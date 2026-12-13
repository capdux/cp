// Type definitions for CP

export error SizedChunksError { CapacityExceeded, IndexOutOfBounds, InvalidCapacity, InvalidRange, InsufficientElements, InvalidInlineLayout }

export class SizeHint {
    lower: usize,
    upper: usize?,
    fn exact(n: usize): SizeHint;
    fn eql(other: SizeHint): bool;
}

export enum Ordering {
    Less,
    Equal,
    Greater
}

export class RangeBounds {
    start: usize?,
    end: usize?,
    inclusive_end: bool,
    fn full(): RangeBounds;
    fn fromTo(start: usize, end: usize): RangeBounds;
    fn inclusive(start: usize, end: usize): RangeBounds;
    fn from(start: usize): RangeBounds;
    fn to(end: usize): RangeBounds;
    fn resolve(total_len: usize): !ResolvedRange;
}

export class ResolvedRange {
    start: usize,
    end: usize,
    fn len(): usize;
}

export fn inlineArrayCapacity(host_size: usize, header_size: usize, element_size: usize, element_align: usize, container_align: usize): usize;
export class Chunk {
    left: usize,
    right: usize,
    cap: usize,
    data: [MAX_CAPACITY]A,
    fn new(): Chunk<A>;
    fn withCapacity(cap: usize): !Chunk<A>;
    fn default(): Chunk<A>;
    fn unit(value: A): Chunk<A>;
    fn unitWithCapacity(cap: usize, value: A): !Chunk<A>;
    fn pair(left_val: A, right_val: A): Chunk<A>;
    fn pairWithCapacity(cap: usize, left_val: A, right_val: A): !Chunk<A>;
    fn fromSlice(items: &[]A): !Chunk<A>;
    fn drainFrom(other: &mut Chunk<A>): Chunk<A>;
    fn collectFromSlice(src: &[]A, count: usize): !Chunk<A>;
    fn fromFront(other: &mut Chunk<A>, count: usize): !Chunk<A>;
    fn fromBack(other: &mut Chunk<A>, count: usize): !Chunk<A>;
    fn clone(): Chunk<A>;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn asSlice(): &[]A;
    fn asMutSlice(_: auto): []A;
    fn get(_: auto, index: usize): (&A)?;
    fn getMut(_: auto, index: usize): (&mut A)?;
    fn at(index: usize): !A;
    fn first(_: auto): (&A)?;
    fn firstMut(_: auto): (&mut A)?;
    fn last(_: auto): (&A)?;
    fn lastMut(_: auto): (&mut A)?;
    fn shiftRange(_: auto, src_from: usize, dst_from: usize, count: usize);
    fn pushFront(_: auto, value: A): !void;
    fn pushBack(_: auto, value: A): !void;
    fn popFront(_: auto): A?;
    fn popBack(_: auto): A?;
    fn dropLeft(_: auto, index: usize): !void;
    fn dropRight(_: auto, index: usize): !void;
    fn splitOff(_: auto, index: usize): !Chunk<A>;
    fn append(_: auto, other: &mut Chunk<A>): !void;
    fn drainFromFront(_: auto, other: &mut Chunk<A>, count: usize): !void;
    fn drainFromBack(_: auto, other: &mut Chunk<A>, count: usize): !void;
    fn set(_: auto, index: usize, value: A): !A;
    fn insert(_: auto, index: usize, value: A): !void;
    fn insertOrdered(_: auto, value: A, cmp_fn: (A, A) => Ordering): !void;
    fn binarySearchPos(value: A, cmp_fn: (A, A) => Ordering): usize;
    fn insertFromSlice(_: auto, index: usize, items: &[]A): !void;
    fn remove(_: auto, index: usize): !A;
    fn clear(_: auto);
    fn extendFromSlice(_: auto, items: &[]A): !void;
    fn reverse(_: auto);
    fn swap(_: auto, a: usize, b: usize): !void;
    fn containsWith(target: A, eq_fn: (A, A) => bool): bool;
    fn positionWith(pred: (A) => bool): usize?;
    fn rpositionWith(pred: (A) => bool): usize?;
    fn retain(_: auto, pred: (A) => bool);
    fn intoIter(): ChunkIter<A>;
    fn drain(_: auto): ChunkDrain<A>;
    fn iter(): ChunkSliceIter<A>;
    fn iterMut(_: auto): ChunkSliceIterMut<A>;
    fn eqlWith(other: &Chunk<A>, eq_fn: (A, A) => bool): bool;
    fn cmpWith(other: &Chunk<A>, cmp_fn: (A, A) => Ordering): Ordering;
}

export class ChunkIter {
    chunk: Chunk<A>,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class ChunkDrain {
    chunk: &mut Chunk<A>,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn finish(_: auto);
}

export class ChunkSliceIter {
    slice: &[]A,
    front: usize,
    back: usize,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class ChunkSliceIterMut {
    slice: []A,
    front: usize,
    back: usize,
    fn next(_: auto): (&mut A)?;
    fn nextBack(_: auto): (&mut A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RawIndex {
    value: usize,
    cap: usize,
    fn from(index: usize, cap: usize): RawIndex;
    fn zero(cap: usize): RawIndex;
    fn toUsize(): usize;
    fn clone(): RawIndex;
    fn eql(other: RawIndex): bool;
    fn inc(_: auto): RawIndex;
    fn decrement(_: auto): RawIndex;
    fn add(offset: usize): RawIndex;
    fn addAssign(_: auto, offset: usize);
    fn sub(offset: usize): RawIndex;
    fn subAssign(_: auto, offset: usize);
    fn addIndex(other: RawIndex): RawIndex;
    fn subIndex(other: RawIndex): RawIndex;
    fn distanceTo(end: RawIndex): usize;
}

export class IndexIter {
    remaining: usize,
    left_index: RawIndex,
    right_index: RawIndex,
    fn new(remaining: usize, left_index: RawIndex, right_index: RawIndex): IndexIter;
    fn clone(): IndexIter;
    fn next(_: auto): RawIndex?;
    fn nextBack(_: auto): RawIndex?;
    fn len(): usize;
    fn isEmpty(): bool;
    fn sizeHint(): SizeHint;
}

export class RingBuffer {
    origin: RawIndex,
    length: usize,
    cap: usize,
    data: [MAX_CAPACITY]A,
    fn new(): RingBuffer<A>;
    fn withCapacity(cap: usize): !RingBuffer<A>;
    fn default(): RingBuffer<A>;
    fn unit(value: A): RingBuffer<A>;
    fn unitWithCapacity(cap: usize, value: A): !RingBuffer<A>;
    fn pair(value1: A, value2: A): RingBuffer<A>;
    fn pairWithCapacity(cap: usize, value1: A, value2: A): !RingBuffer<A>;
    fn fromSlice(items: &[]A): !RingBuffer<A>;
    fn drainFrom(other: &mut RingBuffer<A>): RingBuffer<A>;
    fn collectFromSlice(src: &[]A, count: usize): !RingBuffer<A>;
    fn fromFront(other: &mut RingBuffer<A>, count: usize): !RingBuffer<A>;
    fn fromBack(other: &mut RingBuffer<A>, count: usize): !RingBuffer<A>;
    fn clone(): RingBuffer<A>;
    fn rawIndex(index: usize): RawIndex;
    fn endIndex(): RawIndex;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(_: auto, index: usize): (&A)?;
    fn getMut(_: auto, index: usize): (&mut A)?;
    fn at(index: usize): !A;
    fn set(_: auto, index: usize, value: A): !A;
    fn first(_: auto): (&A)?;
    fn firstMut(_: auto): (&mut A)?;
    fn last(_: auto): (&A)?;
    fn lastMut(_: auto): (&mut A)?;
    fn pushBack(_: auto, value: A): !void;
    fn pushFront(_: auto, value: A): !void;
    fn popBack(_: auto): A?;
    fn popFront(_: auto): A?;
    fn dropLeft(_: auto, index: usize): !void;
    fn dropRight(_: auto, index: usize): !void;
    fn splitOff(_: auto, index: usize): !RingBuffer<A>;
    fn append(_: auto, other: &mut RingBuffer<A>): !void;
    fn drainFromFront(_: auto, other: &mut RingBuffer<A>, count: usize): !void;
    fn drainFromBack(_: auto, other: &mut RingBuffer<A>, count: usize): !void;
    fn insert(_: auto, index: usize, value: A): !void;
    fn insertOrdered(_: auto, value: A, cmp_fn: (A, A) => Ordering): !void;
    fn binarySearchPos(value: A, cmp_fn: (A, A) => Ordering): usize;
    fn insertFromSlice(_: auto, index: usize, items: &[]A): !void;
    fn remove(_: auto, index: usize): !A;
    fn clear(_: auto);
    fn swap(_: auto, a: usize, b: usize): !void;
    fn reverse(_: auto);
    fn extendFromSlice(_: auto, items: &[]A): !void;
    fn slice(bounds: RangeBounds): !RingBufferSlice<A>;
    fn sliceMut(_: auto, bounds: RangeBounds): !RingBufferSliceMut<A>;
    fn iter(): RingBufferIter<A>;
    fn iterMut(_: auto): RingBufferIterMut<A>;
    fn intoIter(): RingBufferOwnedIter<A>;
    fn drain(_: auto): RingBufferDrain<A>;
    fn eqlWith(other: &RingBuffer<A>, eq_fn: (A, A) => bool): bool;
    fn cmpWith(other: &RingBuffer<A>, cmp_fn: (A, A) => Ordering): Ordering;
}

export class RingBufferIter {
    buffer: &[]A,
    indices: IndexIter,
    fn clone(): RingBufferIter<A>;
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RingBufferIterMut {
    buffer: []A,
    indices: IndexIter,
    fn next(_: auto): (&mut A)?;
    fn nextBack(_: auto): (&mut A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RingBufferOwnedIter {
    buffer: RingBuffer<A>,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RingBufferDrain {
    buffer: &mut RingBuffer<A>,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn finish(_: auto);
}

export class SplitSlicePair {
    left: RingBufferSlice<A>,
    right: RingBufferSlice<A>,
}

export class SplitSliceMutPair {
    left: RingBufferSliceMut<A>,
    right: RingBufferSliceMut<A>,
}

export class ContiguousParts {
    first: &[]A,
    second: &[]A,
}

export class ContiguousPartsMut {
    first: []A,
    second: []A,
}

export class SplitFirstResult {
    head: &A,
    tail: RingBufferSlice<A>,
}

export class SplitLastResult {
    last: &A,
    init: RingBufferSlice<A>,
}

export class SplitFirstMutResult {
    head: &mut A,
    tail: RingBufferSliceMut<A>,
}

export class SplitLastMutResult {
    last: &mut A,
    init: RingBufferSliceMut<A>,
}

export class RingBufferSlice {
    buffer: &[]A,
    origin: RawIndex,
    length: usize,
    fn clone(): RingBufferSlice<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn first(_: auto): (&A)?;
    fn last(_: auto): (&A)?;
    fn get(_: auto, index: usize): (&A)?;
    fn at(index: usize): !A;
    fn splitFirst(_: auto): SplitFirstResult<A>?;
    fn splitLast(_: auto): SplitLastResult<A>?;
    fn splitAt(mid: usize): !SplitSlicePair<A>;
    fn slice(bounds: RangeBounds): !RingBufferSlice<A>;
    fn asSlices(): ContiguousParts<A>;
    fn copyToSlice(dst: []A): !void;
    fn iter(): RingBufferSliceIter<A>;
    fn eqlWith(other: RingBufferSlice<A>, eq_fn: (A, A) => bool): bool;
    fn cmpWith(other: RingBufferSlice<A>, cmp_fn: (A, A) => Ordering): Ordering;
}

export class RingBufferSliceMut {
    buffer: []A,
    origin: RawIndex,
    length: usize,
    fn asReadOnly(): RingBufferSlice<A>;
    fn len(): usize;
    fn isEmpty(): bool;
    fn first(_: auto): (&A)?;
    fn firstMut(_: auto): (&mut A)?;
    fn last(_: auto): (&A)?;
    fn lastMut(_: auto): (&mut A)?;
    fn get(_: auto, index: usize): (&A)?;
    fn getMut(_: auto, index: usize): (&mut A)?;
    fn set(_: auto, index: usize, value: A): !A;
    fn splitFirstMut(_: auto): SplitFirstMutResult<A>?;
    fn splitLastMut(_: auto): SplitLastMutResult<A>?;
    fn splitAtMut(_: auto, mid: usize): !SplitSliceMutPair<A>;
    fn sliceMut(_: auto, bounds: RangeBounds): !RingBufferSliceMut<A>;
    fn asMutSlices(_: auto): ContiguousPartsMut<A>;
    fn swap(_: auto, a: usize, b: usize): !void;
    fn reverse(_: auto);
    fn rotateLeft(_: auto, mid: usize): !void;
    fn rotateRight(_: auto, k: usize): !void;
    fn reverseSubrange(_: auto, start: usize, end: usize);
    fn copyFromSlice(_: auto, src: &[]A): !void;
    fn iterMut(_: auto): RingBufferSliceIterMut<A>;
}

export class RingBufferSliceIter {
    buffer: &[]A,
    indices: IndexIter,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class RingBufferSliceIterMut {
    buffer: []A,
    indices: IndexIter,
    fn next(_: auto): (&mut A)?;
    fn nextBack(_: auto): (&mut A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class Bitmap {
    lo: u64,
    hi: u64,
    cap: usize,
    fn new(cap: usize): Bitmap;
    fn clone(): Bitmap;
    fn len(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn get(index: usize): bool;
    fn set(_: auto, index: usize, value: bool): bool;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn nextIndex(index: usize): usize?;
    fn prevIndex(index: usize): usize?;
    fn clear(_: auto);
    fn eql(other: Bitmap): bool;
    fn iter(): BitmapIter;
}

export class BitmapIter {
    bits: Bitmap,
    fn next(_: auto): usize?;
    fn nextBack(_: auto): usize?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class SparseChunkEntry {
    index: usize,
    value: &A,
}

export class SparseChunk {
    map: Bitmap,
    data: [MAX_CAPACITY]A,
    fn new(): SparseChunk<A>;
    fn withCapacity(cap: usize): !SparseChunk<A>;
    fn default(): SparseChunk<A>;
    fn unit(index: usize, value: A): !SparseChunk<A>;
    fn pair(index1: usize, value1: A, index2: usize, value2: A): !SparseChunk<A>;
    fn clone(): SparseChunk<A>;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn insert(_: auto, index: usize, value: A): !A?;
    fn remove(_: auto, index: usize): !A?;
    fn pop(_: auto): A?;
    fn popBack(_: auto): A?;
    fn get(_: auto, index: usize): (&A)?;
    fn getMut(_: auto, index: usize): (&mut A)?;
    fn at(index: usize): !A;
    fn containsIndex(index: usize): bool;
    fn clear(_: auto);
    fn indices(): BitmapIter;
    fn firstIndex(): usize?;
    fn lastIndex(): usize?;
    fn iter(): SparseChunkIter<A>;
    fn iterMut(_: auto): SparseChunkIterMut<A>;
    fn drain(_: auto): SparseChunkDrain<A>;
    fn entries(): SparseChunkEntries<A>;
    fn optionIter(): SparseChunkOptionIter<A>;
    fn optionIterMut(_: auto): SparseChunkOptionIterMut<A>;
    fn optionDrain(_: auto): SparseChunkOptionDrain<A>;
    fn eqlWith(other: &SparseChunk<A>, eq_fn: (A, A) => bool): bool;
}

export class SparseChunkIter {
    chunk: &SparseChunk<A>,
    indices: BitmapIter,
    fn next(_: auto): (&A)?;
    fn nextBack(_: auto): (&A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class SparseChunkIterMut {
    chunk: &mut SparseChunk<A>,
    indices: BitmapIter,
    fn next(_: auto): (&mut A)?;
    fn nextBack(_: auto): (&mut A)?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class SparseChunkDrain {
    chunk: &mut SparseChunk<A>,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class SparseChunkEntries {
    chunk: &SparseChunk<A>,
    indices: BitmapIter,
    fn next(_: auto): SparseChunkEntry<A>?;
    fn nextBack(_: auto): SparseChunkEntry<A>?;
    fn len(): usize;
}

export class OptionSlot {
    value: (&A)?,
}

export class OptionSlotMut {
    value: (&mut A)?,
}

export class OptionSlotOwned {
    value: A?,
}

export class SparseChunkOptionIter {
    chunk: &SparseChunk<A>,
    front: usize,
    back: usize,
    fn next(_: auto): OptionSlot<A>?;
    fn nextBack(_: auto): OptionSlot<A>?;
    fn len(): usize;
}

export class SparseChunkOptionIterMut {
    chunk: &mut SparseChunk<A>,
    front: usize,
    back: usize,
    fn next(_: auto): OptionSlotMut<A>?;
    fn nextBack(_: auto): OptionSlotMut<A>?;
    fn len(): usize;
}

export class SparseChunkOptionDrain {
    chunk: &mut SparseChunk<A>,
    front: usize,
    back: usize,
    fn next(_: auto): OptionSlotOwned<A>?;
    fn nextBack(_: auto): OptionSlotOwned<A>?;
    fn len(): usize;
}

export class InlineArray {
    length: usize,
    cap: usize,
    data: [MAX_CAPACITY]A,
    fn hostCapacity(): usize;
    fn new(): !InlineArray<A, T>;
    fn withCapacity(cap: usize): !InlineArray<A, T>;
    fn default(): !InlineArray<A, T>;
    fn fromSlice(items: &[]A): !InlineArray<A, T>;
    fn clone(): InlineArray<A, T>;
    fn len(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn asSlice(): &[]A;
    fn asMutSlice(_: auto): []A;
    fn get(_: auto, index: usize): (&A)?;
    fn getMut(_: auto, index: usize): (&mut A)?;
    fn at(index: usize): !A;
    fn set(_: auto, index: usize, value: A): !A;
    fn first(_: auto): (&A)?;
    fn last(_: auto): (&A)?;
    fn push(_: auto, value: A): !void;
    fn pop(_: auto): A?;
    fn insert(_: auto, index: usize, value: A): !void;
    fn remove(_: auto, index: usize): A?;
    fn splitOff(_: auto, index: usize): !InlineArray<A, T>;
    fn clear(_: auto);
    fn extendFromSlice(_: auto, items: &[]A): !void;
    fn reverse(_: auto);
    fn drain(_: auto): InlineArrayDrain<A, T>;
    fn intoIter(): InlineArrayIter<A, T>;
    fn eqlWith(other: &InlineArray<A, T>, eq_fn: (A, A) => bool): bool;
    fn cmpWith(other: &InlineArray<A, T>, cmp_fn: (A, A) => Ordering): Ordering;
}

export class InlineArrayIter {
    array: InlineArray<A, T>,
    pos: usize,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
}

export class InlineArrayDrain {
    array: &mut InlineArray<A, T>,
    fn next(_: auto): A?;
    fn nextBack(_: auto): A?;
    fn len(): usize;
    fn sizeHint(): SizeHint;
    fn finish(_: auto);
}

export class ObjectPool {
    free_list: std.ArrayListUnmanaged(*T),
    max_size: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, max_size: usize): ObjectPool<T>;
    fn deinit(_: auto);
    fn getPoolSize(): usize;
    fn getMaxSize(): usize;
    fn isFull(): bool;
    fn acquireRaw(_: auto): !&mut T;
    fn releaseRaw(_: auto, ptr: &mut T);
    fn fill(_: auto, count: usize): !void;
    fn clear(_: auto);
}

export class ChunkPool {
    free_list: std.ArrayListUnmanaged(*Chunk<A>),
    max_size: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, max_size: usize): ChunkPool<A>;
    fn deinit(_: auto);
    fn acquireSlot(_: auto): !&mut Chunk<A>;
    fn defaultChunk(_: auto): !&mut Chunk<A>;
    fn defaultChunkWithCapacity(_: auto, cap: usize): !&mut Chunk<A>;
    fn cloneChunk(_: auto, source: &Chunk<A>): !&mut Chunk<A>;
    fn recycle(_: auto, chunk: &mut Chunk<A>);
    fn len(): usize;
}

export class RingBufferPool {
    free_list: std.ArrayListUnmanaged(*RingBuffer<A>),
    max_size: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, max_size: usize): RingBufferPool<A>;
    fn deinit(_: auto);
    fn acquireSlot(_: auto): !&mut RingBuffer<A>;
    fn defaultRingBuffer(_: auto): !&mut RingBuffer<A>;
    fn defaultRingBufferWithCapacity(_: auto, cap: usize): !&mut RingBuffer<A>;
    fn cloneRingBuffer(_: auto, source: &RingBuffer<A>): !&mut RingBuffer<A>;
    fn recycle(_: auto, rb: &mut RingBuffer<A>);
    fn len(): usize;
}

export class SparseChunkPool {
    free_list: std.ArrayListUnmanaged(*SparseChunk<A>),
    max_size: usize,
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, max_size: usize): SparseChunkPool<A>;
    fn deinit(_: auto);
    fn acquireSlot(_: auto): !&mut SparseChunk<A>;
    fn defaultSparseChunk(_: auto): !&mut SparseChunk<A>;
    fn defaultSparseChunkWithCapacity(_: auto, cap: usize): !&mut SparseChunk<A>;
    fn cloneSparseChunk(_: auto, source: &SparseChunk<A>): !&mut SparseChunk<A>;
    fn recycle(_: auto, sc: &mut SparseChunk<A>);
    fn len(): usize;
}

export error ArbitraryError { NotEnoughData, InvalidChoice }

export class Unstructured {
    data: &[]u8,
    pos: usize,
    fn new(data: &[]u8): Unstructured;
    fn len(): usize;
    fn isEmpty(): bool;
    fn nextU8(_: auto): !u8;
    fn nextU32(_: auto): !u32;
    fn nextI32(_: auto): !i32;
    fn nextU64(_: auto): !u64;
    fn nextBool(_: auto): !bool;
    fn intInRange(_: auto, min_val: usize, max_val: usize): !usize;
    fn arbitraryLen(_: auto, elem_size: usize, max_len: usize): !usize;
}

export fn arbitraryChunk(u: &mut Unstructured, cap: usize, gen_elem: (&mut Unstructured) => !A): !Chunk<A>;
export fn arbitraryRingBuffer(u: &mut Unstructured, cap: usize, gen_elem: (&mut Unstructured) => !A): !RingBuffer<A>;
export fn arbitrarySparseChunk(u: &mut Unstructured, cap: usize, gen_elem: (&mut Unstructured) => !A): !SparseChunk<A>;
export fn arbitraryInlineArray(u: &mut Unstructured, gen_elem: (&mut Unstructured) => !A): !InlineArray<A, T>;
