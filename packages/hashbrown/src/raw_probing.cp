// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// SSE2 16-byte & NEON 8-byte SwissTable control-byte engines (`Sse2RawTableInner`,
// `NeonRawTableInner`) plus probe-chain diagnostics (`ProbeChainStats`,
// `BucketState`, `LoadFactorReport`, `RawTableInspector`) migrated from
// hashbrown 0.14.5 (`src/raw/{sse2.rs, neon.rs, mod.rs}`).

import {
    EMPTY,
    DELETED,
    GROUP_WIDTH,
    Tag,
    BitMask,
    BitMask16,
    ProbeSeq,
    h1,
    h2,
    isFull,
    specialIsEmpty,
} from "./raw_bitmask.cp";
import {
    Group,
    GroupSse2,
    GroupNeon,
    SSE2_GROUP_WIDTH,
    NEON_GROUP_WIDTH,
} from "./raw_group.cp";
import {
    TableLayout,
    InsertSlot,
    AllocationInfo,
    bucketMaskToCapacity,
    capacityToBuckets,
} from "./raw_layout.cp";
import { RawTableInner, TableMetrics } from "./raw_inner.cp";

/// Compile-time feature flag: enables SIMD-width SwissTable control engines.
pub const FEATURE_SIMD_TABLES: bool = true;

// ============================================================================
// SSE2 16-Byte Group SwissTable Engine (src/raw/sse2.rs + src/raw/mod.rs)
// ============================================================================

/// Full 16-byte SSE2-width SwissTable control-byte engine.
///
/// Mirrors `RawTableInner` compiled with `Group = sse2::Group` (`WIDTH = 16`):
/// - Control array length is `buckets + 16` with a 16-byte mirrored wrap-around suffix.
/// - Quadratic triangular probing advances by multiples of 16.
/// - Exact 16-lane `BitMask16` matching with zero false positives.
@cfg(FEATURE_SIMD_TABLES)
pub struct Sse2RawTableInner {
    /// Control byte array of length `buckets + 16` (or 16 when empty).
    pub ctrl: Vec<u8>,
    /// Bucket mask (`buckets - 1`, or 0 when empty singleton).
    pub bucket_mask: usize,
    /// Remaining `EMPTY` slots usable before rehash/growth.
    pub growth_left: usize,
    /// Number of currently occupied buckets.
    pub items: usize,
    /// Element layout metadata (aligned to at least 16 bytes for SSE2).
    pub layout: TableLayout,

    /// Creates a new empty `Sse2RawTableInner` without allocating buckets.
    pub static fn newEmpty(elem_size: usize, elem_align: usize): Sse2RawTableInner {
        let align16 = if (elem_align > SSE2_GROUP_WIDTH) { elem_align } else { SSE2_GROUP_WIDTH };
        let layout = TableLayout { size: elem_size, ctrl_align: align16 };
        let ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < SSE2_GROUP_WIDTH) {
            ctrl.push(EMPTY);
            i = i + 1;
        }
        return Sse2RawTableInner {
            ctrl: ctrl,
            bucket_mask: 0,
            growth_left: 0,
            items: 0,
            layout: layout,
        };
    }

    /// Creates a new `Sse2RawTableInner` with exact power-of-two `num_buckets`.
    pub static fn newWithBuckets(num_buckets: usize, elem_size: usize, elem_align: usize): Sse2RawTableInner {
        if (num_buckets == 0) {
            return Sse2RawTableInner.newEmpty(elem_size, elem_align);
        }
        let align16 = if (elem_align > SSE2_GROUP_WIDTH) { elem_align } else { SSE2_GROUP_WIDTH };
        let layout = TableLayout { size: elem_size, ctrl_align: align16 };
        let num_ctrl = num_buckets + SSE2_GROUP_WIDTH;
        let ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < num_ctrl) {
            ctrl.push(EMPTY);
            i = i + 1;
        }
        let mask = num_buckets - 1;
        return Sse2RawTableInner {
            ctrl: ctrl,
            bucket_mask: mask,
            growth_left: bucketMaskToCapacity(mask),
            items: 0,
            layout: layout,
        };
    }

    /// Allocates a new `Sse2RawTableInner` with capacity for at least `cap` elements.
    pub static fn withCapacity(cap: usize, elem_size: usize, elem_align: usize): Sse2RawTableInner {
        if (cap == 0) {
            return Sse2RawTableInner.newEmpty(elem_size, elem_align);
        }
        if (num_buckets := capacityToBuckets(cap)) {
            return Sse2RawTableInner.newWithBuckets(num_buckets, elem_size, elem_align);
        }
        return Sse2RawTableInner.newEmpty(elem_size, elem_align);
    }

    /// Returns `true` if unallocated empty singleton.
    pub fn isEmptySingleton(): bool {
        return _.bucket_mask == 0;
    }

    /// Returns total bucket count (0 if empty singleton, else `bucket_mask + 1`).
    pub fn buckets(): usize {
        if (_.bucket_mask == 0) {
            return 0;
        }
        return _.bucket_mask + 1;
    }

    /// Returns total control byte count (`buckets + 16`).
    pub fn numCtrlBytes(): usize {
        return _.buckets() + SSE2_GROUP_WIDTH;
    }

    /// Returns effective capacity under SwissTable 7/8 load factor.
    pub fn capacity(): usize {
        if (_.bucket_mask == 0) {
            return 0;
        }
        return bucketMaskToCapacity(_.bucket_mask);
    }

    /// Returns occupied entry count.
    pub fn len(): usize {
        return _.items;
    }

    /// Returns `true` if empty.
    pub fn isEmpty(): bool {
        return _.items == 0;
    }

    /// Reads the control byte at `index`.
    pub fn ctrlByte(index: usize): u8 {
        if (index < _.ctrl.len) {
            return _.ctrl[index];
        }
        return EMPTY;
    }

    /// Returns `true` if bucket `index` is full.
    pub fn isBucketFull(index: usize): bool {
        return isFull(_.ctrlByte(index));
    }

    /// Sets the control byte at `index` and mirrors into the 16-byte wrap-around suffix.
    pub fn setCtrl(*_, index: usize, ctrl_val: u8) {
        if (_.bucket_mask == 0) {
            return;
        }
        let num_buckets = _.bucket_mask + 1;
        _.ctrl[index] = ctrl_val;
        let index2 = ((index -% SSE2_GROUP_WIDTH) & _.bucket_mask) + SSE2_GROUP_WIDTH;
        if (index2 < _.ctrl.len) {
            _.ctrl[index2] = ctrl_val;
        }
        if (index < SSE2_GROUP_WIDTH && (num_buckets + index) < _.ctrl.len) {
            _.ctrl[num_buckets + index] = ctrl_val;
        }
    }

    /// Loads a 16-byte `GroupSse2` starting at `pos`.
    pub fn loadGroup(pos: usize): GroupSse2 {
        let lo: u64 = 0;
        let hi: u64 = 0;
        let i: usize = 0;
        while (i < 8) {
            let idx = pos + i;
            let b: u8 = if (idx < _.ctrl.len) { _.ctrl[idx] } else { EMPTY };
            lo = lo | ((b as u64) << ((i * 8) as u64));
            i = i + 1;
        }
        let j: usize = 0;
        while (j < 8) {
            let idx = pos + 8 + j;
            let b: u8 = if (idx < _.ctrl.len) { _.ctrl[idx] } else { EMPTY };
            hi = hi | ((b as u64) << ((j * 8) as u64));
            j = j + 1;
        }
        return GroupSse2 { lo: lo, hi: hi };
    }

    /// Stores a 16-byte `GroupSse2` back into `ctrl` starting at `pos`.
    pub fn storeGroup(*_, pos: usize, group: GroupSse2) {
        let i: usize = 0;
        while (i < SSE2_GROUP_WIDTH) {
            let idx = pos + i;
            if (idx < _.ctrl.len) {
                _.ctrl[idx] = group.lane(i);
            }
            i = i + 1;
        }
    }

    /// Starts a 16-byte-stride quadratic `ProbeSeq` for `hash_val`.
    pub fn probeSeq(hash_val: u64): ProbeSeq {
        return ProbeSeq.startWithWidth(hash_val, _.bucket_mask, SSE2_GROUP_WIDTH);
    }

    /// Finds the first `EMPTY` or `DELETED` slot in a 16-byte `GroupSse2`.
    pub fn findInsertSlotInGroup(group: GroupSse2, seq: ProbeSeq): usize? {
        if (b := group.matchEmptyOrDeleted().lowestSetBit()) {
            return (seq.pos + b) & _.bucket_mask;
        }
        return null;
    }

    /// Finds an `InsertSlot` for `hash_val` using 16-byte SSE2 group probing.
    pub fn findInsertSlot(hash_val: u64): InsertSlot {
        if (_.bucket_mask == 0) {
            return InsertSlot.new(0);
        }
        let seq = _.probeSeq(hash_val);
        let limit = _.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.loadGroup(seq.pos);
            if (slot := _.findInsertSlotInGroup(group, seq)) {
                return InsertSlot.new(slot);
            }
            seq.moveNext(_.bucket_mask);
            steps = steps + 1;
        }
        return InsertSlot.new(0);
    }

    /// Records insertion at `index` with `hash_val`, updating control bytes and counters.
    pub fn prepareInsertSlot(*_, index: usize, hash_val: u64): u8 {
        let old_ctrl = _.ctrlByte(index);
        if (specialIsEmpty(old_ctrl) && _.growth_left > 0) {
            _.growth_left = _.growth_left - 1;
        }
        _.setCtrl(index, h2(hash_val));
        _.items = _.items + 1;
        return old_ctrl;
    }

    /// Erases bucket `index` using 16-byte SSE2 empty-window tombstoning.
    pub fn erase(*_, index: usize) {
        if (_.bucket_mask == 0 || !_.isBucketFull(index)) {
            return;
        }
        let index_before = (index -% SSE2_GROUP_WIDTH) & _.bucket_mask;
        let empty_before = _.loadGroup(index_before).matchEmpty();
        let empty_after = _.loadGroup(index).matchEmpty();
        let ctrl_val: u8 = if (empty_before.leadingZeros() + empty_after.trailingZeros() >= SSE2_GROUP_WIDTH) {
            DELETED
        } else {
            _.growth_left = _.growth_left + 1;
            EMPTY
        };
        _.setCtrl(index, ctrl_val);
        if (_.items > 0) {
            _.items = _.items - 1;
        }
    }

    /// Resets all control bytes to `EMPTY` without deallocating.
    pub fn clearNoDrop(*_) {
        if (_.isEmptySingleton()) {
            return;
        }
        let i: usize = 0;
        while (i < _.ctrl.len) {
            _.ctrl[i] = EMPTY;
            i = i + 1;
        }
        _.items = 0;
        _.growth_left = bucketMaskToCapacity(_.bucket_mask);
    }

    /// Converts special bytes to `EMPTY` and full bytes to `DELETED` across 16-byte groups.
    pub fn prepareRehashInPlace(*_) {
        if (_.isEmptySingleton()) {
            return;
        }
        let num_buckets = _.buckets();
        let i: usize = 0;
        while (i < num_buckets) {
            let group = _.loadGroup(i);
            _.storeGroup(i, group.convertSpecialToEmptyAndFullToDeleted());
            i = i + SSE2_GROUP_WIDTH;
        }
        let j: usize = 0;
        while (j < SSE2_GROUP_WIDTH && (num_buckets + j) < _.ctrl.len) {
            _.ctrl[num_buckets + j] = _.ctrl[j];
            j = j + 1;
        }
    }

    /// Collects exact H2-matching candidate indices along the 16-byte SSE2 probe sequence.
    pub fn collectHashCandidates(hash_val: u64): Vec<usize> {
        let out: Vec<usize> = [];
        if (_.isEmptySingleton()) {
            return out;
        }
        let tag = h2(hash_val);
        let seq = _.probeSeq(hash_val);
        let limit = _.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    let idx = (seq.pos + b) & _.bucket_mask;
                    out.push(idx);
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return out;
            }
            seq.moveNext(_.bucket_mask);
            steps = steps + 1;
        }
        return out;
    }

    /// Collects occupancy metrics for this SSE2 table.
    pub fn metrics(): TableMetrics {
        let num_buckets = _.buckets();
        let deleted_count: usize = 0;
        let empty_count: usize = 0;
        let i: usize = 0;
        while (i < num_buckets) {
            let b = _.ctrlByte(i);
            if (b == DELETED) {
                deleted_count = deleted_count + 1;
            } else if (b == EMPTY) {
                empty_count = empty_count + 1;
            }
            i = i + 1;
        }
        return TableMetrics {
            buckets: num_buckets,
            items: _.items,
            growth_left: _.growth_left,
            deleted_count: deleted_count,
            empty_count: empty_count,
            capacity: _.capacity(),
        };
    }

    /// Deep-clones this `Sse2RawTableInner`.
    pub fn cloneInner(): Sse2RawTableInner {
        let new_ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < _.ctrl.len) {
            new_ctrl.push(_.ctrl[i]);
            i = i + 1;
        }
        return Sse2RawTableInner {
            ctrl: new_ctrl,
            bucket_mask: _.bucket_mask,
            growth_left: _.growth_left,
            items: _.items,
            layout: _.layout,
        };
    }
}

// ============================================================================
// ARM NEON 8-Byte Group SwissTable Engine (src/raw/neon.rs + src/raw/mod.rs)
// ============================================================================

/// Full 8-byte ARM NEON-width SwissTable control-byte engine.
///
/// Mirrors `RawTableInner` compiled with `Group = neon::Group` (`WIDTH = 8`),
/// using exact byte-equality matching (`vceq_u8` semantics) with zero false positives.
@cfg(FEATURE_SIMD_TABLES)
pub struct NeonRawTableInner {
    /// Control byte array of length `buckets + 8`.
    pub ctrl: Vec<u8>,
    /// Bucket mask (`buckets - 1`, or 0 when empty).
    pub bucket_mask: usize,
    /// Remaining empty slots usable before growth/rehash.
    pub growth_left: usize,
    /// Occupied entry count.
    pub items: usize,
    /// Layout metadata.
    pub layout: TableLayout,

    /// Creates an empty `NeonRawTableInner`.
    pub static fn newEmpty(elem_size: usize, elem_align: usize): NeonRawTableInner {
        let layout = TableLayout.new(elem_size, elem_align);
        let ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < NEON_GROUP_WIDTH) {
            ctrl.push(EMPTY);
            i = i + 1;
        }
        return NeonRawTableInner {
            ctrl: ctrl,
            bucket_mask: 0,
            growth_left: 0,
            items: 0,
            layout: layout,
        };
    }

    /// Creates a `NeonRawTableInner` with exact power-of-two `num_buckets`.
    pub static fn newWithBuckets(num_buckets: usize, elem_size: usize, elem_align: usize): NeonRawTableInner {
        if (num_buckets == 0) {
            return NeonRawTableInner.newEmpty(elem_size, elem_align);
        }
        let layout = TableLayout.new(elem_size, elem_align);
        let num_ctrl = num_buckets + NEON_GROUP_WIDTH;
        let ctrl: Vec<u8> = [];
        let i: usize = 0;
        while (i < num_ctrl) {
            ctrl.push(EMPTY);
            i = i + 1;
        }
        let mask = num_buckets - 1;
        return NeonRawTableInner {
            ctrl: ctrl,
            bucket_mask: mask,
            growth_left: bucketMaskToCapacity(mask),
            items: 0,
            layout: layout,
        };
    }

    /// Returns total bucket count.
    pub fn buckets(): usize {
        if (_.bucket_mask == 0) {
            return 0;
        }
        return _.bucket_mask + 1;
    }

    /// Returns effective capacity.
    pub fn capacity(): usize {
        if (_.bucket_mask == 0) {
            return 0;
        }
        return bucketMaskToCapacity(_.bucket_mask);
    }

    /// Reads control byte at `index`.
    pub fn ctrlByte(index: usize): u8 {
        if (index < _.ctrl.len) {
            return _.ctrl[index];
        }
        return EMPTY;
    }

    /// Sets control byte at `index` with 8-byte wrap-around mirroring.
    pub fn setCtrl(*_, index: usize, ctrl_val: u8) {
        if (_.bucket_mask == 0) {
            return;
        }
        let num_buckets = _.bucket_mask + 1;
        _.ctrl[index] = ctrl_val;
        let index2 = ((index -% NEON_GROUP_WIDTH) & _.bucket_mask) + NEON_GROUP_WIDTH;
        if (index2 < _.ctrl.len) {
            _.ctrl[index2] = ctrl_val;
        }
        if (index < NEON_GROUP_WIDTH && (num_buckets + index) < _.ctrl.len) {
            _.ctrl[num_buckets + index] = ctrl_val;
        }
    }

    /// Loads an 8-byte `GroupNeon` starting at `pos`.
    pub fn loadGroup(pos: usize): GroupNeon {
        let word: u64 = 0;
        let i: usize = 0;
        while (i < NEON_GROUP_WIDTH) {
            let idx = pos + i;
            let b: u8 = if (idx < _.ctrl.len) { _.ctrl[idx] } else { EMPTY };
            word = word | ((b as u64) << ((i * 8) as u64));
            i = i + 1;
        }
        return GroupNeon { word: word };
    }

    /// Finds an `InsertSlot` using NEON 8-byte group probing.
    pub fn findInsertSlot(hash_val: u64): InsertSlot {
        if (_.bucket_mask == 0) {
            return InsertSlot.new(0);
        }
        let seq = ProbeSeq.startWithWidth(hash_val, _.bucket_mask, NEON_GROUP_WIDTH);
        let limit = _.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.loadGroup(seq.pos);
            if (b := group.matchEmptyOrDeleted().lowestSetBit()) {
                return InsertSlot.new((seq.pos + b) & _.bucket_mask);
            }
            seq.moveNext(_.bucket_mask);
            steps = steps + 1;
        }
        return InsertSlot.new(0);
    }

    /// Records insertion at `index` with `hash_val`.
    pub fn prepareInsertSlot(*_, index: usize, hash_val: u64): u8 {
        let old_ctrl = _.ctrlByte(index);
        if (specialIsEmpty(old_ctrl) && _.growth_left > 0) {
            _.growth_left = _.growth_left - 1;
        }
        _.setCtrl(index, h2(hash_val));
        _.items = _.items + 1;
        return old_ctrl;
    }

    /// Erases bucket `index` using NEON 8-byte empty-window tombstoning.
    pub fn erase(*_, index: usize) {
        if (_.bucket_mask == 0 || !isFull(_.ctrlByte(index))) {
            return;
        }
        let index_before = (index -% NEON_GROUP_WIDTH) & _.bucket_mask;
        let empty_before = _.loadGroup(index_before).matchEmpty();
        let empty_after = _.loadGroup(index).matchEmpty();
        let ctrl_val: u8 = if (empty_before.leadingZeros() + empty_after.trailingZeros() >= NEON_GROUP_WIDTH) {
            DELETED
        } else {
            _.growth_left = _.growth_left + 1;
            EMPTY
        };
        _.setCtrl(index, ctrl_val);
        if (_.items > 0) {
            _.items = _.items - 1;
        }
    }

    /// Collects exact H2-matching candidate indices using NEON `matchByte`.
    pub fn collectHashCandidates(hash_val: u64): Vec<usize> {
        let out: Vec<usize> = [];
        if (_.bucket_mask == 0) {
            return out;
        }
        let tag = h2(hash_val);
        let seq = ProbeSeq.startWithWidth(hash_val, _.bucket_mask, NEON_GROUP_WIDTH);
        let limit = _.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = _.loadGroup(seq.pos);
            let mask_iter = group.matchByte(tag).intoIter();
            while (mask_iter.hasNext()) {
                if (b := mask_iter.next()) {
                    out.push((seq.pos + b) & _.bucket_mask);
                }
            }
            if (group.matchEmpty().anyBitSet()) {
                return out;
            }
            seq.moveNext(_.bucket_mask);
            steps = steps + 1;
        }
        return out;
    }
}

// ============================================================================
// SwissTable Probe-Chain & Load-Factor Diagnostics
// ============================================================================

/// Classification of a single SwissTable bucket control byte.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BucketState {
    /// Bucket is empty (`0xFF`).
    Empty,
    /// Bucket is a deleted tombstone (`0x80`).
    Deleted,
    /// Bucket is occupied with a 7-bit H2 tag (`0x00..=0x7F`).
    Full,
}

/// Statistics describing probe-chain behavior and clustering in a `RawTableInner`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ProbeChainStats {
    /// Number of occupied buckets scanned.
    pub full_count: usize,
    /// Number of tombstone buckets scanned.
    pub deleted_count: usize,
    /// Number of empty buckets scanned.
    pub empty_count: usize,
    /// Longest contiguous run of non-empty (full or deleted) buckets.
    pub max_cluster_len: usize,
    /// Number of distinct non-empty clusters.
    pub cluster_count: usize,
    /// Load factor in basis points (`0..=10000`, where `8750` == 87.5%).
    pub load_factor_bps: usize,
    /// Tombstone ratio in basis points (`0..=10000`).
    pub tombstone_bps: usize,
    /// `true` if all SwissTable structural invariants hold (power-of-two buckets,
    /// mirrored trailing control bytes, exact item count).
    pub invariants_valid: bool,
}

/// Inspector utility for auditing SwissTable `RawTableInner` invariants and
/// measuring probe-chain clustering.
pub struct RawTableInspector {
    /// Marker tag.
    pub tag: u8,

    /// Classifies a raw control byte into `BucketState`.
    pub static fn classifyByte(ctrl_byte: u8): BucketState {
        if (ctrl_byte == EMPTY) {
            return BucketState.Empty;
        }
        if (ctrl_byte == DELETED) {
            return BucketState.Deleted;
        }
        return BucketState.Full;
    }

    /// Audits all SwissTable invariants on `inner` and returns a `ProbeChainStats` report.
    pub static fn inspect(inner: RawTableInner): ProbeChainStats {
        let num_buckets = inner.buckets();
        if (num_buckets == 0) {
            return ProbeChainStats {
                full_count: 0,
                deleted_count: 0,
                empty_count: 0,
                max_cluster_len: 0,
                cluster_count: 0,
                load_factor_bps: 0,
                tombstone_bps: 0,
                invariants_valid: inner.items == 0 && inner.growth_left == 0,
            };
        }

        let full_count: usize = 0;
        let deleted_count: usize = 0;
        let empty_count: usize = 0;
        let max_cluster: usize = 0;
        let cur_cluster: usize = 0;
        let cluster_count: usize = 0;
        let in_cluster: bool = false;

        let i: usize = 0;
        while (i < num_buckets) {
            let b = inner.ctrlByte(i);
            if (b == EMPTY) {
                empty_count = empty_count + 1;
                if (in_cluster) {
                    if (cur_cluster > max_cluster) {
                        max_cluster = cur_cluster;
                    }
                    cur_cluster = 0;
                    in_cluster = false;
                }
            } else {
                if (b == DELETED) {
                    deleted_count = deleted_count + 1;
                } else {
                    full_count = full_count + 1;
                }
                if (!in_cluster) {
                    cluster_count = cluster_count + 1;
                    in_cluster = true;
                }
                cur_cluster = cur_cluster + 1;
            }
            i = i + 1;
        }
        if (cur_cluster > max_cluster) {
            max_cluster = cur_cluster;
        }

        // Verify power-of-two buckets, exact item count, and mirrored trailing group.
        let pow2_ok = (num_buckets & (num_buckets - 1)) == 0;
        let count_ok = full_count == inner.items;
        let mirror_ok: bool = true;
        let j: usize = 0;
        while (j < GROUP_WIDTH && (num_buckets + j) < inner.ctrl.len) {
            if (inner.ctrl[num_buckets + j] != inner.ctrl[j]) {
                mirror_ok = false;
            }
            j = j + 1;
        }

        let load_bps = (full_count * 10000) / num_buckets;
        let tomb_bps = (deleted_count * 10000) / num_buckets;

        return ProbeChainStats {
            full_count: full_count,
            deleted_count: deleted_count,
            empty_count: empty_count,
            max_cluster_len: max_cluster,
            cluster_count: cluster_count,
            load_factor_bps: load_bps,
            tombstone_bps: tomb_bps,
            invariants_valid: pow2_ok && count_ok && mirror_ok,
        };
    }

    /// Computes how many group probe steps `hash_val` takes before hitting an `EMPTY`
    /// byte in `inner` (upper-bounded by `inner.buckets()`).
    pub static fn measureProbeGroups(inner: RawTableInner, hash_val: u64): usize {
        if (inner.isEmptySingleton()) {
            return 0;
        }
        let seq = inner.probeSeq(hash_val);
        let limit = inner.buckets();
        let steps: usize = 0;
        while (steps <= limit) {
            let group = inner.loadGroup(seq.pos);
            steps = steps + 1;
            if (group.matchEmpty().anyBitSet()) {
                return steps;
            }
            seq.moveNext(inner.bucket_mask);
        }
        return steps;
    }
}
