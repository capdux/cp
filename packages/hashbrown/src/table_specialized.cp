// Source: crates.io/hashbrown (https://github.com/rust-lang/hashbrown)
// Specialized `HashTable` collections (`HashTableU64`, `HashTableStr`,
// `HashTablePairU64`) and bucket cursor views (`TableCursor<T>`) migrated from
// hashbrown 0.14.5 (`src/table.rs` and `src/raw/mod.rs`).

import { Global } from "./macros.cp";
import { AllocationInfo } from "./raw_layout.cp";
import { ReserveOutcome, TableMetrics } from "./raw_inner.cp";
import { Bucket, RawTable } from "./raw_table.cp";
import { DefaultHashBuilder, makeHashU64, makeHashStr } from "./hasher.cp";
import {
    HashTable,
    TableEntry,
    TableOccupiedEntry,
    TableIter,
    TableDrain,
    TableIntoIter,
    TableExtractIf,
} from "./table.cp";

/// Compile-time feature flag: enables specialized `HashTable` wrappers.
pub const FEATURE_HASH_TABLE_EXT: bool = true;

/// Internal default hash function for `u64` elements in `HashTableU64`.
fn defaultHashU64Item(item: u64): u64 {
    return makeHashU64(DefaultHashBuilder.default(), item);
}

/// Internal default hash function for `string` elements in `HashTableStr`.
fn defaultHashStrItem(item: string): u64 {
    return makeHashStr(DefaultHashBuilder.default(), item);
}

// ============================================================================
// TableCursor<T> — Bucket-Indexed Cursor over RawTable<T>
// ============================================================================

/// A cursor over occupied buckets of a `RawTable<T>`, supporting forward
/// traversal, peeking, seeking, and bucket-index inspection.
@cfg(FEATURE_HASH_TABLE_EXT)
pub struct TableCursor<T> {
    /// Snapshot of occupied buckets.
    pub buckets: Vec<Bucket<T> >,
    /// Current cursor position.
    pub pos: usize,

    /// Creates a `TableCursor<T>` positioned at the first occupied bucket of `raw`.
    pub static fn fromRaw(raw: RawTable<T>): TableCursor<T> {
        let out: Vec<Bucket<T> > = [];
        let it = raw.iter();
        while (true) {
            if (b := it.nextBucket()) {
                out.push(b);
            } else {
                break;
            }
        }
        return TableCursor<T> { buckets: out, pos: 0 };
    }

    /// Creates a `TableCursor<T>` positioned at the first occupied bucket of `table`.
    pub static fn fromTable(table: HashTable<T>): TableCursor<T> {
        return TableCursor<T>.fromRaw(table.raw);
    }

    /// Peeks at the current `Bucket<T>` without advancing the cursor.
    pub fn peek(): Bucket<T>? {
        if (_.pos >= _.buckets.len) {
            return null;
        }
        return _.buckets[_.pos];
    }

    /// Advances the cursor and returns the next `Bucket<T>`, or `null`.
    pub fn next(*_): Bucket<T>? {
        if (_.pos >= _.buckets.len) {
            return null;
        }
        let b = _.buckets[_.pos];
        _.pos = _.pos + 1;
        return b;
    }

    /// Resets the cursor back to position 0.
    pub fn reset(*_) {
        _.pos = 0;
    }

    /// Advances the cursor forward by `n` buckets (clamped to end).
    pub fn skip(*_, n: usize) {
        if (_.pos + n >= _.buckets.len) {
            _.pos = _.buckets.len;
        } else {
            _.pos = _.pos + n;
        }
    }

    /// Returns the remaining number of buckets.
    pub fn remaining(): usize {
        if (_.pos >= _.buckets.len) {
            return 0;
        }
        return _.buckets.len - _.pos;
    }

    /// Returns `true` if the cursor has reached the end.
    pub fn isAtEnd(): bool {
        return _.pos >= _.buckets.len;
    }

    /// Returns the total number of captured buckets.
    pub fn total(): usize {
        return _.buckets.len;
    }
}

// ============================================================================
// HashTablePairItem — (u64, i64) Pair for HashTablePairU64
// ============================================================================

/// Key-value pair stored inside `HashTablePairU64`, mirroring `IndexMap`-style
/// custom entries stored in `hashbrown::HashTable`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HashTablePairItem {
    /// Entry key.
    pub key: u64,
    /// Entry value.
    pub value: i64,
    /// Cached 64-bit hash of `key`.
    pub cached_hash: u64,

    /// Constructs a `HashTablePairItem`.
    pub static fn new(key: u64, value: i64, cached_hash: u64): HashTablePairItem {
        return HashTablePairItem {
            key: key,
            value: value,
            cached_hash: cached_hash,
        };
    }
}

fn hashPairItem(item: HashTablePairItem): u64 {
    return item.cached_hash;
}

// ============================================================================
// HashTableU64 — Ergonomic HashTable<u64>
// ============================================================================

/// Ergonomic `HashTable<u64>` providing direct hash-and-probe SwissTable operations
/// with built-in `DefaultHashBuilder` hashing.
@cfg(FEATURE_HASH_TABLE_EXT)
pub struct HashTableU64 {
    /// Backing generic `HashTable<u64>`.
    pub inner: HashTable<u64>,
    /// Hash builder used for computing element hashes.
    pub builder: DefaultHashBuilder,

    /// Creates a new empty `HashTableU64`.
    pub static fn new(): HashTableU64 {
        return HashTableU64 {
            inner: HashTable<u64>.new(),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Creates a new `HashTableU64` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashTableU64 {
        return HashTableU64 {
            inner: HashTable<u64>.withCapacity(cap),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Creates a new `HashTableU64` with explicit allocator `alloc`.
    pub static fn newIn(alloc: Global): HashTableU64 {
        return HashTableU64 {
            inner: HashTable<u64>.newIn(alloc),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Creates a `HashTableU64` populated from a slice of `u64` values (deduplicated).
    pub static fn fromSlice(values: []u64): HashTableU64 {
        let t = HashTableU64.withCapacity(values.len);
        let i: usize = 0;
        while (i < values.len) {
            let _ins = t.insert(values[i]);
            i = i + 1;
        }
        return t;
    }

    /// Returns the number of elements in the table.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns the allocator.
    pub fn allocator(): Global { return _.inner.allocator(); }
    /// Returns backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns allocation layout metadata.
    pub fn allocationInfo(): AllocationInfo { return _.inner.allocationInfo(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }

    /// Computes the 64-bit hash for `val`.
    pub fn hashValue(val: u64): u64 {
        return _.builder.hashU64(val);
    }

    /// Finds the bucket index of `val`, or `null` if absent.
    pub fn findIndex(val: u64): usize? {
        let h = _.hashValue(val);
        let candidates = _.inner.raw.table.collectHashCandidates(h);
        let i: usize = 0;
        while (i < candidates.len) {
            let idx = candidates[i];
            if (stored := _.inner.raw.getAt(idx)) {
                if (stored == val) {
                    return idx;
                }
            }
            i = i + 1;
        }
        return null;
    }

    /// Returns `true` if `val` is present in the table.
    pub fn contains(val: u64): bool {
        if (idx := _.findIndex(val)) {
            let _i = idx;
            return true;
        }
        return false;
    }

    /// Returns the stored `u64` equal to `val`, or `null`.
    pub fn find(val: u64): u64? {
        if (idx := _.findIndex(val)) {
            return _.inner.raw.getAt(idx);
        }
        return null;
    }

    /// Inserts `val` if not already present; returns `true` if newly inserted.
    pub fn insert(*_, val: u64): bool {
        if (_.contains(val)) {
            return false;
        }
        let h = _.hashValue(val);
        let _idx = _.inner.insertUnique(h, val, defaultHashU64Item);
        return true;
    }

    /// Inserts `val` without checking for duplicates, returning its bucket index.
    pub fn insertUnique(*_, val: u64): usize {
        let h = _.hashValue(val);
        return _.inner.insertUnique(h, val, defaultHashU64Item);
    }

    /// Removes `val` if present, returning it or `null`.
    pub fn remove(*_, val: u64): u64? {
        if (idx := _.findIndex(val)) {
            return _.inner.raw.removeAt(idx);
        }
        return null;
    }

    /// Clears all elements while retaining capacity.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity for at least `additional` more elements.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional, defaultHashU64Item); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome {
        return _.inner.tryReserve(additional, defaultHashU64Item);
    }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(defaultHashU64Item); }
    /// Shrinks capacity with lower bound `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap, defaultHashU64Item); }
    /// Retains only elements satisfying `f`.
    pub fn retain(*_, f: fn (item: u64) bool) { _.inner.retain(f); }

    /// Returns a `TableIter<u64>`.
    pub fn iter(): TableIter<u64> { return _.inner.iter(); }
    /// Returns a `TableCursor<u64>`.
    pub fn cursor(): TableCursor<u64> { return TableCursor<u64>.fromTable(_.inner); }
    /// Drains all elements.
    pub fn drain(*_): TableDrain<u64> { return _.inner.drain(); }
    /// Consumes all elements into a `TableIntoIter<u64>`.
    pub fn intoIter(*_): TableIntoIter<u64> { return _.inner.intoIter(); }
    /// Extracts elements matching `pred`.
    pub fn extractIf(*_, pred: fn (item: u64) bool): TableExtractIf<u64> { return _.inner.extractIf(pred); }
    /// Deep-clones this table.
    pub fn cloneTable(): HashTableU64 {
        return HashTableU64 {
            inner: _.inner.cloneTable(),
            builder: _.builder,
        };
    }
}

// ============================================================================
// HashTableStr — Ergonomic HashTable<string>
// ============================================================================

/// Ergonomic `HashTable<string>` providing direct SwissTable string-interning operations.
@cfg(FEATURE_HASH_TABLE_EXT)
pub struct HashTableStr {
    /// Backing generic `HashTable<string>`.
    pub inner: HashTable<string>,
    /// Hash builder used for computing string hashes.
    pub builder: DefaultHashBuilder,

    /// Creates a new empty `HashTableStr`.
    pub static fn new(): HashTableStr {
        return HashTableStr {
            inner: HashTable<string>.new(),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Creates a new `HashTableStr` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashTableStr {
        return HashTableStr {
            inner: HashTable<string>.withCapacity(cap),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Creates a `HashTableStr` populated from a slice of strings (deduplicated).
    pub static fn fromSlice(values: []string): HashTableStr {
        let t = HashTableStr.withCapacity(values.len);
        let i: usize = 0;
        while (i < values.len) {
            let _ins = t.insert(values[i]);
            i = i + 1;
        }
        return t;
    }

    /// Returns the number of elements in the table.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Returns backing allocation size in bytes.
    pub fn allocationSize(): usize { return _.inner.allocationSize(); }
    /// Returns occupancy metrics.
    pub fn metrics(): TableMetrics { return _.inner.metrics(); }

    /// Computes the 64-bit hash for `val`.
    pub fn hashValue(val: string): u64 {
        return _.builder.hashStr(val);
    }

    /// Finds the bucket index of `val`, or `null` if absent.
    pub fn findIndex(val: string): usize? {
        let h = _.hashValue(val);
        let candidates = _.inner.raw.table.collectHashCandidates(h);
        let i: usize = 0;
        while (i < candidates.len) {
            let idx = candidates[i];
            if (stored := _.inner.raw.getAt(idx)) {
                if (stored == val) {
                    return idx;
                }
            }
            i = i + 1;
        }
        return null;
    }

    /// Returns `true` if `val` is present.
    pub fn contains(val: string): bool {
        if (idx := _.findIndex(val)) {
            let _i = idx;
            return true;
        }
        return false;
    }

    /// Returns the stored string equal to `val`, or `null`.
    pub fn find(val: string): string? {
        if (idx := _.findIndex(val)) {
            return _.inner.raw.getAt(idx);
        }
        return null;
    }

    /// Inserts `val` if absent; returns `true` if newly inserted.
    pub fn insert(*_, val: string): bool {
        if (_.contains(val)) {
            return false;
        }
        let h = _.hashValue(val);
        let _idx = _.inner.insertUnique(h, val, defaultHashStrItem);
        return true;
    }

    /// Removes `val` if present, returning it or `null`.
    pub fn remove(*_, val: string): string? {
        if (idx := _.findIndex(val)) {
            return _.inner.raw.removeAt(idx);
        }
        return null;
    }

    /// Clears all elements.
    pub fn clear(*_) { _.inner.clear(); }
    /// Reserves capacity.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional, defaultHashStrItem); }
    /// Fallibly reserves capacity.
    pub fn tryReserve(*_, additional: usize): ReserveOutcome {
        return _.inner.tryReserve(additional, defaultHashStrItem);
    }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(defaultHashStrItem); }
    /// Shrinks capacity with lower bound `min_cap`.
    pub fn shrinkTo(*_, min_cap: usize) { _.inner.shrinkTo(min_cap, defaultHashStrItem); }
    /// Retains only elements satisfying `f`.
    pub fn retain(*_, f: fn (item: string) bool) { _.inner.retain(f); }
    /// Returns a `TableIter<string>`.
    pub fn iter(): TableIter<string> { return _.inner.iter(); }
    /// Drains all elements.
    pub fn drain(*_): TableDrain<string> { return _.inner.drain(); }
    /// Deep-clones this table.
    pub fn cloneTable(): HashTableStr {
        return HashTableStr {
            inner: _.inner.cloneTable(),
            builder: _.builder,
        };
    }
}

// ============================================================================
// HashTablePairU64 — HashTable<HashTablePairItem>
// ============================================================================

/// High-performance `HashTable<HashTablePairItem>` storing `(u64, i64)` pairs
/// directly in a SwissTable without outer map overhead.
@cfg(FEATURE_HASH_TABLE_EXT)
pub struct HashTablePairU64 {
    /// Backing `HashTable<HashTablePairItem>`.
    pub inner: HashTable<HashTablePairItem>,
    /// Hash builder for computing key hashes.
    pub builder: DefaultHashBuilder,

    /// Creates a new empty `HashTablePairU64`.
    pub static fn new(): HashTablePairU64 {
        return HashTablePairU64 {
            inner: HashTable<HashTablePairItem>.new(),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Creates a new `HashTablePairU64` with at least `cap` capacity.
    pub static fn withCapacity(cap: usize): HashTablePairU64 {
        return HashTablePairU64 {
            inner: HashTable<HashTablePairItem>.withCapacity(cap),
            builder: DefaultHashBuilder.default(),
        };
    }

    /// Returns the number of stored pairs.
    pub fn len(): usize { return _.inner.len(); }
    /// Returns the capacity.
    pub fn capacity(): usize { return _.inner.capacity(); }
    /// Returns `true` if empty.
    pub fn isEmpty(): bool { return _.inner.isEmpty(); }
    /// Clears all pairs.
    pub fn clear(*_) { _.inner.clear(); }

    /// Finds the bucket index for `key`, or `null`.
    pub fn findIndex(key: u64): usize? {
        let h = _.builder.hashU64(key);
        let candidates = _.inner.raw.table.collectHashCandidates(h);
        let i: usize = 0;
        while (i < candidates.len) {
            let idx = candidates[i];
            if (item := _.inner.raw.getAt(idx)) {
                if (item.key == key) {
                    return idx;
                }
            }
            i = i + 1;
        }
        return null;
    }

    /// Looks up the value associated with `key`, or `null`.
    pub fn get(key: u64): i64? {
        if (idx := _.findIndex(key)) {
            if (item := _.inner.raw.getAt(idx)) {
                return item.value;
            }
        }
        return null;
    }

    /// Inserts or updates `(key, value)`, returning the old value if replaced.
    pub fn insert(*_, key: u64, value: i64): i64? {
        let h = _.builder.hashU64(key);
        if (idx := _.findIndex(key)) {
            if (old := _.inner.raw.replaceAt(idx, HashTablePairItem.new(key, value, h))) {
                return old.value;
            }
        }
        let _ins = _.inner.insertUnique(h, HashTablePairItem.new(key, value, h), hashPairItem);
        return null;
    }

    /// Removes `key`, returning its previous value if present.
    pub fn remove(*_, key: u64): i64? {
        if (idx := _.findIndex(key)) {
            if (old := _.inner.raw.removeAt(idx)) {
                return old.value;
            }
        }
        return null;
    }

    /// Reserves capacity for at least `additional` more pairs.
    pub fn reserve(*_, additional: usize) { _.inner.reserve(additional, hashPairItem); }
    /// Shrinks capacity as much as possible.
    pub fn shrinkToFit(*_) { _.inner.shrinkToFit(hashPairItem); }
    /// Returns a `TableIter<HashTablePairItem>`.
    pub fn iter(): TableIter<HashTablePairItem> { return _.inner.iter(); }
    /// Drains all pairs.
    pub fn drain(*_): TableDrain<HashTablePairItem> { return _.inner.drain(); }
}
