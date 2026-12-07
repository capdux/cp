// Type definitions for CP

export fn assertCondition(condition: bool, message: &[]u8): void ! TreeifyError;
export class TreeEntry {
    key: &[]u8,
    value: &TreeNode,
}

export union TreeNode {
    undefined_val: void,
    null_val: void,
    boolean: bool,
    integer: i64,
    float: f64,
    str: &[]u8,
    array: &[]&TreeNode,
    object: &[]TreeEntry,
    fn undefinedVal(): TreeNode;
    fn nullVal(): TreeNode;
    fn fromBool(val: bool): TreeNode;
    fn fromInt(val: i64): TreeNode;
    fn fromFloat(val: f64): TreeNode;
    fn fromStr(val: &[]u8): TreeNode;
    fn fromArray(items: &[]&TreeNode): TreeNode;
    fn fromObject(entries: &[]TreeEntry): TreeNode;
}

export class TreeifyOptions {
    joined: bool,
    spacerNoNeighbour: &[]u8,
    spacerNeighbour: &[]u8,
    keyNoNeighbour: &[]u8,
    keyNeighbour: &[]u8,
    separator: &[]u8,
    renderFn: RenderFn?,
    sortFn: SortFn?,
    breakCircularWith: (&[]u8)?,
}

export fn defaultRenderFn(allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;
export class StackItem {
    depth: usize,
    entry: TreeEntry,
}

export fn sortEntriesForStack(allocator: std.mem.Allocator, entries: &[]TreeEntry, sort_fn: SortFn?): []TreeEntry ! std.mem.Allocator.Error;
export fn containsPointer(lookup: &[]&TreeNode, target: &TreeNode): bool;
export fn renderNode(render_fn: RenderFn?, allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;
export fn treeifyLines(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![][]u8;
export fn treeify(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![]u8;
export fn freeLines(allocator: std.mem.Allocator, lines: [][]u8);
