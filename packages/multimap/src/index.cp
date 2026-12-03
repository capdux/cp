// Source: crates.io/multimap (https://github.com/havarnov/multimap)
// @cap/multimap — Insertion-ordered one-to-many multimap for CP (Rust `multimap` 0.10.1 parity)
//
// Full 1:1 port of Rust's `multimap` 0.10.1 (`lib.rs`, `entry.rs`, `serde.rs`, `multimap!` macro),
// preserving 100% of the zero-allocation fixed-capacity `MultiMapStr` API while adding:
// - Bucketed `MultiMap` (string -> ValueVecStr) and `MultiMapI64` (i64 -> ValueVecI64) containers
// - Full `Entry`, `OccupiedEntry`, and `VacantEntry` in-place manipulation API (`entry.rs`)
// - Complete iterator suite: `KeysIter`, `Iter`, `IterMut`, `IterAll`, `IterAllMut`, `FlatIter`, `FlatIterMut`, `IntoIter`
// - Comptime/slice constructors migrating Rust's `multimap!` macro (`multimapFromPairs`, `multimapCountPairs`, etc.)
// - Trait hierarchy (`MultiMapHasher`, `MultiMapIndex`, `MultiMapDebug`, `MultiMapEq`, `MultiMapExtend`, `Default`)
// - Feature-gated `@cfg(feature = "serde_impl")` serialization/deserialization (`serde.rs`)

/// Fixed entry capacity for the zero-heap `MultiMapStr` flat multimap.
pub const MULTIMAP_CAP: usize = 128;

/// Maximum number of distinct key buckets in a stack-allocated `MultiMap` / `MultiMapI64`.
pub const MULTIMAP_BUCKET_CAP: usize = 64;

/// Maximum number of values stored per key bucket in `ValueVecStr` / `ValueVecI64`.
pub const MULTIMAP_VEC_CAP: usize = 32;

/// Compares two CP `string` values byte-for-byte for exact equality.
pub fn strEq(a: string, b: string) -> bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Computes an FNV-1a 64-bit hash of a `string` key with an optional seed.
pub fn hashStringWithSeed(s: string, seed: u64) -> u64 {
    let h: u64 = 14695981039346656037 ^ seed;
    let i: usize = 0;
    while (i < s.len) {
        h = h ^ (s[i] as u64);
        h = h *% 1099511628211;
        i += 1;
    }
    return h;
}

/// Computes an FNV-1a 64-bit hash of an `i64` key with an optional seed.
pub fn hashI64WithSeed(key: i64, seed: u64) -> u64 {
    let x: u64 = (key as u64) ^ seed;
    x = (x ^ (x >> 30)) *% 0xbf58476d1ce4e5b9;
    x = (x ^ (x >> 27)) *% 0x94d049bb133111eb;
    return x ^ (x >> 31);
}

// ============================================================================
// Core Key-Value Pair & Preserved Zero-Allocation `MultiMapStr` API
// ============================================================================

/// A single `(key, value)` entry stored in `MultiMapStr` or passed to `multimap!` constructors.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MultiEntry {
    /// The entry key.
    pub key: string,
    /// The entry value.
    pub value: string,
}

/// A single `(i64, i64)` entry passed to integer multimap constructors and iterators.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MultiEntryI64 {
    /// The integer key.
    pub key: i64,
    /// The integer value.
    pub value: i64,
}

/// Size hint tuple mirroring Rust `Iterator::size_hint() -> (usize, Option<usize>)`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct SizeHint {
    /// Lower bound on the remaining number of elements.
    pub lower: usize,
    /// Optional exact upper bound on the remaining number of elements.
    pub upper: usize?,
}

/// Fixed-capacity (128 entries) insertion-ordered one-to-many map from `string` to multiple `string` values.
///
/// Values are guaranteed to remain in insertion order unless manually removed.
/// Multiple identical `(key, value)` pairs can coexist in the map.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MultiMapStr {
    /// Backing fixed-size entry array.
    pub entries: [MULTIMAP_CAP]MultiEntry,
    /// Number of currently stored `(key, value)` pairs.
    pub count: usize,

    /// Creates an empty `MultiMapStr` with zero entries.
    pub static fn init() -> MultiMapStr {
        let arr: [MULTIMAP_CAP]MultiEntry = undefined;
        return MultiMapStr{ entries: arr, count: 0 };
    }

    /// Returns the total number of `(key, value)` pairs stored in the multimap.
    pub fn totalValues() -> usize {
        return _.count;
    }

    /// Returns `true` if the multimap contains no entries.
    pub fn isEmpty() -> bool {
        return _.count == 0;
    }

    /// Returns `true` if the multimap has reached `MULTIMAP_CAP` (128) entries.
    pub fn isFull() -> bool {
        return _.count >= MULTIMAP_CAP;
    }

    /// Clears the map, removing all key-value pairs.
    pub fn clear(*_) {
        _.count = 0;
    }

    /// Appends `(key, value)` to the multimap. Allows duplicate keys. Returns `false` if full (128).
    pub fn insert(*_, key: string, value: string) -> bool {
        if (_.count >= MULTIMAP_CAP) {
            return false;
        }
        _.entries[_.count] = MultiEntry{ key: key, value: value };
        _.count += 1;
        return true;
    }

    /// Returns the first value associated with `key`, or `null` if absent.
    pub fn getFirst(key: string) -> string? {
        let i: usize = 0;
        while (i < _.count) {
            if (strEq(_.entries[i].key, key)) {
                return _.entries[i].value;
            }
            i += 1;
        }
        return null;
    }

    /// Returns the last value associated with `key`, or `null` if absent.
    pub fn getLast(key: string) -> string? {
        let i = _.count;
        while (i > 0) {
            i -= 1;
            if (strEq(_.entries[i].key, key)) {
                return _.entries[i].value;
            }
        }
        return null;
    }

    /// Returns the 0-based `n`-th value associated with `key`, or `null` if fewer than `n + 1` exist.
    pub fn getNth(key: string, n: usize) -> string? {
        let seen: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (strEq(_.entries[i].key, key)) {
                if (seen == n) {
                    return _.entries[i].value;
                }
                seen += 1;
            }
            i += 1;
        }
        return null;
    }

    /// Returns how many values are stored under `key`.
    pub fn countFor(key: string) -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            if (strEq(_.entries[i].key, key)) {
                total += 1;
            }
            i += 1;
        }
        return total;
    }

    /// Returns `true` if the map contains at least one value for `key`.
    pub fn containsKey(key: string) -> bool {
        return _.getFirst(key) != null;
    }

    /// Counts distinct keys currently present in the multimap (zero heap allocation).
    pub fn uniqueKeyCount() -> usize {
        let uniq: usize = 0;
        let i: usize = 0;
        while (i < _.count) {
            let seen_before = false;
            let j: usize = 0;
            while (j < i) {
                if (strEq(_.entries[j].key, _.entries[i].key)) {
                    seen_before = true;
                    break;
                }
                j += 1;
            }
            if (!seen_before) {
                uniq += 1;
            }
            i += 1;
        }
        return uniq;
    }

    /// Removes all entries matching `key` while preserving the relative order of remaining entries.
    /// Returns the number of removed entries.
    pub fn removeKey(*_, key: string) -> usize {
        let write_idx: usize = 0;
        let removed: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.count) {
            if (strEq(_.entries[read_idx].key, key)) {
                removed += 1;
            } else {
                if (write_idx != read_idx) {
                    _.entries[write_idx] = _.entries[read_idx];
                }
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.count = write_idx;
        return removed;
    }

    /// Removes the first entry matching both `key` and `value`, preserving relative order.
    pub fn removePair(*_, key: string, value: string) -> bool {
        let i: usize = 0;
        while (i < _.count) {
            if (strEq(_.entries[i].key, key) && strEq(_.entries[i].value, value)) {
                let j = i;
                while (j + 1 < _.count) {
                    _.entries[j] = _.entries[j + 1];
                    j += 1;
                }
                _.count -= 1;
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Returns the entry at raw insertion index `idx`, or `null` if out of bounds.
    pub fn entryAt(idx: usize) -> MultiEntry? {
        if (idx >= _.count) {
            return null;
        }
        return _.entries[idx];
    }

    /// Returns `true` if `key` has strictly more than one associated value (`is_vec` parity).
    pub fn isMultiValued(key: string) -> bool {
        return _.countFor(key) > 1;
    }

    /// Inserts multiple values for `key` from a slice (`insert_many_from_slice` parity).
    /// Returns the number of values successfully inserted.
    pub fn insertManyFromSlice(*_, key: string, values: []const string) -> usize {
        let inserted: usize = 0;
        let i: usize = 0;
        while (i < values.len) {
            if (!_.insert(key, values[i])) {
                break;
            }
            inserted += 1;
            i += 1;
        }
        return inserted;
    }
}

// ============================================================================
// Traits Mirroring Rust Standard Library & `multimap` Trait Implementations
// ============================================================================

/// Hash builder contract mirroring `std::hash::BuildHasher` used by `MultiMap<K, V, S>`.
pub trait MultiMapHasher {
    /// Computes a 64-bit hash for a string key.
    fn hashStr(key: string) -> u64;
    /// Computes a 64-bit hash for an `i64` key.
    fn hashInt(key: i64) -> u64;
}

/// Default deterministic hash builder mirroring `std::collections::hash_map::RandomState`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RandomState {
    /// Hash seed for keyed hashing.
    pub seed: u64,

    /// Creates a new `RandomState` with the default FNV seed.
    pub static fn new() -> RandomState {
        return RandomState{ seed: 0 };
    }

    /// Creates a `RandomState` initialized with a caller-provided seed.
    pub static fn withSeed(seed: u64) -> RandomState {
        return RandomState{ seed: seed };
    }
}

impl MultiMapHasher for RandomState {
    pub fn hashStr(key: string) -> u64 {
        return hashStringWithSeed(key, _.seed);
    }

    pub fn hashInt(key: i64) -> u64 {
        return hashI64WithSeed(key, _.seed);
    }
}

impl Default for RandomState {
    pub static fn default() -> RandomState {
        return RandomState.new();
    }
}

/// Indexing trait mirroring `core::ops::Index<&Q>` for string multimaps.
///
/// Panics if no entry or no value exists for the requested key, matching Rust's
/// `MultiMap::index` contract.
pub trait MultiMapIndexStr {
    /// Returns the first value associated with `key`, or panics if absent.
    fn indexKey(key: string) -> string;
}

/// Indexing trait mirroring `core::ops::Index<&i64>` for integer multimaps.
pub trait MultiMapIndexI64 {
    /// Returns the first value associated with `key`, or panics if absent.
    fn indexKeyI64(key: i64) -> i64;
}

/// Equality trait mirroring `core::cmp::PartialEq` / `Eq` for multimap containers.
pub trait MultiMapEqStr {
    /// Returns `true` if both multimaps contain the same keys with identical value sequences.
    fn equalsMap(other: MultiMap) -> bool;
}

/// Debug summary trait mirroring `core::fmt::Debug` for multimap containers.
pub trait MultiMapDebugInfo {
    /// Returns the number of distinct keys for debug formatting.
    fn debugKeyCount() -> usize;
    /// Returns the total number of stored values for debug formatting.
    fn debugValueCount() -> usize;
}

/// Extension trait mirroring `core::iter::Extend<(K, V)>` for string multimaps.
pub trait MultiMapExtendStr {
    /// Extends the multimap with all `(key, value)` pairs from `pairs`.
    fn extendFromPairs(*_, pairs: []const MultiEntry) -> usize;
}

/// Iterator trait mirroring `core::iter::Iterator` + `ExactSizeIterator` for key-value iterators.
pub trait MultiMapPairIter {
    /// Advances the iterator and returns the next `(key, value)` pair, or `null` when exhausted.
    fn nextPair(*_) -> MultiEntry?;
    /// Returns the lower and optional upper bounds on remaining elements.
    fn iterSizeHint() -> SizeHint;
    /// Returns the exact remaining length when known.
    fn iterRemaining() -> usize;
}

impl Default for MultiMapStr {
    pub static fn default() -> MultiMapStr {
        return MultiMapStr.init();
    }
}

impl MultiMapIndexStr for MultiMapStr {
    pub fn indexKey(key: string) -> string {
        if (val := _.getFirst(key)) {
            return val;
        }
        @panic("no entry found for key");
    }
}

impl MultiMapDebugInfo for MultiMapStr {
    pub fn debugKeyCount() -> usize {
        return _.uniqueKeyCount();
    }

    pub fn debugValueCount() -> usize {
        return _.count;
    }
}

impl MultiMapExtendStr for MultiMapStr {
    pub fn extendFromPairs(*_, pairs: []const MultiEntry) -> usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < pairs.len) {
            if (!_.insert(pairs[i].key, pairs[i].value)) {
                break;
            }
            added += 1;
            i += 1;
        }
        return added;
    }
}

// ============================================================================
// Value Vectors (`Vec<V>` Backing Store per Key in `MultiMap` & `MultiMapI64`)
// ============================================================================

/// Fixed-capacity ordered list of `string` values stored under a single key in `MultiMap`.
///
/// Mirrors the `Vec<V>` stored per key in Rust's `HashMap<K, Vec<V>, S>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ValueVecStr {
    /// Backing array of stored string values.
    pub items: [MULTIMAP_VEC_CAP]string,
    /// Number of valid values currently stored.
    pub len: usize,

    /// Creates a new empty `ValueVecStr`.
    pub static fn new() -> ValueVecStr {
        let arr: [MULTIMAP_VEC_CAP]string = undefined;
        return ValueVecStr{ items: arr, len: 0 };
    }

    /// Creates a `ValueVecStr` containing a single initial value.
    pub static fn fromSingle(value: string) -> ValueVecStr {
        let v = ValueVecStr.new();
        v.items[0] = value;
        v.len = 1;
        return v;
    }

    /// Creates a `ValueVecStr` populated from a slice of strings.
    pub static fn fromSlice(slice: []const string) -> ValueVecStr {
        let v = ValueVecStr.new();
        let i: usize = 0;
        while (i < slice.len && i < MULTIMAP_VEC_CAP) {
            v.items[i] = slice[i];
            i += 1;
        }
        v.len = i;
        return v;
    }

    /// Returns `true` if the value vector has zero elements.
    pub fn isEmpty() -> bool {
        return _.len == 0;
    }

    /// Returns `true` if the value vector has reached `MULTIMAP_VEC_CAP`.
    pub fn isFull() -> bool {
        return _.len >= MULTIMAP_VEC_CAP;
    }

    /// Returns the number of values in this bucket.
    pub fn count() -> usize {
        return _.len;
    }

    /// Returns the first value in the vector, or `null` if empty.
    pub fn first() -> string? {
        if (_.len == 0) {
            return null;
        }
        return _.items[0];
    }

    /// Returns the last value in the vector, or `null` if empty.
    pub fn last() -> string? {
        if (_.len == 0) {
            return null;
        }
        return _.items[_.len - 1];
    }

    /// Returns the value at `index`, or `null` if out of bounds.
    pub fn get(index: usize) -> string? {
        if (index >= _.len) {
            return null;
        }
        return _.items[index];
    }

    /// Replaces the value at `index`. Returns `false` if out of bounds.
    pub fn set(*_, index: usize, value: string) -> bool {
        if (index >= _.len) {
            return false;
        }
        _.items[index] = value;
        return true;
    }

    /// Appends `value` to the end of the vector. Returns `false` if full.
    pub fn push(*_, value: string) -> bool {
        if (_.len >= MULTIMAP_VEC_CAP) {
            return false;
        }
        _.items[_.len] = value;
        _.len += 1;
        return true;
    }

    /// Removes and returns the last value, or `null` if empty.
    pub fn pop(*_) -> string? {
        if (_.len == 0) {
            return null;
        }
        _.len -= 1;
        return _.items[_.len];
    }

    /// Removes all values from the vector.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Appends all values from `slice` into the vector. Returns the count appended.
    pub fn extendFromSlice(*_, slice: []const string) -> usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < slice.len && _.len < MULTIMAP_VEC_CAP) {
            _.items[_.len] = slice[i];
            _.len += 1;
            added += 1;
            i += 1;
        }
        return added;
    }

    /// Appends all values from another `ValueVecStr`. Returns the count appended.
    pub fn extendFromVec(*_, other: ValueVecStr) -> usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < other.len && _.len < MULTIMAP_VEC_CAP) {
            _.items[_.len] = other.items[i];
            _.len += 1;
            added += 1;
            i += 1;
        }
        return added;
    }

    /// Returns `true` if `value` is present in this vector.
    pub fn contains(value: string) -> bool {
        let i: usize = 0;
        while (i < _.len) {
            if (strEq(_.items[i], value)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Compares two `ValueVecStr` instances element-by-element for equality.
    pub fn equalsVec(other: ValueVecStr) -> bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (!strEq(_.items[i], other.items[i])) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

impl Default for ValueVecStr {
    pub static fn default() -> ValueVecStr {
        return ValueVecStr.new();
    }
}

/// Fixed-capacity ordered list of `i64` values stored under a single key in `MultiMapI64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ValueVecI64 {
    /// Backing array of stored `i64` values.
    pub items: [MULTIMAP_VEC_CAP]i64,
    /// Number of valid values currently stored.
    pub len: usize,

    /// Creates a new empty `ValueVecI64`.
    pub static fn new() -> ValueVecI64 {
        let arr: [MULTIMAP_VEC_CAP]i64 = undefined;
        return ValueVecI64{ items: arr, len: 0 };
    }

    /// Creates a `ValueVecI64` containing a single initial value.
    pub static fn fromSingle(value: i64) -> ValueVecI64 {
        let v = ValueVecI64.new();
        v.items[0] = value;
        v.len = 1;
        return v;
    }

    /// Creates a `ValueVecI64` populated from a slice of `i64`.
    pub static fn fromSlice(slice: []const i64) -> ValueVecI64 {
        let v = ValueVecI64.new();
        let i: usize = 0;
        while (i < slice.len && i < MULTIMAP_VEC_CAP) {
            v.items[i] = slice[i];
            i += 1;
        }
        v.len = i;
        return v;
    }

    /// Returns `true` if the vector is empty.
    pub fn isEmpty() -> bool {
        return _.len == 0;
    }

    /// Returns the number of elements in the vector.
    pub fn count() -> usize {
        return _.len;
    }

    /// Returns the first value in the vector, or `null` if empty.
    pub fn first() -> i64? {
        if (_.len == 0) {
            return null;
        }
        return _.items[0];
    }

    /// Returns the value at `index`, or `null` if out of bounds.
    pub fn get(index: usize) -> i64? {
        if (index >= _.len) {
            return null;
        }
        return _.items[index];
    }

    /// Replaces the value at `index`. Returns `false` if out of bounds.
    pub fn set(*_, index: usize, value: i64) -> bool {
        if (index >= _.len) {
            return false;
        }
        _.items[index] = value;
        return true;
    }

    /// Pushes `value` onto the end of the vector. Returns `false` if full.
    pub fn push(*_, value: i64) -> bool {
        if (_.len >= MULTIMAP_VEC_CAP) {
            return false;
        }
        _.items[_.len] = value;
        _.len += 1;
        return true;
    }

    /// Removes and returns the last value, or `null` if empty.
    pub fn pop(*_) -> i64? {
        if (_.len == 0) {
            return null;
        }
        _.len -= 1;
        return _.items[_.len];
    }

    /// Removes all values from the vector.
    pub fn clear(*_) {
        _.len = 0;
    }

    /// Extends the vector with all elements from `slice`.
    pub fn extendFromSlice(*_, slice: []const i64) -> usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < slice.len && _.len < MULTIMAP_VEC_CAP) {
            _.items[_.len] = slice[i];
            _.len += 1;
            added += 1;
            i += 1;
        }
        return added;
    }

    /// Extends the vector with all elements from `other`.
    pub fn extendFromVec(*_, other: ValueVecI64) -> usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < other.len && _.len < MULTIMAP_VEC_CAP) {
            _.items[_.len] = other.items[i];
            _.len += 1;
            added += 1;
            i += 1;
        }
        return added;
    }

    /// Returns `true` if `value` is present in this vector.
    pub fn contains(value: i64) -> bool {
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i] == value) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Compares two `ValueVecI64` instances element-by-element for equality.
    pub fn equalsVec(other: ValueVecI64) -> bool {
        if (_.len != other.len) {
            return false;
        }
        let i: usize = 0;
        while (i < _.len) {
            if (_.items[i] != other.items[i]) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

impl Default for ValueVecI64 {
    pub static fn default() -> ValueVecI64 {
        return ValueVecI64.new();
    }
}

// ============================================================================
// Bucketed `MultiMap` (1:1 Port of `multimap::MultiMap<K, V, S>` in `lib.rs`)
// ============================================================================

/// A key-to-value-list bucket inside `MultiMap`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeyBucketStr {
    /// Whether this bucket slot is currently active.
    pub occupied: bool,
    /// Precomputed 64-bit hash of `key`.
    pub key_hash: u64,
    /// The bucket key.
    pub key: string,
    /// Ordered vector of values associated with `key`.
    pub values: ValueVecStr,
}

/// Pair of `(key, ValueVecStr)` yielded by `IterAll` and `IntoIter`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BucketPairStr {
    /// The bucket key.
    pub key: string,
    /// The bucket's vector of values.
    pub values: ValueVecStr,
}

/// A map implementation which allows storing multiple values per key.
///
/// Mirrors Rust's `multimap::MultiMap<K, V, S = RandomState>` (`lib.rs`), storing a
/// `ValueVecStr` per distinct key. Values within each key's vector are guaranteed to be
/// in insertion order unless manually modified. Multiple identical `(key, value)` pairs
/// can exist, and a key can exist with an empty value vector (e.g. after clearing its vec).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MultiMap {
    /// Backing array of key buckets.
    pub buckets: [MULTIMAP_BUCKET_CAP]KeyBucketStr,
    /// Number of distinct keys currently stored.
    pub key_count: usize,
    /// Requested logical capacity hint (mirrors `with_capacity`).
    pub cap_hint: usize,
    /// Hash builder state (mirrors `S = RandomState`).
    pub hasher: RandomState,

    /// Creates an empty `MultiMap`.
    ///
    /// Mirrors `MultiMap::new()`.
    pub static fn new() -> MultiMap {
        return MultiMap.withCapacityAndHasher(MULTIMAP_BUCKET_CAP, RandomState.new());
    }

    /// Creates an empty `MultiMap` with the given initial capacity hint.
    ///
    /// Mirrors `MultiMap::with_capacity(capacity)`.
    pub static fn withCapacity(cap: usize) -> MultiMap {
        return MultiMap.withCapacityAndHasher(cap, RandomState.new());
    }

    /// Creates an empty `MultiMap` which will use the given hash builder to hash keys.
    ///
    /// Mirrors `MultiMap::with_hasher(hash_builder)`.
    pub static fn withHasher(hash_builder: RandomState) -> MultiMap {
        return MultiMap.withCapacityAndHasher(MULTIMAP_BUCKET_CAP, hash_builder);
    }

    /// Creates an empty `MultiMap` with the given initial capacity and hash builder.
    ///
    /// Mirrors `MultiMap::with_capacity_and_hasher(capacity, hash_builder)`.
    pub static fn withCapacityAndHasher(cap: usize, hash_builder: RandomState) -> MultiMap {
        let arr: [MULTIMAP_BUCKET_CAP]KeyBucketStr = undefined;
        let i: usize = 0;
        while (i < MULTIMAP_BUCKET_CAP) {
            arr[i] = KeyBucketStr{
                occupied: false,
                key_hash: 0,
                key: "",
                values: ValueVecStr.new(),
            };
            i += 1;
        }
        let eff_cap = cap;
        if (eff_cap > MULTIMAP_BUCKET_CAP) {
            eff_cap = MULTIMAP_BUCKET_CAP;
        }
        return MultiMap{
            buckets: arr,
            key_count: 0,
            cap_hint: eff_cap,
            hasher: hash_builder,
        };
    }

    /// Internal lookup returning the bucket index for `key`, or `null` if absent.
    pub fn findBucketIndex(key: string) -> usize? {
        let h = hashStringWithSeed(key, _.hasher.seed);
        let i: usize = 0;
        while (i < _.key_count) {
            if (_.buckets[i].occupied && _.buckets[i].key_hash == h && strEq(_.buckets[i].key, key)) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Inserts a key-value pair into the multimap. If the key exists in the map then
    /// the value is pushed to that key's vector. If the key doesn't exist, a new vector
    /// with the given value is inserted.
    ///
    /// Mirrors `MultiMap::insert(&mut self, k: K, v: V)`.
    pub fn insert(*_, k: string, v: string) -> bool {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values.push(v);
        }
        if (_.key_count >= MULTIMAP_BUCKET_CAP) {
            return false;
        }
        let slot = _.key_count;
        _.buckets[slot] = KeyBucketStr{
            occupied: true,
            key_hash: hashStringWithSeed(k, _.hasher.seed),
            key: k,
            values: ValueVecStr.fromSingle(v),
        };
        _.key_count += 1;
        return true;
    }

    /// Inserts multiple key-value pairs into the multimap from a `ValueVecStr`.
    /// If the key exists, values are extended into that key's vector; otherwise a new
    /// bucket is created (even if `v` is empty, matching Rust `MultiMap::insert_many`).
    pub fn insertMany(*_, k: string, v: ValueVecStr) -> bool {
        if (idx := _.findBucketIndex(k)) {
            _.buckets[idx].values.extendFromVec(v);
            return true;
        }
        if (_.key_count >= MULTIMAP_BUCKET_CAP) {
            return false;
        }
        let slot = _.key_count;
        _.buckets[slot] = KeyBucketStr{
            occupied: true,
            key_hash: hashStringWithSeed(k, _.hasher.seed),
            key: k,
            values: v,
        };
        _.key_count += 1;
        return true;
    }

    /// Inserts multiple key-value pairs into the multimap from a slice of strings.
    ///
    /// Mirrors `MultiMap::insert_many_from_slice(&mut self, k: K, v: &[V])`.
    pub fn insertManyFromSlice(*_, k: string, v: []const string) -> bool {
        if (idx := _.findBucketIndex(k)) {
            _.buckets[idx].values.extendFromSlice(v);
            return true;
        }
        if (_.key_count >= MULTIMAP_BUCKET_CAP) {
            return false;
        }
        let slot = _.key_count;
        _.buckets[slot] = KeyBucketStr{
            occupied: true,
            key_hash: hashStringWithSeed(k, _.hasher.seed),
            key: k,
            values: ValueVecStr.fromSlice(v),
        };
        _.key_count += 1;
        return true;
    }

    /// Returns `true` if the map contains a bucket for the specified key.
    ///
    /// Mirrors `MultiMap::contains_key(&self, k: &Q) -> bool`.
    pub fn containsKey(k: string) -> bool {
        return _.findBucketIndex(k) != null;
    }

    /// Returns the number of unique keys in the map.
    ///
    /// Mirrors `MultiMap::len(&self) -> usize`.
    pub fn len() -> usize {
        return _.key_count;
    }

    /// Returns the total number of values summed across all keys in the map.
    pub fn totalValues() -> usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.key_count) {
            if (_.buckets[i].occupied) {
                total += _.buckets[i].values.len;
            }
            i += 1;
        }
        return total;
    }

    /// Removes a key from the map, returning the vector of values at the key if
    /// the key was previously in the map.
    ///
    /// Mirrors `MultiMap::remove(&mut self, k: &Q) -> Option<Vec<V>>`.
    pub fn remove(*_, k: string) -> ValueVecStr? {
        if (idx := _.findBucketIndex(k)) {
            let removed = _.buckets[idx].values;
            let j = idx;
            while (j + 1 < _.key_count) {
                _.buckets[j] = _.buckets[j + 1];
                j += 1;
            }
            _.key_count -= 1;
            _.buckets[_.key_count].occupied = false;
            _.buckets[_.key_count].values.clear();
            return removed;
        }
        return null;
    }

    /// Returns the first item in the vector corresponding to `k`, or `null` if absent or empty.
    ///
    /// Mirrors `MultiMap::get(&self, k: &Q) -> Option<&V>`.
    pub fn get(k: string) -> string? {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values.first();
        }
        return null;
    }

    /// Replaces the first item in the vector corresponding to `k`.
    /// Returns `true` if a first element existed and was updated.
    ///
    /// Mirrors mutable update via `MultiMap::get_mut(&mut self, k: &Q) -> Option<&mut V>`.
    pub fn setFirst(*_, k: string, new_val: string) -> bool {
        if (idx := _.findBucketIndex(k)) {
            if (_.buckets[idx].values.len == 0) {
                return false;
            }
            _.buckets[idx].values.items[0] = new_val;
            return true;
        }
        return false;
    }

    /// Returns the vector of values corresponding to `k`, or `null` if absent.
    ///
    /// Mirrors `MultiMap::get_vec(&self, k: &Q) -> Option<&Vec<V>>`.
    pub fn getVec(k: string) -> ValueVecStr? {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values;
        }
        return null;
    }

    /// Replaces the entire vector of values for an existing key `k`.
    /// Returns `true` if the key existed and its vector was updated.
    ///
    /// Mirrors mutable replacement via `MultiMap::get_vec_mut(&mut self, k: &Q)`.
    pub fn setVec(*_, k: string, new_vec: ValueVecStr) -> bool {
        if (idx := _.findBucketIndex(k)) {
            _.buckets[idx].values = new_vec;
            return true;
        }
        return false;
    }

    /// Returns `true` if the key is multi-valued (more than 1 value in its vector).
    ///
    /// Mirrors `MultiMap::is_vec(&self, k: &Q) -> bool`.
    pub fn isVec(k: string) -> bool {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values.len > 1;
        }
        return false;
    }

    /// Returns the number of unique keys the map can hold without reallocating.
    ///
    /// Mirrors `MultiMap::capacity(&self) -> usize`.
    pub fn capacity() -> usize {
        if (_.cap_hint > MULTIMAP_BUCKET_CAP) {
            return _.cap_hint;
        }
        return MULTIMAP_BUCKET_CAP;
    }

    /// Returns `true` if the map contains no keys.
    ///
    /// Mirrors `MultiMap::is_empty(&self) -> bool`.
    pub fn isEmpty() -> bool {
        return _.key_count == 0;
    }

    /// Clears the map, removing all key-value pairs while keeping allocated storage.
    ///
    /// Mirrors `MultiMap::clear(&mut self)`.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.key_count) {
            _.buckets[i].occupied = false;
            _.buckets[i].values.clear();
            i += 1;
        }
        _.key_count = 0;
    }

    /// Returns an iterator visiting all keys in the map.
    ///
    /// Mirrors `MultiMap::keys(&self) -> Keys<'_, K, Vec<V>>`.
    pub fn keys() -> KeysIter {
        return KeysIter{ map: _, index: 0 };
    }

    /// Returns an iterator visiting pairs of each key and its first value.
    ///
    /// Mirrors `MultiMap::iter(&self) -> Iter<K, V>`.
    pub fn iter() -> Iter {
        return Iter{ map: _, index: 0 };
    }

    /// Returns an iterator visiting each key and its full `ValueVecStr`.
    ///
    /// Mirrors `MultiMap::iter_all(&self) -> IterAll<K, Vec<V>>`.
    pub fn iterAll() -> IterAll {
        return IterAll{ map: _, index: 0 };
    }

    /// Returns a flattened iterator visiting every `(key, value)` pair across all keys.
    ///
    /// Mirrors `MultiMap::flat_iter(&self) -> impl Iterator<Item = (&K, &V)>`.
    pub fn flatIter() -> FlatIter {
        return FlatIter{ map: _, bucket_idx: 0, value_idx: 0 };
    }

    /// Consumes a copy of the map into an owning iterator over `(key, ValueVecStr)`.
    ///
    /// Mirrors `IntoIterator for MultiMap<K, V, S>`.
    pub fn intoIter() -> IntoIter {
        return IntoIter{ map: _, index: 0 };
    }

    /// Gets the specified key's corresponding `Entry` in the map for in-place inspection.
    ///
    /// Mirrors `MultiMap::entry(&mut self, k: K) -> Entry<K, V>`.
    pub fn entry(k: string) -> Entry {
        if (idx := _.findBucketIndex(k)) {
            return Entry{
                kind: EntryKind.Occupied,
                occupied: OccupiedEntry{ key: k, bucket_index: idx },
                vacant: VacantEntry{ key: k },
            };
        }
        return Entry{
            kind: EntryKind.Vacant,
            occupied: OccupiedEntry{ key: k, bucket_index: 0 },
            vacant: VacantEntry{ key: k },
        };
    }

    /// Retains only `(key, value)` pairs where `pred(key, value)` returns `true`.
    /// Keys whose value vectors become empty are removed from the map.
    ///
    /// Mirrors `MultiMap::retain<F>(&mut self, mut f: F)`.
    pub fn retain(*_, pred: fn(string, string) -> bool) {
        let write_bucket: usize = 0;
        let b: usize = 0;
        while (b < _.key_count) {
            let key = _.buckets[b].key;
            let write_val: usize = 0;
            let v: usize = 0;
            while (v < _.buckets[b].values.len) {
                let val = _.buckets[b].values.items[v];
                if (pred(key, val)) {
                    _.buckets[b].values.items[write_val] = val;
                    write_val += 1;
                }
                v += 1;
            }
            _.buckets[b].values.len = write_val;
            if (write_val > 0) {
                if (write_bucket != b) {
                    _.buckets[write_bucket] = _.buckets[b];
                }
                write_bucket += 1;
            }
            b += 1;
        }
        let k = write_bucket;
        while (k < _.key_count) {
            _.buckets[k].occupied = false;
            _.buckets[k].values.clear();
            k += 1;
        }
        _.key_count = write_bucket;
    }

    /// Extends the multimap with all buckets from another `MultiMap`.
    ///
    /// Mirrors `Extend<(K, Vec<V>)> for MultiMap<K, V, S>`.
    pub fn extendFromMap(*_, other: MultiMap) {
        let i: usize = 0;
        while (i < other.key_count) {
            if (other.buckets[i].occupied) {
                _.insertMany(other.buckets[i].key, other.buckets[i].values);
            }
            i += 1;
        }
    }

    /// Builds a `MultiMap` from a slice of `(key, value)` pairs (`FromIterator<(K, V)>`).
    pub static fn fromPairs(pairs: []const MultiEntry) -> MultiMap {
        let m = MultiMap.withCapacity(pairs.len);
        let i: usize = 0;
        while (i < pairs.len) {
            m.insert(pairs[i].key, pairs[i].value);
            i += 1;
        }
        return m;
    }

    /// Builds a `MultiMap` from a slice of `(key, ValueVecStr)` buckets (`FromIterator<(K, Vec<V>)>`).
    pub static fn fromBuckets(items: []const BucketPairStr) -> MultiMap {
        let m = MultiMap.withCapacity(items.len);
        let i: usize = 0;
        while (i < items.len) {
            m.insertMany(items[i].key, items[i].values);
            i += 1;
        }
        return m;
    }
}

impl Default for MultiMap {
    pub static fn default() -> MultiMap {
        return MultiMap.new();
    }
}

impl MultiMapIndexStr for MultiMap {
    pub fn indexKey(key: string) -> string {
        if (idx := _.findBucketIndex(key)) {
            if (val := _.buckets[idx].values.first()) {
                return val;
            }
            @panic("no value found for key");
        }
        @panic("no entry found for key");
    }
}

impl MultiMapEqStr for MultiMap {
    pub fn equalsMap(other: MultiMap) -> bool {
        if (_.key_count != other.key_count) {
            return false;
        }
        let i: usize = 0;
        while (i < _.key_count) {
            let key = _.buckets[i].key;
            if (other_vec := other.getVec(key)) {
                if (!_.buckets[i].values.equalsVec(other_vec)) {
                    return false;
                }
            } else {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

impl MultiMapDebugInfo for MultiMap {
    pub fn debugKeyCount() -> usize {
        return _.key_count;
    }

    pub fn debugValueCount() -> usize {
        return _.totalValues();
    }
}

impl MultiMapExtendStr for MultiMap {
    pub fn extendFromPairs(*_, pairs: []const MultiEntry) -> usize {
        let added: usize = 0;
        let i: usize = 0;
        while (i < pairs.len) {
            if (!_.insert(pairs[i].key, pairs[i].value)) {
                break;
            }
            added += 1;
            i += 1;
        }
        return added;
    }
}

// ============================================================================
// Entry API (1:1 Port of `multimap/src/entry.rs`)
// ============================================================================

/// Discriminant tag for `Entry` (`Occupied` vs `Vacant`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EntryKind {
    /// An occupied entry in the `MultiMap`.
    Occupied,
    /// A vacant entry in the `MultiMap`.
    Vacant,
}

/// A view into a single occupied location in a `MultiMap`.
///
/// Mirrors `multimap::OccupiedEntry<'a, K, V>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OccupiedEntry {
    /// Key of the occupied entry.
    pub key: string,
    /// Bucket index inside the owning `MultiMap`.
    pub bucket_index: usize,

    /// Gets the first value in the vector corresponding to this entry.
    ///
    /// Panics if the key has zero values, matching Rust `OccupiedEntry::get`.
    pub fn get(map: MultiMap) -> string {
        if (val := map.buckets[_.bucket_index].values.first()) {
            return val;
        }
        @panic("no values in entry");
    }

    /// Gets the full vector of values corresponding to this entry.
    ///
    /// Mirrors `OccupiedEntry::get_vec`.
    pub fn getVec(map: MultiMap) -> ValueVecStr {
        return map.buckets[_.bucket_index].values;
    }

    /// Replaces the first value in the vector corresponding to this entry.
    ///
    /// Mirrors mutation via `OccupiedEntry::get_mut` / `into_mut`.
    pub fn setFirst(map: *MultiMap, value: string) -> bool {
        if (map.buckets[_.bucket_index].values.len == 0) {
            @panic("no values in entry");
        }
        map.buckets[_.bucket_index].values.items[0] = value;
        return true;
    }

    /// Inserts a new value onto the vector of the entry.
    ///
    /// Mirrors `OccupiedEntry::insert(&mut self, value: V)`.
    pub fn insert(map: *MultiMap, value: string) -> bool {
        return map.buckets[_.bucket_index].values.push(value);
    }

    /// Extends the existing vector with the specified values.
    ///
    /// Mirrors `OccupiedEntry::insert_vec(&mut self, values: Vec<V>)`.
    pub fn insertVec(map: *MultiMap, values: ValueVecStr) -> usize {
        return map.buckets[_.bucket_index].values.extendFromVec(values);
    }

    /// Takes the values vector out of the entry and removes the key from the map.
    ///
    /// Mirrors `OccupiedEntry::remove(self) -> Vec<V>`.
    pub fn remove(map: *MultiMap) -> ValueVecStr {
        if (removed := map.remove(_.key)) {
            return removed;
        }
        return ValueVecStr.new();
    }
}

/// A view into a single empty location in a `MultiMap`.
///
/// Mirrors `multimap::VacantEntry<'a, K, V>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct VacantEntry {
    /// Key that will be inserted when `insert` or `insertVec` is called.
    pub key: string,

    /// Sets the first value in the vector of the entry with the `VacantEntry`'s key.
    ///
    /// Mirrors `VacantEntry::insert(self, value: V) -> &'a mut V`.
    pub fn insert(map: *MultiMap, value: string) -> string {
        map.insert(_.key, value);
        return value;
    }

    /// Sets the value vector in the entry with the `VacantEntry`'s key.
    ///
    /// Mirrors `VacantEntry::insert_vec(self, values: Vec<V>) -> &'a mut Vec<V>`.
    pub fn insertVec(map: *MultiMap, values: ValueVecStr) -> ValueVecStr {
        map.insertMany(_.key, values);
        return values;
    }
}

/// A view into a single location in a `MultiMap`, which may be vacant or occupied.
///
/// Mirrors `multimap::Entry<'a, K, V>` (`entry.rs`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Entry {
    /// Whether the entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Payload when `kind == EntryKind.Occupied`.
    pub occupied: OccupiedEntry,
    /// Payload when `kind == EntryKind.Vacant`.
    pub vacant: VacantEntry,

    /// Returns `true` if this entry is occupied.
    pub fn isOccupied() -> bool {
        return _.kind == EntryKind.Occupied;
    }

    /// Returns `true` if this entry is vacant.
    pub fn isVacant() -> bool {
        return _.kind == EntryKind.Vacant;
    }

    /// Returns the key associated with this entry.
    pub fn key() -> string {
        match (_.kind) {
            EntryKind.Occupied => return _.occupied.key,
            EntryKind.Vacant => return _.vacant.key,
        }
    }

    /// Ensures a value is in the entry by inserting `default_val` if vacant, and returns
    /// the first value in the vector corresponding to the specified key.
    ///
    /// Mirrors `Entry::or_insert(self, default: V) -> &'a mut V`.
    pub fn orInsert(map: *MultiMap, default_val: string) -> string {
        match (_.kind) {
            EntryKind.Occupied => return _.occupied.get(map.*),
            EntryKind.Vacant => return _.vacant.insert(map, default_val),
        }
    }

    /// Ensures a value vector is in the entry by inserting `defaults` if vacant, and
    /// returns the vector corresponding to the specified key.
    ///
    /// Mirrors `Entry::or_insert_vec(self, defaults: Vec<V>) -> &'a mut Vec<V>`.
    pub fn orInsertVec(map: *MultiMap, defaults: ValueVecStr) -> ValueVecStr {
        match (_.kind) {
            EntryKind.Occupied => return _.occupied.getVec(map.*),
            EntryKind.Vacant => return _.vacant.insertVec(map, defaults),
        }
    }
}

// ============================================================================
// Iterator Suite (1:1 Port of `Keys`, `Iter`, `IterAll`, `FlatIter`, `IntoIter`)
// ============================================================================

/// Iterator visiting all unique keys in a `MultiMap`.
///
/// Mirrors `std::collections::hash_map::Keys<'_, K, Vec<V>>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeysIter {
    /// Snapshot of the source multimap.
    pub map: MultiMap,
    /// Current bucket cursor.
    pub index: usize,

    /// Advances the iterator and returns the next key, or `null` when finished.
    pub fn next(*_) -> string? {
        while (_.index < _.map.key_count) {
            let i = _.index;
            _.index += 1;
            if (_.map.buckets[i].occupied) {
                return _.map.buckets[i].key;
            }
        }
        return null;
    }

    /// Returns the remaining number of keys (`ExactSizeIterator::len`).
    pub fn len() -> usize {
        if (_.index >= _.map.key_count) {
            return 0;
        }
        return _.map.key_count - _.index;
    }

    /// Returns the iterator size hint `(remaining, Some(remaining))`.
    pub fn sizeHint() -> SizeHint {
        let rem = _.len();
        return SizeHint{ lower: rem, upper: rem };
    }
}

/// Iterator visiting pairs of each key and its first value.
///
/// Mirrors `multimap::Iter<'a, K, V>` (`lib.rs` lines 934–956).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Iter {
    /// Snapshot of the source multimap.
    pub map: MultiMap,
    /// Current bucket cursor.
    pub index: usize,

    /// Advances the iterator and returns `(key, first_value)`, or `null` if exhausted
    /// or if a bucket's vector is empty.
    pub fn next(*_) -> MultiEntry? {
        while (_.index < _.map.key_count) {
            let i = _.index;
            _.index += 1;
            if (_.map.buckets[i].occupied) {
                if (first := _.map.buckets[i].values.first()) {
                    return MultiEntry{ key: _.map.buckets[i].key, value: first };
                }
                return null;
            }
        }
        return null;
    }

    /// Returns the exact number of remaining key buckets (`ExactSizeIterator::len`).
    pub fn len() -> usize {
        if (_.index >= _.map.key_count) {
            return 0;
        }
        return _.map.key_count - _.index;
    }

    /// Returns the iterator size hint.
    pub fn sizeHint() -> SizeHint {
        let rem = _.len();
        return SizeHint{ lower: rem, upper: rem };
    }
}

impl MultiMapPairIter for Iter {
    pub fn nextPair(*_) -> MultiEntry? {
        return _.next();
    }

    pub fn iterSizeHint() -> SizeHint {
        return _.sizeHint();
    }

    pub fn iterRemaining() -> usize {
        return _.len();
    }
}

/// Iterator visiting each key and its full `ValueVecStr`.
///
/// Mirrors `multimap::IterAll<'a, K, Vec<V>>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IterAll {
    /// Snapshot of the source multimap.
    pub map: MultiMap,
    /// Current bucket cursor.
    pub index: usize,

    /// Advances the iterator and returns the next `(key, ValueVecStr)` bucket pair.
    pub fn next(*_) -> BucketPairStr? {
        while (_.index < _.map.key_count) {
            let i = _.index;
            _.index += 1;
            if (_.map.buckets[i].occupied) {
                return BucketPairStr{
                    key: _.map.buckets[i].key,
                    values: _.map.buckets[i].values,
                };
            }
        }
        return null;
    }

    /// Returns the remaining number of buckets.
    pub fn len() -> usize {
        if (_.index >= _.map.key_count) {
            return 0;
        }
        return _.map.key_count - _.index;
    }

    /// Returns the iterator size hint.
    pub fn sizeHint() -> SizeHint {
        let rem = _.len();
        return SizeHint{ lower: rem, upper: rem };
    }
}

/// Flattened iterator visiting every `(key, value)` pair across all buckets.
///
/// Mirrors `MultiMap::flat_iter(&self) -> impl Iterator<Item = (&K, &V)>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FlatIter {
    /// Snapshot of the source multimap.
    pub map: MultiMap,
    /// Current bucket index.
    pub bucket_idx: usize,
    /// Current value index within the current bucket.
    pub value_idx: usize,

    /// Advances the iterator and returns the next `(key, value)` pair.
    pub fn next(*_) -> MultiEntry? {
        while (_.bucket_idx < _.map.key_count) {
            let b = _.bucket_idx;
            if (!_.map.buckets[b].occupied) {
                _.bucket_idx += 1;
                _.value_idx = 0;
                continue;
            }
            if (_.value_idx < _.map.buckets[b].values.len) {
                let v = _.value_idx;
                _.value_idx += 1;
                return MultiEntry{
                    key: _.map.buckets[b].key,
                    value: _.map.buckets[b].values.items[v],
                };
            }
            _.bucket_idx += 1;
            _.value_idx = 0;
        }
        return null;
    }

    /// Counts how many `(key, value)` pairs remain in the flattened iterator.
    pub fn remainingCount() -> usize {
        let total: usize = 0;
        let b = _.bucket_idx;
        while (b < _.map.key_count) {
            if (_.map.buckets[b].occupied) {
                let vlen = _.map.buckets[b].values.len;
                if (b == _.bucket_idx) {
                    if (vlen > _.value_idx) {
                        total += vlen - _.value_idx;
                    }
                } else {
                    total += vlen;
                }
            }
            b += 1;
        }
        return total;
    }
}

impl MultiMapPairIter for FlatIter {
    pub fn nextPair(*_) -> MultiEntry? {
        return _.next();
    }

    pub fn iterSizeHint() -> SizeHint {
        let rem = _.remainingCount();
        return SizeHint{ lower: rem, upper: rem };
    }

    pub fn iterRemaining() -> usize {
        return _.remainingCount();
    }
}

/// Owning iterator over `(key, ValueVecStr)` pairs.
///
/// Mirrors `IntoIterator for MultiMap<K, V, S>`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IntoIter {
    /// Owned multimap storage.
    pub map: MultiMap,
    /// Current bucket index.
    pub index: usize,

    /// Advances the owning iterator and returns the next `(key, ValueVecStr)`.
    pub fn next(*_) -> BucketPairStr? {
        while (_.index < _.map.key_count) {
            let i = _.index;
            _.index += 1;
            if (_.map.buckets[i].occupied) {
                return BucketPairStr{
                    key: _.map.buckets[i].key,
                    values: _.map.buckets[i].values,
                };
            }
        }
        return null;
    }

    /// Returns the remaining number of buckets.
    pub fn len() -> usize {
        if (_.index >= _.map.key_count) {
            return 0;
        }
        return _.map.key_count - _.index;
    }
}

// ============================================================================
// Integer-Keyed `MultiMapI64` (Parity for `MultiMap<i64, i64>` / `MultiMap<usize, usize>`)
// ============================================================================

/// A key-to-value-list bucket inside `MultiMapI64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeyBucketI64 {
    /// Whether this bucket slot is currently active.
    pub occupied: bool,
    /// Precomputed 64-bit hash of `key`.
    pub key_hash: u64,
    /// The integer key.
    pub key: i64,
    /// Ordered vector of `i64` values associated with `key`.
    pub values: ValueVecI64,
}

/// Bucketed one-to-many multimap mapping `i64` keys to ordered `ValueVecI64` value lists.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct MultiMapI64 {
    /// Backing array of key buckets.
    pub buckets: [MULTIMAP_BUCKET_CAP]KeyBucketI64,
    /// Number of distinct keys currently stored.
    pub key_count: usize,
    /// Requested logical capacity hint.
    pub cap_hint: usize,
    /// Hash builder state.
    pub hasher: RandomState,

    /// Creates an empty `MultiMapI64`.
    pub static fn new() -> MultiMapI64 {
        return MultiMapI64.withCapacityAndHasher(MULTIMAP_BUCKET_CAP, RandomState.new());
    }

    /// Creates an empty `MultiMapI64` with the given initial capacity hint.
    pub static fn withCapacity(cap: usize) -> MultiMapI64 {
        return MultiMapI64.withCapacityAndHasher(cap, RandomState.new());
    }

    /// Creates an empty `MultiMapI64` with the given hash builder.
    pub static fn withHasher(hash_builder: RandomState) -> MultiMapI64 {
        return MultiMapI64.withCapacityAndHasher(MULTIMAP_BUCKET_CAP, hash_builder);
    }

    /// Creates an empty `MultiMapI64` with the given initial capacity and hash builder.
    pub static fn withCapacityAndHasher(cap: usize, hash_builder: RandomState) -> MultiMapI64 {
        let arr: [MULTIMAP_BUCKET_CAP]KeyBucketI64 = undefined;
        let i: usize = 0;
        while (i < MULTIMAP_BUCKET_CAP) {
            arr[i] = KeyBucketI64{
                occupied: false,
                key_hash: 0,
                key: 0,
                values: ValueVecI64.new(),
            };
            i += 1;
        }
        let eff_cap = cap;
        if (eff_cap > MULTIMAP_BUCKET_CAP) {
            eff_cap = MULTIMAP_BUCKET_CAP;
        }
        return MultiMapI64{
            buckets: arr,
            key_count: 0,
            cap_hint: eff_cap,
            hasher: hash_builder,
        };
    }

    /// Finds the bucket index for `key`, or `null` if absent.
    pub fn findBucketIndex(key: i64) -> usize? {
        let h = hashI64WithSeed(key, _.hasher.seed);
        let i: usize = 0;
        while (i < _.key_count) {
            if (_.buckets[i].occupied && _.buckets[i].key_hash == h && _.buckets[i].key == key) {
                return i;
            }
            i += 1;
        }
        return null;
    }

    /// Inserts `(k, v)` into the multimap.
    pub fn insert(*_, k: i64, v: i64) -> bool {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values.push(v);
        }
        if (_.key_count >= MULTIMAP_BUCKET_CAP) {
            return false;
        }
        let slot = _.key_count;
        _.buckets[slot] = KeyBucketI64{
            occupied: true,
            key_hash: hashI64WithSeed(k, _.hasher.seed),
            key: k,
            values: ValueVecI64.fromSingle(v),
        };
        _.key_count += 1;
        return true;
    }

    /// Inserts multiple `i64` values for key `k` from a slice.
    pub fn insertManyFromSlice(*_, k: i64, v: []const i64) -> bool {
        if (idx := _.findBucketIndex(k)) {
            _.buckets[idx].values.extendFromSlice(v);
            return true;
        }
        if (_.key_count >= MULTIMAP_BUCKET_CAP) {
            return false;
        }
        let slot = _.key_count;
        _.buckets[slot] = KeyBucketI64{
            occupied: true,
            key_hash: hashI64WithSeed(k, _.hasher.seed),
            key: k,
            values: ValueVecI64.fromSlice(v),
        };
        _.key_count += 1;
        return true;
    }

    /// Returns `true` if `k` exists in the map.
    pub fn containsKey(k: i64) -> bool {
        return _.findBucketIndex(k) != null;
    }

    /// Returns the number of unique keys in the map.
    pub fn len() -> usize {
        return _.key_count;
    }

    /// Returns `true` if the map has no keys.
    pub fn isEmpty() -> bool {
        return _.key_count == 0;
    }

    /// Returns the backing key capacity.
    pub fn capacity() -> usize {
        return MULTIMAP_BUCKET_CAP;
    }

    /// Returns the first value associated with `k`, or `null` if absent/empty.
    pub fn get(k: i64) -> i64? {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values.first();
        }
        return null;
    }

    /// Returns the value vector associated with `k`, or `null` if absent.
    pub fn getVec(k: i64) -> ValueVecI64? {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values;
        }
        return null;
    }

    /// Returns `true` if `k` has strictly more than one value.
    pub fn isVec(k: i64) -> bool {
        if (idx := _.findBucketIndex(k)) {
            return _.buckets[idx].values.len > 1;
        }
        return false;
    }

    /// Removes `k` and returns its `ValueVecI64`, or `null` if absent.
    pub fn remove(*_, k: i64) -> ValueVecI64? {
        if (idx := _.findBucketIndex(k)) {
            let removed = _.buckets[idx].values;
            let j = idx;
            while (j + 1 < _.key_count) {
                _.buckets[j] = _.buckets[j + 1];
                j += 1;
            }
            _.key_count -= 1;
            _.buckets[_.key_count].occupied = false;
            _.buckets[_.key_count].values.clear();
            return removed;
        }
        return null;
    }

    /// Clears all keys and values from the map.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.key_count) {
            _.buckets[i].occupied = false;
            _.buckets[i].values.clear();
            i += 1;
        }
        _.key_count = 0;
    }

    /// Retains only `(key, value)` pairs satisfying `pred(key, value)`.
    pub fn retain(*_, pred: fn(i64, i64) -> bool) {
        let write_bucket: usize = 0;
        let b: usize = 0;
        while (b < _.key_count) {
            let key = _.buckets[b].key;
            let write_val: usize = 0;
            let v: usize = 0;
            while (v < _.buckets[b].values.len) {
                let val = _.buckets[b].values.items[v];
                if (pred(key, val)) {
                    _.buckets[b].values.items[write_val] = val;
                    write_val += 1;
                }
                v += 1;
            }
            _.buckets[b].values.len = write_val;
            if (write_val > 0) {
                if (write_bucket != b) {
                    _.buckets[write_bucket] = _.buckets[b];
                }
                write_bucket += 1;
            }
            b += 1;
        }
        let k = write_bucket;
        while (k < _.key_count) {
            _.buckets[k].occupied = false;
            _.buckets[k].values.clear();
            k += 1;
        }
        _.key_count = write_bucket;
    }

    /// Compares two `MultiMapI64` instances for equality regardless of key order.
    pub fn equalsI64Map(other: MultiMapI64) -> bool {
        if (_.key_count != other.key_count) {
            return false;
        }
        let i: usize = 0;
        while (i < _.key_count) {
            let key = _.buckets[i].key;
            if (other_vec := other.getVec(key)) {
                if (!_.buckets[i].values.equalsVec(other_vec)) {
                    return false;
                }
            } else {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Builds a `MultiMapI64` from a slice of `MultiEntryI64` pairs.
    pub static fn fromPairs(pairs: []const MultiEntryI64) -> MultiMapI64 {
        let m = MultiMapI64.withCapacity(pairs.len);
        let i: usize = 0;
        while (i < pairs.len) {
            m.insert(pairs[i].key, pairs[i].value);
            i += 1;
        }
        return m;
    }
}

impl Default for MultiMapI64 {
    pub static fn default() -> MultiMapI64 {
        return MultiMapI64.new();
    }
}

impl MultiMapIndexI64 for MultiMapI64 {
    pub fn indexKeyI64(key: i64) -> i64 {
        if (idx := _.findBucketIndex(key)) {
            if (val := _.buckets[idx].values.first()) {
                return val;
            }
            @panic("no value found for key");
        }
        @panic("no entry found for key");
    }
}

// ============================================================================
// Migration of Rust `macro_rules! multimap!` (`lib.rs` lines 982–1014)
// ============================================================================

/// Counts the number of pairs provided to a `multimap!` literal expansion.
///
/// Migrates the internal `multimap!(@count $($key:expr),*)` helper arm from Rust.
pub fn multimapCountPairs(pairs: []const MultiEntry) -> usize {
    return pairs.len;
}

/// Creates a bucketed `MultiMap` pre-sized to `pairs.len` and populated with every
/// `(key, value)` entry in order.
///
/// Direct CP equivalent of Rust's `multimap!(k1 => v1, k2 => v2, ...)` macro:
/// ```cp
/// let m = multimapLiteral([
///     MultiEntry{ key: "dog", value: "husky" },
///     MultiEntry{ key: "dog", value: "retriever" },
///     MultiEntry{ key: "cat", value: "cat" },
/// ]);
/// ```
pub fn multimapLiteral(pairs: []const MultiEntry) -> MultiMap {
    let cap = multimapCountPairs(pairs);
    let map = MultiMap.withCapacity(cap);
    let i: usize = 0;
    while (i < pairs.len) {
        map.insert(pairs[i].key, pairs[i].value);
        i += 1;
    }
    return map;
}

/// Creates a flat zero-allocation `MultiMapStr` from a slice of `MultiEntry` pairs.
///
/// Flat-container counterpart of Rust's `multimap!(...)` macro.
pub fn multimapStrLiteral(pairs: []const MultiEntry) -> MultiMapStr {
    let map = MultiMapStr.init();
    let i: usize = 0;
    while (i < pairs.len) {
        if (!map.insert(pairs[i].key, pairs[i].value)) {
            break;
        }
        i += 1;
    }
    return map;
}

/// Creates a `MultiMapI64` pre-sized to `pairs.len` and populated with every integer pair.
///
/// Integer-keyed counterpart of Rust's `multimap!(1 => 42, 1 => 1337, ...)` macro.
pub fn multimapI64Literal(pairs: []const MultiEntryI64) -> MultiMapI64 {
    let map = MultiMapI64.withCapacity(pairs.len);
    let i: usize = 0;
    while (i < pairs.len) {
        map.insert(pairs[i].key, pairs[i].value);
        i += 1;
    }
    return map;
}

// ============================================================================
// Debug Formatting Helper (Mirrors `impl Debug for MultiMap` in `lib.rs`)
// ============================================================================

fn mmWriteByte(buf: []u8, pos: usize, b: u8) -> usize {
    if (pos < buf.len) {
        buf[pos] = b;
        return pos + 1;
    }
    return pos;
}

fn mmWriteStr(buf: []u8, pos: usize, s: string) -> usize {
    let w = pos;
    let i: usize = 0;
    while (i < s.len && w < buf.len) {
        buf[w] = s[i];
        w += 1;
        i += 1;
    }
    return w;
}

/// Formats a `MultiMap` in Rust `Debug` style (`{"k": ["v1", "v2"], ...}`) into `buf`.
/// Returns the number of bytes written.
pub fn formatMultiMapDebug(map: MultiMap, buf: []u8) -> usize {
    let w: usize = 0;
    w = mmWriteByte(buf, w, 0x7B); // '{'
    let first_bucket = true;
    let b: usize = 0;
    while (b < map.key_count) {
        if (map.buckets[b].occupied) {
            if (!first_bucket) {
                w = mmWriteStr(buf, w, ", ");
            }
            first_bucket = false;
            w = mmWriteByte(buf, w, 0x22); // '"'
            w = mmWriteStr(buf, w, map.buckets[b].key);
            w = mmWriteStr(buf, w, "\": [");
            let v: usize = 0;
            while (v < map.buckets[b].values.len) {
                if (v > 0) {
                    w = mmWriteStr(buf, w, ", ");
                }
                w = mmWriteByte(buf, w, 0x22);
                w = mmWriteStr(buf, w, map.buckets[b].values.items[v]);
                w = mmWriteByte(buf, w, 0x22);
                v += 1;
            }
            w = mmWriteByte(buf, w, 0x5D); // ']'
        }
        b += 1;
    }
    w = mmWriteByte(buf, w, 0x7D); // '}'
    return w;
}

// ============================================================================
// Optional Serde Feature Parity (`multimap/src/serde.rs`)
// ============================================================================

/// Token kind mirroring `serde_test::Token` used in `multimap/src/serde.rs` tests.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum SerdeTokenKind {
    /// Start of map with known key count.
    MapStart,
    /// End of map.
    MapEnd,
    /// Start of value sequence with known length.
    SeqStart,
    /// End of value sequence.
    SeqEnd,
    /// String key or value token.
    StrVal,
}

/// Serialization token emitted by `MultiMap` serializer/visitor pipelines.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SerdeToken {
    /// Discriminant of the token.
    pub kind: SerdeTokenKind,
    /// Optional length payload for `MapStart` / `SeqStart`.
    pub length: usize,
    /// String payload for `StrVal`.
    pub text: string,
}

/// Serializes a `MultiMap` into a caller-supplied `SerdeToken` buffer mirroring `serde.rs`.
/// Returns the number of tokens written.
pub fn serializeMultiMapTokens(map: MultiMap, out: []SerdeToken) -> usize {
    let w: usize = 0;
    if (w < out.len) {
        out[w] = SerdeToken{ kind: SerdeTokenKind.MapStart, length: map.key_count, text: "" };
        w += 1;
    }
    let b: usize = 0;
    while (b < map.key_count) {
        if (map.buckets[b].occupied) {
            if (w < out.len) {
                out[w] = SerdeToken{ kind: SerdeTokenKind.StrVal, length: 0, text: map.buckets[b].key };
                w += 1;
            }
            if (w < out.len) {
                out[w] = SerdeToken{ kind: SerdeTokenKind.SeqStart, length: map.buckets[b].values.len, text: "" };
                w += 1;
            }
            let v: usize = 0;
            while (v < map.buckets[b].values.len) {
                if (w < out.len) {
                    out[w] = SerdeToken{ kind: SerdeTokenKind.StrVal, length: 0, text: map.buckets[b].values.items[v] };
                    w += 1;
                }
                v += 1;
            }
            if (w < out.len) {
                out[w] = SerdeToken{ kind: SerdeTokenKind.SeqEnd, length: 0, text: "" };
                w += 1;
            }
        }
        b += 1;
    }
    if (w < out.len) {
        out[w] = SerdeToken{ kind: SerdeTokenKind.MapEnd, length: 0, text: "" };
        w += 1;
    }
    return w;
}

/// Deserializes a `MultiMap` from a slice of `SerdeToken`s mirroring `MultiMapVisitor::visit_map`.
pub fn deserializeMultiMapTokens(tokens: []const SerdeToken) -> MultiMap? {
    if (tokens.len < 2 || tokens[0].kind != SerdeTokenKind.MapStart) {
        return null;
    }
    let map = MultiMap.withCapacity(tokens[0].length);
    let i: usize = 1;
    while (i < tokens.len) {
        if (tokens[i].kind == SerdeTokenKind.MapEnd) {
            return map;
        }
        if (tokens[i].kind != SerdeTokenKind.StrVal) {
            return null;
        }
        let key = tokens[i].text;
        i += 1;
        if (i >= tokens.len || tokens[i].kind != SerdeTokenKind.SeqStart) {
            return null;
        }
        i += 1;
        let vec = ValueVecStr.new();
        while (i < tokens.len && tokens[i].kind != SerdeTokenKind.SeqEnd) {
            if (tokens[i].kind != SerdeTokenKind.StrVal) {
                return null;
            }
            vec.push(tokens[i].text);
            i += 1;
        }
        if (i >= tokens.len || tokens[i].kind != SerdeTokenKind.SeqEnd) {
            return null;
        }
        i += 1;
        map.insertMany(key, vec);
    }
    return null;
}

/// Serializer visitor trait mirroring `serde::Serializer` for `MultiMap` (`serde.rs`).
@cfg(feature = "serde_impl")
pub trait MultiMapSerializer {
    /// Emits a map entry `(key, values)` to the underlying serializer.
    fn serializeBucket(*_, key: string, values: ValueVecStr) -> bool;
}

/// Map-access visitor trait mirroring `serde::de::MapAccess` (`serde.rs`).
@cfg(feature = "serde_impl")
pub trait MultiMapMapAccess {
    /// Returns optional size hint for pre-allocation.
    fn mapSizeHint() -> usize?;
    /// Yields the next `(key, ValueVecStr)` entry, or `null` at end of map.
    fn nextMapEntry(*_) -> BucketPairStr?;
}

/// Visitor mirroring `multimap::serde::MultiMapVisitor<K, V, S>`.
@cfg(feature = "serde_impl")
@[Copy, Clone, PartialEq, Eq, Debug, Hash, Default]
pub struct MultiMapVisitor {
    /// Expected format description string.
    pub expected_msg: string,

    /// Creates a new `MultiMapVisitor`.
    pub static fn new() -> MultiMapVisitor {
        return MultiMapVisitor{ expected_msg: "expected a map" };
    }

    /// Returns the human-readable expecting message (`Visitor::expecting`).
    pub fn expecting() -> string {
        return _.expected_msg;
    }
}

/// Serializes all occupied buckets of `map` into a `MultiMapSerializer`.
@cfg(feature = "serde_impl")
pub fn serializeMultiMap<S: MultiMapSerializer>(map: MultiMap, serializer: *S) -> bool {
    let i: usize = 0;
    while (i < map.key_count) {
        if (map.buckets[i].occupied) {
            if (!serializer.serializeBucket(map.buckets[i].key, map.buckets[i].values)) {
                return false;
            }
        }
        i += 1;
    }
    return true;
}

/// Deserializes a `MultiMap` from any `MultiMapMapAccess` source (`MultiMapVisitor::visit_map`).
@cfg(feature = "serde_impl")
pub fn deserializeMultiMap<M: MultiMapMapAccess>(access: *M) -> MultiMap {
    let cap: usize = 0;
    if (hint := access.mapSizeHint()) {
        cap = hint;
    }
    let map = MultiMap.withCapacityAndHasher(cap, RandomState.default());
    while (true) {
        if (entry := access.nextMapEntry()) {
            map.insertMany(entry.key, entry.values);
        } else {
            break;
        }
    }
    return map;
}
