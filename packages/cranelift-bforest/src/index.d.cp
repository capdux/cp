// Type definitions for CP

export class Node {
    raw: u32,
    fn new(idx: usize): Node;
    fn fromU32(x: u32): Node;
    fn reservedValue(): Node;
    fn isReservedValue(): bool;
    fn index(): usize;
    fn asU32(): u32;
    fn eql(other: Node): bool;
}

export class PackedNode {
    inner: Node,
    fn none(): PackedNode;
    fn some(n: Node): PackedNode;
    fn fromOption(opt: Node?): PackedNode;
    fn isNone(): bool;
    fn isSome(): bool;
    fn expand(): Node?;
    fn take(_: auto): Node?;
}

export class SetValue {
    unit: u8,
    fn new(): SetValue;
}

export class SearchResult {
    found: bool,
    idx: usize,
}

export fn KeyValue(comptime K: type, comptime V: type): type;
export enum BoundKind {
    Unbounded = 0,
    Included = 1,
    Excluded = 2
}

export fn Bound(comptime K: type): type;
export fn DefaultComparator(comptime K: type): type;
export fn binarySearchWith(comptime K: type, comptime C: type, comp: &C, k: K, s: &[]K): SearchResult;
export fn sliceInsert(comptime T: type, s: []T, pos: usize, x: T);
export fn sliceShift(comptime T: type, s: []T, n: usize);
export enum Removed {
    Healthy = 0,
    Rightmost = 1,
    Underflow = 2,
    Empty = 3
}

export fn removedStatus(removed_idx: usize, new_size: usize, cap: usize): Removed;
export fn splitPos(cap: usize, ins: usize): usize;
export enum NodeKind {
    Inner = 0,
    Leaf = 1,
    Free = 2
}

export fn InnerSlices(comptime K: type): type;
export fn LeafSlices(comptime K: type, comptime V: type): type;
export fn LeafSlicesMut(comptime K: type, comptime V: type): type;
export fn SplitOff(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type;
export fn NodeData(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type;
export fn NodePool(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type;
export class LeafPos {
    node: Node,
    entry: usize,
}

export fn RightSibling(comptime K: type): type;
export fn Path(comptime K: type, comptime V: type, comptime LEAF_CAP: usize): type;
export enum RangeDirection {
    None = 0,
    Next = 1,
    NextBack = 2
}

export fn MapForest(comptime K: type, comptime V: type): type;
export fn MapCursorRaw(comptime K: type, comptime V: type): type;
export fn MapCursor(comptime K: type, comptime V: type, comptime C: type): type;
export fn MapCursorMut(comptime K: type, comptime V: type, comptime C: type): type;
export fn MapIter(comptime K: type, comptime V: type): type;
export fn MapIntoIter(comptime K: type, comptime V: type): type;
export fn MapRange(comptime K: type, comptime V: type, comptime C: type): type;
export fn Map(comptime K: type, comptime V: type): type;
export fn SetForest(comptime K: type): type;
export fn SetCursor(comptime K: type, comptime C: type): type;
export fn SetIter(comptime K: type): type;
export fn Set(comptime K: type): type;
