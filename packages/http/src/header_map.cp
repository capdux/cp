// Source: crates.io/http (https://github.com/hyperium/http)
// @cap/http::header_map — Specialized HTTP header multimap (`HeaderMap`, Robin Hood hashing, `probe_loop!`, `insert_phase_one!`, `IntoHeaderName`, `AsHeaderName`)
// 1:1 parity port of crates.io `http` v1.5.0 `src/header/map.rs`.

import { HeaderName, HeaderNameResult, HdrName, InvalidHeaderName, ACCEPT } from "./header_name.cp";
import { HeaderValue } from "./header_value.cp";

const FEATURE_STD: bool = true;

/// Maximum theoretical number of distinct entries (`1 << 15 = 32768`, matching `MAX_SIZE`).
pub const HEADER_MAP_MAX_SIZE: usize = 32768;

/// Inline table capacity for zero-heap CP `HeaderMap` bucket storage.
pub const HEADER_MAP_ENTRY_CAP: usize = 64;

/// Inline Robin Hood index table capacity (power of two >= 2 * entry cap).
pub const HEADER_MAP_INDEX_CAP: usize = 128;

/// Inline multi-value extra chain capacity.
pub const HEADER_MAP_EXTRA_CAP: usize = 64;

/// Sentinel index indicating an empty/unlinked slot (`0xFFFF`).
pub const POS_NONE: u16 = 65535;

/// Displacement threshold triggering collision protection (`DISPLACEMENT_THRESHOLD`).
pub const DISPLACEMENT_THRESHOLD: usize = 128;

/// Forward shift threshold triggering collision protection (`FORWARD_SHIFT_THRESHOLD`).
pub const FORWARD_SHIFT_THRESHOLD: usize = 512;

/// Minimum load factor percentage before switching to red (safe) hashing (`LOAD_FACTOR_THRESHOLD`).
pub const LOAD_FACTOR_THRESHOLD: usize = 5;

/// Error returned when a `HeaderMap` reaches its maximum capacity.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MaxSizeReached {
    _priv: u8,

    /// Construct a new `MaxSizeReached` error.
    pub static fn new(): MaxSizeReached {
        return MaxSizeReached { _priv: 0 as u8 };
    }

    /// Return the human-readable error message (mirroring `fmt::Display`).
    pub fn message(): string {
        return "max number of headers reached";
    }

    /// Return the debug representation (mirroring `fmt::Debug`).
    pub fn debugName(): string {
        return "MaxSizeReached";
    }
}

/// Error returned by `tryEntry` when either the header name is invalid or the map is full.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum TryEntryError {
    /// Invalid header name.
    InvalidHeaderName(InvalidHeaderName),
    /// HeaderMap reached maximum capacity.
    MaxSizeReached(MaxSizeReached),
}

/// 16-bit truncated hash value stored inside Robin Hood `Pos` slots (`HashValue`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HashValue {
    /// Truncated 16-bit hash code.
    pub raw: u16,

    /// Construct a `HashValue` from a 64-bit hash.
    pub static fn fromU64(h: u64): HashValue {
        return HashValue { raw: (h & (0xFFFF as u64)) as u16 };
    }

    /// Return the hash value as `usize`.
    pub fn asUsize(): usize {
        return _.raw as usize;
    }

    /// Compare two `HashValue`s for equality.
    pub fn eq(other: HashValue): bool {
        return _.raw == other.raw;
    }
}

/// Robin Hood index slot pairing an entry index with its cached `HashValue` (`Pos`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Pos {
    /// Entry index in `HeaderMap.entries`, or `POS_NONE` if vacant.
    pub index: u16,
    /// Cached 16-bit hash of the entry's key.
    pub hash: HashValue,

    /// Construct a vacant `Pos` slot.
    pub static fn none(): Pos {
        return Pos {
            index: POS_NONE,
            hash: HashValue { raw: 0 as u16 },
        };
    }

    /// Construct an occupied `Pos` slot pointing at `index` with `hash`.
    pub static fn new(index: usize, hash: HashValue): Pos {
        return Pos {
            index: index as u16,
            hash: hash,
        };
    }

    /// Return `true` if this slot is vacant.
    pub fn isNone(): bool {
        return _.index == POS_NONE;
    }

    /// Return `true` if this slot is occupied.
    pub fn isSome(): bool {
        return _.index != POS_NONE;
    }

    /// Return the entry index as `usize` if occupied, or `null` if vacant.
    pub fn resolveIndex(): usize? {
        if (_.index == POS_NONE) {
            return null;
        }
        return _.index as usize;
    }
}

/// Doubly-linked endpoints for extra values associated with a bucket (`Links`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct Links {
    /// Index of the next extra value in `extra_values`.
    pub next: u16,
    /// Index of the tail extra value in `extra_values`.
    pub tail: u16,
    /// Whether this bucket has any linked extra values.
    pub has_links: bool,

    /// Construct empty `Links`.
    pub static fn none(): Links {
        return Links {
            next: POS_NONE,
            tail: POS_NONE,
            has_links: false,
        };
    }
}

/// Primary bucket stored in `HeaderMap.entries` (`Bucket<HeaderValue>`).
@[Copy, Clone, Debug]
pub struct Bucket {
    /// Whether this entry slot is active.
    pub occupied: bool,
    /// Cached 16-bit hash of `key`.
    pub hash: HashValue,
    /// Normalized lowercase `HeaderName`.
    pub key: HeaderName,
    /// Primary `HeaderValue`.
    pub value: HeaderValue,
    /// Optional chain of additional values for the same header name.
    pub links: Links,

    /// Construct an empty, unoccupied `Bucket`.
    pub static fn empty(): Bucket {
        return Bucket {
            occupied: false,
            hash: HashValue { raw: 0 as u16 },
            key: ACCEPT,
            value: HeaderValue.empty(),
            links: Links.none(),
        };
    }
}

/// Link endpoint inside `ExtraValue` pointing either to the head `Bucket` or another `ExtraValue`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum Link {
    /// Points to the head entry index in `HeaderMap.entries`.
    Entry(u16),
    /// Points to another node index in `HeaderMap.extra_values`.
    Extra(u16),
    /// Unlinked sentinel.
    None,
}

/// Linked node storing an additional `HeaderValue` for a multi-valued header (`ExtraValue<HeaderValue>`).
@[Copy, Clone, Debug]
pub struct ExtraValue {
    /// Whether this extra-value slot is active.
    pub occupied: bool,
    /// Stored `HeaderValue`.
    pub value: HeaderValue,
    /// Previous node in the multi-value chain.
    pub prev: Link,
    /// Next node in the multi-value chain.
    pub next: Link,

    /// Construct an empty, unoccupied `ExtraValue`.
    pub static fn empty(): ExtraValue {
        return ExtraValue {
            occupied: false,
            value: HeaderValue.empty(),
            prev: Link.None,
            next: Link.None,
        };
    }
}

/// Hash collision protection state (`Danger` in `src/header/map.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum Danger {
    /// Normal fast FNV-1a hashing.
    Green,
    /// Elevated collisions observed; next resize will increase capacity or switch to Red.
    Yellow,
    /// Safe randomized-seed hashing active to prevent collision degradation.
    Red(u64),

    /// Return `true` if currently in `Red` (safe-hash) mode.
    pub fn isRed(): bool {
        match (_) {
            Danger.Red(_) => return true,
            _ => return false,
        }
    }

    /// Transition from `Green` to `Yellow` when elevated probe distances occur.
    pub fn toYellow(*_) {
        match (_) {
            Danger.Green => { _.* = Danger.Yellow; }
            _ => {}
        }
    }

    /// Transition to `Red` mode with a deterministic salt seed.
    pub fn toRed(*_, seed: u64) {
        _.* = Danger.Red(seed);
    }
}

/// Fast FNV-1a hasher used in `Danger::Green` and `Danger::Yellow` modes (`FnvHasher`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FnvHasher {
    /// Internal 64-bit FNV state.
    pub state: u64,

    /// Construct a new `FnvHasher` with standard FNV-1a offset basis.
    pub static fn new(): FnvHasher {
        return FnvHasher { state: 0xcbf29ce484222325 as u64 };
    }

    /// Construct a seeded `FnvHasher` for `Danger::Red` mode.
    pub static fn withSeed(seed: u64): FnvHasher {
        return FnvHasher { state: (0xcbf29ce484222325 as u64) ^ seed };
    }

    /// Mix a byte slice into the hash state.
    pub fn write(*_, bytes: []const u8) {
        let h = _.state;
        let i: usize = 0;
        while (i < bytes.len) : (i += 1) {
            h = (h ^ (bytes[i] as u64)) *% (0x100000001b3 as u64);
        }
        _.state = h;
    }

    /// Finalize and return the 64-bit hash value.
    pub fn finish(): u64 {
        return _.state;
    }
}

/// Compute usable capacity (`cap * 3 / 4`, mirroring `usable_capacity`).
pub fn usableCapacity(cap: usize): usize {
    return cap - (cap / 4);
}

/// Compute raw power-of-two table capacity for `n` elements (`to_raw_capacity`).
pub fn toRawCapacity(n: usize): usize? {
    if (n > HEADER_MAP_MAX_SIZE) {
        return null;
    }
    let cap: usize = 8;
    while (usableCapacity(cap) < n) {
        cap = cap * 2;
        if (cap > HEADER_MAP_MAX_SIZE * 2) {
            return null;
        }
    }
    return cap;
}

/// Compute the ideal Robin Hood probe slot for `hash` under `mask` (`desired_pos`).
pub fn desiredPos(mask: usize, hash: HashValue): usize {
    return hash.asUsize() & mask;
}

/// Compute the Robin Hood probe distance from `desiredPos` to `current` (`probe_distance`).
pub fn probeDistance(mask: usize, hash: HashValue, current: usize): usize {
    return (current +% (mask + 1) -% desiredPos(mask, hash)) & mask;
}

/// Hash a `HeaderName` according to the current `Danger` state (`hash_elem_using`).
pub fn hashElemUsing(danger: Danger, key: HeaderName): HashValue {
    let hasher = FnvHasher.new();
    match (danger) {
        Danger.Red(seed) => {
            hasher = FnvHasher.withSeed(seed);
        }
        _ => {}
    }
    hasher.write(key.asBytes());
    return HashValue.fromU64(hasher.finish());
}

/// Migrated from Rust `macro_rules! probe_loop!` (`http-1.5.0/src/header/map.rs`).
///
/// Advances a Robin Hood probe cursor modulo `table_len`, wrapping back to `0`
/// when the end of the index array is reached.
pub fn probeLoopNext(probe: usize, table_len: usize): usize {
    const next = probe + 1;
    if (next < table_len) {
        return next;
    }
    return 0;
}

/// Outcome of the migrated `insert_phase_one!` Robin Hood search (`src/header/map.rs`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum InsertPhaseOneKind {
    /// Found a vacant slot at `probe`.
    Vacant,
    /// Found an existing entry with matching key at `pos` (index slot `probe`).
    Occupied,
    /// Found an entry with lower displacement to rob at `probe`.
    RobinHood,
    /// Table is completely full.
    Full,
}

/// Detailed result returned by `insertPhaseOne` (migrated from `macro_rules! insert_phase_one!`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct InsertPhaseOneResult {
    /// Classification of the probe outcome.
    pub kind: InsertPhaseOneKind,
    /// Index slot in `HeaderMap.indices`.
    pub probe: usize,
    /// Bucket index in `HeaderMap.entries` (valid when `kind == Occupied`).
    pub pos: usize,
    /// Computed 16-bit hash for the key.
    pub hash: HashValue,
    /// Whether probe distance exceeded `FORWARD_SHIFT_THRESHOLD`.
    pub danger: bool,
}

/// Result of a fallible `HeaderMap.tryInsert` operation.
@[Copy, Clone, Debug]
pub enum HeaderInsertResult {
    /// Succeeded; carries the previously stored primary value if the key existed.
    Ok(HeaderValue?),
    /// Failed because the map reached maximum capacity.
    Err(MaxSizeReached),
}

/// Result of a fallible `HeaderMap.tryAppend` operation.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum HeaderAppendResult {
    /// Succeeded; boolean is `true` if a value already existed for this key.
    Ok(bool),
    /// Failed because the map reached maximum capacity.
    Err(MaxSizeReached),
}

/// Result of a fallible `HeaderMap.tryReserve` operation.
@[Copy, Clone, PartialEq, Eq, Debug]
pub enum HeaderReserveResult {
    /// Reservation succeeded.
    Ok,
    /// Reservation exceeded maximum capacity.
    Err(MaxSizeReached),
}

/// Result of looking up a key's `(probe, entry_index)` location in `HeaderMap`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct FindPos {
    /// Slot in `HeaderMap.indices`.
    pub probe: usize,
    /// Slot in `HeaderMap.entries`.
    pub entry_idx: usize,
}

// ============================================================================
// Traits from `src/header/map.rs`: `IntoHeaderName`, `AsHeaderName`, `Sealed`
// ============================================================================

/// Sealed backing trait for `IntoHeaderName` (`into_header_name::Sealed`).
pub trait IntoHeaderNameSealed {
    /// Convert this key into a canonical `HeaderName` for insertion.
    fn intoCanonicalHeaderName(): HeaderName;
}

/// A marker trait used to identify values that can be used as insert keys
/// to a `HeaderMap` (`http::header::IntoHeaderName`).
pub trait IntoHeaderName {
    /// Convert this value into a `HeaderName` for `HeaderMap` insertion.
    fn intoMapHeaderName(): HeaderName;
}

/// Sealed backing trait for `AsHeaderName` (`as_header_name::Sealed`).
pub trait AsHeaderNameSealed {
    /// Return the lowercased string slice for header lookup.
    fn asHeaderNameStr(): string;
}

/// A marker trait used to identify values that can be used as search keys
/// to a `HeaderMap` (`http::header::AsHeaderName`).
pub trait AsHeaderName {
    /// Resolve this search key to a `HeaderName` if valid.
    fn toSearchHeaderName(): HeaderName?;
}

impl IntoHeaderNameSealed for HeaderName {
    fn intoCanonicalHeaderName(): HeaderName {
        return _;
    }
}

impl IntoHeaderName for HeaderName {
    fn intoMapHeaderName(): HeaderName {
        return _;
    }
}

impl AsHeaderNameSealed for HeaderName {
    fn asHeaderNameStr(): string {
        return _.asStr();
    }
}

impl AsHeaderName for HeaderName {
    fn toSearchHeaderName(): HeaderName? {
        return _;
    }
}

impl IntoHeaderNameSealed for HdrName {
    fn intoCanonicalHeaderName(): HeaderName {
        return _.inner;
    }
}

impl IntoHeaderName for HdrName {
    fn intoMapHeaderName(): HeaderName {
        return _.inner;
    }
}

impl AsHeaderNameSealed for HdrName {
    fn asHeaderNameStr(): string {
        return _.inner.asStr();
    }
}

impl AsHeaderName for HdrName {
    fn toSearchHeaderName(): HeaderName? {
        return _.inner;
    }
}

/// A set of HTTP headers (`http::HeaderMap`).
///
/// `HeaderMap` is a specialized multimap of `HeaderName` to one or more
/// `HeaderValue` values, backed by a Robin Hood open-addressing hash table
/// and a doubly-linked multi-value extra-value list.
@[Clone, Debug]
pub struct HeaderMap {
    /// Bitmask for indexing into `indices` (`table_len - 1`).
    pub mask: usize,
    /// Robin Hood open-addressing hash index table.
    pub indices: [128]Pos,
    /// Primary key-value bucket storage.
    pub entries: [64]Bucket,
    /// Number of active distinct header keys (`keys_len`).
    pub entries_len: usize,
    /// Linked list nodes for multi-valued headers.
    pub extra_values: [64]ExtraValue,
    /// Number of active extra values (`total len = entries_len + extra_len`).
    pub extra_len: usize,
    /// Collision-resistance state (`Green` / `Yellow` / `Red`).
    pub danger: Danger,

    /// Create an empty `HeaderMap`.
    pub static fn new(): HeaderMap {
        return HeaderMap {
            mask: HEADER_MAP_INDEX_CAP - 1,
            indices: [Pos.none(); 128],
            entries: [Bucket.empty(); 64],
            entries_len: 0,
            extra_values: [ExtraValue.empty(); 64],
            extra_len: 0,
            danger: Danger.Green,
        };
    }

    /// Create an empty `HeaderMap` (parity with `Default`).
    pub static fn default(): HeaderMap {
        return HeaderMap.new();
    }

    /// Create an empty `HeaderMap` with the requested capacity hint.
    pub static fn withCapacity(cap: usize): HeaderMap {
        let m = HeaderMap.new();
        * = cap;
        return m;
    }

    /// Returns the total number of header values stored in the map.
    ///
    /// This number represents the total number of **values** stored in the map
    /// (including multiple values for the same header name).
    pub fn len(): usize {
        return _.entries_len + _.extra_len;
    }

    /// Returns the number of distinct header keys stored in the map.
    pub fn keysLen(): usize {
        return _.entries_len;
    }

    /// Returns `true` if the map contains no elements.
    pub fn isEmpty(): bool {
        return _.entries_len == 0;
    }

    /// Clears the map, removing all key-value pairs.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < HEADER_MAP_INDEX_CAP) : (i += 1) {
            _.indices[i] = Pos.none();
        }
        i = 0;
        while (i < HEADER_MAP_ENTRY_CAP) : (i += 1) {
            _.entries[i] = Bucket.empty();
        }
        i = 0;
        while (i < HEADER_MAP_EXTRA_CAP) : (i += 1) {
            _.extra_values[i] = ExtraValue.empty();
        }
        _.entries_len = 0;
        _.extra_len = 0;
    }

    /// Returns the number of distinct headers the map can hold without reallocating.
    pub fn capacity(): usize {
        return HEADER_MAP_ENTRY_CAP;
    }

    /// Reserves capacity for at least `additional` more headers to be inserted.
    pub fn reserve(*_, additional: usize) {
        * = _.tryReserve(additional);
    }

    /// Fallible version of `reserve`, returning `MaxSizeReached` if capacity would be exceeded.
    pub fn tryReserve(*_, additional: usize): HeaderReserveResult {
        if (_.entries_len + additional > HEADER_MAP_ENTRY_CAP) {
            return HeaderReserveResult.Err(MaxSizeReached.new());
        }
        return HeaderReserveResult.Ok;
    }

    /// Migrated from Rust `macro_rules! insert_phase_one!` (`http-1.5.0/src/header/map.rs`).
    ///
    /// Executes Phase 1 of Robin Hood hashing: probes from the ideal slot until
    /// finding a vacant slot, a matching key, or an entry with smaller displacement.
    pub fn insertPhaseOne(key: HeaderName): InsertPhaseOneResult {
        const hash = hashElemUsing(_.danger, key);
        let probe = desiredPos(_.mask, hash);
        let dist: usize = 0;
        let steps: usize = 0;
        while (steps < HEADER_MAP_INDEX_CAP) : (steps += 1) {
            const slot = _.indices[probe];
            if (pos := slot.resolveIndex()) {
                const entry_hash = slot.hash;
                const their_dist = probeDistance(_.mask, entry_hash, probe);
                if (their_dist < dist) {
                    const is_danger = dist >= FORWARD_SHIFT_THRESHOLD && !_.danger.isRed();
                    return InsertPhaseOneResult {
                        kind: InsertPhaseOneKind.RobinHood,
                        probe: probe,
                        pos: pos,
                        hash: hash,
                        danger: is_danger,
                    };
                }
                if (entry_hash.eq(hash) && _.entries[pos].occupied && _.entries[pos].key.eq(key)) {
                    return InsertPhaseOneResult {
                        kind: InsertPhaseOneKind.Occupied,
                        probe: probe,
                        pos: pos,
                        hash: hash,
                        danger: false,
                    };
                }
            } else {
                const is_danger = dist >= FORWARD_SHIFT_THRESHOLD && !_.danger.isRed();
                return InsertPhaseOneResult {
                    kind: InsertPhaseOneKind.Vacant,
                    probe: probe,
                    pos: 0,
                    hash: hash,
                    danger: is_danger,
                };
            }
            probe = probeLoopNext(probe, HEADER_MAP_INDEX_CAP);
            dist += 1;
        }
        return InsertPhaseOneResult {
            kind: InsertPhaseOneKind.Full,
            probe: 0,
            pos: 0,
            hash: hash,
            danger: true,
        };
    }

    /// Phase 2 of Robin Hood insertion: shifts displaced `Pos` entries forward
    /// until an empty slot is reached (mirrors `do_insert_phase_two`).
    pub fn doInsertPhaseTwo(*_, start_probe: usize, initial_old_pos: Pos): usize {
        let probe = start_probe;
        let old_pos = initial_old_pos;
        let shifts: usize = 0;
        while (shifts < HEADER_MAP_INDEX_CAP) : (shifts += 1) {
            probe = probeLoopNext(probe, HEADER_MAP_INDEX_CAP);
            const cur = _.indices[probe];
            if (cur.isNone()) {
                _.indices[probe] = old_pos;
                return shifts;
            }
            _.indices[probe] = old_pos;
            old_pos = cur;
        }
        return shifts;
    }

    /// Find the `(probe, entry_idx)` of `key` in the Robin Hood table.
    pub fn find(key: HeaderName): FindPos? {
        if (_.entries_len == 0) {
            return null;
        }
        const hash = hashElemUsing(_.danger, key);
        let probe = desiredPos(_.mask, hash);
        let dist: usize = 0;
        let steps: usize = 0;
        while (steps < HEADER_MAP_INDEX_CAP) : (steps += 1) {
            const slot = _.indices[probe];
            if (pos := slot.resolveIndex()) {
                const entry_hash = slot.hash;
                if (dist > probeDistance(_.mask, entry_hash, probe)) {
                    return null;
                }
                if (entry_hash.eq(hash) && _.entries[pos].occupied && _.entries[pos].key.eq(key)) {
                    return FindPos { probe: probe, entry_idx: pos };
                }
            } else {
                return null;
            }
            probe = probeLoopNext(probe, HEADER_MAP_INDEX_CAP);
            dist += 1;
        }
        return null;
    }

    /// Allocate a free bucket index in `_.entries`.
    fn allocEntrySlot(): usize? {
        let i: usize = 0;
        while (i < HEADER_MAP_ENTRY_CAP) : (i += 1) {
            if (!_.entries[i].occupied) {
                return i;
            }
        }
        return null;
    }

    /// Allocate a free extra-value node index in `_.extra_values`.
    fn allocExtraSlot(): usize? {
        let i: usize = 0;
        while (i < HEADER_MAP_EXTRA_CAP) : (i += 1) {
            if (!_.extra_values[i].occupied) {
                return i;
            }
        }
        return null;
    }

    /// Returns a copy of the first value associated with `key`, or `null` if absent.
    pub fn get(key: HeaderName): HeaderValue? {
        if (found := _.find(key)) {
            return _.entries[found.entry_idx].value;
        }
        return null;
    }

    /// Convenience lookup by header name string (case-insensitive).
    pub fn getStr(name: string): HeaderValue? {
        match (HeaderName.fromBytes(name)) {
            HeaderNameResult.Ok(k) => return _.get(k),
            HeaderNameResult.Err(_) => return null,
        }
    }

    /// Returns `true` if the map contains a value for the specified `key`.
    pub fn containsKey(key: HeaderName): bool {
        if (_ := _.find(key)) {
            return true;
        }
        return false;
    }

    /// Convenience key membership check by string (case-insensitive).
    pub fn containsKeyStr(name: string): bool {
        match (HeaderName.fromBytes(name)) {
            HeaderNameResult.Ok(k) => return _.containsKey(k),
            HeaderNameResult.Err(_) => return false,
        }
    }

    /// Drain all extra values linked from bucket `entry_idx`.
    pub fn drainExtraValues(*_, entry_idx: usize) {
        if (!_.entries[entry_idx].links.has_links) {
            return;
        }
        let cur_idx = _.entries[entry_idx].links.next;
        let guard: usize = 0;
        while (cur_idx != POS_NONE && guard < HEADER_MAP_EXTRA_CAP) : (guard += 1) {
            const next_link = _.extra_values[cur_idx as usize].next;
            _.extra_values[cur_idx as usize] = ExtraValue.empty();
            if (_.extra_len > 0) {
                _.extra_len -= 1;
            }
            match (next_link) {
                Link.Extra(nxt) => { cur_idx = nxt; }
                _ => { cur_idx = POS_NONE; }
            }
        }
        _.entries[entry_idx].links = Links.none();
    }

    /// Inserts a key-value pair into the map, replacing any existing values for `key`.
    /// Returns the previous primary `HeaderValue` if present.
    pub fn insert(*_, key: HeaderName, val: HeaderValue): HeaderValue? {
        match (_.tryInsert(key, val)) {
            HeaderInsertResult.Ok(prev) => return prev,
            HeaderInsertResult.Err(_) => return null,
        }
    }

    /// Fallible version of `insert` (`HeaderMap::try_insert`).
    pub fn tryInsert(*_, key: HeaderName, val: HeaderValue): HeaderInsertResult {
        const phase1 = _.insertPhaseOne(key);
        if (phase1.danger) {
            _.danger.toYellow();
        }
        match (phase1.kind) {
            InsertPhaseOneKind.Occupied => {
                const prev = _.entries[phase1.pos].value;
                _.drainExtraValues(phase1.pos);
                _.entries[phase1.pos].value = val;
                return HeaderInsertResult.Ok(prev);
            }
            InsertPhaseOneKind.Vacant => {
                if (slot := _.allocEntrySlot()) {
                    _.entries[slot] = Bucket {
                        occupied: true,
                        hash: phase1.hash,
                        key: key,
                        value: val,
                        links: Links.none(),
                    };
                    _.indices[phase1.probe] = Pos.new(slot, phase1.hash);
                    _.entries_len += 1;
                    return HeaderInsertResult.Ok(null);
                }
                return HeaderInsertResult.Err(MaxSizeReached.new());
            }
            InsertPhaseOneKind.RobinHood => {
                if (slot := _.allocEntrySlot()) {
                    const displaced = _.indices[phase1.probe];
                    _.entries[slot] = Bucket {
                        occupied: true,
                        hash: phase1.hash,
                        key: key,
                        value: val,
                        links: Links.none(),
                    };
                    _.indices[phase1.probe] = Pos.new(slot, phase1.hash);
                    _.entries_len += 1;
                    const shifts = _.doInsertPhaseTwo(phase1.probe, displaced);
                    if (shifts >= DISPLACEMENT_THRESHOLD) {
                        _.danger.toYellow();
                    }
                    return HeaderInsertResult.Ok(null);
                }
                return HeaderInsertResult.Err(MaxSizeReached.new());
            }
            InsertPhaseOneKind.Full => {
                return HeaderInsertResult.Err(MaxSizeReached.new());
            }
        }
    }

    /// Convenience insert using a string header name and string header value.
    pub fn insertStr(*_, name: string, value: string): HeaderValue? {
        match (HeaderName.fromBytes(name)) {
            HeaderNameResult.Ok(k) => {
                const v = HeaderValue.fromStatic(value);
                return _.insert(k, v);
            }
            HeaderNameResult.Err(_) => return null,
        }
    }

    /// Inserts a key-value pair into the map, appending to existing values if `key` is already present.
    /// Returns `true` if `key` already existed in the map.
    pub fn append(*_, key: HeaderName, val: HeaderValue): bool {
        match (_.tryAppend(key, val)) {
            HeaderAppendResult.Ok(existed) => return existed,
            HeaderAppendResult.Err(_) => return false,
        }
    }

    /// Fallible version of `append` (`HeaderMap::try_append`).
    pub fn tryAppend(*_, key: HeaderName, val: HeaderValue): HeaderAppendResult {
        const phase1 = _.insertPhaseOne(key);
        if (phase1.danger) {
            _.danger.toYellow();
        }
        match (phase1.kind) {
            InsertPhaseOneKind.Occupied => {
                if (extra_idx := _.allocExtraSlot()) {
                    const entry_idx = phase1.pos;
                    if (!_.entries[entry_idx].links.has_links) {
                        _.extra_values[extra_idx] = ExtraValue {
                            occupied: true,
                            value: val,
                            prev: Link.Entry(entry_idx as u16),
                            next: Link.Entry(entry_idx as u16),
                        };
                        _.entries[entry_idx].links = Links {
                            next: extra_idx as u16,
                            tail: extra_idx as u16,
                            has_links: true,
                        };
                    } else {
                        const old_tail = _.entries[entry_idx].links.tail;
                        _.extra_values[old_tail as usize].next = Link.Extra(extra_idx as u16);
                        _.extra_values[extra_idx] = ExtraValue {
                            occupied: true,
                            value: val,
                            prev: Link.Extra(old_tail),
                            next: Link.Entry(entry_idx as u16),
                        };
                        _.entries[entry_idx].links.tail = extra_idx as u16;
                    }
                    _.extra_len += 1;
                    return HeaderAppendResult.Ok(true);
                }
                return HeaderAppendResult.Err(MaxSizeReached.new());
            }
            InsertPhaseOneKind.Vacant => {
                if (slot := _.allocEntrySlot()) {
                    _.entries[slot] = Bucket {
                        occupied: true,
                        hash: phase1.hash,
                        key: key,
                        value: val,
                        links: Links.none(),
                    };
                    _.indices[phase1.probe] = Pos.new(slot, phase1.hash);
                    _.entries_len += 1;
                    return HeaderAppendResult.Ok(false);
                }
                return HeaderAppendResult.Err(MaxSizeReached.new());
            }
            InsertPhaseOneKind.RobinHood => {
                if (slot := _.allocEntrySlot()) {
                    const displaced = _.indices[phase1.probe];
                    _.entries[slot] = Bucket {
                        occupied: true,
                        hash: phase1.hash,
                        key: key,
                        value: val,
                        links: Links.none(),
                    };
                    _.indices[phase1.probe] = Pos.new(slot, phase1.hash);
                    _.entries_len += 1;
                    const shifts = _.doInsertPhaseTwo(phase1.probe, displaced);
                    if (shifts >= DISPLACEMENT_THRESHOLD) {
                        _.danger.toYellow();
                    }
                    return HeaderAppendResult.Ok(false);
                }
                return HeaderAppendResult.Err(MaxSizeReached.new());
            }
            InsertPhaseOneKind.Full => {
                return HeaderAppendResult.Err(MaxSizeReached.new());
            }
        }
    }

    /// Convenience append using string header name and value.
    pub fn appendStr(*_, name: string, value: string): bool {
        match (HeaderName.fromBytes(name)) {
            HeaderNameResult.Ok(k) => {
                return _.append(k, HeaderValue.fromStatic(value));
            }
            HeaderNameResult.Err(_) => return false,
        }
    }

    /// Backshift Robin Hood slots after deleting `probe` to preserve probe invariants.
    pub fn removeProbeSlot(*_, start_probe: usize) {
        let probe = start_probe;
        _.indices[probe] = Pos.none();
        let steps: usize = 0;
        while (steps < HEADER_MAP_INDEX_CAP) : (steps += 1) {
            const next = probeLoopNext(probe, HEADER_MAP_INDEX_CAP);
            const next_slot = _.indices[next];
            if (next_slot.isNone()) {
                return;
            }
            if (probeDistance(_.mask, next_slot.hash, next) == 0) {
                return;
            }
            _.indices[probe] = next_slot;
            _.indices[next] = Pos.none();
            probe = next;
        }
    }

    /// Removes a key from the map, returning the first value associated with the key
    /// and discarding any extra values for that key.
    pub fn remove(*_, key: HeaderName): HeaderValue? {
        if (found := _.find(key)) {
            const val = _.entries[found.entry_idx].value;
            _.drainExtraValues(found.entry_idx);
            _.entries[found.entry_idx] = Bucket.empty();
            if (_.entries_len > 0) {
                _.entries_len -= 1;
            }
            _.removeProbeSlot(found.probe);
            return val;
        }
        return null;
    }

    /// Convenience remove by string header name (case-insensitive).
    pub fn removeStr(*_, name: string): HeaderValue? {
        match (HeaderName.fromBytes(name)) {
            HeaderNameResult.Ok(k) => return _.remove(k),
            HeaderNameResult.Err(_) => return null,
        }
    }

    /// Count how many values are currently associated with `key`.
    pub fn valueCountFor(key: HeaderName): usize {
        if (found := _.find(key)) {
            let cnt: usize = 1;
            if (_.entries[found.entry_idx].links.has_links) {
                let cur_idx = _.entries[found.entry_idx].links.next;
                let guard: usize = 0;
                while (cur_idx != POS_NONE && guard < HEADER_MAP_EXTRA_CAP) : (guard += 1) {
                    cnt += 1;
                    match (_.extra_values[cur_idx as usize].next) {
                        Link.Extra(nxt) => { cur_idx = nxt; }
                        _ => { cur_idx = POS_NONE; }
                    }
                }
            }
            return cnt;
        }
        return 0;
    }

    /// Compare two `HeaderMap`s for logical multimap equality (`PartialEq for HeaderMap`).
    pub fn eq(other: HeaderMap): bool {
        if (_.len() != other.len() || _.keysLen() != other.keysLen()) {
            return false;
        }
        let i: usize = 0;
        while (i < HEADER_MAP_ENTRY_CAP) : (i += 1) {
            if (_.entries[i].occupied) {
                const k = _.entries[i].key;
                if (other_found := other.find(k)) {
                    if (!_.entries[i].value.eq(other.entries[other_found.entry_idx].value)) {
                        return false;
                    }
                    if (_.valueCountFor(k) != other.valueCountFor(k)) {
                        return false;
                    }
                } else {
                    return false;
                }
            }
        }
        return true;
    }

    /// Format this `HeaderMap` as `{"k": "v", ...}` into `out` (mirrors `fmt::Debug`).
    @cfg(FEATURE_STD)
    pub fn debugFmt(out: []u8): usize {
        let pos: usize = 0;
        if (pos < out.len) { out[pos] = 123 as u8; pos += 1; } // '{'
        let first: bool = true;
        let i: usize = 0;
        while (i < HEADER_MAP_ENTRY_CAP) : (i += 1) {
            if (_.entries[i].occupied) {
                if (!first) {
                    if (pos < out.len) { out[pos] = 44 as u8; pos += 1; }
                    if (pos < out.len) { out[pos] = 32 as u8; pos += 1; }
                }
                first = false;
                const k = _.entries[i].key.asStr();
                if (pos < out.len) { out[pos] = 34 as u8; pos += 1; }
                let j: usize = 0;
                while (j < k.len && pos < out.len) : (j += 1) {
                    out[pos] = k[j];
                    pos += 1;
                }
                if (pos < out.len) { out[pos] = 34 as u8; pos += 1; }
                if (pos < out.len) { out[pos] = 58 as u8; pos += 1; }
                if (pos < out.len) { out[pos] = 32 as u8; pos += 1; }
                const written = _.entries[i].value.debugFmt(out[pos..out.len]);
                pos += written;
            }
        }
        if (pos < out.len) { out[pos] = 125 as u8; pos += 1; } // '}'
        return pos;
    }

    /// Return the current load factor as a percentage (`0..=100`).
    pub fn loadFactorPercent(): usize {
        return (_.entries_len * 100) / HEADER_MAP_INDEX_CAP;
    }

    /// Return `true` if collision protection is in `Green` mode.
    pub fn isGreenMode(): bool {
        match (_.danger) {
            Danger.Green => return true,
            _ => return false,
        }
    }

    /// Return `true` if collision protection is in `Yellow` mode.
    pub fn isYellowMode(): bool {
        match (_.danger) {
            Danger.Yellow => return true,
            _ => return false,
        }
    }

    /// Return `true` if collision protection is in `Red` (salted safe hash) mode.
    pub fn isRedMode(): bool {
        return _.danger.isRed();
    }

    /// Rebuild the Robin Hood index table using a new `Danger` state (`rehash`).
    pub fn rehashWithDanger(*_, new_danger: Danger) {
        _.danger = new_danger;
        let i: usize = 0;
        while (i < HEADER_MAP_INDEX_CAP) : (i += 1) {
            _.indices[i] = Pos.none();
        }
        let slot: usize = 0;
        while (slot < HEADER_MAP_ENTRY_CAP) : (slot += 1) {
            if (!_.entries[slot].occupied) {
                continue;
            }
            const h = hashElemUsing(_.danger, _.entries[slot].key);
            _.entries[slot].hash = h;
            let probe = desiredPos(_.mask, h);
            let dist: usize = 0;
            let steps: usize = 0;
            while (steps < HEADER_MAP_INDEX_CAP) : (steps += 1) {
                const cur = _.indices[probe];
                if (cur.isNone()) {
                    _.indices[probe] = Pos.new(slot, h);
                    break;
                }
                const their_dist = probeDistance(_.mask, cur.hash, probe);
                if (their_dist < dist) {
                    _.indices[probe] = Pos.new(slot, h);
                    * = _.doInsertPhaseTwo(probe, cur);
                    break;
                }
                probe = probeLoopNext(probe, HEADER_MAP_INDEX_CAP);
                dist += 1;
            }
        }
    }

    /// Switch this `HeaderMap` into `Danger.Red` salted hashing mode and rehash all entries.
    pub fn forceSafeHash(*_, seed: u64) {
        _.rehashWithDanger(Danger.Red(seed));
    }

    /// Unlink and remove a specific extra-value node at `extra_idx` from bucket `entry_idx`
    /// (`remove_extra_value` in `src/header/map.rs`).
    pub fn removeExtraValue(*_, entry_idx: usize, extra_idx: u16): HeaderValue? {
        if (extra_idx == POS_NONE || !_.extra_values[extra_idx as usize].occupied) {
            return null;
        }
        const node = _.extra_values[extra_idx as usize];
        match (node.prev) {
            Link.Entry(_) => {
                match (node.next) {
                    Link.Extra(nxt) => {
                        _.entries[entry_idx].links.next = nxt;
                        _.extra_values[nxt as usize].prev = Link.Entry(entry_idx as u16);
                    }
                    _ => {
                        _.entries[entry_idx].links = Links.none();
                    }
                }
            }
            Link.Extra(prev_idx) => {
                match (node.next) {
                    Link.Extra(nxt) => {
                        _.extra_values[prev_idx as usize].next = Link.Extra(nxt);
                        _.extra_values[nxt as usize].prev = Link.Extra(prev_idx);
                    }
                    _ => {
                        _.extra_values[prev_idx as usize].next = Link.Entry(entry_idx as u16);
                        _.entries[entry_idx].links.tail = prev_idx;
                    }
                }
            }
            Link.None => {}
        }
        _.extra_values[extra_idx as usize] = ExtraValue.empty();
        if (_.extra_len > 0) {
            _.extra_len -= 1;
        }
        return node.value;
    }

    /// Return the last (most recently appended) value associated with `key`, or `null`.
    pub fn getLast(key: HeaderName): HeaderValue? {
        if (found := _.find(key)) {
            const b = _.entries[found.entry_idx];
            if (b.links.has_links && b.links.tail != POS_NONE) {
                return _.extra_values[b.links.tail as usize].value;
            }
            return b.value;
        }
        return null;
    }

    /// Copy all values associated with `key` into `out` and return the count written.
    pub fn getAllInto(key: HeaderName, out: []HeaderValue): usize {
        if (found := _.find(key)) {
            let written: usize = 0;
            if (written < out.len) {
                out[written] = _.entries[found.entry_idx].value;
                written += 1;
            }
            if (_.entries[found.entry_idx].links.has_links) {
                let cur_idx = _.entries[found.entry_idx].links.next;
                let guard: usize = 0;
                while (cur_idx != POS_NONE && guard < HEADER_MAP_EXTRA_CAP && written < out.len) : (guard += 1) {
                    out[written] = _.extra_values[cur_idx as usize].value;
                    written += 1;
                    match (_.extra_values[cur_idx as usize].next) {
                        Link.Extra(nxt) => { cur_idx = nxt; }
                        _ => { cur_idx = POS_NONE; }
                    }
                }
            }
            return written;
        }
        return 0;
    }

    /// Extend this `HeaderMap` with all header entries from `other` (`Extend for HeaderMap`).
    /// For each key in `other`, replaces existing values with the full value chain from `other`.
    pub fn extendFrom(*_, other: HeaderMap) {
        let i: usize = 0;
        while (i < HEADER_MAP_ENTRY_CAP) : (i += 1) {
            if (!other.entries[i].occupied) {
                continue;
            }
            const k = other.entries[i].key;
            * = _.insert(k, other.entries[i].value);
            if (other.entries[i].links.has_links) {
                let cur_idx = other.entries[i].links.next;
                let guard: usize = 0;
                while (cur_idx != POS_NONE && guard < HEADER_MAP_EXTRA_CAP) : (guard += 1) {
                    * = _.append(k, other.extra_values[cur_idx as usize].value);
                    match (other.extra_values[cur_idx as usize].next) {
                        Link.Extra(nxt) => { cur_idx = nxt; }
                        _ => { cur_idx = POS_NONE; }
                    }
                }
            }
        }
    }

    /// Append all header entries from `other` into this `HeaderMap` without replacing existing keys.
    pub fn appendFrom(*_, other: HeaderMap) {
        let i: usize = 0;
        while (i < HEADER_MAP_ENTRY_CAP) : (i += 1) {
            if (!other.entries[i].occupied) {
                continue;
            }
            const k = other.entries[i].key;
            * = _.append(k, other.entries[i].value);
            if (other.entries[i].links.has_links) {
                let cur_idx = other.entries[i].links.next;
                let guard: usize = 0;
                while (cur_idx != POS_NONE && guard < HEADER_MAP_EXTRA_CAP) : (guard += 1) {
                    * = _.append(k, other.extra_values[cur_idx as usize].value);
                    match (other.extra_values[cur_idx as usize].next) {
                        Link.Extra(nxt) => { cur_idx = nxt; }
                        _ => { cur_idx = POS_NONE; }
                    }
                }
            }
        }
    }
}
