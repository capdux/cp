// Source: crates.io/litemap@0.8.2 (src/store/mod.rs, src/store/slice_impl.rs, src/store/vec_impl.rs)
// Traits and concrete backends for pluggable `LiteMap` storage.

// ============================================================================
// 1. Compile-Time Feature Flags (mirroring litemap Cargo.toml features)
// ============================================================================

/// Enables heap-backed / growable `VecStore` backend and boxed conversion methods.
pub const FEATURE_ALLOC: bool = true;
/// Enables `serde` serialization and deserialization helpers for `LiteMap`.
pub const FEATURE_SERDE: bool = true;
/// Enables `databake` compile-time code generation for `LiteMap`.
pub const FEATURE_DATABAKE: bool = true;
/// Enables `testing` store-equivalence verification utilities.
pub const FEATURE_TESTING: bool = true;
/// Enables `yoke` zero-copy borrowable marker compatibility.
pub const FEATURE_YOKE: bool = false;

/// Default inline capacity for fixed-buffer `VecStore` instances.
pub const VEC_STORE_CAP: usize = 256;

// ============================================================================
// 2. Core Ordering, Range, Pair & Search Types
// ============================================================================

/// Result of a total-order comparison between two keys (mirrors `core::cmp::Ordering`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Ordering {
    /// An ordering where a compared value is less than another.
    Less,
    /// An ordering where a compared value is equal to another.
    Equal,
    /// An ordering where a compared value is greater than another.
    Greater,
}

/// Half-open index range `[start, end)` for slicing a `LiteMap` store (mirrors `core::ops::Range<usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StoreRange {
    /// Inclusive lower bound of the range.
    pub start: usize,
    /// Exclusive upper bound of the range.
    pub end: usize,

    /// Constructs a new half-open range `[start, end)`.
    pub static fn init(start: usize, end: usize): StoreRange {
        return StoreRange{ start: start, end: end };
    }

    /// Returns the number of elements in the range (0 if `start >= end`).
    pub fn len(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }

    /// Returns `true` if the range contains no elements.
    pub fn isEmpty(): bool {
        return _.end <= _.start;
    }

    /// Returns `true` if `index` lies within `[start, end)`.
    pub fn contains(index: usize): bool {
        return index >= _.start && index < _.end;
    }
}

/// Outcome of a binary search over a sorted store (mirrors `Result<usize, usize>`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BinarySearchResult {
    /// `true` if an exact matching key was found at `index`.
    pub found: bool,
    /// Matched element index when `found == true`, or sorted insertion index when `found == false`.
    pub index: usize,

    /// Constructs a successful search outcome at `index`.
    pub static fn ok(index: usize): BinarySearchResult {
        return BinarySearchResult{ found: true, index: index };
    }

    /// Constructs a miss outcome with sorted insertion point `index`.
    pub static fn err(index: usize): BinarySearchResult {
        return BinarySearchResult{ found: false, index: index };
    }

    /// Returns `index` if found, otherwise `null`.
    pub fn okIndex(): usize? {
        if (_.found) {
            return _.index;
        }
        return null;
    }
}

/// Generic key-value tuple entry stored in a `LiteMap` backend.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct KeyValuePair<K, V> {
    /// The entry key.
    pub key: K,
    /// The entry value.
    pub value: V,

    /// Constructs a new key-value pair.
    pub static fn init(key: K, value: V): KeyValuePair<K, V> {
        return KeyValuePair<K, V>{ key: key, value: value };
    }
}

/// Result of partitioning a slice into deduplicated prefix and duplicate suffix.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct PartitionDedupResult {
    /// Length of the deduplicated prefix retaining the last occurrence of each duplicate run.
    pub unique_len: usize,
    /// Number of duplicate entries moved to the trailing suffix.
    pub duplicate_len: usize,
}

// ============================================================================
// 3. Ordering Comparison Primitives
// ============================================================================

/// Compares two byte slices lexicographically.
pub fn cmpBytes(a: []const u8, b: []const u8): Ordering {
    const min_len = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) {
            return Ordering.Less;
        }
        if (a[i] > b[i]) {
            return Ordering.Greater;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return Ordering.Less;
    }
    if (a.len > b.len) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Compares two UTF-8 strings lexicographically by byte value.
pub fn cmpString(a: string, b: string): Ordering {
    const min_len = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) {
            return Ordering.Less;
        }
        if (a[i] > b[i]) {
            return Ordering.Greater;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return Ordering.Less;
    }
    if (a.len > b.len) {
        return Ordering.Greater;
    }
    return Ordering.Equal;
}

/// Compares two `u8` values.
pub fn cmpU8(a: u8, b: u8): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `u16` values.
pub fn cmpU16(a: u16, b: u16): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `u32` values.
pub fn cmpU32(a: u32, b: u32): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `u64` values.
pub fn cmpU64(a: u64, b: u64): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `u128` values.
pub fn cmpU128(a: u128, b: u128): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `usize` values.
pub fn cmpUsize(a: usize, b: usize): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `i8` values.
pub fn cmpI8(a: i8, b: i8): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `i16` values.
pub fn cmpI16(a: i16, b: i16): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `i32` values.
pub fn cmpI32(a: i32, b: i32): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `i64` values.
pub fn cmpI64(a: i64, b: i64): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `i128` values.
pub fn cmpI128(a: i128, b: i128): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

/// Compares two `isize` values.
pub fn cmpIsize(a: isize, b: isize): Ordering {
    if (a < b) { return Ordering.Less; }
    if (a > b) { return Ordering.Greater; }
    return Ordering.Equal;
}

// ============================================================================
// 4. All 10 Pluggable Store Traits (1:1 Parity with litemap::store)
// ============================================================================

/// Trait to enable const construction of an empty store (mirrors `StoreConstEmpty<K, V>`).
pub trait StoreConstEmpty<K, V> {
    /// Returns a freshly constructed empty store.
    static fn lmEmpty(): Self;
}

/// Trait to enable pluggable backends for `LiteMap` (mirrors `Store<K, V>`).
///
/// The general guidelines for a performant data store are:
/// 1. Must support efficient random access for binary search.
/// 2. Should support efficient append operations for deserialization.
pub trait Store<K, V> {
    /// Returns the number of elements in the store.
    fn lmLen(): usize;

    /// Returns whether the store is empty (contains 0 elements).
    fn lmIsEmpty(): bool;

    /// Gets a key/value pair at the specified index.
    fn lmGet(index: usize): KeyValuePair<K, V>?;

    /// Gets the last element in the store, or `null` if the store is empty.
    fn lmLast(): KeyValuePair<K, V>?;

    /// Searches the store for a particular element with a comparator function.
    fn lmBinarySearchBy(cmp: fn (key: K): Ordering): BinarySearchResult;
}

/// Trait to build a sorted store from an unsorted slice of entries (mirrors `StoreFromIterable<K, V>`).
pub trait StoreFromIterable<K, V> {
    /// Creates a sorted, deduplicated store from an input slice of key-value pairs.
    static fn lmSortFromSlice(items: []const KeyValuePair<K, V>): Self;
}

/// Trait for stores that can return sub-slices over an index range (mirrors `StoreSlice<K, V>`).
pub trait StoreSlice<K, V> {
    /// Returns a sub-slice of key-value pairs covering `range`, or `null` if out of bounds.
    fn lmGetRange(range: StoreRange): ([]const KeyValuePair<K, V>)?;
}

/// Trait for mutable `LiteMap` backends supporting insert, remove, and capacity hints (mirrors `StoreMut<K, V>`).
pub trait StoreMut<K, V> {
    /// Creates a new store with the specified capacity hint.
    static fn lmWithCapacity(capacity: usize): Self;

    /// Reserves additional capacity in the store.
    fn lmReserve(*_, additional: usize);

    /// Sets the value at the specified index, returning the previous value if in bounds.
    fn lmSetValue(*_, index: usize, value: V): V?;

    /// Pushes one additional item onto the end of the store.
    fn lmPush(*_, key: K, value: V): bool;

    /// Inserts an item at a specific index in the store.
    fn lmInsert(*_, index: usize, key: K, value: V): bool;

    /// Removes and returns an item at a specific index in the store.
    fn lmRemove(*_, index: usize): KeyValuePair<K, V>?;

    /// Removes all items from the store.
    fn lmClear(*_);
}

/// Trait for bulk mutation operations on a `LiteMap` store (mirrors `StoreBulkMut<K, V>`).
pub trait StoreBulkMut<K, V> {
    /// Retains only items satisfying `predicate` in this store.
    fn lmRetain(*_, predicate: fn (key: K, value: V): bool);

    /// Extends this store with items from a slice using an O(n) sorted fast-path
    /// and O((n + m) log(n + m)) sort + dedup fallback.
    fn lmExtend(*_, items: []const KeyValuePair<K, V>);
}

/// Trait for stores providing ordered forward/backward iteration (mirrors `StoreIterable<K, V>`).
pub trait StoreIterable<K, V> {
    /// Returns the number of remaining elements accessible via indexed iteration.
    fn lmIterCount(): usize;

    /// Visits each `(key, value)` pair in ascending key order.
    fn lmForEach(visitor: fn (key: K, value: V));
}

/// Trait for stores providing mutable value iteration (mirrors `StoreIterableMut<K, V>`).
pub trait StoreIterableMut<K, V> {
    /// Applies a value transformation to every entry in ascending key order.
    fn lmMapValuesMut(*_, mapper: fn (key: K, value: V): V);
}

/// Trait for stores that can be consumed into an owned sequence and merged at either end (mirrors `StoreIntoIterator<K, V>`).
pub trait StoreIntoIterator<K, V> {
    /// Drains all entries from this store into `out`, returning the number written.
    fn lmDrainInto(*_, out: []KeyValuePair<K, V>): usize;

    /// Adds items from `other` to the end of this store.
    fn lmExtendEnd(*_, other: Self);

    /// Adds items from `other` to the beginning of this store.
    fn lmExtendStart(*_, other: Self);
}

/// Marker trait for stores constructible from a tuple sequence (mirrors `StoreFromIterator<K, V>`).
pub trait StoreFromIterator<K, V> {
    /// Builds a store from a pre-sorted slice of key-value pairs.
    static fn lmFromSortedPairs(items: []const KeyValuePair<K, V>): Self;
}

// ============================================================================
// 5. Generic SliceStore<K, V> & Double-Ended Iterator (mirrors slice_impl.rs)
// ============================================================================

/// Double-ended iterator over a `SliceStore<K, V>`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SliceStoreIter<K, V> {
    /// Underlying read-only slice of key-value pairs.
    pub data: []const KeyValuePair<K, V>,
    /// Front cursor (inclusive).
    pub front: usize,
    /// Back cursor (exclusive).
    pub back: usize,

    /// Constructs a double-ended iterator spanning the entire slice.
    pub static fn init(data: []const KeyValuePair<K, V>): SliceStoreIter<K, V> {
        return SliceStoreIter<K, V>{ data: data, front: 0, back: data.len };
    }

    /// Returns the next `(K, V)` pair from the front, or `null` when exhausted.
    pub fn next(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        const item = _.data[_.front];
        _.front += 1;
        return item;
    }

    /// Returns the next `(K, V)` pair from the back, or `null` when exhausted.
    pub fn nextBack(*_): KeyValuePair<K, V>? {
        if (_.front >= _.back) {
            return null;
        }
        _.back -= 1;
        return _.data[_.back];
    }

    /// Returns the exact number of remaining elements.
    pub fn remaining(): usize {
        if (_.back <= _.front) {
            return 0;
        }
        return _.back - _.front;
    }
}

/// Read-only borrowed slice backend for `LiteMap` (mirrors `&'a [(K, V)]`).
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct SliceStore<K, V> {
    /// Sorted, duplicate-free slice of key-value pairs.
    pub slice: []const KeyValuePair<K, V>,

    /// Constructs an empty `SliceStore`.
    pub static fn empty(): SliceStore<K, V> {
        const empty_slice: []const KeyValuePair<K, V> = &[];
        return SliceStore<K, V>{ slice: empty_slice };
    }

    /// Constructs a `SliceStore` from a pre-sorted slice.
    pub static fn fromSlice(slice: []const KeyValuePair<K, V>): SliceStore<K, V> {
        return SliceStore<K, V>{ slice: slice };
    }

    /// Returns the number of elements in the slice.
    pub fn len(): usize {
        return _.slice.len;
    }

    /// Returns `true` if the slice is empty.
    pub fn isEmpty(): bool {
        return _.slice.len == 0;
    }

    /// Gets the key-value pair at `index`, or `null` if out of bounds.
    pub fn get(index: usize): KeyValuePair<K, V>? {
        if (index >= _.slice.len) {
            return null;
        }
        return _.slice[index];
    }

    /// Gets the last key-value pair, or `null` if empty.
    pub fn last(): KeyValuePair<K, V>? {
        if (_.slice.len == 0) {
            return null;
        }
        return _.slice[_.slice.len - 1];
    }

    /// Binary searches the slice using comparator `cmp`.
    pub fn binarySearchBy(cmp: fn (key: K): Ordering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.slice.len;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const ord = cmp(_.slice[mid].key);
            if (ord == Ordering.Equal) {
                return BinarySearchResult.ok(mid);
            }
            if (ord == Ordering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Returns a sub-slice covering `range`, or `null` if invalid or out of bounds.
    pub fn getRange(range: StoreRange): ([]const KeyValuePair<K, V>)? {
        if (range.start > range.end || range.end > _.slice.len) {
            return null;
        }
        return _.slice[range.start..range.end];
    }

    /// Creates a double-ended iterator over the slice entries.
    pub fn iter(): SliceStoreIter<K, V> {
        return SliceStoreIter<K, V>.init(_.slice);
    }
}

// ============================================================================
// 6. Partition Deduplication & Stable Merge Sort (mirrors vec_impl.rs)
// ============================================================================

/// Moves all but the _last_ of consecutive elements with equal keys to the end of `buf[0..len]`.
///
/// Mirrors `litemap::store::vec_impl::partition_dedup_by`.
/// Retains the last element of each duplicate run in `buf[0..unique_len]` in O(n) time
/// using in-place swaps so the slice remains in a valid state at every step.
pub fn partitionDedupBy<K, V>(
    buf: []KeyValuePair<K, V>,
    len: usize,
    eq_fn: fn (a: K, b: K): bool,
): PartitionDedupResult {
    if (len <= 1) {
        return PartitionDedupResult{ unique_len: len, duplicate_len: 0 };
    }
    let read_idx: usize = 1;
    let write_idx: usize = 1;
    while (read_idx < len) {
        if (eq_fn(buf[read_idx].key, buf[write_idx - 1].key)) {
            const tmp = buf[read_idx];
            buf[read_idx] = buf[write_idx - 1];
            buf[write_idx - 1] = tmp;
        } else {
            if (write_idx != read_idx) {
                const tmp = buf[read_idx];
                buf[read_idx] = buf[write_idx];
                buf[write_idx] = tmp;
            }
            write_idx += 1;
        }
        read_idx += 1;
    }
    return PartitionDedupResult{
        unique_len: write_idx,
        duplicate_len: len - write_idx,
    };
}

/// Stable in-place insertion sort used to preserve relative order of duplicate keys
/// before `partitionDedupBy` retains the final occurrence of each key.
pub fn stableSortPairs<K, V>(
    buf: []KeyValuePair<K, V>,
    len: usize,
    cmp_fn: fn (a: K, b: K): Ordering,
) {
    if (len <= 1) {
        return;
    }
    let i: usize = 1;
    while (i < len) {
        const key_item = buf[i];
        let j: usize = i;
        while (j > 0 && cmp_fn(buf[j - 1].key, key_item.key) == Ordering.Greater) {
            buf[j] = buf[j - 1];
            j -= 1;
        }
        buf[j] = key_item;
        i += 1;
    }
}

/// Checks how many leading elements starting from `start_idx` are already strictly ascending.
pub fn countSortedRun<K, V>(
    buf: []const KeyValuePair<K, V>,
    start_idx: usize,
    len: usize,
    cmp_fn: fn (a: K, b: K): Ordering,
): usize {
    if (len == 0 || start_idx >= len) {
        return 0;
    }
    let run: usize = 0;
    let i: usize = start_idx;
    while (i + 1 < len) {
        if (cmp_fn(buf[i].key, buf[i + 1].key) == Ordering.Less) {
            run += 1;
            i += 1;
        } else {
            break;
        }
    }
    return run;
}

// ============================================================================
// 7. Generic VecStore<K, V> (mirrors vec_impl.rs)
// ============================================================================

/// Owned flat-array mutable store backend for `LiteMap` (mirrors `Vec<(K, V)>`).
///
/// Supports O(log n) binary search, O(1) sorted append, O(n) ordered insert/remove,
/// and two-pass (stable sort + `partitionDedupBy`) bulk `extend`.
@cfg(FEATURE_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct VecStore<K, V> {
    /// Contiguous flat array storage for sorted key-value pairs.
    pub data: [VEC_STORE_CAP]KeyValuePair<K, V>,
    /// Current number of active entries in `data[0..count]`.
    pub count: usize,

    /// Constructs a new empty `VecStore`.
    pub static fn init(): VecStore<K, V> {
        let arr: [VEC_STORE_CAP]KeyValuePair<K, V> = undefined;
        return VecStore<K, V>{ data: arr, count: 0 };
    }

    /// Constructs a new empty `VecStore` with a capacity hint (clamped to `VEC_STORE_CAP`).
    pub static fn withCapacity(cap_hint: usize): VecStore<K, V> {
        let _cap = cap_hint;
        return VecStore<K, V>.init();
    }

    /// Returns the number of active elements.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns `true` if the store has zero elements.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns the maximum capacity of this inline `VecStore`.
    pub fn capacity(): usize {
        return VEC_STORE_CAP;
    }

    /// Reserves additional capacity (no-op for inline storage up to `VEC_STORE_CAP`).
    pub fn reserve(*_, additional: usize) {
        let _add = additional;
    }

    /// Returns the key-value pair at `index`, or `null` if out of bounds.
    pub fn get(index: usize): KeyValuePair<K, V>? {
        if (index >= _.count) {
            return null;
        }
        return _.data[index];
    }

    /// Returns the last key-value pair, or `null` if empty.
    pub fn last(): KeyValuePair<K, V>? {
        if (_.count == 0) {
            return null;
        }
        return _.data[_.count - 1];
    }

    /// Replaces the value at `index`, returning the old value or `null` if out of bounds.
    pub fn setValue(*_, index: usize, value: V): V? {
        if (index >= _.count) {
            return null;
        }
        const prev = _.data[index].value;
        _.data[index].value = value;
        return prev;
    }

    /// Pushes a `(key, value)` pair onto the back of the store. Returns `false` if full.
    pub fn push(*_, key: K, value: V): bool {
        if (_.count >= VEC_STORE_CAP) {
            return false;
        }
        _.data[_.count] = KeyValuePair<K, V>.init(key, value);
        _.count += 1;
        return true;
    }

    /// Inserts `(key, value)` at `index`, shifting subsequent elements right. Returns `false` if full or invalid index.
    pub fn insert(*_, index: usize, key: K, value: V): bool {
        if (index > _.count || _.count >= VEC_STORE_CAP) {
            return false;
        }
        let j = _.count;
        while (j > index) {
            _.data[j] = _.data[j - 1];
            j -= 1;
        }
        _.data[index] = KeyValuePair<K, V>.init(key, value);
        _.count += 1;
        return true;
    }

    /// Removes and returns the pair at `index`, shifting subsequent elements left.
    pub fn remove(*_, index: usize): KeyValuePair<K, V>? {
        if (index >= _.count) {
            return null;
        }
        const removed = _.data[index];
        let j = index;
        while (j + 1 < _.count) {
            _.data[j] = _.data[j + 1];
            j += 1;
        }
        _.count -= 1;
        return removed;
    }

    /// Clears all entries from the store.
    pub fn clear(*_) {
        _.count = 0;
    }

    /// Truncates the store to at most `new_len` elements.
    pub fn truncate(*_, new_len: usize) {
        if (new_len < _.count) {
            _.count = new_len;
        }
    }

    /// Binary searches the store with comparator `cmp`.
    pub fn binarySearchBy(cmp: fn (key: K): Ordering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.count;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const ord = cmp(_.data[mid].key);
            if (ord == Ordering.Equal) {
                return BinarySearchResult.ok(mid);
            }
            if (ord == Ordering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return BinarySearchResult.err(lo);
    }

    /// Retains only elements for which `predicate(key, value)` returns `true`.
    pub fn retain(*_, predicate: fn (key: K, value: V): bool) {
        let write_idx: usize = 0;
        let read_idx: usize = 0;
        while (read_idx < _.count) {
            const item = _.data[read_idx];
            if (predicate(item.key, item.value)) {
                _.data[write_idx] = item;
                write_idx += 1;
            }
            read_idx += 1;
        }
        _.count = write_idx;
    }

    /// Extends this store with `items`, using an O(m) sorted fast-path when possible
    /// and falling back to stable sort + `partitionDedupBy` (keeping the last duplicate).
    pub fn extendWithCmp(
        *_,
        items: []const KeyValuePair<K, V>,
        cmp_fn: fn (a: K, b: K): Ordering,
        eq_fn: fn (a: K, b: K): bool,
    ) {
        let sorted_len: usize = _.count;
        let idx: usize = 0;
        while (idx < items.len && _.count < VEC_STORE_CAP) {
            _.data[_.count] = items[idx];
            _.count += 1;
            idx += 1;
        }
        const check_start = if (sorted_len > 0) { sorted_len - 1 } else { 0 };
        sorted_len += countSortedRun(_.data[0.._.count], check_start, _.count, cmp_fn);
        if (sorted_len == 0 && _.count > 0) {
            sorted_len += 1;
        }
        if (sorted_len >= _.count) {
            return;
        }
        stableSortPairs(_.data[0.._.count], _.count, cmp_fn);
        const dedup = partitionDedupBy(_.data[0.._.count], _.count, eq_fn);
        _.count = dedup.unique_len;
    }

    /// Appends all entries from `other` to the end of this store.
    pub fn extendEnd(*_, other: VecStore<K, V>) {
        let i: usize = 0;
        while (i < other.count && _.count < VEC_STORE_CAP) {
            _.data[_.count] = other.data[i];
            _.count += 1;
            i += 1;
        }
    }

    /// Prepends all entries from `other` to the beginning of this store.
    pub fn extendStart(*_, other: VecStore<K, V>) {
        if (other.count == 0) {
            return;
        }
        const avail = if (other.count + _.count <= VEC_STORE_CAP) {
            other.count
        } else {
            VEC_STORE_CAP - _.count
        };
        if (avail == 0) {
            return;
        }
        let j: usize = _.count;
        while (j > 0) {
            j -= 1;
            _.data[j + avail] = _.data[j];
        }
        let i: usize = 0;
        while (i < avail) {
            _.data[i] = other.data[i];
            i += 1;
        }
        _.count += avail;
    }

    /// Returns a read-only sub-slice covering `range`, or `null` if out of bounds.
    pub fn getRange(range: StoreRange): ([]const KeyValuePair<K, V>)? {
        if (range.start > range.end || range.end > _.count) {
            return null;
        }
        return _.data[range.start..range.end];
    }

    /// Returns a read-only slice view of all active entries.
    pub fn asSlice(): []const KeyValuePair<K, V> {
        return _.data[0.._.count];
    }

    /// Returns a double-ended iterator over all active entries.
    pub fn iter(): SliceStoreIter<K, V> {
        return SliceStoreIter<K, V>.init(_.data[0.._.count]);
    }
}

// ============================================================================
// 8. Concrete Store Trait Implementations (10/10 Store Traits Implemented)
// ============================================================================

/// Concrete `VecStore<u32, u64>` alias used by standard tests and `testing::check_store`.
pub type VecStoreU32U64 = VecStore<u32, u64>;
/// Concrete `SliceStore<u32, u64>` alias for borrowed slice store trait impls.
pub type SliceStoreU32U64 = SliceStore<u32, u64>;

fn eqU32(a: u32, b: u32): bool {
    return a == b;
}

impl StoreConstEmpty<u32, u64> for SliceStoreU32U64 {
    pub static fn lmEmpty(): SliceStoreU32U64 {
        return SliceStoreU32U64.empty();
    }
}

impl Store<u32, u64> for SliceStoreU32U64 {
    pub fn lmLen(): usize {
        return _.len();
    }

    pub fn lmIsEmpty(): bool {
        return _.isEmpty();
    }

    pub fn lmGet(index: usize): KeyValuePair<u32, u64>? {
        return _.get(index);
    }

    pub fn lmLast(): KeyValuePair<u32, u64>? {
        return _.last();
    }

    pub fn lmBinarySearchBy(cmp: fn (key: u32): Ordering): BinarySearchResult {
        return _.binarySearchBy(cmp);
    }
}

impl StoreSlice<u32, u64> for SliceStoreU32U64 {
    pub fn lmGetRange(range: StoreRange): ([]const KeyValuePair<u32, u64>)? {
        return _.getRange(range);
    }
}

impl StoreIterable<u32, u64> for SliceStoreU32U64 {
    pub fn lmIterCount(): usize {
        return _.slice.len;
    }

    pub fn lmForEach(visitor: fn (key: u32, value: u64)) {
        let i: usize = 0;
        while (i < _.slice.len) {
            visitor(_.slice[i].key, _.slice[i].value);
            i += 1;
        }
    }
}

@cfg(FEATURE_ALLOC)
impl StoreConstEmpty<u32, u64> for VecStoreU32U64 {
    pub static fn lmEmpty(): VecStoreU32U64 {
        return VecStoreU32U64.init();
    }
}

@cfg(FEATURE_ALLOC)
impl Store<u32, u64> for VecStoreU32U64 {
    pub fn lmLen(): usize {
        return _.len();
    }

    pub fn lmIsEmpty(): bool {
        return _.isEmpty();
    }

    pub fn lmGet(index: usize): KeyValuePair<u32, u64>? {
        return _.get(index);
    }

    pub fn lmLast(): KeyValuePair<u32, u64>? {
        return _.last();
    }

    pub fn lmBinarySearchBy(cmp: fn (key: u32): Ordering): BinarySearchResult {
        return _.binarySearchBy(cmp);
    }
}

@cfg(FEATURE_ALLOC)
impl StoreSlice<u32, u64> for VecStoreU32U64 {
    pub fn lmGetRange(range: StoreRange): ([]const KeyValuePair<u32, u64>)? {
        return _.getRange(range);
    }
}

@cfg(FEATURE_ALLOC)
impl StoreMut<u32, u64> for VecStoreU32U64 {
    pub static fn lmWithCapacity(capacity: usize): VecStoreU32U64 {
        return VecStoreU32U64.withCapacity(capacity);
    }

    pub fn lmReserve(*_, additional: usize) {
        _.reserve(additional);
    }

    pub fn lmSetValue(*_, index: usize, value: u64): u64? {
        return _.setValue(index, value);
    }

    pub fn lmPush(*_, key: u32, value: u64): bool {
        return _.push(key, value);
    }

    pub fn lmInsert(*_, index: usize, key: u32, value: u64): bool {
        return _.insert(index, key, value);
    }

    pub fn lmRemove(*_, index: usize): KeyValuePair<u32, u64>? {
        return _.remove(index);
    }

    pub fn lmClear(*_) {
        _.clear();
    }
}

@cfg(FEATURE_ALLOC)
impl StoreBulkMut<u32, u64> for VecStoreU32U64 {
    pub fn lmRetain(*_, predicate: fn (key: u32, value: u64): bool) {
        _.retain(predicate);
    }

    pub fn lmExtend(*_, items: []const KeyValuePair<u32, u64>) {
        _.extendWithCmp(items, cmpU32, eqU32);
    }
}

@cfg(FEATURE_ALLOC)
impl StoreFromIterable<u32, u64> for VecStoreU32U64 {
    pub static fn lmSortFromSlice(items: []const KeyValuePair<u32, u64>): VecStoreU32U64 {
        let store = VecStoreU32U64.init();
        store.extendWithCmp(items, cmpU32, eqU32);
        return store;
    }
}

@cfg(FEATURE_ALLOC)
impl StoreIterable<u32, u64> for VecStoreU32U64 {
    pub fn lmIterCount(): usize {
        return _.count;
    }

    pub fn lmForEach(visitor: fn (key: u32, value: u64)) {
        let i: usize = 0;
        while (i < _.count) {
            visitor(_.data[i].key, _.data[i].value);
            i += 1;
        }
    }
}

@cfg(FEATURE_ALLOC)
impl StoreIterableMut<u32, u64> for VecStoreU32U64 {
    pub fn lmMapValuesMut(*_, mapper: fn (key: u32, value: u64): u64) {
        let i: usize = 0;
        while (i < _.count) {
            _.data[i].value = mapper(_.data[i].key, _.data[i].value);
            i += 1;
        }
    }
}

@cfg(FEATURE_ALLOC)
impl StoreIntoIterator<u32, u64> for VecStoreU32U64 {
    pub fn lmDrainInto(*_, out: []KeyValuePair<u32, u64>): usize {
        const n = if (_.count < out.len) { _.count } else { out.len };
        let i: usize = 0;
        while (i < n) {
            out[i] = _.data[i];
            i += 1;
        }
        _.count = 0;
        return n;
    }

    pub fn lmExtendEnd(*_, other: VecStoreU32U64) {
        _.extendEnd(other);
    }

    pub fn lmExtendStart(*_, other: VecStoreU32U64) {
        _.extendStart(other);
    }
}

@cfg(FEATURE_ALLOC)
impl StoreFromIterator<u32, u64> for VecStoreU32U64 {
    pub static fn lmFromSortedPairs(items: []const KeyValuePair<u32, u64>): VecStoreU32U64 {
        let store = VecStoreU32U64.init();
        let i: usize = 0;
        while (i < items.len && store.count < VEC_STORE_CAP) {
            store.data[store.count] = items[i];
            store.count += 1;
            i += 1;
        }
        return store;
    }
}
