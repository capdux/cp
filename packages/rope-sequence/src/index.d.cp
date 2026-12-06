// Type definitions for CP

export enum RopeNodeKind {
    leaf,
    append
}

export class RopeNode {
    kind: RopeNodeKind,
    values: &[]T,
    left: (&RopeNode<T>)?,
    right: (&RopeNode<T>)?,
    length: usize,
    depth: usize,
    fn createLeaf(allocator: std.mem.Allocator, items: &[]T): !&RopeNode<T>;
    fn createLeafOwned(allocator: std.mem.Allocator, owned_items: &[]T): !&RopeNode<T>;
    fn createAppend(allocator: std.mem.Allocator, left_node: &RopeNode<T>, right_node: &RopeNode<T>): !&RopeNode<T>;
    fn getInner(i: usize): T;
    fn flattenInto(allocator: std.mem.Allocator, out: &mut std.ArrayList(T)): !void;
    fn flatten(allocator: std.mem.Allocator): ![]T;
    fn leafAppend(allocator: std.mem.Allocator, other: &RopeNode<T>): !(&RopeNode<T>)?;
    fn leafPrepend(allocator: std.mem.Allocator, other: &RopeNode<T>): !(&RopeNode<T>)?;
    fn appendInner(allocator: std.mem.Allocator, self_ptr: &RopeNode<T>, other: &RopeNode<T>): !&RopeNode<T>;
    fn sliceInner(allocator: std.mem.Allocator, self_ptr: &RopeNode<T>, from_idx: usize, to_idx: usize): !&RopeNode<T>;
    fn forEachInner(ctx: auto, cb: auto, from_idx: usize, to_idx: usize, start: usize): bool;
    fn forEachInvertedInner(ctx: auto, cb: auto, from_idx: usize, to_idx: usize, start: usize): bool;
}

export fn appendNodes(comptime T: type, allocator: std.mem.Allocator, a: &RopeNode<T>, b: &RopeNode<T>): !&RopeNode<T>;
export class RopeSequence {
    root: (&RopeNode<T>)?,
    length: usize,
    depth: usize,
    fn empty(): RopeSequence<T>;
    fn from(allocator: std.mem.Allocator, values: &[]T): !RopeSequence<T>;
    fn fromRope(rope: RopeSequence<T>): RopeSequence<T>;
    fn len(): usize;
    fn getDepth(): usize;
    fn append(allocator: std.mem.Allocator, other: RopeSequence<T>): !RopeSequence<T>;
    fn appendSlice(allocator: std.mem.Allocator, values: &[]T): !RopeSequence<T>;
    fn prepend(allocator: std.mem.Allocator, other: RopeSequence<T>): !RopeSequence<T>;
    fn prependSlice(allocator: std.mem.Allocator, values: &[]T): !RopeSequence<T>;
    fn slice(allocator: std.mem.Allocator, from_opt: usize?, to_opt: usize?): !RopeSequence<T>;
    fn get(i: usize): T?;
    fn flatten(allocator: std.mem.Allocator): ![]T;
    fn forEach(ctx: auto, cb: auto, from_opt: usize?, to_opt: usize?);
    fn map(comptime U: type, allocator: std.mem.Allocator, ctx: auto, cb: auto, from_opt: usize?, to_opt: usize?): ![]U;
}

