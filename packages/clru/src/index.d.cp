// Type definitions for CP

export trait WeightScale {
    fn weightOf(key: &K, value: &V): usize;
}

export fn zeroWeightFn(_key: &K, _value: &V): usize;
export class ZeroWeightScale {
    _dummy: u8,
    fn default(): ZeroWeightScale<K, V>;
    fn weightOf(_key: &K, _value: &V): usize;
}

export class FnWeightScale {
    weight_fn: (&K, &V) => usize,
    fn new(f: (&K, &V) => usize): FnWeightScale<K, V>;
    fn weightOf(key: &K, value: &V): usize;
}

export class NonZeroUsize {
    value: usize,
    fn new(n: usize): NonZeroUsize?;
    fn newUnchecked(n: usize): NonZeroUsize;
    fn get(): usize;
    fn eql(other: NonZeroUsize): bool;
}

export class CLruCacheConfig {
    capacity: NonZeroUsize,
    reserve: usize?,
    weight_fn: (&K, &V) => usize,
    is_zero_weight: bool,
    hash_fn: ((&K) => u64)?,
    eql_fn: ((&K, &K) => bool)?,
    fn new(cap: NonZeroUsize): CLruCacheConfig<K, V>;
    fn withHasher(h_fn: (&K) => u64, e_fn: (&K, &K) => bool): CLruCacheConfig<K, V>;
    fn withMemory(res: usize): CLruCacheConfig<K, V>;
    fn withScale(w_fn: (&K, &V) => usize): CLruCacheConfig<K, V>;
}

export class SizeHint {
    lower: usize,
    upper: usize?,
}

export class IdxDataRef {
    idx: usize,
    data: &T,
}

export class IdxDataMut {
    idx: usize,
    data: &mut T,
}

export class FixedSizeListNode {
    prev: usize,
    next: usize,
    data: T,
}

export class FixedSizeList {
    alloc: std.mem.Allocator,
    capacity_val: usize,
    nodes: std.ArrayList(FixedSizeListNode<T>?),
    free: std.ArrayList(usize),
    front_val: usize,
    back_val: usize,
    fn new(alloc: std.mem.Allocator, cap: usize): FixedSizeList<T>;
    fn withMemory(alloc: std.mem.Allocator, cap: usize, res: usize): !FixedSizeList<T>;
    fn deinit(_: auto);
    fn capacity(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn clear(_: auto);
    fn nextSlot(_: auto): !usize?;
    fn nodeRef(idx: usize): (&FixedSizeListNode<T>)?;
    fn get(idx: usize): (&T)?;
    fn nodeMut(_: auto, idx: usize): (&mut FixedSizeListNode<T>)?;
    fn getMut(_: auto, idx: usize): (&mut T)?;
    fn front(): (&T)?;
    fn frontMut(_: auto): (&mut T)?;
    fn frontIdx(): usize;
    fn backIdx(): usize;
    fn back(): (&T)?;
    fn backMut(_: auto): (&mut T)?;
    fn pushFront(_: auto, data: T): !IdxDataMut<T>?;
    fn pushBack(_: auto, data: T): !IdxDataMut<T>?;
    fn popFront(_: auto): T?;
    fn popBack(_: auto): T?;
    fn remove(_: auto, idx: usize): T?;
    fn moveFront(_: auto, idx: usize): (&mut T)?;
    fn reorder(_: auto);
    fn resize(_: auto, new_cap: usize);
    fn retain(_: auto, comptime Ctx: type, ctx: Ctx, pred: (Ctx, usize, &T) => bool);
    fn retainMut(_: auto, comptime Ctx: type, ctx: Ctx, pred: (Ctx, usize, &mut T) => bool);
    fn iter(): FixedSizeListIter<T>;
    fn iterMut(_: auto): FixedSizeListIterMut<T>;
}

export class FixedSizeListIter {
    list: &FixedSizeList<T>,
    front_cur: usize,
    back_cur: usize,
    remaining: usize,
    fn next(_: auto): IdxDataRef<T>?;
    fn nextBack(_: auto): IdxDataRef<T>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn clone(): FixedSizeListIter<T>;
}

export class FixedSizeListIterMut {
    list: &mut FixedSizeList<T>,
    front_cur: usize,
    back_cur: usize,
    remaining: usize,
    fn next(_: auto): IdxDataMut<T>?;
    fn nextBack(_: auto): IdxDataMut<T>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class CLruNode {
    key: K,
    value: V,
}

export class EntryRef {
    key: &K,
    value: &V,
}

export class EntryMut {
    key: &K,
    value: &mut V,
}

export class KeyValue {
    key: K,
    value: V,
}

export class PutWeightResult {
    is_ok: bool,
    prev: V?,
    rejected: KeyValue<K, V>?,
    fn ok(previous: V?): PutWeightResult<K, V>;
    fn err(kv: KeyValue<K, V>): PutWeightResult<K, V>;
    fn isOk(): bool;
    fn isRejected(): bool;
}

export enum BucketState {
    Empty,
    Occupied,
    Tombstone
}

export class HashBucket {
    state: BucketState,
    hash: u64,
    idx: usize,
}

export class IndexHashTable {
    alloc: std.mem.Allocator,
    buckets: std.ArrayList(HashBucket),
    count: usize,
    tombstones: usize,
    fn new(alloc: std.mem.Allocator): IndexHashTable;
    fn withCapacity(alloc: std.mem.Allocator, reserve: usize): !IndexHashTable;
    fn deinit(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn allocBuckets(_: auto, num_buckets: usize): !void;
    fn needsGrow(): bool;
    fn rehash(_: auto, new_cap: usize): !void;
    fn ensureRoom(_: auto): !void;
    fn insertUnique(_: auto, hash: u64, idx: usize): !void;
    fn removeByIdx(_: auto, hash: u64, idx: usize): bool;
}

export class CLruCache {
    alloc: std.mem.Allocator,
    lookup: IndexHashTable,
    storage: FixedSizeList<CLruNode<K, V>>,
    weight_fn: (&K, &V) => usize,
    is_zero_weight: bool,
    hash_fn: (&K) => u64,
    eql_fn: (&K, &K) => bool,
    weight_val: usize,
    fn new(alloc: std.mem.Allocator, cap: NonZeroUsize): CLruCache<K, V>;
    fn withMemory(alloc: std.mem.Allocator, cap: NonZeroUsize, reserve: usize): !CLruCache<K, V>;
    fn withHasher(alloc: std.mem.Allocator, cap: NonZeroUsize, h_fn: (&K) => u64, e_fn: (&K, &K) => bool): CLruCache<K, V>;
    fn withScale(alloc: std.mem.Allocator, cap: NonZeroUsize, w_fn: (&K, &V) => usize): CLruCache<K, V>;
    fn withConfig(alloc: std.mem.Allocator, config: CLruCacheConfig<K, V>): !CLruCache<K, V>;
    fn deinit(_: auto);
    fn len(): usize;
    fn capacity(): usize;
    fn weight(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn front(): EntryRef<K, V>?;
    fn back(): EntryRef<K, V>?;
    fn frontMut(_: auto): EntryMut<K, V>?;
    fn backMut(_: auto): EntryMut<K, V>?;
    fn findIdx(hash: u64, key: &K): usize?;
    fn evictBack(_: auto);
    fn rebuildLookup(_: auto): !void;
    fn putWithWeight(_: auto, key: K, value: V): !PutWeightResult<K, V>;
    fn put(_: auto, key: K, value: V): !V?;
    fn putOrModify(_: auto, comptime T: type, key: K, put_op: (&K, T) => V, modify_op: (&K, &mut V, T) => void, data: T): !&mut V;
    fn tryPutOrModify(_: auto, comptime T: type, key: K, put_op: (&K, T) => !V, modify_op: (&K, &mut V, T) => !void, data: T): !&mut V;
    fn get(_: auto, key: K): (&V)?;
    fn getMut(_: auto, key: K): (&mut V)?;
    fn peek(key: K): (&V)?;
    fn peekMut(_: auto, key: K): (&mut V)?;
    fn contains(key: K): bool;
    fn pop(_: auto, key: K): V?;
    fn popFront(_: auto): KeyValue<K, V>?;
    fn popBack(_: auto): KeyValue<K, V>?;
    fn clear(_: auto);
    fn resize(_: auto, new_cap: NonZeroUsize): !void;
    fn retain(_: auto, comptime Ctx: type, ctx: Ctx, pred: (Ctx, &K, &V) => bool);
    fn retainMut(_: auto, comptime Ctx: type, ctx: Ctx, pred: (Ctx, &K, &mut V) => bool);
    fn extend(_: auto, items: &[]KeyValue<K, V>): !void;
    fn fromSlice(alloc: std.mem.Allocator, items: &[]KeyValue<K, V>): !CLruCache<K, V>;
    fn iter(): CLruCacheIter<K, V>;
    fn iterMut(_: auto): CLruCacheIterMut<K, V>;
    fn intoIter(_: auto): CLruCacheIntoIter<K, V>;
}

export class CLruCacheIter {
    inner: FixedSizeListIter<CLruNode<K, V>>,
    fn next(_: auto): EntryRef<K, V>?;
    fn nextBack(_: auto): EntryRef<K, V>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn clone(): CLruCacheIter<K, V>;
}

export class CLruCacheIterMut {
    inner: FixedSizeListIterMut<CLruNode<K, V>>,
    fn next(_: auto): EntryMut<K, V>?;
    fn nextBack(_: auto): EntryMut<K, V>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class CLruCacheIntoIter {
    cache: CLruCache<K, V>,
    fn next(_: auto): KeyValue<K, V>?;
    fn nextBack(_: auto): KeyValue<K, V>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

