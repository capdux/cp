// Source: crates.io/litemap@0.8.2 (src/map.rs)
// Flat sorted key-value map (`LiteMap`), Entry API, const slice lookup specializations,
// and legacy zero-allocation `LiteMapStr` / `LiteMapU64` types.

import {
    VEC_STORE_CAP,
    Ordering,
    StoreRange,
    BinarySearchResult,
    KeyValuePair,
    cmpBytes,
    cmpString,
    cmpU8,
    cmpU16,
    cmpU32,
    cmpU64,
    cmpU128,
    cmpUsize,
    cmpI8,
    cmpI16,
    cmpI32,
    cmpI64,
    cmpI128,
    cmpIsize,
    SliceStoreIter,
    SliceStore,
    VecStore,
    VecStoreU32U64,
    SliceStoreU32U64,
} from "./store.cp";

const CFG_ALLOC: bool = true;

// ============================================================================
// 1. Legacy Zero-Allocation Types (100% Backward Compatible)
// ============================================================================

/// Default fixed capacity for legacy `LiteMapStr` and `LiteMapU64`.
pub const LITEMAP_CAP: usize = 64;

/// Binary search result for `LiteMapStr` and `LiteMapU64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SearchResult {
    /// Whether the key was found in the map.
    pub found: bool,
    /// Matched index if `found == true`, or sorted insertion point otherwise.
    pub index: usize,
}

/// Key-value entry stored in `LiteMapStr`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StrEntry {
    /// Entry key.
    pub key: string,
    /// Entry value.
    pub value: string,
}

/// Insertion outcome for `LiteMapStr::insert`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StrInsertResult {
    /// `true` if insertion or replacement succeeded; `false` if map is at capacity.
    pub ok: bool,
    /// `true` if an existing key was replaced.
    pub replaced: bool,
    /// Previous value when `replaced == true`, otherwise `""`.
    pub prev: string,
}

/// Key-value entry stored in `LiteMapU64`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U64Entry {
    /// Entry key.
    pub key: u64,
    /// Entry value.
    pub value: i64,
}

/// Insertion outcome for `LiteMapU64::insert`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct U64InsertResult {
    /// `true` if insertion or replacement succeeded; `false` if map is at capacity.
    pub ok: bool,
    /// `true` if an existing key was replaced.
    pub replaced: bool,
    /// Previous value when `replaced == true`, otherwise `0`.
    pub prev: i64,
}

fn cmpStr(a: string, b: string): i8 {
    const min_len = if (a.len < b.len) { a.len } else { b.len };
    let i: usize = 0;
    while (i < min_len) {
        if (a[i] < b[i]) {
            return -1;
        }
        if (a[i] > b[i]) {
            return 1;
        }
        i += 1;
    }
    if (a.len < b.len) {
        return -1;
    }
    if (a.len > b.len) {
        return 1;
    }
    return 0;
}

/// Fixed-capacity (64) sorted flat-array map from `string` to `string` with O(log N) binary search.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LiteMapStr {
    /// Contiguous sorted array of string entries.
    pub entries: [LITEMAP_CAP]StrEntry,
    /// Number of active entries.
    pub count: usize,

    /// Creates an empty `LiteMapStr`.
    pub static fn init(): LiteMapStr {
        let arr: [LITEMAP_CAP]StrEntry = undefined;
        return LiteMapStr{ entries: arr, count: 0 };
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns `true` if the map contains no entries.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns `true` if the map has reached its fixed capacity (`LITEMAP_CAP`).
    pub fn isFull(): bool {
        return _.count >= LITEMAP_CAP;
    }

    /// Removes all entries from the map.
    pub fn clear(*_) {
        _.count = 0;
    }

    /// Binary searches for `key`. If found, `index` is its position; otherwise `index` is the sorted insertion point.
    pub fn binarySearch(key: string): SearchResult {
        let lo: usize = 0;
        let hi: usize = _.count;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const c = cmpStr(_.entries[mid].key, key);
            if (c == 0) {
                return SearchResult{ found: true, index: mid };
            }
            if (c < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return SearchResult{ found: false, index: lo };
    }

    /// Returns the value associated with `key`, or `null` if absent.
    pub fn get(key: string): string? {
        const sr = _.binarySearch(key);
        if (sr.found) {
            return _.entries[sr.index].value;
        }
        return null;
    }

    /// Returns `true` if `key` is present in the map.
    pub fn containsKey(key: string): bool {
        return _.binarySearch(key).found;
    }

    /// Inserts or replaces `(key, value)` maintaining strict ascending lexicographical order.
    /// Returns `ok: false` if the map is already at capacity (64) and `key` is new.
    pub fn insert(*_, key: string, value: string): StrInsertResult {
        const sr = _.binarySearch(key);
        if (sr.found) {
            const old = _.entries[sr.index].value;
            _.entries[sr.index].value = value;
            return StrInsertResult{ ok: true, replaced: true, prev: old };
        }
        if (_.count >= LITEMAP_CAP) {
            return StrInsertResult{ ok: false, replaced: false, prev: "" };
        }
        let j = _.count;
        while (j > sr.index) {
            _.entries[j] = _.entries[j - 1];
            j -= 1;
        }
        _.entries[sr.index] = StrEntry{ key: key, value: value };
        _.count += 1;
        return StrInsertResult{ ok: true, replaced: false, prev: "" };
    }

    /// Removes `key` if present, shifting subsequent entries left to preserve sort order, and returns its old value.
    pub fn remove(*_, key: string): string? {
        const sr = _.binarySearch(key);
        if (!sr.found) {
            return null;
        }
        const removed = _.entries[sr.index].value;
        let j = sr.index;
        while (j + 1 < _.count) {
            _.entries[j] = _.entries[j + 1];
            j += 1;
        }
        _.count -= 1;
        return removed;
    }

    /// Returns the entry at sorted index `idx`, or `null` if out of bounds.
    pub fn entryAt(idx: usize): StrEntry? {
        if (idx >= _.count) {
            return null;
        }
        return _.entries[idx];
    }

    /// Returns the lowest-rank entry, or `null` if empty.
    pub fn first(): StrEntry? {
        return _.entryAt(0);
    }

    /// Returns the highest-rank entry, or `null` if empty.
    pub fn last(): StrEntry? {
        if (_.count == 0) {
            return null;
        }
        return _.entries[_.count - 1];
    }

    /// Appends `(key, value)` to the end if `key` sorts strictly greater than the current last key.
    /// Returns `null` on success, or the rejected `StrEntry` if out of order or full.
    pub fn tryAppend(*_, key: string, value: string): StrEntry? {
        if (_.count >= LITEMAP_CAP) {
            return StrEntry{ key: key, value: value };
        }
        if (_.count > 0) {
            if (cmpStr(_.entries[_.count - 1].key, key) >= 0) {
                return StrEntry{ key: key, value: value };
            }
        }
        _.entries[_.count] = StrEntry{ key: key, value: value };
        _.count += 1;
        return null;
    }

    /// Retains only entries satisfying `predicate(key, value)`.
    pub fn retain(*_, predicate: fn (key: string, value: string): bool) {
        let w: usize = 0;
        let r: usize = 0;
        while (r < _.count) {
            const e = _.entries[r];
            if (predicate(e.key, e.value)) {
                _.entries[w] = e;
                w += 1;
            }
            r += 1;
        }
        _.count = w;
    }
}

/// Fixed-capacity (64) sorted flat-array map from `u64` to `i64` with O(log N) binary search.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LiteMapU64 {
    /// Contiguous sorted array of u64->i64 entries.
    pub entries: [LITEMAP_CAP]U64Entry,
    /// Number of active entries.
    pub count: usize,

    /// Creates an empty `LiteMapU64`.
    pub static fn init(): LiteMapU64 {
        let arr: [LITEMAP_CAP]U64Entry = undefined;
        return LiteMapU64{ entries: arr, count: 0 };
    }

    /// Returns the number of entries in the map.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns `true` if the map contains no entries.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Returns `true` if the map has reached its fixed capacity (`LITEMAP_CAP`).
    pub fn isFull(): bool {
        return _.count >= LITEMAP_CAP;
    }

    /// Removes all entries from the map.
    pub fn clear(*_) {
        _.count = 0;
    }

    /// Binary searches for `key`.
    pub fn binarySearch(key: u64): SearchResult {
        let lo: usize = 0;
        let hi: usize = _.count;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const cur = _.entries[mid].key;
            if (cur == key) {
                return SearchResult{ found: true, index: mid };
            }
            if (cur < key) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return SearchResult{ found: false, index: lo };
    }

    /// Returns the value associated with `key`, or `null` if absent.
    pub fn get(key: u64): i64? {
        const sr = _.binarySearch(key);
        if (sr.found) {
            return _.entries[sr.index].value;
        }
        return null;
    }

    /// Returns `true` if `key` is present in the map.
    pub fn containsKey(key: u64): bool {
        return _.binarySearch(key).found;
    }

    /// Inserts or replaces `(key, value)` maintaining strict ascending numeric key order.
    pub fn insert(*_, key: u64, value: i64): U64InsertResult {
        const sr = _.binarySearch(key);
        if (sr.found) {
            const old = _.entries[sr.index].value;
            _.entries[sr.index].value = value;
            return U64InsertResult{ ok: true, replaced: true, prev: old };
        }
        if (_.count >= LITEMAP_CAP) {
            return U64InsertResult{ ok: false, replaced: false, prev: 0 };
        }
        let j = _.count;
        while (j > sr.index) {
            _.entries[j] = _.entries[j - 1];
            j -= 1;
        }
        _.entries[sr.index] = U64Entry{ key: key, value: value };
        _.count += 1;
        return U64InsertResult{ ok: true, replaced: false, prev: 0 };
    }

    /// Removes `key` if present and returns its previous value.
    pub fn remove(*_, key: u64): i64? {
        const sr = _.binarySearch(key);
        if (!sr.found) {
            return null;
        }
        const removed = _.entries[sr.index].value;
        let j = sr.index;
        while (j + 1 < _.count) {
            _.entries[j] = _.entries[j + 1];
            j += 1;
        }
        _.count -= 1;
        return removed;
    }

    /// Returns the entry at sorted index `idx`, or `null` if out of bounds.
    pub fn entryAt(idx: usize): U64Entry? {
        if (idx >= _.count) {
            return null;
        }
        return _.entries[idx];
    }

    /// Returns the lowest-rank entry, or `null` if empty.
    pub fn first(): U64Entry? {
        return _.entryAt(0);
    }

    /// Returns the highest-rank entry, or `null` if empty.
    pub fn last(): U64Entry? {
        if (_.count == 0) {
            return null;
        }
        return _.entries[_.count - 1];
    }

    /// Appends `(key, value)` if `key` sorts strictly greater than the current last key.
    pub fn tryAppend(*_, key: u64, value: i64): U64Entry? {
        if (_.count >= LITEMAP_CAP) {
            return U64Entry{ key: key, value: value };
        }
        if (_.count > 0) {
            if (_.entries[_.count - 1].key >= key) {
                return U64Entry{ key: key, value: value };
            }
        }
        _.entries[_.count] = U64Entry{ key: key, value: value };
        _.count += 1;
        return null;
    }

    /// Retains only entries satisfying `predicate(key, value)`.
    pub fn retain(*_, predicate: fn (key: u64, value: i64): bool) {
        let w: usize = 0;
        let r: usize = 0;
        while (r < _.count) {
            const e = _.entries[r];
            if (predicate(e.key, e.value)) {
                _.entries[w] = e;
                w += 1;
            }
            r += 1;
        }
        _.count = w;
    }
}

// ============================================================================
// 2. Generic Iterators for LiteMap (keys(), values(), iter())
// ============================================================================

/// Double-ended iterator over keys in a `LiteMap`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LiteMapKeysIter<K, V> {
    /// Underlying key-value slice iterator.
    pub inner: SliceStoreIter<K, V>,

    /// Constructs a key iterator from a slice of key-value pairs.
    pub static fn init(data: []const KeyValuePair<K, V>): LiteMapKeysIter<K, V> {
        return LiteMapKeysIter<K, V>{ inner: SliceStoreIter<K, V>.init(data) };
    }

    /// Returns the next key from the front, or `null` when exhausted.
    pub fn next(*_): K? {
        const pair = _.inner.next();
        if (pair == null) {
            return null;
        }
        return (pair ?? unreachable).key;
    }

    /// Returns the next key from the back, or `null` when exhausted.
    pub fn nextBack(*_): K? {
        const pair = _.inner.nextBack();
        if (pair == null) {
            return null;
        }
        return (pair ?? unreachable).key;
    }

    /// Returns the number of remaining keys.
    pub fn remaining(): usize {
        return _.inner.remaining();
    }
}

/// Double-ended iterator over values in a `LiteMap`, ordered by their keys.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LiteMapValuesIter<K, V> {
    /// Underlying key-value slice iterator.
    pub inner: SliceStoreIter<K, V>,

    /// Constructs a value iterator from a slice of key-value pairs.
    pub static fn init(data: []const KeyValuePair<K, V>): LiteMapValuesIter<K, V> {
        return LiteMapValuesIter<K, V>{ inner: SliceStoreIter<K, V>.init(data) };
    }

    /// Returns the next value from the front, or `null` when exhausted.
    pub fn next(*_): V? {
        const pair = _.inner.next();
        if (pair == null) {
            return null;
        }
        return (pair ?? unreachable).value;
    }

    /// Returns the next value from the back, or `null` when exhausted.
    pub fn nextBack(*_): V? {
        const pair = _.inner.nextBack();
        if (pair == null) {
            return null;
        }
        return (pair ?? unreachable).value;
    }

    /// Returns the number of remaining values.
    pub fn remaining(): usize {
        return _.inner.remaining();
    }
}

// ============================================================================
// 3. Indexed Get-Or-Insert & Entry API (mirrors Entry, OccupiedEntry, VacantEntry)
// ============================================================================

/// Result of `LiteMap::tryGetOrInsert` containing the entry's index and value.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct IndexedValue<V> {
    /// Sorted index of the key-value pair in the backing store.
    pub index: usize,
    /// Value stored at `index`.
    pub value: V,
}

/// Discriminant tag for `Entry`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EntryKind {
    /// Entry already exists in the map.
    Occupied,
    /// Entry is absent and may be inserted at `index`.
    Vacant,
}

/// A view into an occupied entry in a `LiteMap` (mirrors `litemap::OccupiedEntry`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OccupiedEntry<K, V> {
    /// Index of the occupied entry in the backing `LiteMap`.
    pub index: usize,
    /// Key of the occupied entry.
    pub entry_key: K,
    /// Current value of the occupied entry.
    pub entry_value: V,

    /// Gets the key in the occupied entry.
    pub fn key(): K {
        return _.entry_key;
    }

    /// Gets the value in the occupied entry.
    pub fn get(): V {
        return _.entry_value;
    }

    /// Sets the value of the entry inside `map` and returns the old value.
    pub fn insert(map: *LiteMap<K, V>, value: V): V {
        const old = map.values.setValue(_.index, value) ?? _.entry_value;
        return old;
    }

    /// Removes the entry from `map` and returns its value.
    pub fn remove(map: *LiteMap<K, V>): V {
        const removed = map.values.remove(_.index);
        if (removed != null) {
            return (removed ?? unreachable).value;
        }
        return _.entry_value;
    }
}

/// A view into a vacant entry in a `LiteMap` (mirrors `litemap::VacantEntry`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct VacantEntry<K, V> {
    /// Sorted insertion index where the key would be placed.
    pub index: usize,
    /// Key that will be inserted when `insert` is called.
    pub entry_key: K,

    /// Gets the key that would be used when inserting through this `VacantEntry`.
    pub fn key(): K {
        return _.entry_key;
    }

    /// Inserts `value` with this entry's key into `map` and returns `value`.
    pub fn insert(map: *LiteMap<K, V>, value: V): V {
        let _ok = map.values.insert(_.index, _.entry_key, value);
        return value;
    }
}

/// An entry in a `LiteMap`, which may be either occupied or vacant (mirrors `litemap::Entry`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Entry<K, V> {
    /// Whether this entry is `Occupied` or `Vacant`.
    pub kind: EntryKind,
    /// Sorted index in the map.
    pub index: usize,
    /// Entry key.
    pub entry_key: K,
    /// Present value if `kind == EntryKind.Occupied`.
    pub entry_value: V?,

    /// Returns `true` if this entry is occupied.
    pub fn isOccupied(): bool {
        return _.kind == EntryKind.Occupied;
    }

    /// Returns `true` if this entry is vacant.
    pub fn isVacant(): bool {
        return _.kind == EntryKind.Vacant;
    }

    /// Converts into an `OccupiedEntry` if occupied, otherwise `null`.
    pub fn asOccupied(): OccupiedEntry<K, V>? {
        if (_.kind != EntryKind.Occupied) {
            return null;
        }
        return OccupiedEntry<K, V>{
            index: _.index,
            entry_key: _.entry_key,
            entry_value: _.entry_value ?? unreachable,
        };
    }

    /// Converts into a `VacantEntry` if vacant, otherwise `null`.
    pub fn asVacant(): VacantEntry<K, V>? {
        if (_.kind != EntryKind.Vacant) {
            return null;
        }
        return VacantEntry<K, V>{
            index: _.index,
            entry_key: _.entry_key,
        };
    }

    /// Ensures a value is in the entry by inserting `default_val` if vacant,
    /// returning the final value stored in `map`.
    pub fn orInsert(map: *LiteMap<K, V>, default_val: V): V {
        if (_.kind == EntryKind.Occupied) {
            const pair = map.values.get(_.index);
            if (pair != null) {
                return (pair ?? unreachable).value;
            }
            return default_val;
        }
        let _ok = map.values.insert(_.index, _.entry_key, default_val);
        return default_val;
    }

    /// Ensures a value is in the entry by invoking `default_fn()` if vacant,
    /// returning the final value stored in `map`.
    pub fn orInsertWith(map: *LiteMap<K, V>, default_fn: fn (): V): V {
        if (_.kind == EntryKind.Occupied) {
            const pair = map.values.get(_.index);
            if (pair != null) {
                return (pair ?? unreachable).value;
            }
        }
        const computed = default_fn();
        let _ok = map.values.insert(_.index, _.entry_key, computed);
        return computed;
    }

    /// Provides in-place modification of an occupied entry before any potential insert.
    pub fn andModify(map: *LiteMap<K, V>, f: fn (v: V): V): Entry<K, V> {
        if (_.kind == EntryKind.Occupied) {
            const pair = map.values.get(_.index);
            if (pair != null) {
                const updated = f((pair ?? unreachable).value);
                let _prev = map.values.setValue(_.index, updated);
                return Entry<K, V>{
                    kind: EntryKind.Occupied,
                    index: _.index,
                    entry_key: _.entry_key,
                    entry_value: updated,
                };
            }
        }
        return Entry<K, V>{
            kind: _.kind,
            index: _.index,
            entry_key: _.entry_key,
            entry_value: _.entry_value,
        };
    }
}

// ============================================================================
// 4. Generic LiteMap<K, V> & LiteMapSlice<K, V> (migrating macro_rules! litemap_impl!)
// ============================================================================

/// A read-only borrowed-slice `LiteMap` (mirrors `LiteMap<K, V, &'a [(K, V)]>`).
///
/// Supports O(log n) binary search, indexed access, sub-range slicing, and double-ended iteration.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LiteMapSlice<K, V> {
    /// Underlying sorted, duplicate-free slice store.
    pub values: SliceStore<K, V>,

    /// Constructs a new empty `LiteMapSlice`.
    pub static fn empty(): LiteMapSlice<K, V> {
        return LiteMapSlice<K, V>{ values: SliceStore<K, V>.empty() };
    }

    /// Constructs a `LiteMapSlice` from a pre-sorted, duplicate-free slice.
    pub static fn fromSortedStoreUnchecked(slice: []const KeyValuePair<K, V>): LiteMapSlice<K, V> {
        return LiteMapSlice<K, V>{ values: SliceStore<K, V>.fromSlice(slice) };
    }

    /// Returns the number of elements in the map.
    pub fn len(): usize {
        return _.values.len();
    }

    /// Returns `true` if the map is empty.
    pub fn isEmpty(): bool {
        return _.values.isEmpty();
    }

    /// Gets the key-value pair at `index`, or `null` if out of bounds.
    pub fn getIndexed(index: usize): KeyValuePair<K, V>? {
        return _.values.get(index);
    }

    /// Gets the lowest-rank key-value pair, or `null` if empty.
    pub fn first(): KeyValuePair<K, V>? {
        return _.values.get(0);
    }

    /// Gets the highest-rank key-value pair, or `null` if empty.
    pub fn last(): KeyValuePair<K, V>? {
        return _.values.last();
    }

    /// Binary searches the map with comparator `predicate` and returns the matched value.
    pub fn getBy(predicate: fn (key: K): Ordering): V? {
        const res = _.values.binarySearchBy(predicate);
        if (!res.found) {
            return null;
        }
        const pair = _.values.get(res.index);
        if (pair == null) {
            return null;
        }
        return (pair ?? unreachable).value;
    }

    /// Creates a new `LiteMapSlice` covering `range`, or `null` if out of bounds.
    pub fn getIndexedRange(range: StoreRange): LiteMapSlice<K, V>? {
        const sub = _.values.getRange(range);
        if (sub == null) {
            return null;
        }
        return LiteMapSlice<K, V>.fromSortedStoreUnchecked(sub ?? unreachable);
    }

    /// Borrows the backing sorted slice directly.
    pub fn asSlice(): []const KeyValuePair<K, V> {
        return _.values.slice;
    }

    /// Returns a double-ended iterator over `(key, value)` pairs.
    pub fn iter(): SliceStoreIter<K, V> {
        return _.values.iter();
    }

    /// Returns a double-ended iterator over keys.
    pub fn keys(): LiteMapKeysIter<K, V> {
        return LiteMapKeysIter<K, V>.init(_.values.slice);
    }

    /// Returns a double-ended iterator over values ordered by their keys.
    pub fn valuesIter(): LiteMapValuesIter<K, V> {
        return LiteMapValuesIter<K, V>.init(_.values.slice);
    }
}

/// A simple "flat" key-value map based on a sorted vector (`VecStore<K, V>`).
///
/// Migrated 1:1 from Rust `macro_rules! litemap_impl!` with `@cfg(CFG_ALLOC)`.
/// The API mirrors `std::collections::BTreeMap` while minimizing binary size and memory overhead
/// for small collections (< 20 items).
@cfg(CFG_ALLOC)
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct LiteMap<K, V> {
    /// Sorted, duplicate-free backing store.
    pub values: VecStore<K, V>,

    /// Construct a new empty `LiteMap` backed by `VecStore` (mirrors `LiteMap::new_vec`).
    pub static fn newVec(): LiteMap<K, V> {
        return LiteMap<K, V>{ values: VecStore<K, V>.init() };
    }

    /// Construct a new empty `LiteMap` (mirrors `LiteMap::new`).
    pub static fn init(): LiteMap<K, V> {
        return LiteMap<K, V>{ values: VecStore<K, V>.init() };
    }

    /// Construct a new `LiteMap` with a capacity hint (mirrors `LiteMap::with_capacity`).
    pub static fn withCapacity(cap_hint: usize): LiteMap<K, V> {
        return LiteMap<K, V>{ values: VecStore<K, V>.withCapacity(cap_hint) };
    }

    /// Construct a new `LiteMap` from an already-sorted, duplicate-free `VecStore`
    /// (mirrors `LiteMap::from_sorted_store_unchecked`).
    pub static fn fromSortedStoreUnchecked(store: VecStore<K, V>): LiteMap<K, V> {
        return LiteMap<K, V>{ values: store };
    }

    /// Converts this `LiteMap` into its underlying sorted `VecStore` (mirrors `LiteMap::into_tuple_vec`).
    pub fn intoTupleVec(): VecStore<K, V> {
        return _.values;
    }

    /// Returns the number of elements in the `LiteMap`.
    pub fn len(): usize {
        return _.values.len();
    }

    /// Returns `true` if the `LiteMap` contains no elements.
    pub fn isEmpty(): bool {
        return _.values.isEmpty();
    }

    /// Gets the key-value pair at `index`, or `null` if out of bounds.
    pub fn getIndexed(index: usize): KeyValuePair<K, V>? {
        return _.values.get(index);
    }

    /// Gets the lowest-rank key-value pair, or `null` if empty.
    pub fn first(): KeyValuePair<K, V>? {
        return _.values.get(0);
    }

    /// Gets the highest-rank key-value pair, or `null` if empty.
    pub fn last(): KeyValuePair<K, V>? {
        return _.values.last();
    }

    /// Removes all elements from the `LiteMap`.
    pub fn clear(*_) {
        _.values.clear();
    }

    /// Reserves capacity for `additional` more elements.
    pub fn reserve(*_, additional: usize) {
        _.values.reserve(additional);
    }

    /// Binary searches the map with `predicate` to find a key, returning its value.
    pub fn getBy(predicate: fn (key: K): Ordering): V? {
        const res = _.values.binarySearchBy(predicate);
        if (!res.found) {
            return null;
        }
        const pair = _.values.get(res.index);
        if (pair == null) {
            return null;
        }
        return (pair ?? unreachable).value;
    }

    /// Obtains the index for `key` using `cmp_fn`, or the sorted insertion index if absent.
    pub fn findIndexWith(key: K, cmp_fn: fn (a: K, b: K): Ordering): BinarySearchResult {
        let lo: usize = 0;
        let hi: usize = _.values.count;
        while (lo < hi) {
            const mid = lo + ((hi - lo) >> 1);
            const ord = cmp_fn(_.values.data[mid].key, key);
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

    /// Gets the value associated with `key` using `cmp_fn`, or `null` if absent.
    pub fn getWith(key: K, cmp_fn: fn (a: K, b: K): Ordering): V? {
        const res = _.findIndexWith(key, cmp_fn);
        if (!res.found) {
            return null;
        }
        return _.values.data[res.index].value;
    }

    /// Returns `true` if `key` exists in the map according to `cmp_fn`.
    pub fn containsKeyWith(key: K, cmp_fn: fn (a: K, b: K): Ordering): bool {
        return _.findIndexWith(key, cmp_fn).found;
    }

    /// Creates a borrowed `LiteMapSlice` covering `range`, or `null` if out of bounds.
    pub fn getIndexedRange(range: StoreRange): LiteMapSlice<K, V>? {
        const sub = _.values.getRange(range);
        if (sub == null) {
            return null;
        }
        return LiteMapSlice<K, V>.fromSortedStoreUnchecked(sub ?? unreachable);
    }

    /// Borrows this `LiteMap` as a `LiteMapSlice`.
    pub fn asSliced(): LiteMapSlice<K, V> {
        return LiteMapSlice<K, V>.fromSortedStoreUnchecked(_.values.asSlice());
    }

    /// Borrows the backing sorted slice of key-value pairs.
    pub fn asSlice(): []const KeyValuePair<K, V> {
        return _.values.asSlice();
    }

    /// Appends `(key, value)` to the end if `key` sorts strictly greater than the current last key.
    /// Returns `null` on success, or the rejected `KeyValuePair<K, V>` if out of order or duplicate.
    pub fn tryAppendWith(*_, key: K, value: V, cmp_fn: fn (a: K, b: K): Ordering): KeyValuePair<K, V>? {
        if (_.values.count > 0) {
            const ord = cmp_fn(_.values.data[_.values.count - 1].key, key);
            if (ord != Ordering.Less) {
                return KeyValuePair<K, V>.init(key, value);
            }
        }
        if (!_.values.push(key, value)) {
            return KeyValuePair<K, V>.init(key, value);
        }
        return null;
    }

    /// Inserts `(key, value)`, returning the previous value if `key` was already present.
    pub fn insertWith(*_, key: K, value: V, cmp_fn: fn (a: K, b: K): Ordering): V? {
        const res = _.findIndexWith(key, cmp_fn);
        if (res.found) {
            const prev = _.values.data[res.index].value;
            _.values.data[res.index].value = value;
            return prev;
        }
        let _ok = _.values.insert(res.index, key, value);
        return null;
    }

    /// Internal helper mirroring `insert_save_key`: returns `(key, old_value)` on replacement.
    pub fn insertSaveKeyWith(*_, key: K, value: V, cmp_fn: fn (a: K, b: K): Ordering): KeyValuePair<K, V>? {
        const res = _.findIndexWith(key, cmp_fn);
        if (res.found) {
            const prev = _.values.data[res.index].value;
            _.values.data[res.index].value = value;
            return KeyValuePair<K, V>.init(key, prev);
        }
        let _ok = _.values.insert(res.index, key, value);
        return null;
    }

    /// Attempts to insert a unique entry. If `key` already exists, makes no change and returns `(key, value)`.
    pub fn tryInsertWith(*_, key: K, value: V, cmp_fn: fn (a: K, b: K): Ordering): KeyValuePair<K, V>? {
        const res = _.findIndexWith(key, cmp_fn);
        if (res.found) {
            return KeyValuePair<K, V>.init(key, value);
        }
        if (!_.values.insert(res.index, key, value)) {
            return KeyValuePair<K, V>.init(key, value);
        }
        return null;
    }

    /// Gets the existing entry for `key`, or computes and inserts one via `value_fn(key)`.
    /// Returns the index and stored value.
    pub fn tryGetOrInsertWith(
        *_,
        key: K,
        cmp_fn: fn (a: K, b: K): Ordering,
        value_fn: fn (k: K): V?,
    ): IndexedValue<V>? {
        const res = _.findIndexWith(key, cmp_fn);
        if (res.found) {
            return IndexedValue<V>{
                index: res.index,
                value: _.values.data[res.index].value,
            };
        }
        const computed = value_fn(key);
        if (computed == null) {
            return null;
        }
        const val = computed ?? unreachable;
        if (!_.values.insert(res.index, key, val)) {
            return null;
        }
        return IndexedValue<V>{
            index: res.index,
            value: val,
        };
    }

    /// Removes `key` if present, returning its previous value.
    pub fn removeWith(*_, key: K, cmp_fn: fn (a: K, b: K): Ordering): V? {
        const res = _.findIndexWith(key, cmp_fn);
        if (!res.found) {
            return null;
        }
        const removed = _.values.remove(res.index);
        if (removed == null) {
            return null;
        }
        return (removed ?? unreachable).value;
    }

    /// Retains only elements satisfying `predicate(key, value)`.
    pub fn retain(*_, predicate: fn (key: K, value: V): bool) {
        _.values.retain(predicate);
    }

    /// Extends this map with all elements from `other`, replacing duplicate keys and returning
    /// any displaced `(key, old_value)` entries as a new `LiteMap` (or `null` if no overlap).
    ///
    /// Optimized to O(m) append/prepend when the key ranges of `self` and `other` do not overlap.
    pub fn extendFromLitemapWith(*_, other: LiteMap<K, V>, cmp_fn: fn (a: K, b: K): Ordering): LiteMap<K, V>? {
        if (_.isEmpty()) {
            _.values = other.values;
            return null;
        }
        if (other.isEmpty()) {
            return null;
        }
        const self_last = _.values.data[_.values.count - 1].key;
        const other_first = other.values.data[0].key;
        if (cmp_fn(self_last, other_first) == Ordering.Less) {
            _.values.extendEnd(other.values);
            return null;
        }
        const self_first = _.values.data[0].key;
        const other_last = other.values.data[other.values.count - 1].key;
        if (cmp_fn(self_first, other_last) == Ordering.Greater) {
            _.values.extendStart(other.values);
            return null;
        }
        let leftovers = LiteMap<K, V>.init();
        let i: usize = 0;
        while (i < other.values.count) {
            const pair = other.values.data[i];
            const displaced = _.insertSaveKeyWith(pair.key, pair.value, cmp_fn);
            if (displaced != null) {
                const dp = displaced ?? unreachable;
                let _ok = leftovers.values.push(dp.key, dp.value);
            }
            i += 1;
        }
        if (leftovers.isEmpty()) {
            return null;
        }
        return leftovers;
    }

    /// Extends this map with an arbitrary slice of `(key, value)` pairs, sorting and deduplicating
    /// (retaining the last occurrence of duplicate keys).
    pub fn extendWith(
        *_,
        items: []const KeyValuePair<K, V>,
        cmp_fn: fn (a: K, b: K): Ordering,
        eq_fn: fn (a: K, b: K): bool,
    ) {
        _.values.extendWithCmp(items, cmp_fn, eq_fn);
    }

    /// Looks up the `Entry` for `key` for in-place manipulation.
    pub fn entryWith(key: K, cmp_fn: fn (a: K, b: K): Ordering): Entry<K, V> {
        const res = _.findIndexWith(key, cmp_fn);
        if (res.found) {
            return Entry<K, V>{
                kind: EntryKind.Occupied,
                index: res.index,
                entry_key: key,
                entry_value: _.values.data[res.index].value,
            };
        }
        return Entry<K, V>{
            kind: EntryKind.Vacant,
            index: res.index,
            entry_key: key,
            entry_value: null,
        };
    }

    /// Returns a double-ended iterator over `(key, value)` pairs.
    pub fn iter(): SliceStoreIter<K, V> {
        return _.values.iter();
    }

    /// Returns a double-ended iterator over keys.
    pub fn keys(): LiteMapKeysIter<K, V> {
        return LiteMapKeysIter<K, V>.init(_.values.asSlice());
    }

    /// Returns a double-ended iterator over values ordered by their keys.
    pub fn valuesIter(): LiteMapValuesIter<K, V> {
        return LiteMapValuesIter<K, V>.init(_.values.asSlice());
    }

    /// Builds a sorted `LiteMap` from an unsorted slice of `(key, value)` pairs.
    pub static fn fromSliceWith(
        items: []const KeyValuePair<K, V>,
        cmp_fn: fn (a: K, b: K): Ordering,
        eq_fn: fn (a: K, b: K): bool,
    ): LiteMap<K, V> {
        let map = LiteMap<K, V>.init();
        map.extendWith(items, cmp_fn, eq_fn);
        return map;
    }
}

// ============================================================================
// 5. Const Slice Lookup Specializations
//    (Migrating `const_cmp_bytes` & `macro_rules! impl_const_get_with_index_for_integer!`)
// ============================================================================

/// Const byte-slice lexicographical comparison (mirrors `const_cmp_bytes`).
pub fn constCmpBytes(a: []const u8, b: []const u8): Ordering {
    const max_len = if (a.len < b.len) { a.len } else { b.len };
    const default_ord = if (a.len == b.len) {
        Ordering.Equal
    } else if (a.len < b.len) {
        Ordering.Less
    } else {
        Ordering.Greater
    };
    let i: usize = 0;
    while (i < max_len) {
        if (a[i] == b[i]) {
            i += 1;
            continue;
        }
        if (a[i] < b[i]) {
            return Ordering.Less;
        }
        return Ordering.Greater;
    }
    return default_ord;
}

/// Const version of `LiteMap::len()` for a slice store.
pub fn constLen<K, V>(slice: []const KeyValuePair<K, V>): usize {
    return slice.len;
}

/// Const version of `LiteMap::is_empty()` for a slice store.
pub fn constIsEmpty<K, V>(slice: []const KeyValuePair<K, V>): bool {
    return slice.len == 0;
}

/// Const version of `LiteMap::get_indexed()` for a slice store (returns `null` if out of bounds).
pub fn constGetIndexed<K, V>(slice: []const KeyValuePair<K, V>, index: usize): KeyValuePair<K, V>? {
    if (index >= slice.len) {
        return null;
    }
    return slice[index];
}

/// Const binary search for a `string` key in a sorted slice store, returning `(index, value)`.
pub fn constGetWithIndexStr<V>(slice: []const KeyValuePair<string, V>, key: string): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        const ord = constCmpBytes(key, x.key);
        if (ord == Ordering.Equal) {
            return IndexedValue<V>{ index: mid, value: x.value };
        }
        if (ord == Ordering.Greater) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `[]const u8` key in a sorted slice store, returning `(index, value)`.
pub fn constGetWithIndexBytes<V>(slice: []const KeyValuePair<[]const u8, V>, key: []const u8): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        const ord = constCmpBytes(key, x.key);
        if (ord == Ordering.Equal) {
            return IndexedValue<V>{ index: mid, value: x.value };
        }
        if (ord == Ordering.Greater) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `u8` key (migrated from `impl_const_get_with_index_for_integer!(u8)`).
pub fn constGetWithIndexU8<V>(slice: []const KeyValuePair<u8, V>, key: u8): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `u16` key (migrated from `impl_const_get_with_index_for_integer!(u16)`).
pub fn constGetWithIndexU16<V>(slice: []const KeyValuePair<u16, V>, key: u16): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `u32` key (migrated from `impl_const_get_with_index_for_integer!(u32)`).
pub fn constGetWithIndexU32<V>(slice: []const KeyValuePair<u32, V>, key: u32): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `u64` key (migrated from `impl_const_get_with_index_for_integer!(u64)`).
pub fn constGetWithIndexU64<V>(slice: []const KeyValuePair<u64, V>, key: u64): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `u128` key (migrated from `impl_const_get_with_index_for_integer!(u128)`).
pub fn constGetWithIndexU128<V>(slice: []const KeyValuePair<u128, V>, key: u128): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for a `usize` key (migrated from `impl_const_get_with_index_for_integer!(usize)`).
pub fn constGetWithIndexUsize<V>(slice: []const KeyValuePair<usize, V>, key: usize): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for an `i8` key (migrated from `impl_const_get_with_index_for_integer!(i8)`).
pub fn constGetWithIndexI8<V>(slice: []const KeyValuePair<i8, V>, key: i8): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for an `i16` key (migrated from `impl_const_get_with_index_for_integer!(i16)`).
pub fn constGetWithIndexI16<V>(slice: []const KeyValuePair<i16, V>, key: i16): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for an `i32` key (migrated from `impl_const_get_with_index_for_integer!(i32)`).
pub fn constGetWithIndexI32<V>(slice: []const KeyValuePair<i32, V>, key: i32): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for an `i64` key (migrated from `impl_const_get_with_index_for_integer!(i64)`).
pub fn constGetWithIndexI64<V>(slice: []const KeyValuePair<i64, V>, key: i64): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for an `i128` key (migrated from `impl_const_get_with_index_for_integer!(i128)`).
pub fn constGetWithIndexI128<V>(slice: []const KeyValuePair<i128, V>, key: i128): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

/// Const binary search for an `isize` key (migrated from `impl_const_get_with_index_for_integer!(isize)`).
pub fn constGetWithIndexIsize<V>(slice: []const KeyValuePair<isize, V>, key: isize): IndexedValue<V>? {
    let i: usize = 0;
    let j: usize = slice.len;
    while (i < j) {
        const mid = (i + j) / 2;
        const x = slice[mid];
        if (key == x.key) {
            return IndexedValue<V>{ index: mid, value: x.value };
        } else if (key > x.key) {
            i = mid + 1;
        } else {
            j = mid;
        }
    }
    return null;
}

// ============================================================================
// 6. Standard Conversion / Default / Extend / Index Traits & Concrete Impls
// ============================================================================

/// Default construction trait (mirrors `core::default::Default`).
pub trait Default {
    /// Returns the default empty value for this type.
    static fn default(): Self;
}

/// Read-only key indexing trait (mirrors `core::ops::Index<K>`).
pub trait IndexKey<K, V> {
    /// Returns the value for `key`, or `null` if absent.
    fn indexKey(key: K): V?;
}

/// Bulk extension trait (mirrors `core::iter::Extend<(K, V)>`).
pub trait ExtendPairs<K, V> {
    /// Extends the collection with a slice of `(key, value)` pairs.
    fn extendPairs(*_, items: []const KeyValuePair<K, V>);
}

/// Concrete `LiteMap<u32, u64>` alias used across `testing` and `serde`.
pub type LiteMapU32U64 = LiteMap<u32, u64>;
/// Concrete `LiteMap<u32, string>` alias used by `serde` and `databake`.
pub type LiteMapU32Str = LiteMap<u32, string>;
/// Concrete `LiteMap<string, string>` alias.
pub type LiteMapStrMap = LiteMap<string, string>;

fn eqKeyU32(a: u32, b: u32): bool {
    return a == b;
}

fn eqKeyStr(a: string, b: string): bool {
    return cmpString(a, b) == Ordering.Equal;
}

impl Default for LiteMapStr {
    pub static fn default(): LiteMapStr {
        return LiteMapStr.init();
    }
}

impl Default for LiteMapU64 {
    pub static fn default(): LiteMapU64 {
        return LiteMapU64.init();
    }
}

@cfg(CFG_ALLOC)
impl Default for LiteMapU32U64 {
    pub static fn default(): LiteMapU32U64 {
        return LiteMapU32U64.init();
    }
}

@cfg(CFG_ALLOC)
impl IndexKey<u32, u64> for LiteMapU32U64 {
    pub fn indexKey(key: u32): u64? {
        return _.getWith(key, cmpU32);
    }
}

@cfg(CFG_ALLOC)
impl ExtendPairs<u32, u64> for LiteMapU32U64 {
    pub fn extendPairs(*_, items: []const KeyValuePair<u32, u64>) {
        _.extendWith(items, cmpU32, eqKeyU32);
    }
}

@cfg(CFG_ALLOC)
impl Default for LiteMapStrMap {
    pub static fn default(): LiteMapStrMap {
        return LiteMapStrMap.init();
    }
}

@cfg(CFG_ALLOC)
impl IndexKey<string, string> for LiteMapStrMap {
    pub fn indexKey(key: string): string? {
        return _.getWith(key, cmpString);
    }
}

@cfg(CFG_ALLOC)
impl ExtendPairs<string, string> for LiteMapStrMap {
    pub fn extendPairs(*_, items: []const KeyValuePair<string, string>) {
        _.extendWith(items, cmpString, eqKeyStr);
    }
}
