// Weighted O(1) LRU cache backed by an open-addressing index hash table and FixedSizeList.
// Ported 1:1 from crates.io/clru@0.6.3 `src/lib.rs`.

const std = @import("std");
import { zeroWeightFn } from "./weight.cp";
import { NonZeroUsize, CLruCacheConfig } from "./config.cp";
import {
    SENTINEL,
    SizeHint,
    FixedSizeList,
    FixedSizeListIter,
    FixedSizeListIterMut,
} from "./list.cp";

/// Internal key-value node stored inside `FixedSizeList`.
pub struct CLruNode<K, V> {
    pub key: K,
    pub value: V,
}

/// Immutable reference pair `(*const K, *const V)` returned by `front`, `back`, and `iter`.
pub struct EntryRef<K, V> {
    pub key: *const K,
    pub value: *const V,
}

/// Mutable value reference pair `(*const K, *V)` returned by `frontMut`, `backMut`, and `iterMut`.
pub struct EntryMut<K, V> {
    pub key: *const K,
    pub value: *V,
}

/// Owned `(key, value)` pair returned by `popFront`, `popBack`, `intoIter`, and rejected weighted puts.
pub struct KeyValue<K, V> {
    pub key: K,
    pub value: V,
}

/// Result of `CLruCache.putWithWeight`: either accepted (`is_ok == true`, with optional `prev` value)
/// or rejected (`is_ok == false`, returning ownership of `(key, value)` in `rejected`).
pub struct PutWeightResult<K, V> {
    pub is_ok: bool,
    pub prev: V?,
    pub rejected: KeyValue<K, V>?,

    pub static fn ok(previous: V?): PutWeightResult<K, V> {
        return PutWeightResult<K, V> { is_ok: true, prev: previous, rejected: null };
    }

    pub static fn err(kv: KeyValue<K, V>): PutWeightResult<K, V> {
        return PutWeightResult<K, V> { is_ok: false, prev: null, rejected: kv };
    }

    pub fn isOk(): bool {
        return _.is_ok;
    }

    pub fn isRejected(): bool {
        return !_.is_ok;
    }
}

/// Default key hash & equality helpers supporting `[]const u8` slices and arbitrary value types.
pub struct DefaultKeyOps<K> {
    pub static fn hash(key: *const K): u64 {
        let hasher = std.hash.Wyhash.init(0);
        std.hash.autoHashStrat(&hasher, key.*, .Deep);
        return hasher.final();
    }

    pub static fn eql(a: *const K, b: *const K): bool {
        return switch (@typeInfo(K)) {
            .pointer => std.mem.eql(u8, a.*, b.*),
            else => std.meta.eql(a.*, b.*),
        };
    }
}

/// Slot occupancy state in `IndexHashTable`.
pub enum BucketState {
    Empty,
    Occupied,
    Tombstone,
}

/// Single slot in the open-addressing index hash table.
pub struct HashBucket {
    pub state: BucketState,
    pub hash: u64,
    pub idx: usize,
}

/// Open-addressing hash table mapping key hashes to `FixedSizeList` storage indices.
/// Mirrors `hashbrown::HashTable<usize>` with O(1) amortized lookup, insert, and delete.
pub struct IndexHashTable {
    pub alloc: std.mem.Allocator,
    pub buckets: std.ArrayList(HashBucket),
    pub count: usize,
    pub tombstones: usize,

    /// Creates an empty hash table with no initial allocation.
    pub static fn new(alloc: std.mem.Allocator): IndexHashTable {
        return IndexHashTable {
            alloc: alloc,
            buckets: .empty,
            count: 0,
            tombstones: 0,
        };
    }

    /// Creates an empty hash table pre-sized to hold at least `reserve` entries without rehashing.
    pub static fn withCapacity(alloc: std.mem.Allocator, reserve: usize): IndexHashTable! {
        let table = IndexHashTable.new(alloc);
        if (reserve > 0) {
            const target = nextPow2ForLoad(reserve);
            try table.allocBuckets(target);
        }
        return table;
    }

    /// Releases the bucket array.
    pub fn deinit(*_) {
        _.buckets.deinit(_.alloc);
    }

    /// Returns the number of live indices stored in the table.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns true if the table contains no entries.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Clears all entries without freeing the underlying bucket array.
    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buckets.items.len) {
            _.buckets.items[i] = HashBucket { state: BucketState.Empty, hash: 0, idx: 0 };
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
    }

    /// Allocates a fresh power-of-two bucket slice initialized to `Empty`.
    fn allocBuckets(*_, num_buckets: usize): !void {
        _.buckets.items.len = 0;
        try _.buckets.ensureTotalCapacity(_.alloc, num_buckets);
        _.buckets.items.len = num_buckets;
        let i: usize = 0;
        while (i < num_buckets) {
            _.buckets.items[i] = HashBucket { state: BucketState.Empty, hash: 0, idx: 0 };
            i += 1;
        }
        _.count = 0;
        _.tombstones = 0;
    }

    /// Returns true if the table should grow/rehash before inserting another element.
    pub fn needsGrow(): bool {
        const cap = _.buckets.items.len;
        if (cap == 0) {
            return true;
        }
        return (_.count + _.tombstones + 1) * 10 >= cap * 7;
    }

    /// Rehashes all live buckets into a table of size `new_cap` (power of two).
    pub fn rehash(*_, new_cap: usize): !void {
        let new_buckets: std.ArrayList(HashBucket) = .empty;
        try new_buckets.ensureTotalCapacity(_.alloc, new_cap);
        new_buckets.items.len = new_cap;
        let i: usize = 0;
        while (i < new_cap) {
            new_buckets.items[i] = HashBucket { state: BucketState.Empty, hash: 0, idx: 0 };
            i += 1;
        }

        const mask = new_cap - 1;
        let old_i: usize = 0;
        while (old_i < _.buckets.items.len) {
            const b = _.buckets.items[old_i];
            if (b.state == BucketState.Occupied) {
                let pos = @as(usize, @intCast(b.hash)) & mask;
                while (new_buckets.items[pos].state == BucketState.Occupied) {
                    pos = (pos + 1) & mask;
                }
                new_buckets.items[pos] = b;
            }
            old_i += 1;
        }

        _.buckets.deinit(_.alloc);
        _.buckets = new_buckets;
        _.tombstones = 0;
    }

    /// Ensures there is room to insert at least one more entry without exceeding load factor.
    pub fn ensureRoom(*_): !void {
        if (!_.needsGrow()) {
            return;
        }
        const cur = _.buckets.items.len;
        let next_cap: usize = 8;
        if (cur > 0) {
            if (_.count * 10 < cur * 4) {
                next_cap = cur;
            } else {
                next_cap = cur * 2;
            }
        }
        try _.rehash(next_cap);
    }

    /// Inserts `(hash, idx)` assuming the key is not already present in the table.
    pub fn insertUnique(*_, hash: u64, idx: usize): !void {
        try _.ensureRoom();
        const mask = _.buckets.items.len - 1;
        let pos = @as(usize, @intCast(hash)) & mask;
        while (true) {
            const st = _.buckets.items[pos].state;
            if (st != BucketState.Occupied) {
                if (st == BucketState.Tombstone) {
                    _.tombstones -= 1;
                }
                _.buckets.items[pos] = HashBucket {
                    state: BucketState.Occupied,
                    hash: hash,
                    idx: idx,
                };
                _.count += 1;
                return;
            }
            pos = (pos + 1) & mask;
        }
    }

    /// Removes the entry matching `(hash, idx)`. Returns `true` if found and removed.
    pub fn removeByIdx(*_, hash: u64, idx: usize): bool {
        const cap = _.buckets.items.len;
        if (cap == 0 or _.count == 0) {
            return false;
        }
        const mask = cap - 1;
        let pos = @as(usize, @intCast(hash)) & mask;
        let steps: usize = 0;
        while (steps < cap) {
            const b = _.buckets.items[pos];
            if (b.state == BucketState.Empty) {
                return false;
            }
            if (b.state == BucketState.Occupied and b.hash == hash and b.idx == idx) {
                _.buckets.items[pos].state = BucketState.Tombstone;
                _.count -= 1;
                _.tombstones += 1;
                return true;
            }
            pos = (pos + 1) & mask;
            steps += 1;
        }
        return false;
    }
}

/// Computes the smallest power of two >= 8 that holds `reserve` entries at <= 70% load.
fn nextPow2ForLoad(reserve: usize): usize {
    const needed = (reserve * 10) / 7 + 1;
    let cap: usize = 8;
    while (cap < needed) {
        cap *= 2;
    }
    return cap;
}

/// A weighted LRU cache with mostly constant-time O(1) operations (`CLruCache`).
///
/// Each key-value pair in the cache can have a weight retrieved using the configured
/// weight scale callback. The default scale always returns `0`. The invariant maintained is:
///
/// `cache.len() + cache.weight() <= cache.capacity()`
pub struct CLruCache<K, V> {
    pub alloc: std.mem.Allocator,
    pub lookup: IndexHashTable,
    pub storage: FixedSizeList<CLruNode<K, V> >,
    pub weight_fn: fn (*const K, *const V): usize,
    pub is_zero_weight: bool,
    pub hash_fn: fn (*const K): u64,
    pub eql_fn: fn (*const K, *const K): bool,
    pub weight_val: usize,

    /// Creates a new LRU cache that holds at most `cap` elements with default zero weight.
    pub static fn new(alloc: std.mem.Allocator, cap: NonZeroUsize): CLruCache<K, V> {
        return CLruCache<K, V> {
            alloc: alloc,
            lookup: IndexHashTable.new(alloc),
            storage: FixedSizeList<CLruNode<K, V> >.new(alloc, cap.get()),
            weight_fn: ZeroWeightScale(K, V).weight,
            is_zero_weight: true,
            hash_fn: DefaultKeyOps<K>.hash,
            eql_fn: DefaultKeyOps<K>.eql,
            weight_val: 0,
        };
    }

    /// Creates a new LRU cache that holds at most `cap` elements and pre-allocates
    /// memory to hold at least `reserve` elements without reallocating.
    pub static fn withMemory(
        alloc: std.mem.Allocator,
        cap: NonZeroUsize,
        reserve: usize,
    ): CLruCache<K, V>! {
        const clamped = if (reserve > cap.get()) cap.get() else reserve;
        let table = try IndexHashTable.withCapacity(alloc, clamped);
        errdefer table.deinit();
        let list = try FixedSizeList<CLruNode<K, V> >.withMemory(alloc, cap.get(), clamped);
        return CLruCache<K, V> {
            alloc: alloc,
            lookup: table,
            storage: list,
            weight_fn: ZeroWeightScale(K, V).weight,
            is_zero_weight: true,
            hash_fn: DefaultKeyOps<K>.hash,
            eql_fn: DefaultKeyOps<K>.eql,
            weight_val: 0,
        };
    }

    /// Creates a new LRU cache that uses custom key hashing and equality callbacks.
    pub static fn withHasher(
        alloc: std.mem.Allocator,
        cap: NonZeroUsize,
        h_fn: fn (*const K): u64,
        e_fn: fn (*const K, *const K): bool,
    ): CLruCache<K, V> {
        return CLruCache<K, V> {
            alloc: alloc,
            lookup: IndexHashTable.new(alloc),
            storage: FixedSizeList<CLruNode<K, V> >.new(alloc, cap.get()),
            weight_fn: ZeroWeightScale(K, V).weight,
            is_zero_weight: true,
            hash_fn: h_fn,
            eql_fn: e_fn,
            weight_val: 0,
        };
    }

    /// Creates a new LRU cache that uses the provided weight scale callback.
    pub static fn withScale(
        alloc: std.mem.Allocator,
        cap: NonZeroUsize,
        w_fn: fn (*const K, *const V): usize,
    ): CLruCache<K, V> {
        return CLruCache<K, V> {
            alloc: alloc,
            lookup: IndexHashTable.new(alloc),
            storage: FixedSizeList<CLruNode<K, V> >.new(alloc, cap.get()),
            weight_fn: w_fn,
            is_zero_weight: false,
            hash_fn: DefaultKeyOps<K>.hash,
            eql_fn: DefaultKeyOps<K>.eql,
            weight_val: 0,
        };
    }

    /// Creates a new LRU cache using the provided `CLruCacheConfig`.
    pub static fn withConfig(
        alloc: std.mem.Allocator,
        config: CLruCacheConfig<K, V>,
    ): CLruCache<K, V>! {
        const cap_val = config.capacity.get();
        let table = IndexHashTable.new(alloc);
        let list = FixedSizeList<CLruNode<K, V> >.new(alloc, cap_val);
        if (res := config.reserve) {
            const clamped = if (res > cap_val) cap_val else res;
            table = try IndexHashTable.withCapacity(alloc, clamped);
            errdefer table.deinit();
            list = try FixedSizeList<CLruNode<K, V> >.withMemory(alloc, cap_val, clamped);
        }
        return CLruCache<K, V> {
            alloc: alloc,
            lookup: table,
            storage: list,
            weight_fn: config.weight_fn,
            is_zero_weight: config.is_zero_weight,
            hash_fn: config.hash_fn ?? DefaultKeyOps<K>.hash,
            eql_fn: config.eql_fn ?? DefaultKeyOps<K>.eql,
            weight_val: 0,
        };
    }

    /// Releases all memory owned by this cache.
    pub fn deinit(*_) {
        _.lookup.deinit();
        _.storage.deinit();
    }

    /// Returns the number of key-value pairs currently in the cache.
    pub fn len(): usize {
        return _.storage.len();
    }

    /// Returns the capacity of the cache (upper bound on `len() + weight()`).
    pub fn capacity(): usize {
        return _.storage.capacity();
    }

    /// Returns the total weight of the elements currently in the cache.
    pub fn weight(): usize {
        return _.weight_val;
    }

    /// Returns true if the cache contains no elements.
    pub fn isEmpty(): bool {
        return _.storage.isEmpty();
    }

    /// Returns true if `len() + weight() == capacity()`.
    pub fn isFull(): bool {
        return _.len() + _.weight_val == _.capacity();
    }

    /// Returns the most recently used `(key, value)` pair without changing LRU order.
    pub fn front(): EntryRef<K, V>? {
        if (node := _.storage.front()) {
            return EntryRef<K, V> { key: &node.key, value: &node.value };
        }
        return null;
    }

    /// Returns the least recently used `(key, value)` pair without changing LRU order.
    pub fn back(): EntryRef<K, V>? {
        if (node := _.storage.back()) {
            return EntryRef<K, V> { key: &node.key, value: &node.value };
        }
        return null;
    }

    /// Returns the most recently used `(&K, &mut V)` pair without changing LRU order.
    pub fn frontMut(*_): EntryMut<K, V>? {
        if (node := _.storage.frontMut()) {
            return EntryMut<K, V> { key: &node.key, value: &node.value };
        }
        return null;
    }

    /// Returns the least recently used `(&K, &mut V)` pair without changing LRU order.
    pub fn backMut(*_): EntryMut<K, V>? {
        if (node := _.storage.backMut()) {
            return EntryMut<K, V> { key: &node.key, value: &node.value };
        }
        return null;
    }

    /// Internal lookup: finds the storage index for `key` with precomputed `hash`.
    fn findIdx(hash: u64, key: *const K): usize? {
        const cap = _.lookup.buckets.items.len;
        if (cap == 0 or _.lookup.count == 0) {
            return null;
        }
        const mask = cap - 1;
        let pos = @as(usize, @intCast(hash)) & mask;
        let steps: usize = 0;
        while (steps < cap) {
            const b = _.lookup.buckets.items[pos];
            if (b.state == BucketState.Empty) {
                return null;
            }
            if (b.state == BucketState.Occupied and b.hash == hash) {
                const node = _.storage.get(b.idx).?;
                if (_.eql_fn(&node.key, key)) {
                    return b.idx;
                }
            }
            pos = (pos + 1) & mask;
            steps += 1;
        }
        return null;
    }

    /// Evicts the least recently used entry from the cache.
    fn evictBack(*_) {
        const back_idx = _.storage.backIdx();
        if (back_idx == SENTINEL) {
            return;
        }
        const back_hash = _.hash_fn(&_.storage.get(back_idx).?.key);
        * = _.lookup.removeByIdx(back_hash, back_idx);
        const removed = _.storage.remove(back_idx).?;
        _.weight_val -= _.weight_fn(&removed.key, &removed.value);
    }

    /// Rebuilds the hash table from the compacted storage indices `0..len()`.
    fn rebuildLookup(*_): !void {
        _.lookup.clear();
        const total = _.storage.len();
        let idx: usize = 0;
        while (idx < total) {
            const node = _.storage.get(idx).?;
            const h = _.hash_fn(&node.key);
            try _.lookup.insertUnique(h, idx);
            idx += 1;
        }
    }

    /// Puts a key-value pair into the cache taking its weight into account (`put_with_weight`).
    ///
    /// If `weight(key, value) >= capacity()`, returns `PutWeightResult.Rejected` with `(key, value)`.
    /// Otherwise evicts enough least recently used entries to make room, inserts `(key, value)`
    /// at the front, and returns `PutWeightResult.Ok` with the previous value if the key existed.
    pub fn putWithWeight(*_, key: K, value: V): PutWeightResult<K, V>! {
        const new_weight = _.weight_fn(&key, &value);
        if (new_weight >= _.capacity()) {
            return PutWeightResult<K, V>.err(KeyValue<K, V> { key: key, value: value });
        }
        const hash = _.hash_fn(&key);
        if (existing_idx := _.findIdx(hash, &key)) {
            * = _.lookup.removeByIdx(hash, existing_idx);
            const old = _.storage.remove(existing_idx).?;
            _.weight_val -= _.weight_fn(&old.key, &old.value);

            while (_.storage.len() + _.weight_val + new_weight >= _.storage.capacity()) {
                _.evictBack();
            }

            const pushed = (try _.storage.pushFront(CLruNode<K, V> { key: key, value: value })).?;
            try _.lookup.insertUnique(hash, pushed.idx);
            _.weight_val += new_weight;
            return PutWeightResult<K, V>.ok(old.value);
        }

        while (_.storage.len() + _.weight_val + new_weight >= _.storage.capacity()) {
            _.evictBack();
        }
        const pushed = (try _.storage.pushFront(CLruNode<K, V> { key: key, value: value })).?;
        try _.lookup.insertUnique(hash, pushed.idx);
        _.weight_val += new_weight;
        return PutWeightResult<K, V>.ok(null);
    }

    /// Puts a key-value pair into a zero-weight cache (`put`).
    /// If the key already exists, updates its value, moves it to the front, and returns the old value.
    /// Otherwise evicts at most 1 LRU element if full, inserts at the front, and returns `null`.
    pub fn put(*_, key: K, value: V): (V?)! {
        const hash = _.hash_fn(&key);
        if (existing_idx := _.findIdx(hash, &key)) {
            let node = _.storage.moveFront(existing_idx).?;
            const old_val = node.value;
            node.value = value;
            return old_val;
        }

        if (_.storage.isFull()) {
            const back_idx = _.storage.backIdx();
            const old_hash = _.hash_fn(&_.storage.get(back_idx).?.key);
            * = _.lookup.removeByIdx(old_hash, back_idx);
            let node = _.storage.moveFront(back_idx).?;
            node.* = CLruNode<K, V> { key: key, value: value };
            try _.lookup.insertUnique(hash, back_idx);
        } else {
            const pushed = (try _.storage.pushFront(CLruNode<K, V> { key: key, value: value })).?;
            try _.lookup.insertUnique(hash, pushed.idx);
        }
        return null;
    }

    /// Puts a new key-value pair or modifies an existing value (`put_or_modify`).
    ///
    /// If `key` exists, moves it to the front and calls `modify_op(&key, &mut value, data)`.
    /// Otherwise calls `put_op(&key, data)` to construct the value, inserts it at the front
    /// (evicting the LRU entry if full), and returns a mutable pointer to the value.
    pub fn putOrModify(
        *_,
        comptime T: type,
        key: K,
        put_op: fn (*const K, T): V,
        modify_op: fn (*const K, *V, T),
        data: T,
    ): (*V)! {
        const hash = _.hash_fn(&key);
        if (existing_idx := _.findIdx(hash, &key)) {
            let node = _.storage.moveFront(existing_idx).?;
            modify_op(&node.key, &node.value, data);
            return &_.storage.getMut(existing_idx).?.value;
        }

        const value = put_op(&key, data);
        if (_.storage.isFull()) {
            const back_idx = _.storage.backIdx();
            const old_hash = _.hash_fn(&_.storage.get(back_idx).?.key);
            * = _.lookup.removeByIdx(old_hash, back_idx);
            let node = _.storage.moveFront(back_idx).?;
            node.* = CLruNode<K, V> { key: key, value: value };
            try _.lookup.insertUnique(hash, back_idx);
            return &_.storage.getMut(back_idx).?.value;
        } else {
            const pushed = (try _.storage.pushFront(CLruNode<K, V> { key: key, value: value })).?;
            try _.lookup.insertUnique(hash, pushed.idx);
            return &_.storage.getMut(pushed.idx).?.value;
        }
    }

    /// Fallible version of `putOrModify` (`try_put_or_modify`).
    ///
    /// If `put_op` or `modify_op` returns an error, the error is propagated without corrupting
    /// the cache invariants.
    pub fn tryPutOrModify(
        *_,
        comptime T: type,
        key: K,
        put_op: fn (*const K, T): V!,
        modify_op: fn (*const K, *V, T): !void,
        data: T,
    ): (*V)! {
        const hash = _.hash_fn(&key);
        if (existing_idx := _.findIdx(hash, &key)) {
            let node = _.storage.moveFront(existing_idx).?;
            try modify_op(&node.key, &node.value, data);
            return &_.storage.getMut(existing_idx).?.value;
        }

        const value = try put_op(&key, data);
        if (_.storage.isFull()) {
            const back_idx = _.storage.backIdx();
            const old_hash = _.hash_fn(&_.storage.get(back_idx).?.key);
            * = _.lookup.removeByIdx(old_hash, back_idx);
            let node = _.storage.moveFront(back_idx).?;
            node.* = CLruNode<K, V> { key: key, value: value };
            try _.lookup.insertUnique(hash, back_idx);
            return &_.storage.getMut(back_idx).?.value;
        } else {
            const pushed = (try _.storage.pushFront(CLruNode<K, V> { key: key, value: value })).?;
            try _.lookup.insertUnique(hash, pushed.idx);
            return &_.storage.getMut(pushed.idx).?.value;
        }
    }

    /// Returns a const pointer to the value for `key` and moves it to the front of the LRU list.
    pub fn get(*_, key: K): (*const V)? {
        const hash = _.hash_fn(&key);
        const idx = _.findIdx(hash, &key) ?? return null;
        if (_.storage.moveFront(idx) == null) { return null; }
        return &_.storage.get(idx).?.value;
    }

    /// Returns a mutable pointer to the value for `key` and moves it to the front of the LRU list.
    pub fn getMut(*_, key: K): (*V)? {
        const hash = _.hash_fn(&key);
        const idx = _.findIdx(hash, &key) ?? return null;
        if (_.storage.moveFront(idx) == null) { return null; }
        return &_.storage.getMut(idx).?.value;
    }

    /// Returns a const pointer to the value for `key` without modifying LRU order.
    pub fn peek(key: K): (*const V)? {
        const hash = _.hash_fn(&key);
        const idx = _.findIdx(hash, &key) ?? return null;
        if (_.storage.get(idx) == null) { return null; }
        return &_.storage.get(idx).?.value;
    }

    /// Returns a mutable pointer to the value for `key` without modifying LRU order.
    pub fn peekMut(*_, key: K): (*V)? {
        const hash = _.hash_fn(&key);
        const idx = _.findIdx(hash, &key) ?? return null;
        if (_.storage.getMut(idx) == null) { return null; }
        return &_.storage.getMut(idx).?.value;
    }

    /// Returns true if `key` is present in the cache without modifying LRU order.
    pub fn contains(key: K): bool {
        return _.peek(key) != null;
    }

    /// Removes and returns the value corresponding to `key`, or `null` if not found.
    pub fn pop(*_, key: K): V? {
        const hash = _.hash_fn(&key);
        const idx = _.findIdx(hash, &key) ?? return null;
        * = _.lookup.removeByIdx(hash, idx);
        const removed = _.storage.remove(idx) ?? return null;
        _.weight_val -= _.weight_fn(&removed.key, &removed.value);
        return removed.value;
    }

    /// Removes and returns the most recently used `(key, value)` pair, or `null` if empty.
    pub fn popFront(*_): KeyValue<K, V>? {
        const front_idx = _.storage.frontIdx();
        if (front_idx == SENTINEL) {
            return null;
        }
        const hash = _.hash_fn(&_.storage.get(front_idx).?.key);
        * = _.lookup.removeByIdx(hash, front_idx);
        const removed = _.storage.remove(front_idx).?;
        _.weight_val -= _.weight_fn(&removed.key, &removed.value);
        return KeyValue<K, V> { key: removed.key, value: removed.value };
    }

    /// Removes and returns the least recently used `(key, value)` pair, or `null` if empty.
    pub fn popBack(*_): KeyValue<K, V>? {
        const back_idx = _.storage.backIdx();
        if (back_idx == SENTINEL) {
            return null;
        }
        const hash = _.hash_fn(&_.storage.get(back_idx).?.key);
        * = _.lookup.removeByIdx(hash, back_idx);
        const removed = _.storage.remove(back_idx).?;
        _.weight_val -= _.weight_fn(&removed.key, &removed.value);
        return KeyValue<K, V> { key: removed.key, value: removed.value };
    }

    /// Clears all entries from the cache and resets total weight to `0`.
    pub fn clear(*_) {
        _.lookup.clear();
        _.storage.clear();
        _.weight_val = 0;
    }

    /// Resizes the cache capacity. If the new capacity is smaller than `len() + weight()`,
    /// least recently used entries are evicted until the invariant holds.
    pub fn resize(*_, new_cap: NonZeroUsize): !void {
        while (new_cap.get() < _.storage.len() + _.weight_val) {
            _.evictBack();
        }
        _.storage.resize(new_cap.get());
        try _.rebuildLookup();
    }

    /// Retains only entries for which `pred(ctx, &key, &value)` returns `true`.
    pub fn retain(*_, comptime Ctx: type, ctx: Ctx, pred: fn (Ctx, *const K, *const V): bool) {
        let cur = _.storage.frontIdx();
        while (cur != SENTINEL) {
            const node_ptr = _.storage.nodes.items[cur].?;
            const next_idx = node_ptr.next;
            if (!pred(ctx, &node_ptr.data.key, &node_ptr.data.value)) {
                const h = _.hash_fn(&node_ptr.data.key);
                * = _.lookup.removeByIdx(h, cur);
                const removed = _.storage.remove(cur).?;
                _.weight_val -= _.weight_fn(&removed.key, &removed.value);
            }
            cur = next_idx;
        }
    }

    /// Retains only entries for which `pred(ctx, &key, &mut value)` returns `true`.
    pub fn retainMut(*_, comptime Ctx: type, ctx: Ctx, pred: fn (Ctx, *const K, *V): bool) {
        let cur = _.storage.frontIdx();
        while (cur != SENTINEL) {
            const next_idx = _.storage.nodes.items[cur].?.next;
            let data_ptr = &_.storage.nodes.items[cur].?.data;
            if (!pred(ctx, &data_ptr.key, &data_ptr.value)) {
                const h = _.hash_fn(&data_ptr.key);
                * = _.lookup.removeByIdx(h, cur);
                const removed = _.storage.remove(cur).?;
                _.weight_val -= _.weight_fn(&removed.key, &removed.value);
            }
            cur = next_idx;
        }
    }

    /// Inserts all `(key, value)` pairs from `items` into the cache (`Extend<(K, V)>`).
    pub fn extend(*_, items: []const KeyValue<K, V>): !void {
        let i: usize = 0;
        while (i < items.len) {
            * = try _.put(items[i].key, items[i].value);
            i += 1;
        }
    }

    /// Builds a `CLruCache` from a slice of `KeyValue<K, V>` (`FromIterator<(K, V)>`).
    pub static fn fromSlice(
        alloc: std.mem.Allocator,
        items: []const KeyValue<K, V>,
    ): CLruCache<K, V>! {
        let cache = CLruCache<K, V>.new(alloc, NonZeroUsize.MAX);
        errdefer cache.deinit();
        try cache.extend(items);
        const final_cap = NonZeroUsize.new(cache.len()) ?? NonZeroUsize.MIN;
        try cache.resize(final_cap);
        return cache;
    }

    /// Returns an immutable double-ended iterator over `EntryRef<K, V>` in MRU-to-LRU order.
    pub fn iter(*_): CLruCacheIter<K, V> {
        return CLruCacheIter<K, V> { inner: _.storage.iter() };
    }

    /// Returns a mutable double-ended iterator over `EntryMut<K, V>` in MRU-to-LRU order.
    pub fn iterMut(*_): CLruCacheIterMut<K, V> {
        return CLruCacheIterMut<K, V> { inner: _.storage.iterMut() };
    }

    /// Consumes the cache into an owning double-ended iterator (`IntoIterator`).
    pub fn intoIter(*_): CLruCacheIntoIter<K, V> {
        const moved = CLruCache<K, V> {
            alloc: _.alloc,
            lookup: _.lookup,
            storage: _.storage,
            weight_fn: _.weight_fn,
            is_zero_weight: _.is_zero_weight,
            hash_fn: _.hash_fn,
            eql_fn: _.eql_fn,
            weight_val: _.weight_val,
        };
        _.lookup = IndexHashTable.new(_.alloc);
        _.storage = FixedSizeList<CLruNode<K, V> >.new(_.alloc, _.storage.capacity());
        _.weight_val = 0;
        return CLruCacheIntoIter<K, V> { cache: moved };
    }
}

/// An immutable double-ended iterator over the entries of a `CLruCache`.
pub struct CLruCacheIter<K, V> {
    pub inner: FixedSizeListIter<CLruNode<K, V> >,

    /// Returns the next entry from the front (MRU) end.
    pub fn next(*_): EntryRef<K, V>? {
        if (item := _.inner.next()) {
            return EntryRef<K, V> { key: &item.data.key, value: &item.data.value };
        }
        return null;
    }

    /// Returns the next entry from the back (LRU) end.
    pub fn nextBack(*_): EntryRef<K, V>? {
        if (item := _.inner.nextBack()) {
            return EntryRef<K, V> { key: &item.data.key, value: &item.data.value };
        }
        return null;
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns the `(lower, upper)` size hint.
    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }

    /// Clones the iterator at its current position.
    pub fn clone(): CLruCacheIter<K, V> {
        return CLruCacheIter<K, V> { inner: _.inner.clone() };
    }
}

/// A mutable double-ended iterator over the entries of a `CLruCache`.
pub struct CLruCacheIterMut<K, V> {
    pub inner: FixedSizeListIterMut<CLruNode<K, V> >,

    /// Returns the next mutable entry from the front (MRU) end.
    pub fn next(*_): EntryMut<K, V>? {
        if (item := _.inner.next()) {
            return EntryMut<K, V> { key: &item.data.key, value: &item.data.value };
        }
        return null;
    }

    /// Returns the next mutable entry from the back (LRU) end.
    pub fn nextBack(*_): EntryMut<K, V>? {
        if (item := _.inner.nextBack()) {
            return EntryMut<K, V> { key: &item.data.key, value: &item.data.value };
        }
        return null;
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        return _.inner.len();
    }

    /// Returns the `(lower, upper)` size hint.
    pub fn sizeHint(): SizeHint {
        return _.inner.sizeHint();
    }
}

/// An owning double-ended iterator over the elements of a `CLruCache`.
pub struct CLruCacheIntoIter<K, V> {
    pub cache: CLruCache<K, V>,

    /// Pops and returns the next `(key, value)` from the front (MRU) end.
    pub fn next(*_): KeyValue<K, V>? {
        return _.cache.popFront();
    }

    /// Pops and returns the next `(key, value)` from the back (LRU) end.
    pub fn nextBack(*_): KeyValue<K, V>? {
        return _.cache.popBack();
    }

    /// Returns the exact number of remaining elements.
    pub fn len(): usize {
        return _.cache.len();
    }

    /// Returns the `(lower, upper)` size hint.
    pub fn sizeHint(): SizeHint {
        const n = _.cache.len();
        return SizeHint { lower: n, upper: n };
    }

    /// Releases the backing memory of the consumed cache.
    pub fn deinit(*_) {
        _.cache.deinit();
    }
}
