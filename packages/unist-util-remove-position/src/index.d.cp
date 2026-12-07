// Type definitions for CP

export class Point {
    line: usize,
    column: usize,
    offset: usize?,
}

export class Position {
    start: Point,
    end: Point,
}

export class Options {
    force: bool,
}

export class UnistNode {
    kind: string,
    value: string,
    position: Position?,
    has_position_key: bool,
    parent: u32,
    first_child: u32,
    next_sibling: u32,
}

export class UnistTree {
    alloc: std.mem.Allocator,
    nodes: std.ArrayListUnmanaged(UnistNode),
    fn init(alloc: std.mem.Allocator): UnistTree;
    fn deinit(_: auto);
    fn addNode(_: auto, kind: string, value: string, parent_idx: u32, position: Position?): !u32;
}

export fn removeNodePosition(node: &mut UnistNode, options: Options?);
export fn removePositionAt(tree: &mut UnistTree, root_idx: u32, options: Options?): !void;
export fn removePosition(tree: &mut UnistTree, options: Options?): !void;
