// Type definitions for CP

export fn rrbLevelSize(level: usize): usize;
export fn rrbNodeMaxSpan(level: usize): usize;
export fn rrbDenseIndex(level: usize, index: usize): usize;
export fn rrbDenseOffset(level: usize, index: usize): usize;
export fn hamtMask(hash: u64, shift: usize): usize;
export error ImError { IndexOutOfBounds, InvalidRange, OutOfMemory, EmptyCollection, InvalidTreeState, CapacityExceeded }

export enum Side {
    Left,
    Right
}

export enum BoundKind {
    Unbounded,
    Included,
    Excluded
}

export class Bound {
    kind: BoundKind,
    key: K?,
    fn unbounded(): Bound<K>;
    fn included(k: K): Bound<K>;
    fn excluded(k: K): Bound<K>;
    fn isUnbounded(): bool;
}

export class KeyRange {
    start: Bound<K>,
    end: Bound<K>,
    fn full(): KeyRange<K>;
    fn halfOpen(start: K, end: K): KeyRange<K>;
    fn inclusive(start: K, end: K): KeyRange<K>;
    fn from(start: K): KeyRange<K>;
    fn to(end: K): KeyRange<K>;
    fn toInclusive(end: K): KeyRange<K>;
    fn matchesStart(key: K, cmp_fn: (K, K) => Ordering): bool;
    fn matchesEnd(key: K, cmp_fn: (K, K) => Ordering): bool;
    fn contains(key: K, cmp_fn: (K, K) => Ordering): bool;
}

export fn toRange(bounds: RangeBounds, len: usize): !ResolvedRange;
export class RefInner {
    strong: usize,
    value: T,
}

export class RefBox {
    inner: &mut RefInner<T>,
    fn new(allocator: std.mem.Allocator, value: T): !RefBox<T>;
    fn cloneRef(): RefBox<T>;
    fn refCount(): usize;
    fn isUnique(): bool;
    fn ptrEq(other: RefBox<T>): bool;
    fn get(): &T;
    fn getMut(_: auto): (&mut T)?;
    fn makeMutShallow(_: auto, allocator: std.mem.Allocator): !&mut T;
    fn makeMutWith(_: auto, allocator: std.mem.Allocator, clone_fn: (&T, std.mem.Allocator) => T ! ImError): !&mut T;
    fn release(_: auto, allocator: std.mem.Allocator);
    fn releaseWith(_: auto, allocator: std.mem.Allocator, drop_fn: (&mut T, std.mem.Allocator) => void);
}

export class Pool {
    max_size: usize,
    free_list: std.ArrayListUnmanaged(*RefInner<T>),
    allocator: std.mem.Allocator,
    fn new(size: usize): Pool<T>;
    fn withAllocator(allocator: std.mem.Allocator, size: usize): Pool<T>;
    fn default(): Pool<T>;
    fn getPoolSize(): usize;
    fn getMaxSize(): usize;
    fn fill(_: auto): !void;
    fn alloc(_: auto, value: T): !RefBox<T>;
    fn recycle(_: auto, cell: &mut RefInner<T>);
    fn deinit(_: auto);
}

export class FnvHasher {
    state: u64,
    fn new(): FnvHasher;
    fn withSeed(seed: u64): FnvHasher;
    fn write(_: auto, bytes: &[]u8);
    fn writeU64(_: auto, v: u64);
    fn finish(): u64;
}

export class KeyOps {
    fn hash(key: T): u64;
    fn eql(a: T, b: T): bool;
    fn cmp(a: T, b: T): Ordering;
    fn linearSearchBy(items: &[]T, target: T, cmp_fn: (T, T) => Ordering): SearchResult;
    fn binarySearchBy(items: &[]T, target: T, cmp_fn: (T, T) => Ordering): SearchResult;
}

export fn defaultHash(key: K): u64;
export fn defaultEq(a: T, b: T): bool;
export fn defaultCmp(a: T, b: T): Ordering;
export class SearchResult {
    found: bool,
    index: usize,
    fn ok(idx: usize): SearchResult;
    fn err(idx: usize): SearchResult;
}

export class KeyValue {
    key: K,
    value: V,
    fn new(key: K, value: V): KeyValue<K, V>;
}

export class KeyValueMut {
    key: &K,
    value: &mut V,
}

export class KeyValueRef {
    key: &K,
    value: &V,
}

export fn swapValues(a: &mut T, b: &mut T);
export class ArcInner {
    strong: std.atomic.Value(usize),
    value: T,
}

export class ArcBox {
    inner: &mut ArcInner<T>,
    fn new(allocator: std.mem.Allocator, value: T): !ArcBox<T>;
    fn cloneRef(): ArcBox<T>;
    fn refCount(): usize;
    fn isUnique(): bool;
    fn ptrEq(other: ArcBox<T>): bool;
    fn get(): &T;
    fn getMut(_: auto): (&mut T)?;
    fn makeMutShallow(_: auto, allocator: std.mem.Allocator): !&mut T;
    fn makeMutWith(_: auto, allocator: std.mem.Allocator, clone_fn: (&T, std.mem.Allocator) => T ! ImError): !&mut T;
    fn release(_: auto, allocator: std.mem.Allocator);
    fn releaseWith(_: auto, allocator: std.mem.Allocator, drop_fn: (&mut T, std.mem.Allocator) => void);
}

export class SyncLock {
    locked: std.atomic.Value(bool),
    value: T,
    fn new(value: T): SyncLock<T>;
    fn lock(_: auto): &mut T;
    fn tryLock(_: auto): (&mut T)?;
    fn unlock(_: auto);
    fn isLocked(): bool;
}

export class AtomicPool {
    max_size: usize,
    free_list: std.ArrayListUnmanaged(*ArcInner<T>),
    lock_flag: std.atomic.Value(bool),
    allocator: std.mem.Allocator,
    fn new(size: usize): AtomicPool<T>;
    fn withAllocator(allocator: std.mem.Allocator, size: usize): AtomicPool<T>;
    fn default(): AtomicPool<T>;
    fn acquireLock(_: auto);
    fn releaseLock(_: auto);
    fn getPoolSize(_: auto): usize;
    fn alloc(_: auto, value: T): !ArcBox<T>;
    fn recycle(_: auto, cell: &mut ArcInner<T>);
    fn deinit(_: auto);
}

export class UnfoldStep {
    item: A,
    state: S,
    fn new(item: A, state: S): UnfoldStep<A, S>;
}

export class Unfold {
    state: S?,
    step_fn: (S) => UnfoldStep<A, S>?,
    fn new(initial: S, step_fn: (S) => UnfoldStep<A, S>?): Unfold<S, A>;
    fn next(_: auto): A?;
    fn takeToList(_: auto, allocator: std.mem.Allocator, limit: usize): !std.ArrayListUnmanaged(A);
    fn sizeHint(): SizeHint;
}

export fn unfold(comptime S: type, comptime A: type, initial: S, step_fn: (S) => UnfoldStep<A, S>?): Unfold<S, A>;
export class RangeIter {
    current: usize,
    end: usize,
    fn new(start: usize, end: usize): RangeIter;
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RepeatIter {
    value: A,
    remaining: usize,
    fn new(value: A, count: usize): RepeatIter<A>;
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class SizeTableIndex {
    child_index: usize,
    local_offset: usize,
}

export class SizeTable {
    sizes: Chunk<usize>,
    fn new(): SizeTable;
    fn unit(size: usize): SizeTable;
    fn fromChildLengths(lengths: &[]usize): !SizeTable;
    fn clone(): SizeTable;
    fn len(): usize;
    fn isEmpty(): bool;
    fn totalSize(): usize;
    fn cumulativeAt(child_idx: usize): usize;
    fn childSize(child_idx: usize): usize;
    fn childStart(child_idx: usize): usize;
    fn indexOf(index: usize): !SizeTableIndex;
    fn push(_: auto, side: Side, size: usize): !void;
    fn pop(_: auto, side: Side): usize?;
    fn addDeltaFrom(_: auto, child_idx: usize, delta: usize);
    fn subDeltaFrom(_: auto, child_idx: usize, delta: usize);
    fn splitOff(_: auto, child_idx: usize): !SizeTable;
    fn append(_: auto, other: &mut SizeTable): !void;
    fn isDenseForLevel(level: usize): bool;
}

export enum RrbNodeKind {
    Empty,
    Leaf,
    Internal
}

export enum RrbPushStatus {
    Done,
    Full
}

export class RrbPushResult {
    status: RrbPushStatus,
    overflow: RefBox<RrbNode<A>>?,
}

export enum RrbPopStatus {
    Done,
    Drained,
    Empty
}

export class RrbPopResult {
    status: RrbPopStatus,
    chunk: RefBox<Chunk<A>>?,
}

export class RrbSplitResult {
    left: RefBox<RrbNode<A>>,
    right: RefBox<RrbNode<A>>,
}

export class RrbChunkLookup {
    chunk: &Chunk<A>,
    chunk_start: usize,
    chunk_end: usize,
    local_index: usize,
}

export class RrbChunkLookupMut {
    chunk: &mut Chunk<A>,
    chunk_start: usize,
    chunk_end: usize,
    local_index: usize,
}

export class RrbChildren {
    chunk: Chunk<RefBox<RrbNode<A> >>,
}

export class RrbNode {
    kind: RrbNodeKind,
    level: usize,
    total_len: usize,
    leaf: RefBox<Chunk<A>>?,
    children: RefBox<RrbChildren<A>>?,
    sizes: RefBox<SizeTable>?,
    fn empty(): RrbNode<A>;
    fn newEmpty(allocator: std.mem.Allocator): !RefBox<RrbNode<A>>;
    fn fromLeafRef(allocator: std.mem.Allocator, leaf_ref: RefBox<Chunk<A>>): !RefBox<RrbNode<A>>;
    fn fromLeafChunk(allocator: std.mem.Allocator, chunk: Chunk<A>): !RefBox<RrbNode<A>>;
    fn singleParent(allocator: std.mem.Allocator, level: usize, child: RefBox<RrbNode<A>>): !RefBox<RrbNode<A>>;
    fn pairParent(allocator: std.mem.Allocator, level: usize, left_child: RefBox<RrbNode<A>>, right_child: RefBox<RrbNode<A>>): !RefBox<RrbNode<A>>;
    fn cloneShallow(): RrbNode<A>;
    fn cloneChildrenChunk(src: &Chunk<RefBox<RrbNode<A> >>): Chunk<RefBox<RrbNode<A> >>;
    fn makeNodeMut(node_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator): !&mut RrbNode<A>;
    fn makeChildrenMut(_: auto, allocator: std.mem.Allocator): !&mut Chunk<RefBox<RrbNode<A> >>;
    fn makeLeafMut(_: auto, allocator: std.mem.Allocator): !&mut Chunk<A>;
    fn makeSizesMut(_: auto, allocator: std.mem.Allocator): !&mut SizeTable;
    fn releaseNode(node_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator);
    fn len(): usize;
    fn isEmpty(): bool;
    fn isLeaf(): bool;
    fn isDense(): bool;
    fn numberOfChildren(): usize;
    fn isFull(): bool;
    fn resolveChild(index: usize): !SizeTableIndex;
    fn getAt(root: &RrbNode<A>, index: usize): (&A)?;
    fn lookupChunkAt(root: &RrbNode<A>, index: usize, base_offset: usize): !RrbChunkLookup<A>;
    fn lookupChunkMut(node_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, index: usize, base_offset: usize): !RrbChunkLookupMut<A>;
    fn pushChunk(node_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, side: Side, leaf_chunk: RefBox<Chunk<A>>): !RrbPushResult<A>;
    fn pushChunkRoot(root_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, side: Side, leaf_chunk: RefBox<Chunk<A>>): !void;
    fn popChunk(node_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, side: Side): !RrbPopResult<A>;
    fn popChunkRoot(root_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, side: Side): !RefBox<Chunk<A>>?;
    fn collapseRoot(root_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator): !void;
    fn split(node_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, index: usize): !RrbSplitResult<A>;
    fn fromChildrenChunk(allocator: std.mem.Allocator, level: usize, children: Chunk<RefBox<RrbNode<A> >>): !RefBox<RrbNode<A>>;
    fn raiseToLevel(node_ref: RefBox<RrbNode<A>>, allocator: std.mem.Allocator, target_level: usize): !RefBox<RrbNode<A>>;
    fn merge(left_in: RefBox<RrbNode<A>>, right_in: RefBox<RrbNode<A>>, allocator: std.mem.Allocator): !RefBox<RrbNode<A>>;
    fn collectLeaves(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(*const Chunk<A>)): !void;
}

export class RrbLeafIterFrame {
    node: &RrbNode<A>,
    child_idx: usize,
}

export class RrbLeafIter {
    stack: [RRB_MAX_DEPTH]RrbLeafIterFrame<A>,
    depth: usize,
    single_leaf: (&Chunk<A>)?,
    single_done: bool,
    fn empty(): RrbLeafIter<A>;
    fn new(root: &RrbNode<A>): RrbLeafIter<A>;
    fn next(_: auto): (&Chunk<A>)?;
}

export class RrbElemIter {
    leaf_iter: RrbLeafIter<A>,
    cur_chunk: (&Chunk<A>)?,
    cur_idx: usize,
    remaining: usize,
    fn new(root: &RrbNode<A>): RrbElemIter<A>;
    fn next(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RrbNodeOps {
    fn fromSliceBulk(allocator: std.mem.Allocator, items: &[]A): !RefBox<RrbNode<A>>;
    fn depth(node: &RrbNode<A>): usize;
    fn leafCount(node: &RrbNode<A>): usize;
    fn treeEql(a: &RefBox<RrbNode<A>>, b: &RefBox<RrbNode<A>>): bool;
    fn sliceRange(root_ref: &mut RefBox<RrbNode<A>>, allocator: std.mem.Allocator, start: usize, end: usize): !RefBox<RrbNode<A>>;
    fn deepClone(allocator: std.mem.Allocator, node: &RrbNode<A>): !RefBox<RrbNode<A>>;
    fn toArrayList(allocator: std.mem.Allocator, root: &RrbNode<A>): !std.ArrayListUnmanaged(A);
}

export fn maskHash(hash: u64, shift: usize): usize;
export enum HamtEntryKind {
    Value,
    Collision,
    Node
}

export class CollisionNode {
    hash: u64,
    entries: std.ArrayListUnmanaged(KeyValue<K, V>),
    fn pair(allocator: std.mem.Allocator, hash: u64, first: KeyValue<K, V>, second: KeyValue<K, V>): !CollisionNode<K, V>;
    fn cloneWith(allocator: std.mem.Allocator): !CollisionNode<K, V>;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn len(): usize;
    fn get(key: K): (&KeyValue<K, V>)?;
    fn getMut(_: auto, key: K): (&mut KeyValue<K, V>)?;
    fn insert(_: auto, allocator: std.mem.Allocator, kv: KeyValue<K, V>): !KeyValue<K, V>?;
    fn remove(_: auto, key: K): KeyValue<K, V>?;
    fn pop(_: auto): KeyValue<K, V>?;
}

export class HamtEntry {
    kind: HamtEntryKind,
    hash: u64,
    kv: KeyValue<K, V>?,
    collision: RefBox<CollisionNode<K, V>>?,
    child: RefBox<HamtNode<K, V>>?,
    fn fromValue(hash: u64, kv: KeyValue<K, V>): HamtEntry<K, V>;
    fn fromCollision(hash: u64, col: RefBox<CollisionNode<K, V>>): HamtEntry<K, V>;
    fn fromNode(node: RefBox<HamtNode<K, V>>): HamtEntry<K, V>;
    fn cloneRef(): HamtEntry<K, V>;
    fn release(_: auto, allocator: std.mem.Allocator);
}

export class HamtNode {
    occupied: Bitmap,
    data: SparseChunk<HamtEntry<K, V>>,
    fn empty(): !HamtNode<K, V>;
    fn newEmpty(allocator: std.mem.Allocator): !RefBox<HamtNode<K, V>>;
    fn single(allocator: std.mem.Allocator, index: usize, entry: HamtEntry<K, V>): !RefBox<HamtNode<K, V>>;
    fn mergeValues(allocator: std.mem.Allocator, shift: usize, hash1: u64, kv1: KeyValue<K, V>, hash2: u64, kv2: KeyValue<K, V>): !RefBox<HamtNode<K, V>>;
    fn cloneShallow(): !HamtNode<K, V>;
    fn makeNodeMut(node_ref: &mut RefBox<HamtNode<K, V>>, allocator: std.mem.Allocator): !&mut HamtNode<K, V>;
    fn makeCollisionMut(col_ref: &mut RefBox<CollisionNode<K, V>>, allocator: std.mem.Allocator): !&mut CollisionNode<K, V>;
    fn releaseNode(node_ref: &mut RefBox<HamtNode<K, V>>, allocator: std.mem.Allocator);
    fn slotCount(): usize;
    fn isEmpty(): bool;
    fn getAt(root: &HamtNode<K, V>, hash: u64, shift_start: usize, key: K): (&KeyValue<K, V>)?;
    fn getMutAt(node_ref: &mut RefBox<HamtNode<K, V>>, allocator: std.mem.Allocator, hash: u64, shift_start: usize, key: K): !(&mut KeyValue<K, V>)?;
    fn insertAt(node_ref: &mut RefBox<HamtNode<K, V>>, allocator: std.mem.Allocator, hash: u64, shift: usize, kv: KeyValue<K, V>): !KeyValue<K, V>?;
    fn removeAt(node_ref: &mut RefBox<HamtNode<K, V>>, allocator: std.mem.Allocator, hash: u64, shift: usize, key: K): !KeyValue<K, V>?;
    fn popAny(node_ref: &mut RefBox<HamtNode<K, V>>, allocator: std.mem.Allocator): !KeyValue<K, V>?;
}

export class HamtIterFrame {
    node: &HamtNode<K, V>,
    next_slot: usize?,
}

export class HamtIter {
    stack: [HASH_MAX_DEPTH + 2]HamtIterFrame<K, V>,
    depth: usize,
    active_collision: (&CollisionNode<K, V>)?,
    collision_idx: usize,
    remaining: usize,
    fn empty(): HamtIter<K, V>;
    fn new(root: &HamtNode<K, V>, count: usize): HamtIter<K, V>;
    fn next(_: auto): (&KeyValue<K, V>)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class HamtMergeResult {
    root: RefBox<HamtNode<K, V>>?,
    len: usize,
}

export class HamtMergeOps {
    fn countEntries(node: &HamtNode<K, V>): usize;
    fn nodeEql(a: &RefBox<HamtNode<K, V>>, b: &RefBox<HamtNode<K, V>>): bool;
    fn unionRoots(allocator: std.mem.Allocator, left_opt: RefBox<HamtNode<K, V>>?, left_len: usize, right_opt: RefBox<HamtNode<K, V>>?, right_len: usize): !HamtMergeResult<K, V>;
    fn intersectRoots(allocator: std.mem.Allocator, left_opt: RefBox<HamtNode<K, V>>?, left_len: usize, right_opt: RefBox<HamtNode<K, V>>?, right_len: usize): !HamtMergeResult<K, V>;
    fn diffRoots(allocator: std.mem.Allocator, left_opt: RefBox<HamtNode<K, V>>?, left_len: usize, right_opt: RefBox<HamtNode<K, V>>?, right_len: usize): !HamtMergeResult<K, V>;
    fn symDiffRoots(allocator: std.mem.Allocator, left_opt: RefBox<HamtNode<K, V>>?, left_len: usize, right_opt: RefBox<HamtNode<K, V>>?, right_len: usize): !HamtMergeResult<K, V>;
}

export enum BTreeInsertStatus {
    Added,
    Replaced,
    Split
}

export class BTreeInsertResult {
    status: BTreeInsertStatus,
    replaced: KeyValue<K, V>?,
    median: KeyValue<K, V>?,
    right: RefBox<BTreeNode<K, V>>?,
}

export class BTreeSplitResult {
    left: RefBox<BTreeNode<K, V>>?,
    left_len: usize,
    middle: KeyValue<K, V>?,
    right: RefBox<BTreeNode<K, V>>?,
    right_len: usize,
}

export class BTreeNode {
    keys: Chunk<KeyValue<K, V>>,
    children: Chunk<RefBox<BTreeNode<K, V> >>,
    fn empty(): !BTreeNode<K, V>;
    fn newEmpty(allocator: std.mem.Allocator): !RefBox<BTreeNode<K, V>>;
    fn newUnit(allocator: std.mem.Allocator, kv: KeyValue<K, V>): !RefBox<BTreeNode<K, V>>;
    fn newFromSplit(allocator: std.mem.Allocator, left: RefBox<BTreeNode<K, V>>, median: KeyValue<K, V>, right: RefBox<BTreeNode<K, V>>): !RefBox<BTreeNode<K, V>>;
    fn cloneShallow(): !BTreeNode<K, V>;
    fn makeNodeMut(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !&mut BTreeNode<K, V>;
    fn releaseNode(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator);
    fn isLeaf(): bool;
    fn hasRoom(): bool;
    fn tooSmall(): bool;
    fn canLend(): bool;
    fn searchKey(key: K): SearchResult;
    fn minAt(root: &BTreeNode<K, V>): (&KeyValue<K, V>)?;
    fn maxAt(root: &BTreeNode<K, V>): (&KeyValue<K, V>)?;
    fn minMutAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !(&mut KeyValue<K, V>)?;
    fn maxMutAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !(&mut KeyValue<K, V>)?;
    fn lookupAt(root: &BTreeNode<K, V>, key: K): (&KeyValue<K, V>)?;
    fn lookupMutAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator, key: K): !(&mut KeyValue<K, V>)?;
    fn lookupPrevAt(root: &BTreeNode<K, V>, key: K): (&KeyValue<K, V>)?;
    fn lookupNextAt(root: &BTreeNode<K, V>, key: K): (&KeyValue<K, V>)?;
    fn insertAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator, kv: KeyValue<K, V>): !BTreeInsertResult<K, V>;
    fn splitFullLeaf(node: &mut BTreeNode<K, V>, allocator: std.mem.Allocator, insert_idx: usize, kv: KeyValue<K, V>): !BTreeInsertResult<K, V>;
    fn splitFullInternal(node: &mut BTreeNode<K, V>, allocator: std.mem.Allocator, insert_idx: usize, promoted_key: KeyValue<K, V>, promoted_right_child: RefBox<BTreeNode<K, V>>): !BTreeInsertResult<K, V>;
    fn insertRoot(root_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator, kv: KeyValue<K, V>): !KeyValue<K, V>?;
    fn rebalanceChild(parent: &mut BTreeNode<K, V>, allocator: std.mem.Allocator, child_idx: usize): !void;
    fn removeMinAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !KeyValue<K, V>?;
    fn removeMaxAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !KeyValue<K, V>?;
    fn removeAt(node_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator, key: K): !KeyValue<K, V>?;
    fn collapseRoot(root_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator);
    fn removeRoot(root_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator, key: K): !KeyValue<K, V>?;
    fn removeMinRoot(root_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !KeyValue<K, V>?;
    fn removeMaxRoot(root_ref: &mut RefBox<BTreeNode<K, V>>, allocator: std.mem.Allocator): !KeyValue<K, V>?;
}

export class BTreeIterFrame {
    node: &BTreeNode<K, V>,
    index: usize,
}

export class BTreeIter {
    fwd_stack: [BTREE_MAX_DEPTH]BTreeIterFrame<K, V>,
    fwd_depth: usize,
    bwd_stack: [BTREE_MAX_DEPTH]BTreeIterFrame<K, V>,
    bwd_depth: usize,
    remaining: usize,
    fn empty(): BTreeIter<K, V>;
    fn new(root: &BTreeNode<K, V>, count: usize): BTreeIter<K, V>;
    fn pushLeftSpine(_: auto, start_node: &BTreeNode<K, V>);
    fn pushRightSpine(_: auto, start_node: &BTreeNode<K, V>);
    fn next(_: auto): (&KeyValue<K, V>)?;
    fn nextBack(_: auto): (&KeyValue<K, V>)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class BTreeRangedIter {
    inner: BTreeIter<K, V>,
    range: KeyRange<K>,
    done: bool,
    fn new(root: &BTreeNode<K, V>, total_count: usize, range: KeyRange<K>): BTreeRangedIter<K, V>;
    fn next(_: auto): (&KeyValue<K, V>)?;
    fn nextBack(_: auto): (&KeyValue<K, V>)?;
}

export class BTreeNodeOps {
    fn countEntries(node: &BTreeNode<K, V>): usize;
    fn height(node: &BTreeNode<K, V>): usize;
    fn nodeCount(node: &BTreeNode<K, V>): usize;
    fn fromSortedSlice(allocator: std.mem.Allocator, sorted: &[]KeyValue<K, V>): !RefBox<BTreeNode<K, V>>?;
    fn treeEql(a: &RefBox<BTreeNode<K, V>>, b: &RefBox<BTreeNode<K, V>>): bool;
    fn collectRange(allocator: std.mem.Allocator, root: &BTreeNode<K, V>, range: KeyRange<K>, out: &mut std.ArrayListUnmanaged(KeyValue<K, V>)): !void;
    fn selectNth(root: &BTreeNode<K, V>, target_rank: usize): (&KeyValue<K, V>)?;
    fn countLessThan(root: &BTreeNode<K, V>, key: K): usize;
    fn isStrictlySorted(root: &BTreeNode<K, V>): bool;
    fn deepClone(allocator: std.mem.Allocator, root: &BTreeNode<K, V>): !RefBox<BTreeNode<K, V>>;
}

export class RrbNodeStats {
    total_elements: usize,
    total_nodes: usize,
    leaf_count: usize,
    internal_count: usize,
    relaxed_nodes: usize,
    max_depth: usize,
}

export class RrbVerifier {
    fn verify(root: &RrbNode<A>): !usize;
    fn stats(root: &RrbNode<A>): RrbNodeStats;
    fn collectStats(node: &RrbNode<A>, depth: usize, out: &mut RrbNodeStats);
}

export class HamtNodeStats {
    total_entries: usize,
    total_nodes: usize,
    collision_buckets: usize,
    max_depth: usize,
}

export class HamtVerifier {
    fn verify(root: &HamtNode<K, V>): !usize;
    fn verifyAt(node: &HamtNode<K, V>, shift: usize): !usize;
    fn stats(root: &HamtNode<K, V>): HamtNodeStats;
    fn collectStats(node: &HamtNode<K, V>, depth: usize, out: &mut HamtNodeStats);
}

export class BTreeNodeStats {
    total_entries: usize,
    total_nodes: usize,
    leaf_nodes: usize,
    internal_nodes: usize,
    height: usize,
}

export class BTreeVerifier {
    fn verify(root: &BTreeNode<K, V>): !usize;
    fn verifySubtree(node: &BTreeNode<K, V>, is_root: bool, total: &mut usize): !usize;
    fn stats(root: &BTreeNode<K, V>): BTreeNodeStats;
    fn collectStats(node: &BTreeNode<K, V>, out: &mut BTreeNodeStats): usize;
}

export enum VectorReprKind {
    Inline,
    Single,
    Full
}

export class VectorStorage {
    kind: VectorReprKind,
    total_len: usize,
    inline_chunk: Chunk<A>,
    front_chunk: RefBox<Chunk<A>>?,
    middle_tree: RefBox<RrbNode<A>>?,
    back_chunk: RefBox<Chunk<A>>?,
    allocator: std.mem.Allocator,
    fn empty(allocator: std.mem.Allocator): VectorStorage<A>;
    fn cloneStorage(): VectorStorage<A>;
    fn releaseStorage(_: auto);
    fn makeFrontMut(_: auto): !&mut Chunk<A>;
    fn makeBackMut(_: auto): !&mut Chunk<A>;
    fn lookupChunkAt(storage: &VectorStorage<A>, index: usize): !RrbChunkLookup<A>;
    fn lookupChunkMut(_: auto, index: usize): !RrbChunkLookupMut<A>;
}

export class FocusSplitResult {
    left: Focus<A>,
    right: Focus<A>,
}

export class FocusMutSplitResult {
    left: FocusMut<A>,
    right: FocusMut<A>,
}

export class Focus {
    storage: &VectorStorage<A>,
    view_start: usize,
    view_end: usize,
    cached_chunk: (&Chunk<A>)?,
    cached_start: usize,
    cached_end: usize,
    fn new(storage: &VectorStorage<A>): Focus<A>;
    fn slice(storage: &VectorStorage<A>, start: usize, end: usize): !Focus<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(_: auto, idx: usize): (&A)?;
    fn index(_: auto, idx: usize): !A;
    fn chunkAt(_: auto, idx: usize): !RrbChunkLookup<A>;
    fn narrow(_: auto, start: usize, end: usize): !void;
    fn splitAt(mid: usize): !FocusSplitResult<A>;
    fn iter(): FocusIter<A>;
}

export class FocusIter {
    focus: Focus<A>,
    front: usize,
    back: usize,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class FocusMut {
    storage: &mut VectorStorage<A>,
    view_start: usize,
    view_end: usize,
    cached_chunk: (&mut Chunk<A>)?,
    cached_start: usize,
    cached_end: usize,
    fn new(storage: &mut VectorStorage<A>): FocusMut<A>;
    fn slice(storage: &mut VectorStorage<A>, start: usize, end: usize): !FocusMut<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn get(_: auto, idx: usize): (&A)?;
    fn getMut(_: auto, idx: usize): !(&mut A)?;
    fn index(_: auto, idx: usize): !A;
    fn set(_: auto, idx: usize, value: A): !A;
    fn swap(_: auto, a: usize, b: usize): !void;
    fn narrow(_: auto, start: usize, end: usize): !void;
    fn splitAt(_: auto, mid: usize): !FocusMutSplitResult<A>;
    fn unmut(): Focus<A>;
}

export class Xoshiro256Plus {
    s: [4]u64,
    fn seedFromU64(seed: u64): Xoshiro256Plus;
    fn nextU64(_: auto): u64;
    fn genRange(_: auto, min: usize, max: usize): usize;
}

export class VectorSorter {
    fn quicksort(focus: &mut FocusMut<A>): !void;
    fn quicksortBy(focus: &mut FocusMut<A>, cmp_fn: (A, A) => Ordering): !void;
    fn isSorted(focus: &mut Focus<A>): bool;
    fn isSortedBy(focus: &mut Focus<A>, cmp_fn: (A, A) => Ordering): bool;
    fn insertionSort(focus: &mut FocusMut<A>, cmp_fn: (A, A) => Ordering): !void;
    fn doQuicksort(vec: &mut FocusMut<A>, cmp_fn: (A, A) => Ordering, rng: &mut Xoshiro256Plus): !void;
}

export class VectorPool {
    chunk_pool: Pool<Chunk<A>>,
    node_pool: Pool<RrbNode<A>>,
    fn new(size: usize): VectorPool<A>;
    fn withAllocator(allocator: std.mem.Allocator, size: usize): VectorPool<A>;
    fn default(): VectorPool<A>;
    fn fill(_: auto): !void;
    fn poolSize(): usize;
    fn deinit(_: auto);
}

export class Vector {
    storage: VectorStorage<A>,
    fn new(): Vector<A>;
    fn withAllocator(allocator: std.mem.Allocator): Vector<A>;
    fn default(): Vector<A>;
    fn unit(value: A): Vector<A>;
    fn unitWithAllocator(allocator: std.mem.Allocator, value: A): Vector<A>;
    fn fromSlice(items: &[]A): !Vector<A>;
    fn fromSliceWithAllocator(allocator: std.mem.Allocator, items: &[]A): !Vector<A>;
    fn fromRrbTree(allocator: std.mem.Allocator, root_in: RefBox<RrbNode<A>>): !Vector<A>;
    fn clone(): Vector<A>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn isInline(): bool;
    fn ptrEq(other: &Vector<A>): bool;
    fn promoteToFull(_: auto): !void;
    fn promoteToFullRight(_: auto): !void;
    fn pushBack(_: auto, value: A): !void;
    fn pushFront(_: auto, value: A): !void;
    fn popBack(_: auto): !A?;
    fn popFront(_: auto): !A?;
    fn get(_: auto, index: usize): (&A)?;
    fn getMut(_: auto, index: usize): !(&mut A)?;
    fn at(_: auto, index: usize): !A;
    fn set(_: auto, index: usize, value: A): !A;
    fn swap(_: auto, a: usize, b: usize): !void;
    fn front(_: auto): (&A)?;
    fn head(_: auto): (&A)?;
    fn back(_: auto): (&A)?;
    fn last(_: auto): (&A)?;
    fn frontMut(_: auto): !(&mut A)?;
    fn backMut(_: auto): !(&mut A)?;
    fn intoUnifiedTree(_: auto): !RefBox<RrbNode<A>>;
    fn splitOff(_: auto, index: usize): !Vector<A>;
    fn append(_: auto, other: &mut Vector<A>): !void;
    fn insert(_: auto, index: usize, value: A): !void;
    fn insertOrd(_: auto, value: A): !void;
    fn insertOrdBy(_: auto, value: A, cmp_fn: (A, A) => Ordering): !void;
    fn remove(_: auto, index: usize): !A;
    fn slice(_: auto, bounds: RangeBounds): !Vector<A>;
    fn skip(_: auto, count: usize): !Vector<A>;
    fn take(_: auto, count: usize): !Vector<A>;
    fn truncate(_: auto, new_len: usize): !void;
    fn retain(_: auto, pred: (A) => bool): !void;
    fn reverse(_: auto): !void;
    fn focus(_: auto): Focus<A>;
    fn focusMut(_: auto): FocusMut<A>;
    fn sort(_: auto): !void;
    fn sortBy(_: auto, cmp_fn: (A, A) => Ordering): !void;
    fn isSorted(_: auto): bool;
    fn isSortedBy(_: auto, cmp_fn: (A, A) => Ordering): bool;
    fn binarySearch(_: auto, target: A): SearchResult;
    fn binarySearchBy(_: auto, target: A, cmp_fn: (A, A) => Ordering): SearchResult;
    fn indexOf(_: auto, target: A): usize?;
    fn contains(_: auto, target: A): bool;
    fn startsWith(_: auto, prefix: &[]A): bool;
    fn endsWith(_: auto, suffix: &[]A): bool;
    fn eql(_: auto, other: &Vector<A>): bool;
    fn cmp(_: auto, other: &Vector<A>): Ordering;
    fn iter(_: auto): VectorIter<A>;
    fn iterMut(_: auto): VectorIterMut<A>;
    fn toArrayList(_: auto, allocator: std.mem.Allocator): !std.ArrayListUnmanaged(A);
}

export class VectorIter {
    focus: Focus<A>,
    front: usize,
    back: usize,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class VectorIterMut {
    focus: FocusMut<A>,
    front: usize,
    back: usize,
    fn next(_: auto): !(&mut A)?;
    fn nextBack(_: auto): !(&mut A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class VectorPair {
    first: A,
    second: B,
    fn new(first: A, second: B): VectorPair<A, B>;
}

export class VectorPartition {
    matched: Vector<A>,
    unmatched: Vector<A>,
}

export class VectorUnzipResult {
    left: Vector<A>,
    right: Vector<B>,
}

export class VectorConsumingIter {
    vec: Vector<A>,
    fn new(vec: Vector<A>): VectorConsumingIter<A>;
    fn next(_: auto): !A?;
    fn nextBack(_: auto): !A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class VectorDrain {
    drained: Vector<A>,
    fn new(vec: &mut Vector<A>, bounds: RangeBounds): !VectorDrain<A>;
    fn next(_: auto): !A?;
    fn nextBack(_: auto): !A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class VectorChunks {
    source: &mut Vector<A>,
    chunk_size: usize,
    offset: usize,
    fn new(source: &mut Vector<A>, chunk_size: usize): !VectorChunks<A>;
    fn next(_: auto): !Vector<A>?;
    fn len(): usize;
}

export class VectorWindows {
    source: &mut Vector<A>,
    window_size: usize,
    offset: usize,
    fn new(source: &mut Vector<A>, window_size: usize): !VectorWindows<A>;
    fn next(_: auto): !Vector<A>?;
    fn len(): usize;
}

export class VectorOps {
    fn repeat(allocator: std.mem.Allocator, value: A, count: usize): !Vector<A>;
    fn fill(vec: &mut Vector<A>, value: A): !void;
    fn extendFromSlice(vec: &mut Vector<A>, items: &[]A): !void;
    fn prependFromSlice(vec: &mut Vector<A>, items: &[]A): !void;
    fn filter(vec: &mut Vector<A>, pred: (A) => bool): !Vector<A>;
    fn partition(vec: &mut Vector<A>, pred: (A) => bool): !VectorPartition<A>;
    fn dedup(vec: &mut Vector<A>): !Vector<A>;
    fn dedupBy(vec: &mut Vector<A>, same_fn: (A, A) => bool): !Vector<A>;
    fn rotateLeft(vec: &mut Vector<A>, k: usize): !void;
    fn rotateRight(vec: &mut Vector<A>, k: usize): !void;
    fn splice(vec: &mut Vector<A>, bounds: RangeBounds, replacement: &mut Vector<A>): !Vector<A>;
    fn takeWhile(vec: &mut Vector<A>, pred: (A) => bool): !Vector<A>;
    fn skipWhile(vec: &mut Vector<A>, pred: (A) => bool): !Vector<A>;
    fn reduce(vec: &mut Vector<A>, combine: (A, A) => A): !A?;
    fn any(vec: &mut Vector<A>, pred: (A) => bool): bool;
    fn all(vec: &mut Vector<A>, pred: (A) => bool): bool;
    fn find(vec: &mut Vector<A>, pred: (A) => bool): A?;
    fn position(vec: &mut Vector<A>, pred: (A) => bool): usize?;
    fn rposition(vec: &mut Vector<A>, pred: (A) => bool): usize?;
    fn countWhere(vec: &mut Vector<A>, pred: (A) => bool): usize;
    fn parFilter(vec: &mut Vector<A>, pred: (A) => bool): !Vector<A>;
    fn parAny(vec: &mut Vector<A>, pred: (A) => bool): bool;
    fn parAll(vec: &mut Vector<A>, pred: (A) => bool): bool;
    fn parCount(vec: &mut Vector<A>, pred: (A) => bool): usize;
}

export class VectorMapOps {
    fn map(vec: &mut Vector<A>, f: (A) => B): !Vector<B>;
    fn filterMap(vec: &mut Vector<A>, f: (A) => B?): !Vector<B>;
    fn fold(vec: &mut Vector<A>, init: B, f: (B, A) => B): !B;
    fn foldRight(vec: &mut Vector<A>, init: B, f: (A, B) => B): !B;
    fn zip(left: &mut Vector<A>, right: &mut Vector<B>): !Vector<VectorPair<A, B>>;
    fn unzip(pairs: &mut Vector<VectorPair<A, B>>): !VectorUnzipResult<A, B>;
    fn parMap(vec: &mut Vector<A>, f: (A) => B): !Vector<B>;
    fn parFold(vec: &mut Vector<A>, init: B, f: (B, A) => B): !B;
}

export class VectorCursor {
    focus: Focus<A>,
    pos: usize,
    fn atStart(vec: &mut Vector<A>): VectorCursor<A>;
    fn atEnd(vec: &mut Vector<A>): VectorCursor<A>;
    fn atIndex(vec: &mut Vector<A>, index: usize): VectorCursor<A>;
    fn position(): usize;
    fn len(): usize;
    fn isValid(): bool;
    fn remainingBefore(): usize;
    fn remainingAfter(): usize;
    fn peek(_: auto): (&A)?;
    fn peekPrev(_: auto): (&A)?;
    fn peekNext(_: auto): (&A)?;
    fn moveNext(_: auto): (&A)?;
    fn movePrev(_: auto): (&A)?;
    fn seekTo(_: auto, index: usize): !void;
    fn advanceBy(_: auto, delta: usize);
    fn rewindBy(_: auto, delta: usize);
}

export class VectorCursorMut {
    vec: &mut Vector<A>,
    pos: usize,
    fn atStart(vec: &mut Vector<A>): VectorCursorMut<A>;
    fn atEnd(vec: &mut Vector<A>): VectorCursorMut<A>;
    fn atIndex(vec: &mut Vector<A>, index: usize): VectorCursorMut<A>;
    fn position(): usize;
    fn len(): usize;
    fn isValid(): bool;
    fn peek(_: auto): (&A)?;
    fn peekMut(_: auto): !(&mut A)?;
    fn replaceCurrent(_: auto, value: A): !A;
    fn insertBefore(_: auto, value: A): !void;
    fn insertHere(_: auto, value: A): !void;
    fn removeCurrent(_: auto): !A;
    fn splitHere(_: auto): !Vector<A>;
    fn stepForward(_: auto): bool;
    fn stepBackward(_: auto): bool;
}

export class VectorBuilder {
    vec: Vector<A>,
    fn new(): VectorBuilder<A>;
    fn withAllocator(allocator: std.mem.Allocator): VectorBuilder<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, value: A): !void;
    fn pushFront(_: auto, value: A): !void;
    fn pushSlice(_: auto, items: &[]A): !void;
    fn pushRepeat(_: auto, value: A, count: usize): !void;
    fn build(_: auto): Vector<A>;
    fn deinit(_: auto);
}

export class VectorHistory {
    versions: std.ArrayListUnmanaged(Vector<A>),
    cursor: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, initial: Vector<A>): !VectorHistory<A>;
    fn current(_: auto): &mut Vector<A>;
    fn version(): usize;
    fn versionCount(): usize;
    fn commit(_: auto, snapshot: Vector<A>): !void;
    fn undo(_: auto): bool;
    fn redo(_: auto): bool;
    fn deinit(_: auto);
}

export class HashMapPool {
    node_pool: Pool<HamtNode<K, V>>,
    fn new(size: usize): HashMapPool<K, V>;
    fn withAllocator(allocator: std.mem.Allocator, size: usize): HashMapPool<K, V>;
    fn default(): HashMapPool<K, V>;
    fn fill(_: auto): !void;
    fn poolSize(): usize;
    fn deinit(_: auto);
}

export enum HashMapDiffKind {
    Insert,
    Update,
    Remove
}

export class HashMapDiffItem {
    kind: HashMapDiffKind,
    key: K,
    old_value: V?,
    new_value: V?,
}

export class HashMapDiffIter {
    items: std.ArrayListUnmanaged(HashMapDiffItem<K, V>),
    index: usize,
    allocator: std.mem.Allocator,
    fn next(_: auto): HashMapDiffItem<K, V>?;
    fn len(): usize;
    fn deinit(_: auto);
}

export class HashMapEntry {
    map: &mut ImHashMap<K, V>,
    key: K,
    occupied: bool,
    fn isOccupied(): bool;
    fn isVacant(): bool;
    fn orInsert(_: auto, default_val: V): !&mut V;
    fn orInsertWith(_: auto, default_fn: () => V): !&mut V;
    fn andModify(_: auto, f: (&mut V) => void): !&mut HashMapEntry<K, V>;
    fn insertEntry(_: auto, value: V): !V?;
    fn removeEntry(_: auto): !V?;
}

export class HashMapKeys {
    inner: HamtIter<K, V>,
    fn next(_: auto): (&K)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class HashMapValues {
    inner: HamtIter<K, V>,
    fn next(_: auto): (&V)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class ImHashMap {
    size: usize,
    root: RefBox<HamtNode<K, V>>?,
    allocator: std.mem.Allocator,
    fn new(): ImHashMap<K, V>;
    fn withAllocator(allocator: std.mem.Allocator): ImHashMap<K, V>;
    fn default(): ImHashMap<K, V>;
    fn unit(key: K, value: V): !ImHashMap<K, V>;
    fn fromSlice(pairs: &[]KeyValue<K, V>): !ImHashMap<K, V>;
    fn fromSliceWithAllocator(allocator: std.mem.Allocator, pairs: &[]KeyValue<K, V>): !ImHashMap<K, V>;
    fn clone(): ImHashMap<K, V>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn ptrEq(other: &ImHashMap<K, V>): bool;
    fn get(key: K): (&V)?;
    fn getKeyValue(key: K): (&KeyValue<K, V>)?;
    fn getMut(_: auto, key: K): !(&mut V)?;
    fn containsKey(key: K): bool;
    fn insert(_: auto, key: K, value: V): !V?;
    fn remove(_: auto, key: K): !V?;
    fn removeWithKey(_: auto, key: K): !KeyValue<K, V>?;
    fn pop(_: auto): !KeyValue<K, V>?;
    fn update(key: K, value: V): !ImHashMap<K, V>;
    fn without(key: K): !ImHashMap<K, V>;
    fn alter(_: auto, key: K, f: (V?) => V?): !void;
    fn updateWithKey(_: auto, key: K, f: (K, V?) => V?): !void;
    fn entry(_: auto, key: K): HashMapEntry<K, V>;
    fn unionMap(other: &ImHashMap<K, V>): !ImHashMap<K, V>;
    fn unionWith(other: &ImHashMap<K, V>, combine: (V, V) => V): !ImHashMap<K, V>;
    fn unionWithKey(other: &ImHashMap<K, V>, combine: (K, V, V) => V): !ImHashMap<K, V>;
    fn unions(maps: &[]ImHashMap<K, V>): !ImHashMap<K, V>;
    fn relativeComplement(other: &ImHashMap<K, V>): !ImHashMap<K, V>;
    fn symmetricDifference(other: &ImHashMap<K, V>): !ImHashMap<K, V>;
    fn difference(other: &ImHashMap<K, V>): !ImHashMap<K, V>;
    fn symmetricDifferenceWith(other: &ImHashMap<K, V>, combine: (V, V) => V?): !ImHashMap<K, V>;
    fn intersection(other: &ImHashMap<K, V>): !ImHashMap<K, V>;
    fn intersectionWith(other: &ImHashMap<K, V>, combine: (V, V) => V): !ImHashMap<K, V>;
    fn intersectionWithKey(other: &ImHashMap<K, V>, combine: (K, V, V) => V): !ImHashMap<K, V>;
    fn isSubmap(other: &ImHashMap<K, V>): bool;
    fn isSubmapBy(other: &ImHashMap<K, V>, cmp_val: (V, V) => bool): bool;
    fn isProperSubmap(other: &ImHashMap<K, V>): bool;
    fn retain(_: auto, pred: (K, V) => bool): !void;
    fn iter(): HamtIter<K, V>;
    fn keys(): HashMapKeys<K, V>;
    fn values(): HashMapValues<K, V>;
    fn diff(other: &ImHashMap<K, V>): !HashMapDiffIter<K, V>;
    fn eql(other: &ImHashMap<K, V>): bool;
}

export class HashSetPool {
    inner: HashMapPool<A, u8>,
    fn new(size: usize): HashSetPool<A>;
    fn default(): HashSetPool<A>;
    fn fill(_: auto): !void;
    fn poolSize(): usize;
    fn deinit(_: auto);
}

export enum HashSetDiffKind {
    Insert,
    Remove
}

export class HashSetDiffItem {
    kind: HashSetDiffKind,
    value: A,
}

export class HashSetDiffIter {
    items: std.ArrayListUnmanaged(HashSetDiffItem<A>),
    index: usize,
    allocator: std.mem.Allocator,
    fn next(_: auto): HashSetDiffItem<A>?;
    fn len(): usize;
    fn deinit(_: auto);
}

export class HashSetIter {
    inner: HashMapKeys<A, u8>,
    fn next(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class ImHashSet {
    map: ImHashMap<A, u8>,
    fn new(): ImHashSet<A>;
    fn withAllocator(allocator: std.mem.Allocator): ImHashSet<A>;
    fn default(): ImHashSet<A>;
    fn unit(value: A): !ImHashSet<A>;
    fn fromSlice(items: &[]A): !ImHashSet<A>;
    fn fromSliceWithAllocator(allocator: std.mem.Allocator, items: &[]A): !ImHashSet<A>;
    fn clone(): ImHashSet<A>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn ptrEq(other: &ImHashSet<A>): bool;
    fn insert(_: auto, value: A): !A?;
    fn contains(value: A): bool;
    fn remove(_: auto, value: A): !A?;
    fn pop(_: auto): !A?;
    fn update(value: A): !ImHashSet<A>;
    fn without(value: A): !ImHashSet<A>;
    fn unionSet(other: &ImHashSet<A>): !ImHashSet<A>;
    fn unions(sets: &[]ImHashSet<A>): !ImHashSet<A>;
    fn intersection(other: &ImHashSet<A>): !ImHashSet<A>;
    fn difference(other: &ImHashSet<A>): !ImHashSet<A>;
    fn relativeComplement(other: &ImHashSet<A>): !ImHashSet<A>;
    fn symmetricDifference(other: &ImHashSet<A>): !ImHashSet<A>;
    fn isSubset(other: &ImHashSet<A>): bool;
    fn isProperSubset(other: &ImHashSet<A>): bool;
    fn isDisjoint(other: &ImHashSet<A>): bool;
    fn retain(_: auto, pred: (A) => bool): !void;
    fn iter(): HashSetIter<A>;
    fn diff(other: &ImHashSet<A>): !HashSetDiffIter<A>;
    fn eql(other: &ImHashSet<A>): bool;
}

export class HashMapPartition {
    matched: ImHashMap<K, V>,
    unmatched: ImHashMap<K, V>,
}

export class HashSetPartition {
    matched: ImHashSet<A>,
    unmatched: ImHashSet<A>,
}

export class HashMapConsumingIter {
    map: ImHashMap<K, V>,
    fn new(map: ImHashMap<K, V>): HashMapConsumingIter<K, V>;
    fn next(_: auto): !KeyValue<K, V>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class HashSetConsumingIter {
    set: ImHashSet<A>,
    fn new(set: ImHashSet<A>): HashSetConsumingIter<A>;
    fn next(_: auto): !A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class HashMapOps {
    fn filter(map: &ImHashMap<K, V>, pred: (K, V) => bool): !ImHashMap<K, V>;
    fn filterKeys(map: &ImHashMap<K, V>, pred: (K) => bool): !ImHashMap<K, V>;
    fn filterValues(map: &ImHashMap<K, V>, pred: (V) => bool): !ImHashMap<K, V>;
    fn partition(map: &ImHashMap<K, V>, pred: (K, V) => bool): !HashMapPartition<K, V>;
    fn extractIf(map: &mut ImHashMap<K, V>, pred: (K, V) => bool): !ImHashMap<K, V>;
    fn getOrDefault(map: &ImHashMap<K, V>, key: K, fallback: V): V;
    fn updateOrInsert(map: &mut ImHashMap<K, V>, key: K, initial: V, update_fn: (V) => V): !V;
    fn fromKeys(allocator: std.mem.Allocator, keys: &[]K, value_fn: (K) => V): !ImHashMap<K, V>;
    fn extendFromSlice(map: &mut ImHashMap<K, V>, pairs: &[]KeyValue<K, V>): !void;
    fn any(map: &ImHashMap<K, V>, pred: (K, V) => bool): bool;
    fn all(map: &ImHashMap<K, V>, pred: (K, V) => bool): bool;
    fn countWhere(map: &ImHashMap<K, V>, pred: (K, V) => bool): usize;
    fn keysToVector(map: &ImHashMap<K, V>): !Vector<K>;
    fn valuesToVector(map: &ImHashMap<K, V>): !Vector<V>;
    fn entriesToVector(map: &ImHashMap<K, V>): !Vector<KeyValue<K, V>>;
}

export class HashMapMapOps {
    fn mapValues(map: &ImHashMap<K, V>, f: (K, V) => W): !ImHashMap<K, W>;
    fn filterMap(map: &ImHashMap<K, V>, f: (K, V) => W?): !ImHashMap<K, W>;
    fn fold(map: &ImHashMap<K, V>, init: W, f: (W, K, V) => W): W;
}

export class HashSetOps {
    fn filter(set: &ImHashSet<A>, pred: (A) => bool): !ImHashSet<A>;
    fn partition(set: &ImHashSet<A>, pred: (A) => bool): !HashSetPartition<A>;
    fn isSuperset(a: &ImHashSet<A>, b: &ImHashSet<A>): bool;
    fn isProperSuperset(a: &ImHashSet<A>, b: &ImHashSet<A>): bool;
    fn extractIf(set: &mut ImHashSet<A>, pred: (A) => bool): !ImHashSet<A>;
    fn extendFromSlice(set: &mut ImHashSet<A>, items: &[]A): !void;
    fn any(set: &ImHashSet<A>, pred: (A) => bool): bool;
    fn all(set: &ImHashSet<A>, pred: (A) => bool): bool;
    fn countWhere(set: &ImHashSet<A>, pred: (A) => bool): usize;
    fn toVector(set: &ImHashSet<A>): !Vector<A>;
}

export class HashSetMapOps {
    fn map(set: &ImHashSet<A>, f: (A) => B): !ImHashSet<B>;
    fn filterMap(set: &ImHashSet<A>, f: (A) => B?): !ImHashSet<B>;
    fn fold(set: &ImHashSet<A>, init: B, f: (B, A) => B): B;
}

export class HashMapBuilder {
    map: ImHashMap<K, V>,
    fn new(): HashMapBuilder<K, V>;
    fn withAllocator(allocator: std.mem.Allocator): HashMapBuilder<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn put(_: auto, key: K, value: V): !void;
    fn putSlice(_: auto, pairs: &[]KeyValue<K, V>): !void;
    fn remove(_: auto, key: K): !void;
    fn build(_: auto): ImHashMap<K, V>;
    fn deinit(_: auto);
}

export class HashSetBuilder {
    set: ImHashSet<A>,
    fn new(): HashSetBuilder<A>;
    fn withAllocator(allocator: std.mem.Allocator): HashSetBuilder<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn add(_: auto, value: A): !void;
    fn addSlice(_: auto, items: &[]A): !void;
    fn remove(_: auto, value: A): !void;
    fn build(_: auto): ImHashSet<A>;
    fn deinit(_: auto);
}

export class HashMapHistory {
    versions: std.ArrayListUnmanaged(ImHashMap<K, V>),
    cursor: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, initial: ImHashMap<K, V>): !HashMapHistory<K, V>;
    fn current(_: auto): &mut ImHashMap<K, V>;
    fn version(): usize;
    fn versionCount(): usize;
    fn commit(_: auto, snapshot: ImHashMap<K, V>): !void;
    fn undo(_: auto): bool;
    fn redo(_: auto): bool;
    fn deinit(_: auto);
}

export class HashSetHistory {
    versions: std.ArrayListUnmanaged(ImHashSet<A>),
    cursor: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, initial: ImHashSet<A>): !HashSetHistory<A>;
    fn current(_: auto): &mut ImHashSet<A>;
    fn version(): usize;
    fn versionCount(): usize;
    fn commit(_: auto, snapshot: ImHashSet<A>): !void;
    fn undo(_: auto): bool;
    fn redo(_: auto): bool;
    fn deinit(_: auto);
}

export class HashMapMerge3Result {
    merged: ImHashMap<K, V>,
    conflict_count: usize,
}

export class HashMapMerger {
    fn merge3(base: &ImHashMap<K, V>, ours: &ImHashMap<K, V>, theirs: &ImHashMap<K, V>, resolve: (K, V, V) => V): !HashMapMerge3Result<K, V>;
}

export class OrdMapPool {
    node_pool: Pool<BTreeNode<K, V>>,
    fn new(size: usize): OrdMapPool<K, V>;
    fn withAllocator(allocator: std.mem.Allocator, size: usize): OrdMapPool<K, V>;
    fn default(): OrdMapPool<K, V>;
    fn fill(_: auto): !void;
    fn poolSize(): usize;
    fn deinit(_: auto);
}

export enum OrdMapDiffKind {
    Insert,
    Update,
    Remove
}

export class OrdMapDiffItem {
    kind: OrdMapDiffKind,
    key: K,
    old_value: V?,
    new_value: V?,
}

export class OrdMapDiffIter {
    items: std.ArrayListUnmanaged(OrdMapDiffItem<K, V>),
    index: usize,
    allocator: std.mem.Allocator,
    fn next(_: auto): OrdMapDiffItem<K, V>?;
    fn len(): usize;
    fn deinit(_: auto);
}

export class OrdMapSplitResult {
    left: OrdMap<K, V>,
    right: OrdMap<K, V>,
}

export class OrdMapSplitLookupResult {
    left: OrdMap<K, V>,
    middle: V?,
    right: OrdMap<K, V>,
}

export class OrdMapEntry {
    map: &mut OrdMap<K, V>,
    key: K,
    occupied: bool,
    fn isOccupied(): bool;
    fn isVacant(): bool;
    fn orInsert(_: auto, default_val: V): !&mut V;
    fn orInsertWith(_: auto, default_fn: () => V): !&mut V;
    fn andModify(_: auto, f: (&mut V) => void): !&mut OrdMapEntry<K, V>;
    fn insertEntry(_: auto, value: V): !V?;
    fn removeEntry(_: auto): !V?;
}

export class OrdMapKeys {
    inner: BTreeIter<K, V>,
    fn next(_: auto): (&K)?;
    fn nextBack(_: auto): (&K)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class OrdMapValues {
    inner: BTreeIter<K, V>,
    fn next(_: auto): (&V)?;
    fn nextBack(_: auto): (&V)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class OrdMap {
    size: usize,
    root: RefBox<BTreeNode<K, V>>?,
    allocator: std.mem.Allocator,
    fn new(): OrdMap<K, V>;
    fn withAllocator(allocator: std.mem.Allocator): OrdMap<K, V>;
    fn default(): OrdMap<K, V>;
    fn unit(key: K, value: V): !OrdMap<K, V>;
    fn fromSlice(pairs: &[]KeyValue<K, V>): !OrdMap<K, V>;
    fn fromSliceWithAllocator(allocator: std.mem.Allocator, pairs: &[]KeyValue<K, V>): !OrdMap<K, V>;
    fn clone(): OrdMap<K, V>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn ptrEq(other: &OrdMap<K, V>): bool;
    fn get(key: K): (&V)?;
    fn getKeyValue(key: K): (&KeyValue<K, V>)?;
    fn getMut(_: auto, key: K): !(&mut V)?;
    fn getPrev(key: K): (&KeyValue<K, V>)?;
    fn getNext(key: K): (&KeyValue<K, V>)?;
    fn containsKey(key: K): bool;
    fn getMin(): (&KeyValue<K, V>)?;
    fn getMax(): (&KeyValue<K, V>)?;
    fn getMinMut(_: auto): !(&mut KeyValue<K, V>)?;
    fn getMaxMut(_: auto): !(&mut KeyValue<K, V>)?;
    fn insert(_: auto, key: K, value: V): !V?;
    fn remove(_: auto, key: K): !V?;
    fn removeWithKey(_: auto, key: K): !KeyValue<K, V>?;
    fn removeMinWithKey(_: auto): !KeyValue<K, V>?;
    fn removeMaxWithKey(_: auto): !KeyValue<K, V>?;
    fn removeMin(_: auto): !V?;
    fn removeMax(_: auto): !V?;
    fn update(key: K, value: V): !OrdMap<K, V>;
    fn without(key: K): !OrdMap<K, V>;
    fn alter(_: auto, key: K, f: (V?) => V?): !void;
    fn updateWithKey(_: auto, key: K, f: (K, V?) => V?): !void;
    fn entry(_: auto, key: K): OrdMapEntry<K, V>;
    fn split(pivot: K): !OrdMapSplitResult<K, V>;
    fn splitLookup(pivot: K): !OrdMapSplitLookupResult<K, V>;
    fn range(bounds: KeyRange<K>): BTreeRangedIter<K, V>;
    fn unionMap(other: &OrdMap<K, V>): !OrdMap<K, V>;
    fn unionWith(other: &OrdMap<K, V>, combine: (V, V) => V): !OrdMap<K, V>;
    fn unionWithKey(other: &OrdMap<K, V>, combine: (K, V, V) => V): !OrdMap<K, V>;
    fn unions(maps: &[]OrdMap<K, V>): !OrdMap<K, V>;
    fn relativeComplement(other: &OrdMap<K, V>): !OrdMap<K, V>;
    fn difference(other: &OrdMap<K, V>): !OrdMap<K, V>;
    fn symmetricDifference(other: &OrdMap<K, V>): !OrdMap<K, V>;
    fn symmetricDifferenceWith(other: &OrdMap<K, V>, combine: (V, V) => V?): !OrdMap<K, V>;
    fn intersection(other: &OrdMap<K, V>): !OrdMap<K, V>;
    fn intersectionWith(other: &OrdMap<K, V>, combine: (V, V) => V): !OrdMap<K, V>;
    fn intersectionWithKey(other: &OrdMap<K, V>, combine: (K, V, V) => V): !OrdMap<K, V>;
    fn isSubmap(other: &OrdMap<K, V>): bool;
    fn isSubmapBy(other: &OrdMap<K, V>, cmp_val: (V, V) => bool): bool;
    fn isProperSubmap(other: &OrdMap<K, V>): bool;
    fn retain(_: auto, pred: (K, V) => bool): !void;
    fn iter(): BTreeIter<K, V>;
    fn keys(): OrdMapKeys<K, V>;
    fn values(): OrdMapValues<K, V>;
    fn diff(other: &OrdMap<K, V>): !OrdMapDiffIter<K, V>;
    fn eql(other: &OrdMap<K, V>): bool;
    fn cmp(other: &OrdMap<K, V>): Ordering;
}

export class OrdSetPool {
    inner: OrdMapPool<A, u8>,
    fn new(size: usize): OrdSetPool<A>;
    fn default(): OrdSetPool<A>;
    fn fill(_: auto): !void;
    fn poolSize(): usize;
    fn deinit(_: auto);
}

export enum OrdSetDiffKind {
    Insert,
    Remove
}

export class OrdSetDiffItem {
    kind: OrdSetDiffKind,
    value: A,
}

export class OrdSetDiffIter {
    items: std.ArrayListUnmanaged(OrdSetDiffItem<A>),
    index: usize,
    allocator: std.mem.Allocator,
    fn next(_: auto): OrdSetDiffItem<A>?;
    fn len(): usize;
    fn deinit(_: auto);
}

export class OrdSetSplitResult {
    left: OrdSet<A>,
    right: OrdSet<A>,
}

export class OrdSetIter {
    inner: OrdMapKeys<A, u8>,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class OrdSetRangedIter {
    inner: BTreeRangedIter<A, u8>,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
}

export class OrdSet {
    map: OrdMap<A, u8>,
    fn new(): OrdSet<A>;
    fn withAllocator(allocator: std.mem.Allocator): OrdSet<A>;
    fn default(): OrdSet<A>;
    fn unit(value: A): !OrdSet<A>;
    fn fromSlice(items: &[]A): !OrdSet<A>;
    fn fromSliceWithAllocator(allocator: std.mem.Allocator, items: &[]A): !OrdSet<A>;
    fn clone(): OrdSet<A>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn len(): usize;
    fn isEmpty(): bool;
    fn ptrEq(other: &OrdSet<A>): bool;
    fn insert(_: auto, value: A): !A?;
    fn contains(value: A): bool;
    fn remove(_: auto, value: A): !A?;
    fn update(value: A): !OrdSet<A>;
    fn without(value: A): !OrdSet<A>;
    fn getMin(): (&A)?;
    fn getMax(): (&A)?;
    fn getPrev(value: A): (&A)?;
    fn getNext(value: A): (&A)?;
    fn removeMin(_: auto): !A?;
    fn removeMax(_: auto): !A?;
    fn split(pivot: A): !OrdSetSplitResult<A>;
    fn range(bounds: KeyRange<A>): OrdSetRangedIter<A>;
    fn unionSet(other: &OrdSet<A>): !OrdSet<A>;
    fn unions(sets: &[]OrdSet<A>): !OrdSet<A>;
    fn intersection(other: &OrdSet<A>): !OrdSet<A>;
    fn difference(other: &OrdSet<A>): !OrdSet<A>;
    fn relativeComplement(other: &OrdSet<A>): !OrdSet<A>;
    fn symmetricDifference(other: &OrdSet<A>): !OrdSet<A>;
    fn isSubset(other: &OrdSet<A>): bool;
    fn isProperSubset(other: &OrdSet<A>): bool;
    fn isDisjoint(other: &OrdSet<A>): bool;
    fn retain(_: auto, pred: (A) => bool): !void;
    fn iter(): OrdSetIter<A>;
    fn diff(other: &OrdSet<A>): !OrdSetDiffIter<A>;
    fn eql(other: &OrdSet<A>): bool;
    fn cmp(other: &OrdSet<A>): Ordering;
}

export class OrdMapPartition {
    matched: OrdMap<K, V>,
    unmatched: OrdMap<K, V>,
}

export class OrdSetPartition {
    matched: OrdSet<A>,
    unmatched: OrdSet<A>,
}

export class OrdMapConsumingIter {
    map: OrdMap<K, V>,
    fn new(map: OrdMap<K, V>): OrdMapConsumingIter<K, V>;
    fn next(_: auto): !KeyValue<K, V>?;
    fn nextBack(_: auto): !KeyValue<K, V>?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class OrdSetConsumingIter {
    set: OrdSet<A>,
    fn new(set: OrdSet<A>): OrdSetConsumingIter<A>;
    fn next(_: auto): !A?;
    fn nextBack(_: auto): !A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn deinit(_: auto);
}

export class OrdMapRangedKeys {
    inner: BTreeRangedIter<K, V>,
    fn next(_: auto): (&K)?;
    fn nextBack(_: auto): (&K)?;
}

export class OrdMapRangedValues {
    inner: BTreeRangedIter<K, V>,
    fn next(_: auto): (&V)?;
    fn nextBack(_: auto): (&V)?;
}

export class OrdMapOps {
    fn filter(map: &OrdMap<K, V>, pred: (K, V) => bool): !OrdMap<K, V>;
    fn filterKeys(map: &OrdMap<K, V>, pred: (K) => bool): !OrdMap<K, V>;
    fn filterValues(map: &OrdMap<K, V>, pred: (V) => bool): !OrdMap<K, V>;
    fn partition(map: &OrdMap<K, V>, pred: (K, V) => bool): !OrdMapPartition<K, V>;
    fn extractIf(map: &mut OrdMap<K, V>, pred: (K, V) => bool): !OrdMap<K, V>;
    fn getOrDefault(map: &OrdMap<K, V>, key: K, fallback: V): V;
    fn updateOrInsert(map: &mut OrdMap<K, V>, key: K, initial: V, update_fn: (V) => V): !V;
    fn fromKeys(allocator: std.mem.Allocator, keys: &[]K, value_fn: (K) => V): !OrdMap<K, V>;
    fn rangeCount(map: &OrdMap<K, V>, bounds: KeyRange<K>): usize;
    fn rankOf(map: &OrdMap<K, V>, key: K): usize;
    fn nthEntry(map: &OrdMap<K, V>, n: usize): (&KeyValue<K, V>)?;
    fn any(map: &OrdMap<K, V>, pred: (K, V) => bool): bool;
    fn all(map: &OrdMap<K, V>, pred: (K, V) => bool): bool;
    fn countWhere(map: &OrdMap<K, V>, pred: (K, V) => bool): usize;
    fn keysToVector(map: &OrdMap<K, V>): !Vector<K>;
    fn valuesToVector(map: &OrdMap<K, V>): !Vector<V>;
    fn entriesToVector(map: &OrdMap<K, V>): !Vector<KeyValue<K, V>>;
}

export class OrdMapMapOps {
    fn mapValues(map: &OrdMap<K, V>, f: (K, V) => W): !OrdMap<K, W>;
    fn filterMap(map: &OrdMap<K, V>, f: (K, V) => W?): !OrdMap<K, W>;
    fn fold(map: &OrdMap<K, V>, init: W, f: (W, K, V) => W): W;
    fn foldRight(map: &OrdMap<K, V>, init: W, f: (K, V, W) => W): W;
}

export class OrdSetOps {
    fn filter(set: &OrdSet<A>, pred: (A) => bool): !OrdSet<A>;
    fn partition(set: &OrdSet<A>, pred: (A) => bool): !OrdSetPartition<A>;
    fn isSuperset(a: &OrdSet<A>, b: &OrdSet<A>): bool;
    fn isProperSuperset(a: &OrdSet<A>, b: &OrdSet<A>): bool;
    fn extractIf(set: &mut OrdSet<A>, pred: (A) => bool): !OrdSet<A>;
    fn rangeCount(set: &OrdSet<A>, bounds: KeyRange<A>): usize;
    fn rankOf(set: &OrdSet<A>, value: A): usize;
    fn nth(set: &OrdSet<A>, n: usize): (&A)?;
    fn any(set: &OrdSet<A>, pred: (A) => bool): bool;
    fn all(set: &OrdSet<A>, pred: (A) => bool): bool;
    fn countWhere(set: &OrdSet<A>, pred: (A) => bool): usize;
    fn toVector(set: &OrdSet<A>): !Vector<A>;
}

export class OrdSetMapOps {
    fn map(set: &OrdSet<A>, f: (A) => B): !OrdSet<B>;
    fn filterMap(set: &OrdSet<A>, f: (A) => B?): !OrdSet<B>;
    fn fold(set: &OrdSet<A>, init: B, f: (B, A) => B): B;
    fn foldRight(set: &OrdSet<A>, init: B, f: (A, B) => B): B;
}

export class OrdMapBuilder {
    map: OrdMap<K, V>,
    fn new(): OrdMapBuilder<K, V>;
    fn withAllocator(allocator: std.mem.Allocator): OrdMapBuilder<K, V>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn put(_: auto, key: K, value: V): !void;
    fn putSlice(_: auto, pairs: &[]KeyValue<K, V>): !void;
    fn remove(_: auto, key: K): !void;
    fn build(_: auto): OrdMap<K, V>;
    fn deinit(_: auto);
}

export class OrdSetBuilder {
    set: OrdSet<A>,
    fn new(): OrdSetBuilder<A>;
    fn withAllocator(allocator: std.mem.Allocator): OrdSetBuilder<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn add(_: auto, value: A): !void;
    fn addSlice(_: auto, items: &[]A): !void;
    fn remove(_: auto, value: A): !void;
    fn build(_: auto): OrdSet<A>;
    fn deinit(_: auto);
}

export class OrdMapCursor {
    map: &OrdMap<K, V>,
    cur_entry: (&KeyValue<K, V>)?,
    fn atFirst(map: &OrdMap<K, V>): OrdMapCursor<K, V>;
    fn atLast(map: &OrdMap<K, V>): OrdMapCursor<K, V>;
    fn isValid(): bool;
    fn current(): (&KeyValue<K, V>)?;
    fn seekFirst(_: auto);
    fn seekLast(_: auto);
    fn seekGe(_: auto, key: K);
    fn seekLe(_: auto, key: K);
    fn stepForward(_: auto): bool;
    fn stepBackward(_: auto): bool;
}

export class OrdSetCursor {
    inner: OrdMapCursor<A, u8>,
    fn atFirst(set: &OrdSet<A>): OrdSetCursor<A>;
    fn atLast(set: &OrdSet<A>): OrdSetCursor<A>;
    fn isValid(): bool;
    fn current(): (&A)?;
    fn seekFirst(_: auto);
    fn seekLast(_: auto);
    fn seekGe(_: auto, value: A);
    fn seekLe(_: auto, value: A);
    fn stepForward(_: auto): bool;
    fn stepBackward(_: auto): bool;
}

export class OrdMapHistory {
    versions: std.ArrayListUnmanaged(OrdMap<K, V>),
    cursor: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, initial: OrdMap<K, V>): !OrdMapHistory<K, V>;
    fn current(_: auto): &mut OrdMap<K, V>;
    fn version(): usize;
    fn versionCount(): usize;
    fn commit(_: auto, snapshot: OrdMap<K, V>): !void;
    fn undo(_: auto): bool;
    fn redo(_: auto): bool;
    fn deinit(_: auto);
}

export class OrdSetHistory {
    versions: std.ArrayListUnmanaged(OrdSet<A>),
    cursor: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, initial: OrdSet<A>): !OrdSetHistory<A>;
    fn current(_: auto): &mut OrdSet<A>;
    fn version(): usize;
    fn versionCount(): usize;
    fn commit(_: auto, snapshot: OrdSet<A>): !void;
    fn undo(_: auto): bool;
    fn redo(_: auto): bool;
    fn deinit(_: auto);
}

export class OrdMapMerge3Result {
    merged: OrdMap<K, V>,
    conflict_count: usize,
}

export class OrdMapMerger {
    fn merge3(base: &OrdMap<K, V>, ours: &OrdMap<K, V>, theirs: &OrdMap<K, V>, resolve: (K, V, V) => V): !OrdMapMerge3Result<K, V>;
}

export error SerError { OutOfMemory, UnexpectedEof, InvalidFormat, BufferTooSmall }

export class ByteWriter {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator): ByteWriter;
    fn deinit(_: auto);
    fn asSlice(): &[]u8;
    fn writeU8(_: auto, v: u8): !void;
    fn writeU64(_: auto, v: u64): !void;
    fn writeI64(_: auto, v: i64): !void;
    fn writeBytes(_: auto, bytes: &[]u8): !void;
}

export class ByteReader {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): ByteReader;
    fn remaining(): usize;
    fn readU8(_: auto): !u8;
    fn readU64(_: auto): !u64;
    fn readI64(_: auto): !i64;
    fn readBytes(_: auto): !&[]u8;
}

export class VectorSer {
    fn serialize(vec: &mut Vector<A>, writer: &mut ByteWriter, encode_fn: (&mut ByteWriter, A) => void ! SerError): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader, decode_fn: (&mut ByteReader) => A ! SerError): !Vector<A>;
}

export class HashMapSer {
    fn serialize(map: &ImHashMap<K, V>, writer: &mut ByteWriter, encode_k: (&mut ByteWriter, K) => void ! SerError, encode_v: (&mut ByteWriter, V) => void ! SerError): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader, decode_k: (&mut ByteReader) => K ! SerError, decode_v: (&mut ByteReader) => V ! SerError): !ImHashMap<K, V>;
}

export class HashSetSer {
    fn serialize(set: &ImHashSet<A>, writer: &mut ByteWriter, encode_fn: (&mut ByteWriter, A) => void ! SerError): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader, decode_fn: (&mut ByteReader) => A ! SerError): !ImHashSet<A>;
}

export class OrdMapSer {
    fn serialize(map: &OrdMap<K, V>, writer: &mut ByteWriter, encode_k: (&mut ByteWriter, K) => void ! SerError, encode_v: (&mut ByteWriter, V) => void ! SerError): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader, decode_k: (&mut ByteReader) => K ! SerError, decode_v: (&mut ByteReader) => V ! SerError): !OrdMap<K, V>;
}

export class OrdSetSer {
    fn serialize(set: &OrdSet<A>, writer: &mut ByteWriter, encode_fn: (&mut ByteWriter, A) => void ! SerError): !void;
    fn deserialize(allocator: std.mem.Allocator, reader: &mut ByteReader, decode_fn: (&mut ByteReader) => A ! SerError): !OrdSet<A>;
}

export error ArbitraryError { NotEnoughData, OutOfMemory }

export class ImUnstructured {
    bytes: &[]u8,
    offset: usize,
    fn new(bytes: &[]u8): ImUnstructured;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn takeU8(_: auto): !u8;
    fn takeI32(_: auto): !i32;
    fn takeU64(_: auto): !u64;
    fn intInRange(_: auto, min: usize, max: usize): !usize;
}

export class ArbitraryVector {
    fn fromUnstructured(allocator: std.mem.Allocator, u: &mut ImUnstructured, max_len: usize, gen_fn: (&mut ImUnstructured) => A ! ArbitraryError): !Vector<A>;
    fn seeded(allocator: std.mem.Allocator, seed: u64, min_len: usize, max_len: usize, gen_fn: (&mut Xoshiro256Plus) => A): !Vector<A>;
}

export class ArbitraryHashMap {
    fn seeded(allocator: std.mem.Allocator, seed: u64, count: usize, gen_k: (&mut Xoshiro256Plus) => K, gen_v: (&mut Xoshiro256Plus) => V): !ImHashMap<K, V>;
}

export class ArbitraryHashSet {
    fn seeded(allocator: std.mem.Allocator, seed: u64, count: usize, gen_fn: (&mut Xoshiro256Plus) => A): !ImHashSet<A>;
}

export class ArbitraryOrdMap {
    fn seeded(allocator: std.mem.Allocator, seed: u64, count: usize, gen_k: (&mut Xoshiro256Plus) => K, gen_v: (&mut Xoshiro256Plus) => V): !OrdMap<K, V>;
}

export class ArbitraryOrdSet {
    fn seeded(allocator: std.mem.Allocator, seed: u64, count: usize, gen_fn: (&mut Xoshiro256Plus) => A): !OrdSet<A>;
}

