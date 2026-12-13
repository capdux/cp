// Type definitions for CP

export enum Ordering {
    Less = -1,
    Equal = 0,
    Greater = 1
}

export fn compareNumbers(a: f64, b: f64): i32;
export fn compareI64(a: i64, b: i64): i32;
export fn compareI32(a: i32, b: i32): i32;
export fn compareUsize(a: usize, b: usize): i32;
export fn compareU32(a: u32, b: u32): i32;
export fn compareU64(a: u64, b: u64): i32;
export fn compareStrings(a: &[]u8, b: &[]u8): i32;
export fn compareStringsIgnoreCase(a: &[]u8, b: &[]u8): i32;
export fn compareI64Desc(a: i64, b: i64): i32;
export fn compareNumbersDesc(a: f64, b: f64): i32;
export fn compareUsizeDesc(a: usize, b: usize): i32;
export fn compareStringsDesc(a: &[]u8, b: &[]u8): i32;
export fn defaultCompare(comptime T: type, a: T, b: T): i32;
export fn reverseCompare(comptime T: type, a: T, b: T): i32;
export fn defaultEqual(comptime T: type, a: T, b: T): bool;
export fn stringEqual(a: &[]u8, b: &[]u8): bool;
export fn stringEqualIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn clz32(x: u32): u32;
export fn ctz32(x: u32): u32;
export fn popcount32(x: u32): u32;
export fn popcount64(x: u64): u32;
export fn isPowerOfTwo(n: usize): bool;
export fn nextPowerOfTwo(n: usize): usize;
export fn log2Floor(n: usize): u32;
export fn log2Ceil(n: usize): u32;
export fn msbIndex(x: u32): u32?;
export fn lsbIndex(x: u32): u32?;
export fn rotateLeft32(x: u32, r: u5): u32;
export fn rotateRight32(x: u32, r: u5): u32;
export fn reverseBits32(x: u32): u32;
export fn bitRank32(word: u32, pos: u32): u32;
export fn bitSelect32(word: u32, k: u32): u32?;
export fn lowestSetBit(x: u32): u32;
export fn clearLowestSetBit(x: u32): u32;
export fn murmurHash3(data: &[]u8, seed: u32): u32;
export class DoubleHash {
    h1: u32,
    h2: u32,
}

export fn murmurHash3Double(data: &[]u8, seed1: u32, seed2: u32): DoubleHash;
export fn fnv1a32(data: &[]u8): u32;
export fn fnv1a64(data: &[]u8): u64;
export fn wyhashStr(data: &[]u8, seed: u64): u64;
export fn hashTableCapacity(expected_size: usize, load_factor: f64): usize;
export fn nextPowerOfTwoCapacity(min_cap: usize): usize;
export fn hashU64(x: u64): u64;
export fn hashU32(x: u32): u32;
export enum TypedArrayKind {
    Uint8,
    Uint8Clamped,
    Int8,
    Uint16,
    Int16,
    Uint32,
    Int32,
    Float32,
    Float64,
    Usize
}

export fn getPointerArrayKind(max_value: usize): TypedArrayKind;
export fn getByteWidth(kind: TypedArrayKind): usize;
export fn isSignedKind(kind: TypedArrayKind): bool;
export fn isFloatKind(kind: TypedArrayKind): bool;
export fn clampUint8(v: i64): u8;
export fn clampUint8F64(v: f64): u8;
export fn binarySearch(comptime T: type, slice: &[]T, target: T): usize?;
export fn binarySearchWith(comptime T: type, slice: &[]T, target: T, cmp: (T, T) => i32): usize?;
export fn lowerBound(comptime T: type, slice: &[]T, target: T): usize;
export fn lowerBoundWith(comptime T: type, slice: &[]T, target: T, cmp: (T, T) => i32): usize;
export fn upperBound(comptime T: type, slice: &[]T, target: T): usize;
export fn upperBoundWith(comptime T: type, slice: &[]T, target: T, cmp: (T, T) => i32): usize;
export fn lowerBoundRange(comptime T: type, slice: &[]T, target: T, lo_init: usize, hi_init: usize): usize;
export fn gallopingSearch(comptime T: type, slice: &[]T, target: T): usize?;
export fn interpolationSearchI64(slice: &[]i64, target: i64): usize?;
export class SliceIter {
    data: &[]T,
    index: usize,
    fn init(data: &[]T): SliceIter<T>;
    fn next(_: auto): T?;
    fn remaining(): usize;
    fn reset(_: auto);
}

export class ReverseSliceIter {
    data: &[]T,
    index: usize,
    fn init(data: &[]T): ReverseSliceIter<T>;
    fn next(_: auto): T?;
    fn remaining(): usize;
}

export class RangeIter {
    current: i64,
    end: i64,
    step: i64,
    fn init(start: i64, end: i64, step: i64): RangeIter;
    fn next(_: auto): i64?;
}

export class Entry {
    key: K,
    value: V,
}

export fn takeSlice(comptime T: type, slice: &[]T, n: usize): &[]T;
export fn skipSlice(comptime T: type, slice: &[]T, n: usize): &[]T;
export fn isSorted(comptime T: type, slice: &[]T): bool;
export fn isSortedWith(comptime T: type, slice: &[]T, cmp: (T, T) => i32): bool;
export fn insertionSort(comptime T: type, slice: []T);
export fn insertionSortBy(comptime T: type, slice: []T, cmp: (T, T) => i32);
export fn quickSort(comptime T: type, slice: []T);
export fn quickSortBy(comptime T: type, slice: []T, cmp: (T, T) => i32);
export fn radixSortU32(allocator: std.mem.Allocator, slice: []u32): !void;
export fn radixSortU64(allocator: std.mem.Allocator, slice: []u64): !void;
export fn mergeSortedSlices(comptime T: type, allocator: std.mem.Allocator, a: &[]T, b: &[]T): ![]T;
export fn mergeSortedSlicesBy(comptime T: type, allocator: std.mem.Allocator, a: &[]T, b: &[]T, cmp: (T, T) => i32): ![]T;
export fn mergeUniqueSorted(comptime T: type, allocator: std.mem.Allocator, a: &[]T, b: &[]T): ![]T;
export fn intersectSorted(comptime T: type, allocator: std.mem.Allocator, a: &[]T, b: &[]T): ![]T;
export fn differenceSorted(comptime T: type, allocator: std.mem.Allocator, a: &[]T, b: &[]T): ![]T;
export fn kWayMerge(comptime T: type, allocator: std.mem.Allocator, lists: &[]&[]T): ![]T;
export fn mergeSortBy(comptime T: type, allocator: std.mem.Allocator, slice: []T, cmp: (T, T) => i32): !void;
export fn levenshteinDistance(a: &[]u8, b: &[]u8): usize;
export fn boundedLevenshtein(a: &[]u8, b: &[]u8, max_dist: usize): usize?;
export fn damerauLevenshteinDistance(a: &[]u8, b: &[]u8): usize;
export fn hammingDistance(a: &[]u8, b: &[]u8): usize?;
export fn levenshteinSimilarity(a: &[]u8, b: &[]u8): f64;
export fn euclideanDistance(a: &[]f64, b: &[]f64): f64;
export fn squaredEuclideanDistance(a: &[]f64, b: &[]f64): f64;
export fn manhattanDistance(a: &[]f64, b: &[]f64): f64;
export class Stack {
    items: std.ArrayListUnmanaged(T),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Stack<T>;
    fn initCapacity(allocator: std.mem.Allocator, capacity: usize): !Stack<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !Stack<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn len(): usize;
    fn isEmpty(): bool;
    fn push(_: auto, item: T): !usize;
    fn pushSlice(_: auto, source: &[]T): !usize;
    fn pop(_: auto): T?;
    fn peek(): T?;
    fn peekAt(offset: usize): T?;
    fn clear(_: auto);
    fn reverse(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
    fn asSlice(): &[]T;
    fn consume(_: auto, allocator: std.mem.Allocator): ![]T;
}

export error FixedContainerError { Overflow, InvalidCapacity, IndexOutOfBounds }

export class FixedStack {
    items: []T,
    capacity: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !FixedStack<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !FixedStack<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn remaining(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, item: T): !usize;
    fn tryPush(_: auto, item: T): bool;
    fn pop(_: auto): T?;
    fn peek(): T?;
    fn get(index: usize): T?;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
    fn asSlice(): &[]T;
}

export class Queue {
    items: []T,
    head: usize,
    tail: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): Queue<T>;
    fn initCapacity(allocator: std.mem.Allocator, min_cap: usize): !Queue<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !Queue<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn capacity(): usize;
    fn grow(_: auto): !void;
    fn enqueue(_: auto, item: T): !usize;
    fn push(_: auto, item: T): !usize;
    fn dequeue(_: auto): T?;
    fn shift(_: auto): T?;
    fn peek(): T?;
    fn peekLast(): T?;
    fn get(offset: usize): T?;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
    fn consume(_: auto, allocator: std.mem.Allocator): ![]T;
}

export class FixedDeque {
    items: []T,
    capacity: usize,
    start: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !FixedDeque<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !FixedDeque<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, item: T): !usize;
    fn unshift(_: auto, item: T): !usize;
    fn pop(_: auto): T?;
    fn shift(_: auto): T?;
    fn peekFirst(): T?;
    fn peekLast(): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): bool;
    fn rotateLeft(_: auto, steps: usize);
    fn rotateRight(_: auto, steps: usize);
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class CircularBuffer {
    items: []T,
    capacity: usize,
    start: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !CircularBuffer<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !CircularBuffer<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn push(_: auto, item: T): T?;
    fn shift(_: auto): T?;
    fn pop(_: auto): T?;
    fn peekFirst(): T?;
    fn peekLast(): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): bool;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class LinkedListNode {
    value: T,
    prev: usize,
    next: usize,
    alive: bool,
}

export class LinkedList {
    nodes: std.ArrayListUnmanaged(LinkedListNode<T>),
    free_list: std.ArrayListUnmanaged(usize),
    head: usize,
    tail: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): LinkedList<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !LinkedList<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn allocNode(_: auto, value: T, prev: usize, next: usize): !usize;
    fn push(_: auto, item: T): !usize;
    fn unshift(_: auto, item: T): !usize;
    fn shift(_: auto): T?;
    fn pop(_: auto): T?;
    fn peek(): T?;
    fn peekLast(): T?;
    fn get(index: usize): T?;
    fn removeAt(_: auto, index: usize): T?;
    fn reverse(_: auto);
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class HashedArrayTree {
    leaves: [][]T,
    allocated_leaves: usize,
    power: u6,
    leaf_size: usize,
    mask: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, init_power: u6): !HashedArrayTree<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn grow(_: auto): !void;
    fn push(_: auto, item: T): !usize;
    fn pop(_: auto): T?;
    fn peek(): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): bool;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class StaticDisjointSet {
    parents: []usize,
    ranks: []u8,
    length: usize,
    size: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !StaticDisjointSet;
    fn deinit(_: auto);
    fn dimension(): usize;
    fn subsetCount(): usize;
    fn find(_: auto, x: usize): usize;
    fn findConst(x: usize): usize;
    fn unionSets(_: auto, a: usize, b: usize): bool;
    fn connected(_: auto, a: usize, b: usize): bool;
    fn reset(_: auto);
    fn componentSize(_: auto, x: usize): usize;
    fn getComponentMembers(_: auto, allocator: std.mem.Allocator, x: usize): ![]usize;
}

export class MultiArray {
    heads: []usize,
    tails: []usize,
    counts: []usize,
    values: std.ArrayListUnmanaged(T),
    next_ptrs: std.ArrayListUnmanaged(usize),
    free_slots: std.ArrayListUnmanaged(usize),
    length: usize,
    total_size: usize,
    non_empty_keys: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !MultiArray<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn count(key: usize): usize;
    fn has(key: usize): bool;
    fn set(_: auto, key: usize, value: T): !bool;
    fn push(_: auto, key: usize, value: T): !bool;
    fn get(allocator: std.mem.Allocator, key: usize): ![]T;
    fn deleteKey(_: auto, key: usize): bool;
    fn remove(_: auto, key: usize, value: T): bool;
    fn clear(_: auto);
}

export class VectorOptions {
    initial_length: usize,
    max_length: usize,
    growth_factor: f64,
}

export class Vector {
    items: []T,
    length: usize,
    capacity: usize,
    max_length: usize,
    growth_factor: f64,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): !Vector<T>;
    fn initWithOptions(allocator: std.mem.Allocator, opts: VectorOptions): !Vector<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T): !Vector<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn len(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn reallocate(_: auto, new_cap: usize): !void;
    fn grow(_: auto): !void;
    fn resize(_: auto, new_len: usize, fill_val: T): !void;
    fn push(_: auto, item: T): !usize;
    fn extend(_: auto, source: &[]T): !usize;
    fn pop(_: auto): T?;
    fn peek(): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): bool;
    fn swapRemove(_: auto, index: usize): T?;
    fn orderedRemove(_: auto, index: usize): T?;
    fn fill(_: auto, value: T);
    fn reverse(_: auto);
    fn clear(_: auto);
    fn slice(): &[]T;
    fn sliceMut(_: auto): []T;
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class SparseSet {
    dense: []usize,
    sparse: []usize,
    length: usize,
    size_val: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !SparseSet;
    fn deinit(_: auto);
    fn size(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn has(member: usize): bool;
    fn testMember(member: usize): bool;
    fn add(_: auto, member: usize): bool;
    fn delete(_: auto, member: usize): bool;
    fn clear(_: auto);
    fn denseSlice(): &[]usize;
    fn unionInto(other: SparseSet, dest: &mut SparseSet);
    fn intersectionInto(other: SparseSet, dest: &mut SparseSet);
    fn toSlice(allocator: std.mem.Allocator): ![]usize;
}

export class SparseQueueSet {
    dense: []usize,
    sparse: []usize,
    length: usize,
    head: usize,
    tail: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !SparseQueueSet;
    fn deinit(_: auto);
    fn size(): usize;
    fn visitedCount(): usize;
    fn isEmpty(): bool;
    fn has(member: usize): bool;
    fn isQueued(member: usize): bool;
    fn add(_: auto, member: usize): bool;
    fn enqueue(_: auto, member: usize): bool;
    fn dequeue(_: auto): usize?;
    fn peek(): usize?;
    fn clear(_: auto);
    fn remainingSlice(): &[]usize;
    fn denseSlice(): &[]usize;
}

export class SparseMap {
    dense_keys: []usize,
    dense_vals: []V,
    sparse: []usize,
    length: usize,
    size_val: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !SparseMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn has(key: usize): bool;
    fn get(key: usize): V?;
    fn set(_: auto, key: usize, value: V): bool;
    fn delete(_: auto, key: usize): bool;
    fn clear(_: auto);
    fn keysSlice(): &[]usize;
    fn valuesSlice(): &[]V;
}

export class Heap {
    items: std.ArrayListUnmanaged(T),
    cmp: (T, T) => i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, cmp: (T, T) => i32): Heap<T>;
    fn fromSlice(allocator: std.mem.Allocator, source: &[]T, cmp: (T, T) => i32): !Heap<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn siftUp(_: auto, start_idx: usize);
    fn siftDown(_: auto, start_idx: usize);
    fn heapify(_: auto);
    fn push(_: auto, item: T): !usize;
    fn peek(): T?;
    fn pop(_: auto): T?;
    fn replace(_: auto, item: T): !T?;
    fn pushpop(_: auto, item: T): T;
    fn clear(_: auto);
    fn consume(_: auto, allocator: std.mem.Allocator): ![]T;
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export fn heapifySlice(comptime T: type, slice: []T, cmp: (T, T) => i32);
export fn nsmallest(comptime T: type, allocator: std.mem.Allocator, k: usize, source: &[]T, cmp: (T, T) => i32): ![]T;
export fn nlargest(comptime T: type, allocator: std.mem.Allocator, k: usize, source: &[]T, cmp: (T, T) => i32): ![]T;
export class MinHeap {
    items: std.ArrayListUnmanaged(T),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): MinHeap<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn peek(): T?;
    fn push(_: auto, item: T): !usize;
    fn pop(_: auto): T?;
    fn clear(_: auto);
}

export class MaxHeap {
    items: std.ArrayListUnmanaged(T),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): MaxHeap<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn peek(): T?;
    fn push(_: auto, item: T): !usize;
    fn pop(_: auto): T?;
    fn clear(_: auto);
}

export class FixedReverseHeap {
    items: []T,
    capacity: usize,
    length: usize,
    cmp: (T, T) => i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize, cmp: (T, T) => i32): !FixedReverseHeap<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn peek(): T?;
    fn siftUp(_: auto, start_idx: usize);
    fn siftDown(_: auto, start_idx: usize);
    fn push(_: auto, item: T): usize;
    fn pop(_: auto): T?;
    fn clear(_: auto);
    fn consume(_: auto, allocator: std.mem.Allocator): ![]T;
}

export class FibNode {
    value: T,
    degree: usize,
    parent: usize,
    child: usize,
    left: usize,
    right: usize,
    marked: bool,
}

export class FibonacciHeap {
    nodes: std.ArrayListUnmanaged(FibNode<T>),
    free_list: std.ArrayListUnmanaged(usize),
    min_idx: usize,
    count: usize,
    cmp: (T, T) => i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, cmp: (T, T) => i32): FibonacciHeap<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn peek(): T?;
    fn allocNode(_: auto, value: T): !usize;
    fn insertRoot(_: auto, node_idx: usize);
    fn push(_: auto, value: T): !usize;
    fn linkNodes(_: auto, y: usize, x: usize);
    fn consolidate(_: auto);
    fn pop(_: auto): T?;
    fn unionHeap(_: auto, other: &mut FibonacciHeap<T>): !void;
    fn clear(_: auto);
    fn consume(_: auto, allocator: std.mem.Allocator): ![]T;
}

export fn createMinFibonacciHeapI64(allocator: std.mem.Allocator): FibonacciHeap<i64>;
export fn createMaxFibonacciHeapI64(allocator: std.mem.Allocator): FibonacciHeap<i64>;
export class Interval {
    start: f64,
    end: f64,
    value: T,
    fn init(a: f64, b: f64, value: T): Interval<T>;
    fn containsPoint(point: f64): bool;
    fn overlaps(q_start: f64, q_end: f64): bool;
    fn containedIn(q_start: f64, q_end: f64): bool;
    fn span(): f64;
    fn midpoint(): f64;
}

export class IntervalTreeNode {
    center: f64,
    left: usize,
    right: usize,
    by_start: []Interval<T>,
    by_end: []Interval<T>,
}

export class StaticIntervalTree {
    nodes: std.ArrayListUnmanaged(IntervalTreeNode<T>),
    root: usize,
    count: usize,
    min_start: f64,
    max_end: f64,
    allocator: std.mem.Allocator,
    fn fromIntervals(allocator: std.mem.Allocator, intervals: &[]Interval<T>): !StaticIntervalTree<T>;
    fn buildNode(_: auto, intervals: &[]Interval<T>): !usize;
    fn finalizeNode(_: auto, center: f64, center_items: &[]Interval<T>, left_items: &[]Interval<T>, right_items: &[]Interval<T>): !usize;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn minBound(): f64;
    fn maxBound(): f64;
    fn intervalsContainingPoint(allocator: std.mem.Allocator, point: f64): ![]Interval<T>;
    fn pointCount(point: f64): usize;
    fn intervalsOverlappingInterval(allocator: std.mem.Allocator, low_in: f64, high_in: f64): ![]Interval<T>;
    fn overlapCount(allocator: std.mem.Allocator, low_in: f64, high_in: f64): !usize;
    fn intervalsContainedInInterval(allocator: std.mem.Allocator, low_in: f64, high_in: f64): ![]Interval<T>;
}

export class BiEntry {
    key: K,
    value: V,
}

export class BiMap {
    entries: std.ArrayListUnmanaged(BiEntry<K, V>),
    key_eq: (K, K) => bool,
    val_eq: (V, V) => bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, key_eq: (K, K) => bool, val_eq: (V, V) => bool): BiMap<K, V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn has(key: K): bool;
    fn inverseHas(value: V): bool;
    fn get(key: K): V?;
    fn inverseGet(value: V): K?;
    fn delete(_: auto, key: K): bool;
    fn inverseDelete(_: auto, value: V): bool;
    fn set(_: auto, key: K, value: V): !void;
    fn clear(_: auto);
    fn keys(allocator: std.mem.Allocator): ![]K;
    fn values(allocator: std.mem.Allocator): ![]V;
    fn asEntries(): &[]BiEntry<K, V>;
}

export class StringBiMap {
    forward: std.StringHashMapUnmanaged([]const u8),
    backward: std.StringHashMapUnmanaged([]const u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): StringBiMap;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn has(key: &[]u8): bool;
    fn inverseHas(value: &[]u8): bool;
    fn get(key: &[]u8): (&[]u8)?;
    fn inverseGet(value: &[]u8): (&[]u8)?;
    fn set(_: auto, key: &[]u8, value: &[]u8): !void;
    fn delete(_: auto, key: &[]u8): bool;
    fn inverseDelete(_: auto, value: &[]u8): bool;
    fn clear(_: auto);
}

export class DefaultMapEntry {
    key: K,
    value: V,
}

export class DefaultMap {
    entries: std.ArrayListUnmanaged(DefaultMapEntry<K, V>),
    factory: (K) => V,
    key_eq: (K, K) => bool,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, factory: (K) => V, key_eq: (K, K) => bool): DefaultMap<K, V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn has(key: K): bool;
    fn peek(key: K): V?;
    fn get(_: auto, key: K): !V;
    fn set(_: auto, key: K, value: V): !void;
    fn delete(_: auto, key: K): bool;
    fn clear(_: auto);
}

export class StringDefaultMap {
    map: std.StringHashMapUnmanaged(V),
    factory: (&[]u8) => V,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, factory: (&[]u8) => V): StringDefaultMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn has(key: &[]u8): bool;
    fn peek(key: &[]u8): V?;
    fn get(_: auto, key: &[]u8): !V;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn delete(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
}

export class DefaultWeakMap {
    map: std.AutoHashMapUnmanaged(usize, V),
    factory: (usize) => V,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, factory: (usize) => V): DefaultWeakMap<V>;
    fn deinit(_: auto);
    fn has(handle: usize): bool;
    fn peek(handle: usize): V?;
    fn get(_: auto, handle: usize): !V;
    fn set(_: auto, handle: usize, value: V): !void;
    fn delete(_: auto, handle: usize): bool;
}

export fn defaultFuzzyNormalize(allocator: std.mem.Allocator, raw: &[]u8): FuzzyBuf ! std.mem.Allocator.Error;
export class FuzzyMap {
    map: std.StringHashMapUnmanaged(V),
    owned_keys: std.ArrayListUnmanaged([]u8),
    hash_fn: FuzzyHashFn,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, hash_fn: FuzzyHashFn): FuzzyMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn set(_: auto, raw_key: &[]u8, value: V): !void;
    fn get(raw_key: &[]u8): !V?;
    fn has(raw_key: &[]u8): !bool;
    fn delete(_: auto, raw_key: &[]u8): !bool;
    fn clear(_: auto);
}

export class FuzzyBucket {
    items: std.ArrayListUnmanaged(V),
}

export class FuzzyMultiMap {
    map: std.StringHashMapUnmanaged(usize),
    buckets: std.ArrayListUnmanaged(FuzzyBucket<V>),
    owned_keys: std.ArrayListUnmanaged([]u8),
    total_size: usize,
    hash_fn: FuzzyHashFn,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, hash_fn: FuzzyHashFn): FuzzyMultiMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn set(_: auto, raw_key: &[]u8, value: V): !void;
    fn get(raw_key: &[]u8): !(&[]V)?;
    fn has(raw_key: &[]u8): !bool;
    fn count(raw_key: &[]u8): !usize;
    fn clear(_: auto);
}

export class MultiMapBucket {
    key: K,
    values: std.ArrayListUnmanaged(V),
}

export class MultiMap {
    buckets: std.ArrayListUnmanaged(MultiMapBucket<K, V>),
    key_eq: (K, K) => bool,
    val_eq: (V, V) => bool,
    unique_values: bool,
    total_size: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, key_eq: (K, K) => bool, val_eq: (V, V) => bool, unique_values: bool): MultiMap<K, V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn isEmpty(): bool;
    fn findBucket(key: K): usize?;
    fn has(key: K): bool;
    fn hasAssociation(key: K, value: V): bool;
    fn count(key: K): usize;
    fn get(key: K): (&[]V)?;
    fn set(_: auto, key: K, value: V): !void;
    fn remove(_: auto, key: K, value: V): bool;
    fn delete(_: auto, key: K): bool;
    fn clear(_: auto);
    fn keys(allocator: std.mem.Allocator): ![]K;
}

export class StringMultiMap {
    index: std.StringHashMapUnmanaged(usize),
    buckets: std.ArrayListUnmanaged(std.ArrayListUnmanaged(V)),
    total_size: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): StringMultiMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn has(key: &[]u8): bool;
    fn get(key: &[]u8): (&[]V)?;
    fn count(key: &[]u8): usize;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn delete(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
}

export class MultiSetEntry {
    item: K,
    count: usize,
}

export class MultiSet {
    entries: std.ArrayListUnmanaged(MultiSetEntry<K>),
    key_eq: (K, K) => bool,
    total_size: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, key_eq: (K, K) => bool): MultiSet<K>;
    fn fromSlice(allocator: std.mem.Allocator, items: &[]K, key_eq: (K, K) => bool): !MultiSet<K>;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn isEmpty(): bool;
    fn findIndex(item: K): usize?;
    fn has(item: K): bool;
    fn get(item: K): usize;
    fn multiplicity(item: K): usize;
    fn add(_: auto, item: K, count: usize): !void;
    fn set(_: auto, item: K, count: usize): !void;
    fn remove(_: auto, item: K, count: usize): bool;
    fn delete(_: auto, item: K): bool;
    fn clear(_: auto);
    fn top(allocator: std.mem.Allocator, k: usize): ![]MultiSetEntry<K>;
    fn isSubset(other: MultiSet<K>): bool;
    fn isSuperset(other: MultiSet<K>): bool;
    fn asEntries(): &[]MultiSetEntry<K>;
}

export class StringMultiSet {
    map: std.StringHashMapUnmanaged(usize),
    total_size: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): StringMultiSet;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn has(item: &[]u8): bool;
    fn get(item: &[]u8): usize;
    fn add(_: auto, item: &[]u8, count: usize): !void;
    fn remove(_: auto, item: &[]u8, count: usize): bool;
    fn delete(_: auto, item: &[]u8): bool;
    fn clear(_: auto);
}

export class StringSet {
    map: std.StringHashMapUnmanaged(u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): StringSet;
    fn fromSlice(allocator: std.mem.Allocator, items: &[]&[]u8): !StringSet;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn has(item: &[]u8): bool;
    fn add(_: auto, item: &[]u8): !void;
    fn delete(_: auto, item: &[]u8): bool;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]&[]u8;
}

export class SetOps {
    fn addAll(target: &mut StringSet, src: StringSet): !void;
    fn unionSets(allocator: std.mem.Allocator, a: StringSet, b: StringSet): !StringSet;
    fn intersection(allocator: std.mem.Allocator, a: StringSet, b: StringSet): !StringSet;
    fn difference(allocator: std.mem.Allocator, a: StringSet, b: StringSet): !StringSet;
    fn symmetricDifference(allocator: std.mem.Allocator, a: StringSet, b: StringSet): !StringSet;
    fn isSubset(a: StringSet, b: StringSet): bool;
    fn isSuperset(a: StringSet, b: StringSet): bool;
    fn isDisjoint(a: StringSet, b: StringSet): bool;
    fn intersectionSize(a: StringSet, b: StringSet): usize;
    fn unionSize(a: StringSet, b: StringSet): usize;
    fn jaccard(a: StringSet, b: StringSet): f64;
    fn overlap(a: StringSet, b: StringSet): f64;
    fn dice(a: StringSet, b: StringSet): f64;
    fn cosine(a: StringSet, b: StringSet): f64;
}

export class LruEvicted {
    evicted: bool,
    key: &[]u8,
    value: V,
}

export class LRUCache {
    keys: []&[]u8,
    values: []V,
    forward: []usize,
    backward: []usize,
    items: std.StringHashMapUnmanaged(usize),
    capacity: usize,
    length: usize,
    head: usize,
    tail: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !LRUCache<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn moveToHead(_: auto, ptr: usize);
    fn has(key: &[]u8): bool;
    fn peek(key: &[]u8): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn setpop(_: auto, key: &[]u8, value: V): !LruEvicted<V>;
    fn clear(_: auto);
    fn keysSlice(allocator: std.mem.Allocator): ![]&[]u8;
    fn valuesSlice(allocator: std.mem.Allocator): ![]V;
}

export class LRUCacheWithDelete {
    keys: []&[]u8,
    values: []V,
    forward: []usize,
    backward: []usize,
    free_slots: []usize,
    free_top: usize,
    allocated: usize,
    items: std.StringHashMapUnmanaged(usize),
    capacity: usize,
    length: usize,
    head: usize,
    tail: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !LRUCacheWithDelete<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn unlink(_: auto, ptr: usize);
    fn linkHead(_: auto, ptr: usize);
    fn moveToHead(_: auto, ptr: usize);
    fn has(key: &[]u8): bool;
    fn peek(key: &[]u8): V?;
    fn get(_: auto, key: &[]u8): V?;
    fn setpop(_: auto, key: &[]u8, value: V): !LruEvicted<V>;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn removePop(_: auto, key: &[]u8): V?;
    fn remove(_: auto, key: &[]u8): bool;
    fn delete(_: auto, key: &[]u8): bool;
    fn pop(_: auto): LruEvicted<V>?;
    fn clear(_: auto);
    fn keysSlice(allocator: std.mem.Allocator): ![]&[]u8;
}

export class LRUStack {
    cache: LRUCacheWithDelete<u8>,
    fn init(allocator: std.mem.Allocator, capacity: usize): !LRUStack;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn has(key: &[]u8): bool;
    fn push(_: auto, key: &[]u8): !void;
    fn touch(_: auto, key: &[]u8): bool;
    fn remove(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]&[]u8;
}

export class BloomFilter {
    bits: []u32,
    length: usize,
    hash_functions: u32,
    expected_capacity: usize,
    target_error_rate: f64,
    items_added: usize,
    allocator: std.mem.Allocator,
    fn optimalBitLength(capacity: usize, error_rate: f64): usize;
    fn optimalHashCount(bit_length: usize, capacity: usize): u32;
    fn init(allocator: std.mem.Allocator, capacity: usize, error_rate: f64): !BloomFilter;
    fn initExact(allocator: std.mem.Allocator, bit_length: usize, hash_functions: u32): !BloomFilter;
    fn deinit(_: auto);
    fn bitCount(): usize;
    fn hashCount(): u32;
    fn size(): usize;
    fn add(_: auto, item: &[]u8);
    fn testItem(item: &[]u8): bool;
    fn popcount(): usize;
    fn rate(): f64;
    fn clear(_: auto);
    fn unionWith(_: auto, other: BloomFilter): bool;
    fn intersectWith(_: auto, other: BloomFilter): bool;
}

export class BitSet {
    words: []u32,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !BitSet;
    fn clone(allocator: std.mem.Allocator): !BitSet;
    fn deinit(_: auto);
    fn bitLength(): usize;
    fn maskTail(_: auto);
    fn get(index: usize): u1;
    fn testBit(index: usize): bool;
    fn set(_: auto, index: usize, value: u1);
    fn reset(_: auto, index: usize);
    fn flip(_: auto, index: usize);
    fn clear(_: auto);
    fn fill(_: auto);
    fn invert(_: auto);
    fn count(): usize;
    fn popcount(): usize;
    fn isEmpty(): bool;
    fn rank(index: usize): usize;
    fn select(k: usize): usize?;
    fn firstSet(): usize?;
    fn lastSet(): usize?;
    fn nextSet(from_index: usize): usize?;
    fn andWith(_: auto, other: BitSet);
    fn orWith(_: auto, other: BitSet);
    fn xorWith(_: auto, other: BitSet);
    fn andNotWith(_: auto, other: BitSet);
    fn isSubsetOf(other: BitSet): bool;
    fn equals(other: BitSet): bool;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class BitVector {
    words: []u32,
    length: usize,
    capacity_bits: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, initial_bits: usize): !BitVector;
    fn deinit(_: auto);
    fn bitLength(): usize;
    fn size(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn ensureCapacity(_: auto, min_bits: usize): !void;
    fn push(_: auto, bit_val: u1): !usize;
    fn pop(_: auto): u1?;
    fn getRaw(index: usize): u1;
    fn get(index: usize): u1;
    fn testBit(index: usize): bool;
    fn set(_: auto, index: usize, bit_val: u1);
    fn reset(_: auto, index: usize);
    fn flip(_: auto, index: usize);
    fn resize(_: auto, new_len: usize, fill_val: u1): !void;
    fn count(): usize;
    fn popcount(): usize;
    fn rank(index: usize): usize;
    fn select(k: usize): usize?;
    fn clear(_: auto);
    fn toBitSet(allocator: std.mem.Allocator): !BitSet;
    fn toString(allocator: std.mem.Allocator): ![]u8;
}

export class TrieEdge {
    byte: u8,
    child: usize,
}

export class TrieNode {
    edges: std.ArrayListUnmanaged(TrieEdge),
    is_terminal: bool,
}

export class Trie {
    nodes: std.ArrayListUnmanaged(TrieNode),
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): !Trie;
    fn fromSlice(allocator: std.mem.Allocator, words: &[]&[]u8): !Trie;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn findChild(node_idx: usize, b: u8): usize?;
    fn add(_: auto, word: &[]u8): !bool;
    fn has(word: &[]u8): bool;
    fn hasPrefix(prefix: &[]u8): bool;
    fn remove(_: auto, word: &[]u8): bool;
    fn delete(_: auto, word: &[]u8): bool;
    fn countSubtree(node_idx: usize): usize;
    fn countPrefix(prefix: &[]u8): usize;
    fn longestPrefixLen(text: &[]u8): usize?;
    fn longestPrefix(text: &[]u8): (&[]u8)?;
    fn collectSubtree(allocator: std.mem.Allocator, node_idx: usize, buf: &mut std.ArrayListUnmanaged(u8), out: &mut std.ArrayListUnmanaged([]u8)): !void;
    fn find(allocator: std.mem.Allocator, prefix: &[]u8): ![][]u8;
    fn clear(_: auto): !void;
}

export class TrieMapEntry {
    key: []u8,
    value: V,
}

export class TrieMapNode {
    edges: std.ArrayListUnmanaged(TrieEdge),
    has_value: bool,
    value: V,
}

export class TrieMap {
    nodes: std.ArrayListUnmanaged(TrieMapNode<V>),
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): !TrieMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn findChild(node_idx: usize, b: u8): usize?;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn get(key: &[]u8): V?;
    fn has(key: &[]u8): bool;
    fn update(_: auto, key: &[]u8, updater: (V?) => V): !void;
    fn delete(_: auto, key: &[]u8): bool;
    fn remove(_: auto, key: &[]u8): bool;
    fn collectEntries(allocator: std.mem.Allocator, node_idx: usize, buf: &mut std.ArrayListUnmanaged(u8), out: &mut std.ArrayListUnmanaged(TrieMapEntry<V>)): !void;
    fn find(allocator: std.mem.Allocator, prefix: &[]u8): ![]TrieMapEntry<V>;
    fn clear(_: auto): !void;
}

export class SemiDynamicNode {
    byte: u8,
    is_terminal: bool,
    first_child: u32,
    next_sibling: u32,
}

export class SemiDynamicTrie {
    nodes: std.ArrayListUnmanaged(SemiDynamicNode),
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): !SemiDynamicTrie;
    fn deinit(_: auto);
    fn size(): usize;
    fn nodeCount(): usize;
    fn findChild(parent_idx: u32, b: u8): u32?;
    fn add(_: auto, word: &[]u8): !bool;
    fn has(word: &[]u8): bool;
    fn collectDFS(allocator: std.mem.Allocator, node_idx: u32, buf: &mut std.ArrayListUnmanaged(u8), out: &mut std.ArrayListUnmanaged([]u8)): !void;
    fn find(allocator: std.mem.Allocator, prefix: &[]u8): ![][]u8;
    fn clear(_: auto): !void;
}

export class CritBitDiff {
    byte_index: usize,
    other_bits: u8,
    direction: u1,
}

export fn findCriticalBit(a: &[]u8, b: &[]u8): CritBitDiff?;
export fn evalCritBitDirection(key: &[]u8, byte_index: usize, other_bits: u8): usize;
export class CritbitEntry {
    key: &[]u8,
    value: V,
}

export class CritbitNode {
    is_leaf: bool,
    byte_index: usize,
    other_bits: u8,
    left: usize,
    right: usize,
    key: &[]u8,
    value: V,
}

export class CritbitTreeMap {
    nodes: std.ArrayListUnmanaged(CritbitNode<V>),
    free_list: std.ArrayListUnmanaged(usize),
    root: usize,
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): CritbitTreeMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn allocNode(_: auto, node: CritbitNode<V>): !usize;
    fn findBestLeaf(key: &[]u8): usize;
    fn get(key: &[]u8): V?;
    fn has(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn delete(_: auto, key: &[]u8): bool;
    fn minKey(): (&[]u8)?;
    fn maxKey(): (&[]u8)?;
    fn collectSubtree(allocator: std.mem.Allocator, node_idx: usize, out: &mut std.ArrayListUnmanaged(CritbitEntry<V>)): !void;
    fn findPrefix(allocator: std.mem.Allocator, prefix: &[]u8): ![]CritbitEntry<V>;
    fn entries(allocator: std.mem.Allocator): ![]CritbitEntry<V>;
    fn keys(allocator: std.mem.Allocator): ![]&[]u8;
    fn clear(_: auto);
}

export class FixedCritbitTreeMap {
    nodes: []CritbitNode<V>,
    free_slots: []usize,
    free_top: usize,
    allocated: usize,
    root: usize,
    capacity: usize,
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !FixedCritbitTreeMap<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn allocSlot(_: auto, node: CritbitNode<V>): usize?;
    fn findBestLeaf(key: &[]u8): usize;
    fn get(key: &[]u8): V?;
    fn has(key: &[]u8): bool;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn delete(_: auto, key: &[]u8): bool;
    fn clear(_: auto);
}

export fn buildSuffixArray(allocator: std.mem.Allocator, text: &[]u8): ![]usize;
export fn buildLcpArray(allocator: std.mem.Allocator, text: &[]u8, sa: &[]usize): ![]usize;
export class SuffixArray {
    source: &[]u8,
    array: []usize,
    lcp: []usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, text: &[]u8): !SuffixArray;
    fn deinit(_: auto);
    fn length(): usize;
    fn suffixSlice(): &[]usize;
    fn lcpSlice(): &[]usize;
    fn comparePrefix(suffix_start: usize, pattern: &[]u8): i32;
    fn lowerBoundPattern(pattern: &[]u8): usize;
    fn upperBoundPattern(pattern: &[]u8): usize;
    fn has(pattern: &[]u8): bool;
    fn countOccurrences(pattern: &[]u8): usize;
    fn findAll(allocator: std.mem.Allocator, pattern: &[]u8): ![]usize;
    fn longestRepeatedSubstring(): &[]u8;
    fn suffixAt(rank_idx: usize): (&[]u8)?;
}

export class GeneralizedSuffixArray {
    combined: []u8,
    doc_ids: []usize,
    array: []usize,
    lcp: []usize,
    doc_count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, docs: &[]&[]u8): !GeneralizedSuffixArray;
    fn deinit(_: auto);
    fn documentCount(): usize;
    fn length(): usize;
    fn longestCommonSubstring(allocator: std.mem.Allocator): !&[]u8;
    fn findDocumentsContaining(allocator: std.mem.Allocator, pattern: &[]u8): ![]usize;
}

export class BKChildEdge {
    distance: usize,
    child: usize,
}

export class BKNode {
    item: &[]u8,
    children: std.ArrayListUnmanaged(BKChildEdge),
}

export class BKMatch {
    item: &[]u8,
    distance: usize,
}

export class BKTree {
    nodes: std.ArrayListUnmanaged(BKNode),
    metric: DiscreteMetricFn,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, metric: DiscreteMetricFn): BKTree;
    fn fromSlice(allocator: std.mem.Allocator, items: &[]&[]u8, metric: DiscreteMetricFn): !BKTree;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn add(_: auto, item: &[]u8): !void;
    fn search(allocator: std.mem.Allocator, query: &[]u8, max_distance: usize): ![]BKMatch;
    fn nearest(allocator: std.mem.Allocator, query: &[]u8): !BKMatch?;
    fn clear(_: auto);
}

export class KDPoint {
    coords: &[]f64,
    value: V,
}

export class KDMatch {
    value: V,
    coords: &[]f64,
    distance: f64,
}

export class KDNode {
    point: KDPoint<V>,
    axis: usize,
    left: usize,
    right: usize,
}

export class KDTree {
    nodes: std.ArrayListUnmanaged(KDNode<V>),
    root: usize,
    dims: usize,
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, points: &[]KDPoint<V>, dims: usize): !KDTree<V>;
    fn buildRecursive(_: auto, slice: []KDPoint<V>, depth: usize): !usize;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimensions(): usize;
    fn distSq(a: &[]f64, b: &[]f64): f64;
    fn nearestRecursive(node_idx: usize, query: &[]f64, best_idx: &mut usize, best_dist_sq: &mut f64);
    fn nearestNeighbor(query: &[]f64): KDMatch<V>?;
    fn knnRecursive(allocator: std.mem.Allocator, node_idx: usize, query: &[]f64, k: usize, results: &mut std.ArrayListUnmanaged(KDMatch<V>)): !void;
    fn kNearestNeighbors(allocator: std.mem.Allocator, k: usize, query: &[]f64): ![]KDMatch<V>;
    fn radiusRecursive(allocator: std.mem.Allocator, node_idx: usize, query: &[]f64, radius: f64, radius_sq: f64, out: &mut std.ArrayListUnmanaged(KDMatch<V>)): !void;
    fn radiusSearch(allocator: std.mem.Allocator, query: &[]f64, radius: f64): ![]KDMatch<V>;
    fn rangeRecursive(allocator: std.mem.Allocator, node_idx: usize, min_bounds: &[]f64, max_bounds: &[]f64, out: &mut std.ArrayListUnmanaged(KDPoint<V>)): !void;
    fn rangeSearch(allocator: std.mem.Allocator, min_bounds: &[]f64, max_bounds: &[]f64): ![]KDPoint<V>;
}

export class VPMatch {
    item: T,
    distance: f64,
}

export class VPNode {
    item: T,
    threshold: f64,
    left: usize,
    right: usize,
}

export class VPTree {
    nodes: std.ArrayListUnmanaged(VPNode<T>),
    root: usize,
    count: usize,
    distance_fn: (T, T) => f64,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, items: &[]T, distance_fn: (T, T) => f64): !VPTree<T>;
    fn buildRecursive(_: auto, slice: []T): !usize;
    fn deinit(_: auto);
    fn size(): usize;
    fn knnRecursive(allocator: std.mem.Allocator, node_idx: usize, query: T, k: usize, tau: &mut f64, results: &mut std.ArrayListUnmanaged(VPMatch<T>)): !void;
    fn nearestNeighbors(allocator: std.mem.Allocator, k: usize, query: T): ![]VPMatch<T>;
    fn radiusRecursive(allocator: std.mem.Allocator, node_idx: usize, query: T, radius: f64, out: &mut std.ArrayListUnmanaged(VPMatch<T>)): !void;
    fn neighborsWithinRadius(allocator: std.mem.Allocator, radius: f64, query: T): ![]VPMatch<T>;
}

export fn defaultTokenize(allocator: std.mem.Allocator, text: &[]u8): ![][]u8;
export class InvertedIndex {
    docs: std.ArrayListUnmanaged(V),
    postings: std.ArrayListUnmanaged(std.ArrayListUnmanaged(usize)),
    term_map: std.StringHashMapUnmanaged(usize),
    owned_terms: std.ArrayListUnmanaged([]u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): InvertedIndex<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn dimension(): usize;
    fn add(_: auto, text: &[]u8, doc: V): !void;
    fn addTokens(_: auto, tokens: &[]&[]u8, doc: V): !void;
    fn get(allocator: std.mem.Allocator, term: &[]u8): ![]V;
    fn andQuery(allocator: std.mem.Allocator, query: &[]u8): ![]V;
    fn orQuery(allocator: std.mem.Allocator, query: &[]u8): ![]V;
    fn search(allocator: std.mem.Allocator, query: &[]u8): ![]V;
    fn clear(_: auto);
}

export class PassjoinMatch {
    item: &[]u8,
    distance: usize,
}

export class PassjoinIndex {
    max_distance: usize,
    items: std.ArrayListUnmanaged([]const u8),
    seg_map: std.StringHashMapUnmanaged(usize),
    buckets: std.ArrayListUnmanaged(PassjoinBucket),
    owned_keys: std.ArrayListUnmanaged([]u8),
    min_len: usize,
    max_len: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, max_distance: usize): PassjoinIndex;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxDist(): usize;
    fn makeSegmentKey(allocator: std.mem.Allocator, str_len: usize, part: usize, seg: &[]u8): ![]u8;
    fn add(_: auto, item: &[]u8): !void;
    fn search(allocator: std.mem.Allocator, query: &[]u8): ![]PassjoinMatch;
    fn clear(_: auto);
}

export class SymSpellOptions {
    max_distance: usize,
    prefix_length: usize,
}

export class SymSpellMatch {
    term: &[]u8,
    distance: usize,
    frequency: usize,
}

export class SymSpell {
    max_distance: usize,
    prefix_length: usize,
    terms: std.ArrayListUnmanaged([]const u8),
    freqs: std.ArrayListUnmanaged(usize),
    exact_map: std.StringHashMapUnmanaged(usize),
    deletes_map: std.StringHashMapUnmanaged(usize),
    delete_buckets: std.ArrayListUnmanaged(SymDeleteBucket),
    owned_deletes: std.ArrayListUnmanaged([]u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, opts: SymSpellOptions): SymSpell;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxDist(): usize;
    fn generateDeletes(allocator: std.mem.Allocator, word: &[]u8, max_d: usize, out: &mut std.ArrayListUnmanaged([]u8)): !void;
    fn add(_: auto, term: &[]u8, frequency: usize): !void;
    fn hasExact(term: &[]u8): bool;
    fn search(allocator: std.mem.Allocator, query: &[]u8, edit_dist_in: usize): ![]SymSpellMatch;
    fn bestSuggestion(allocator: std.mem.Allocator, query: &[]u8, edit_dist: usize): !SymSpellMatch?;
    fn clear(_: auto);
}

export class FixedQueue {
    items: []T,
    capacity: usize,
    head: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !FixedQueue<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn isFull(): bool;
    fn enqueue(_: auto, item: T): !usize;
    fn tryEnqueue(_: auto, item: T): bool;
    fn dequeue(_: auto): T?;
    fn peek(): T?;
    fn peekLast(): T?;
    fn get(index: usize): T?;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class RingDeque {
    items: []T,
    head: usize,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): RingDeque<T>;
    fn initCapacity(allocator: std.mem.Allocator, min_cap: usize): !RingDeque<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn capacity(): usize;
    fn isEmpty(): bool;
    fn grow(_: auto): !void;
    fn push(_: auto, item: T): !usize;
    fn unshift(_: auto, item: T): !usize;
    fn pop(_: auto): T?;
    fn shift(_: auto): T?;
    fn peekFirst(): T?;
    fn peekLast(): T?;
    fn get(index: usize): T?;
    fn set(_: auto, index: usize, value: T): bool;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]T;
}

export class IntLruEvicted {
    evicted: bool,
    key: u64,
    value: V,
}

export class IntLRUCache {
    keys: []u64,
    values: []V,
    forward: []usize,
    backward: []usize,
    items: std.AutoHashMapUnmanaged(u64, usize),
    capacity: usize,
    length: usize,
    head: usize,
    tail: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !IntLRUCache<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn maxCapacity(): usize;
    fn isEmpty(): bool;
    fn moveToHead(_: auto, ptr: usize);
    fn has(key: u64): bool;
    fn peek(key: u64): V?;
    fn get(_: auto, key: u64): V?;
    fn setpop(_: auto, key: u64, value: V): !IntLruEvicted<V>;
    fn set(_: auto, key: u64, value: V): !void;
    fn clear(_: auto);
}

export class IntLRUCacheWithDelete {
    keys: []u64,
    values: []V,
    forward: []usize,
    backward: []usize,
    free_slots: []usize,
    free_top: usize,
    allocated: usize,
    items: std.AutoHashMapUnmanaged(u64, usize),
    capacity: usize,
    length: usize,
    head: usize,
    tail: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize): !IntLRUCacheWithDelete<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn unlink(_: auto, ptr: usize);
    fn linkHead(_: auto, ptr: usize);
    fn moveToHead(_: auto, ptr: usize);
    fn has(key: u64): bool;
    fn peek(key: u64): V?;
    fn get(_: auto, key: u64): V?;
    fn setpop(_: auto, key: u64, value: V): !IntLruEvicted<V>;
    fn set(_: auto, key: u64, value: V): !void;
    fn removePop(_: auto, key: u64): V?;
    fn remove(_: auto, key: u64): bool;
    fn clear(_: auto);
}

export class CountingBloomFilter {
    counters: []u8,
    hash_functions: u32,
    items_count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, capacity: usize, error_rate: f64): !CountingBloomFilter;
    fn deinit(_: auto);
    fn slotCount(): usize;
    fn hashCount(): u32;
    fn size(): usize;
    fn add(_: auto, item: &[]u8);
    fn remove(_: auto, item: &[]u8): bool;
    fn testItem(item: &[]u8): bool;
    fn estimateCount(item: &[]u8): u8;
    fn clear(_: auto);
}

export class RadixEntry {
    key: []u8,
    value: V,
}

export class RadixNode {
    edge: []u8,
    children: std.ArrayListUnmanaged(usize),
    has_value: bool,
    value: V,
}

export class RadixTree {
    nodes: std.ArrayListUnmanaged(RadixNode<V>),
    count: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): !RadixTree<V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn set(_: auto, key: &[]u8, value: V): !void;
    fn get(key: &[]u8): V?;
    fn has(key: &[]u8): bool;
    fn delete(_: auto, key: &[]u8): bool;
    fn longestPrefixValue(text: &[]u8): V?;
    fn collectSubtree(allocator: std.mem.Allocator, node_idx: usize, buf: &mut std.ArrayListUnmanaged(u8), out: &mut std.ArrayListUnmanaged(RadixEntry<V>)): !void;
    fn findPrefix(allocator: std.mem.Allocator, prefix: &[]u8): ![]RadixEntry<V>;
}

export class FenwickTree {
    tree: []i64,
    length: usize,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, length: usize): !FenwickTree;
    fn fromSlice(allocator: std.mem.Allocator, values: &[]i64): !FenwickTree;
    fn deinit(_: auto);
    fn size(): usize;
    fn add(_: auto, index: usize, delta: i64);
    fn prefixSum(index: usize): i64;
    fn rangeSum(left: usize, right: usize): i64;
    fn get(index: usize): i64;
    fn set(_: auto, index: usize, value: i64);
    fn lowerBoundPrefix(target: i64): usize?;
    fn clear(_: auto);
}

export class SegmentTree {
    tree: []T,
    length: usize,
    identity: T,
    combine: (T, T) => T,
    allocator: std.mem.Allocator,
    fn fromSlice(allocator: std.mem.Allocator, values: &[]T, identity: T, combine: (T, T) => T): !SegmentTree<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn get(index: usize): T?;
    fn update(_: auto, index: usize, value: T);
    fn query(left_in: usize, right_in: usize): T;
}

export class SkipListEntry {
    key: K,
    value: V,
}

export class SkipNode {
    key: K,
    value: V,
    level: usize,
    forward: [SK_MAX_LEVEL]usize,
}

export class SkipList {
    nodes: std.ArrayListUnmanaged(SkipNode<K, V>),
    free_list: std.ArrayListUnmanaged(usize),
    level: usize,
    count: usize,
    rng_state: u64,
    cmp: (K, K) => i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, cmp: (K, K) => i32): !SkipList<K, V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn randomLevel(_: auto): usize;
    fn allocNode(_: auto, key: K, value: V, lvl: usize): !usize;
    fn get(key: K): V?;
    fn has(key: K): bool;
    fn set(_: auto, key: K, value: V): !void;
    fn delete(_: auto, key: K): bool;
    fn minKey(): K?;
    fn range(allocator: std.mem.Allocator, low: K, high: K): ![]SkipListEntry<K, V>;
    fn clear(_: auto): !void;
}

export class IntSet {
    map: std.AutoHashMapUnmanaged(u64, u8),
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator): IntSet;
    fn fromSlice(allocator: std.mem.Allocator, items: &[]u64): !IntSet;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn has(item: u64): bool;
    fn add(_: auto, item: u64): !void;
    fn delete(_: auto, item: u64): bool;
    fn clear(_: auto);
    fn toSlice(allocator: std.mem.Allocator): ![]u64;
}

export class IntPair {
    first: u64,
    second: u64,
}

export class IntSetOps {
    fn addAll(target: &mut IntSet, src: IntSet): !void;
    fn unionSets(allocator: std.mem.Allocator, a: IntSet, b: IntSet): !IntSet;
    fn intersection(allocator: std.mem.Allocator, a: IntSet, b: IntSet): !IntSet;
    fn difference(allocator: std.mem.Allocator, a: IntSet, b: IntSet): !IntSet;
    fn symmetricDifference(allocator: std.mem.Allocator, a: IntSet, b: IntSet): !IntSet;
    fn isSubset(a: IntSet, b: IntSet): bool;
    fn isSuperset(a: IntSet, b: IntSet): bool;
    fn isDisjoint(a: IntSet, b: IntSet): bool;
    fn intersectionSize(a: IntSet, b: IntSet): usize;
    fn unionSize(a: IntSet, b: IntSet): usize;
    fn jaccard(a: IntSet, b: IntSet): f64;
    fn overlap(a: IntSet, b: IntSet): f64;
    fn dice(a: IntSet, b: IntSet): f64;
    fn cosine(a: IntSet, b: IntSet): f64;
    fn cartesianProduct(allocator: std.mem.Allocator, a: IntSet, b: IntSet): ![]IntPair;
}

export class OrderedSet {
    items: std.ArrayListUnmanaged(T),
    cmp: (T, T) => i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, cmp: (T, T) => i32): OrderedSet<T>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn lowerBoundIdx(value: T): usize;
    fn upperBoundIdx(value: T): usize;
    fn has(value: T): bool;
    fn add(_: auto, value: T): !bool;
    fn delete(_: auto, value: T): bool;
    fn min(): T?;
    fn max(): T?;
    fn floor(value: T): T?;
    fn ceil(value: T): T?;
    fn rank(value: T): usize;
    fn select(index: usize): T?;
    fn rangeSlice(low: T, high: T): &[]T;
    fn asSlice(): &[]T;
    fn clear(_: auto);
    fn unionWith(allocator: std.mem.Allocator, other: OrderedSet<T>): !OrderedSet<T>;
    fn intersectWith(allocator: std.mem.Allocator, other: OrderedSet<T>): !OrderedSet<T>;
    fn differenceWith(allocator: std.mem.Allocator, other: OrderedSet<T>): !OrderedSet<T>;
}

export class OrderedMapEntry {
    key: K,
    value: V,
}

export class OrderedMap {
    entries: std.ArrayListUnmanaged(OrderedMapEntry<K, V>),
    cmp: (K, K) => i32,
    allocator: std.mem.Allocator,
    fn init(allocator: std.mem.Allocator, cmp: (K, K) => i32): OrderedMap<K, V>;
    fn deinit(_: auto);
    fn size(): usize;
    fn isEmpty(): bool;
    fn lowerBoundIdx(key: K): usize;
    fn upperBoundIdx(key: K): usize;
    fn has(key: K): bool;
    fn get(key: K): V?;
    fn set(_: auto, key: K, value: V): !void;
    fn delete(_: auto, key: K): bool;
    fn minEntry(): OrderedMapEntry<K, V>?;
    fn maxEntry(): OrderedMapEntry<K, V>?;
    fn floorEntry(key: K): OrderedMapEntry<K, V>?;
    fn ceilEntry(key: K): OrderedMapEntry<K, V>?;
    fn rangeSlice(low: K, high: K): &[]OrderedMapEntry<K, V>;
    fn asEntries(): &[]OrderedMapEntry<K, V>;
    fn clear(_: auto);
}

export class MultiSetOps {
    fn unionBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): !StringMultiSet;
    fn sumBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): !StringMultiSet;
    fn intersectionBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): !StringMultiSet;
    fn differenceBag(allocator: std.mem.Allocator, a: StringMultiSet, b: StringMultiSet): !StringMultiSet;
    fn jaccardBag(a: StringMultiSet, b: StringMultiSet): f64;
    fn cosineBag(a: StringMultiSet, b: StringMultiSet): f64;
    fn shannonEntropy(ms: StringMultiSet): f64;
}

