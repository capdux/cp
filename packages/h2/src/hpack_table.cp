// Source: crates.io/h2 (https://github.com/hyperium/h2)
// HPACK dynamic table with Robin Hood hash index, ring-buffer FIFO eviction,
// and migrated `probe_loop!` macro (`h2::hpack::table`).

import {
    HPACK_DYNAMIC_TABLE_OFFSET,
    HPACK_ENTRY_OVERHEAD,
    Header,
    HeaderKind,
    fnv1aHashBytes,
    fnv1aHashHeaderPair,
    hpackEqBytes,
    staticTableFind,
    staticTableFindName,
} from "./hpack_header.cp";

/// Compile-time feature gate mirroring Cargo `unstable` feature.
const FEATURE_UNSTABLE: bool = true;

/// Maximum dynamic table capacity in bytes (`65,536`).
pub const HPACK_TABLE_MAX_SIZE: usize = 65536;
/// Fixed ring-buffer slot capacity for zero-allocation dynamic table storage (`256` entries).
pub const HPACK_TABLE_SLOTS_CAP: usize = 256;
/// Fixed open-addressing hash bucket capacity (`512`, power-of-two, load factor <= 0.5).
pub const HPACK_TABLE_BUCKETS_CAP: usize = 512;
/// Bitmask for bucket index wrapping (`HPACK_TABLE_BUCKETS_CAP - 1`).
pub const HPACK_TABLE_BUCKET_MASK: usize = 511;

/// Hash value wrapper mirroring `h2::hpack::table::HashValue`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HashValue {
    /// 64-bit FNV-1a hash.
    pub raw: u64 = 0;

    /// Computes hash for a header `(name, value)` pair.
    pub static fn hashHeader(h: Header): HashValue {
        return HashValue{ raw: fnv1aHashHeaderPair(h.field_name, h.field_value) };
    }

    /// Computes hash for a header `name` alone.
    pub static fn hashName(name: string): HashValue {
        return HashValue{ raw: fnv1aHashBytes(name) };
    }

    /// Computes the desired bucket index in `[0, HPACK_TABLE_BUCKETS_CAP)`.
    pub fn desiredPos(mask: usize): usize {
        return (_.raw as usize) & mask;
    }
}

/// Hash bucket position entry mirroring `h2::hpack::table::Pos`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct TablePos {
    /// Slot ring-buffer monotonic sequence index.
    pub slot_seq: usize = 0;
    /// Cached hash value for Robin Hood probe distance computation.
    pub hash_val: HashValue = HashValue{ raw: 0 };
    /// True if this bucket is occupied.
    pub occupied: bool = false;
}

/// Dynamic table entry slot mirroring `h2::hpack::table::Slot`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TableSlot {
    /// Cached header hash.
    pub hash_val: HashValue = HashValue{ raw: 0 };
    /// Stored header entry.
    pub header: Header = Header{ header_kind: HeaderKind.Field, field_name: "", field_value: "", sensitive: false };
    /// Optional chain link to older slot with same header name.
    pub next_seq: usize? = null;
    /// True if this slot currently holds a live entry.
    pub occupied: bool = false;
}

/// Discriminant for [`TableIndex`] lookup/insert results.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum TableIndexKind {
    /// Both name and value are already indexed at `index`.
    Indexed,
    /// Only the header name is indexed at `index`.
    Name,
    /// The full header was newly inserted into the dynamic table at `index`.
    Inserted,
    /// Only the value was newly inserted while name matched at `index`.
    InsertedValue,
    /// The header was not indexed (e.g. too large for `max_size`).
    NotIndexed,
}

/// Result of querying or inserting a header in [`Table`] (`h2::hpack::table::Index`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct TableIndex {
    /// Outcome discriminant.
    pub kind: TableIndexKind = TableIndexKind.NotIndexed;
    /// 1-based HPACK index (static `1..=61` or dynamic `>= 62`).
    pub hpack_index: usize = 0;
    /// Slot sequence index for `InsertedValue`.
    pub slot_index: usize = 0;
    /// Associated header entry.
    pub header: Header = Header{ header_kind: HeaderKind.Field, field_name: "", field_value: "", sensitive: false };
}

/// Migrated from Rust `macro_rules! probe_loop!` (`src/hpack/table.rs:60`).
///
/// Advances an open-addressing probe cursor modulo `table_len` (wrapping from `table_len - 1` to `0`).
pub fn probeLoopNext(probe: usize, table_len: usize): usize {
    if (table_len == 0) {
        return 0;
    }
    const next = probe + 1;
    if (next < table_len) {
        return next;
    }
    return 0;
}

/// Computes the Robin Hood probe distance of `pos` from its ideal bucket `desired`.
pub fn probeDistance(mask: usize, hash: HashValue, current_pos: usize): usize {
    const desired = hash.desiredPos(mask);
    if (current_pos >= desired) {
        return current_pos - desired;
    }
    return (mask + 1) - desired + current_pos;
}

/// HPACK dynamic table for both encoding and decoding (`h2::hpack::Table`).
///
/// Maintains a FIFO ring buffer of entries with RFC 7541 Section 4.1 byte-size accounting
/// (`name.len + value.len + 32`) and an open-addressing hash index for O(1) lookup.
@[Copy, Clone, Debug]
pub struct Table {
    /// Power-of-two bucket mask (`HPACK_TABLE_BUCKET_MASK`).
    pub mask: usize = HPACK_TABLE_BUCKET_MASK;
    /// Open-addressing hash buckets indexing into `slots`.
    pub indices: [512]TablePos = [TablePos{ slot_seq: 0, hash_val: HashValue{ raw: 0 }, occupied: false }; 512];
    /// Ring buffer of dynamic table entries.
    pub slots: [256]TableSlot = [TableSlot{
        hash_val: HashValue{ raw: 0 },
        header: Header{ header_kind: HeaderKind.Field, field_name: "", field_value: "", sensitive: false },
        next_seq: null,
        occupied: false,
    }; 256];
    /// Monotonic count of total insertions (newest entry has seq `inserted - 1`).
    pub inserted: usize = 0;
    /// Number of currently live entries in the ring buffer.
    pub live_count: usize = 0;
    /// Current dynamic table size in RFC 7541 octets.
    pub cur_size: usize = 0;
    /// Maximum allowed dynamic table size in RFC 7541 octets.
    pub max_size: usize = 4096;

    /// Creates a new `Table` with the given `max_table_size` (capped at `HPACK_TABLE_MAX_SIZE`).
    pub static fn new(max_table_size: usize): Table {
        const clamped = if (max_table_size > HPACK_TABLE_MAX_SIZE) HPACK_TABLE_MAX_SIZE else max_table_size;
        const empty_pos = TablePos{ slot_seq: 0, hash_val: HashValue{ raw: 0 }, occupied: false };
        const empty_slot = TableSlot{
            hash_val: HashValue{ raw: 0 },
            header: Header{ header_kind: HeaderKind.Field, field_name: "", field_value: "", sensitive: false },
            next_seq: null,
            occupied: false,
        };
        const idx_arr: [512]TablePos = [empty_pos; 512];
        const slot_arr: [256]TableSlot = [empty_slot; 256];
        return Table{
            mask: HPACK_TABLE_BUCKET_MASK,
            indices: idx_arr,
            slots: slot_arr,
            inserted: 0,
            live_count: 0,
            cur_size: 0,
            max_size: clamped,
        };
    }

    /// Returns the current dynamic table size in RFC 7541 bytes.
    pub fn size(): usize {
        return _.cur_size;
    }

    /// Returns the configured maximum dynamic table size in RFC 7541 bytes.
    pub fn maxSize(): usize {
        return _.max_size;
    }

    /// Returns the number of live entries currently stored in the dynamic table.
    pub fn len(): usize {
        return _.live_count;
    }

    /// Returns true if the dynamic table has no live entries.
    pub fn isEmpty(): bool {
        return _.live_count == 0;
    }

    /// Returns the ring-buffer capacity (`HPACK_TABLE_SLOTS_CAP`).
    pub fn capacity(): usize {
        return HPACK_TABLE_SLOTS_CAP;
    }

    /// Retrieves a dynamic table entry by 0-based dynamic offset (`0` = most recently inserted).
    pub fn getDynamic(dyn_idx: usize): Header? {
        if (dyn_idx >= _.live_count) {
            return null;
        }
        const seq = _.inserted - 1 - dyn_idx;
        const slot_pos = seq % HPACK_TABLE_SLOTS_CAP;
        if (!_.slots[slot_pos].occupied) {
            return null;
        }
        return _.slots[slot_pos].header;
    }

    /// Retrieves a dynamic table entry by 1-based HPACK index (`>= 62`).
    pub fn getByHpackIndex(hpack_idx: usize): Header? {
        if (hpack_idx < HPACK_DYNAMIC_TABLE_OFFSET) {
            return null;
        }
        return _.getDynamic(hpack_idx - HPACK_DYNAMIC_TABLE_OFFSET);
    }

    /// Converts a monotonic slot sequence number into its current 1-based HPACK index.
    pub fn seqToHpackIndex(seq: usize): usize {
        const dyn_idx = _.inserted - 1 - seq;
        return HPACK_DYNAMIC_TABLE_OFFSET + dyn_idx;
    }

    /// Updates `max_size` and evicts oldest entries until `cur_size <= new_max`.
    pub fn setMaxSize(*_, new_max: usize) {
        const clamped = if (new_max > HPACK_TABLE_MAX_SIZE) HPACK_TABLE_MAX_SIZE else new_max;
        _.max_size = clamped;
        _.evictToFit(0);
    }

    /// Evicts oldest entries so that `cur_size + needed <= max_size` and `live_count < HPACK_TABLE_SLOTS_CAP`.
    pub fn evictToFit(*_, needed: usize) {
        while (_.live_count > 0 && (_.cur_size + needed > _.max_size || _.live_count >= HPACK_TABLE_SLOTS_CAP)) {
            const oldest_seq = _.inserted - _.live_count;
            const slot_pos = oldest_seq % HPACK_TABLE_SLOTS_CAP;
            if (_.slots[slot_pos].occupied) {
                const entry_len = _.slots[slot_pos].header.len();
                if (_.cur_size >= entry_len) {
                    _.cur_size -= entry_len;
                } else {
                    _.cur_size = 0;
                }
                _.removeBucket(oldest_seq, _.slots[slot_pos].hash_val);
                _.slots[slot_pos].occupied = false;
                _.slots[slot_pos].next_seq = null;
            }
            _.live_count -= 1;
        }
    }

    /// Clears all entries from the dynamic table.
    pub fn clear(*_) {
        _.live_count = 0;
        _.cur_size = 0;
        let i: usize = 0;
        while (i < HPACK_TABLE_BUCKETS_CAP) {
            _.indices[i].occupied = false;
            i += 1;
        }
        let j: usize = 0;
        while (j < HPACK_TABLE_SLOTS_CAP) {
            _.slots[j].occupied = false;
            _.slots[j].next_seq = null;
            j += 1;
        }
    }

    /// Inserts a bucket entry into the open-addressing hash index using `probeLoopNext`.
    pub fn insertBucket(*_, seq: usize, h: HashValue) {
        let probe = h.desiredPos(_.mask);
        let steps: usize = 0;
        while (steps < HPACK_TABLE_BUCKETS_CAP) {
            if (!_.indices[probe].occupied) {
                _.indices[probe] = TablePos{
                    slot_seq: seq,
                    hash_val: h,
                    occupied: true,
                };
                return;
            }
            probe = probeLoopNext(probe, HPACK_TABLE_BUCKETS_CAP);
            steps += 1;
        }
    }

    /// Removes a specific `seq` bucket from the open-addressing index using backward-shift deletion.
    pub fn removeBucket(*_, seq: usize, h: HashValue) {
        let probe = h.desiredPos(_.mask);
        let steps: usize = 0;
        while (steps < HPACK_TABLE_BUCKETS_CAP) {
            if (!_.indices[probe].occupied) {
                return;
            }
            if (_.indices[probe].slot_seq == seq) {
                _.indices[probe].occupied = false;
                // Backward-shift subsequent displaced entries to preserve probe chains.
                let hole = probe;
                let cur = probeLoopNext(hole, HPACK_TABLE_BUCKETS_CAP);
                let shift_steps: usize = 0;
                while (shift_steps < HPACK_TABLE_BUCKETS_CAP && _.indices[cur].occupied) {
                    const dist = probeDistance(_.mask, _.indices[cur].hash_val, cur);
                    if (dist == 0) {
                        break;
                    }
                    _.indices[hole] = _.indices[cur];
                    _.indices[cur].occupied = false;
                    hole = cur;
                    cur = probeLoopNext(cur, HPACK_TABLE_BUCKETS_CAP);
                    shift_steps += 1;
                }
                return;
            }
            probe = probeLoopNext(probe, HPACK_TABLE_BUCKETS_CAP);
            steps += 1;
        }
    }

    /// Inserts `header` into the dynamic table (RFC 7541 Section 4.4).
    ///
    /// If `header.len() > max_size`, clears the table and returns `false` without inserting.
    pub fn insert(*_, header: Header): bool {
        const entry_size = header.len();
        if (entry_size > _.max_size) {
            _.clear();
            return false;
        }
        _.evictToFit(entry_size);
        const seq = _.inserted;
        const slot_pos = seq % HPACK_TABLE_SLOTS_CAP;
        const h = HashValue.hashHeader(header);
        _.slots[slot_pos] = TableSlot{
            hash_val: h,
            header: header,
            next_seq: null,
            occupied: true,
        };
        _.insertBucket(seq, h);
        _.inserted += 1;
        _.live_count += 1;
        _.cur_size += entry_size;
        return true;
    }

    /// Finds an exact `(name, value)` match in the dynamic table, returning its 1-based HPACK index or `0`.
    pub fn findExact(header: Header): usize {
        if (_.live_count == 0) {
            return 0;
        }
        const h = HashValue.hashHeader(header);
        let probe = h.desiredPos(_.mask);
        let steps: usize = 0;
        while (steps < HPACK_TABLE_BUCKETS_CAP) {
            if (!_.indices[probe].occupied) {
                return 0;
            }
            if (_.indices[probe].hash_val.raw == h.raw) {
                const seq = _.indices[probe].slot_seq;
                const slot_pos = seq % HPACK_TABLE_SLOTS_CAP;
                if (_.slots[slot_pos].occupied && _.slots[slot_pos].header.eq(header)) {
                    return _.seqToHpackIndex(seq);
                }
            }
            probe = probeLoopNext(probe, HPACK_TABLE_BUCKETS_CAP);
            steps += 1;
        }
        return 0;
    }

    /// Finds the newest entry in the dynamic table matching `name`, returning its 1-based HPACK index or `0`.
    pub fn findName(name: string): usize {
        let i: usize = 0;
        while (i < _.live_count) {
            const seq = _.inserted - 1 - i;
            const slot_pos = seq % HPACK_TABLE_SLOTS_CAP;
            if (_.slots[slot_pos].occupied && hpackEqBytes(_.slots[slot_pos].header.field_name, name)) {
                return HPACK_DYNAMIC_TABLE_OFFSET + i;
            }
            i += 1;
        }
        return 0;
    }

    /// Looks up `header` in static + dynamic tables and optionally inserts it for future reuse.
    ///
    /// Mirrors `h2::hpack::Table::index`.
    pub fn index(*_, header: Header, allow_insert: bool): TableIndex {
        // 1. Check static table for exact match first.
        const static_exact = staticTableFind(header.field_name, header.field_value);
        if (static_exact > 0) {
            return TableIndex{
                kind: TableIndexKind.Indexed,
                hpack_index: static_exact,
                slot_index: 0,
                header: header,
            };
        }

        // 2. Check dynamic table for exact match.
        const dyn_exact = _.findExact(header);
        if (dyn_exact > 0) {
            return TableIndex{
                kind: TableIndexKind.Indexed,
                hpack_index: dyn_exact,
                slot_index: 0,
                header: header,
            };
        }

        // 3. Check static and dynamic tables for name-only match.
        let name_idx = staticTableFindName(header.field_name);
        if (name_idx == 0) {
            name_idx = _.findName(header.field_name);
        }

        // 4. Insert into dynamic table if permitted and non-sensitive.
        if (allow_insert && !header.sensitive) {
            const inserted_ok = _.insert(header);
            if (inserted_ok) {
                if (name_idx > 0) {
                    return TableIndex{
                        kind: TableIndexKind.InsertedValue,
                        hpack_index: name_idx,
                        slot_index: HPACK_DYNAMIC_TABLE_OFFSET,
                        header: header,
                    };
                }
                return TableIndex{
                    kind: TableIndexKind.Inserted,
                    hpack_index: HPACK_DYNAMIC_TABLE_OFFSET,
                    slot_index: HPACK_DYNAMIC_TABLE_OFFSET,
                    header: header,
                };
            }
        }

        if (name_idx > 0) {
            return TableIndex{
                kind: TableIndexKind.Name,
                hpack_index: name_idx,
                slot_index: 0,
                header: header,
            };
        }

        return TableIndex{
            kind: TableIndexKind.NotIndexed,
            hpack_index: 0,
            slot_index: 0,
            header: header,
        };
    }
}
