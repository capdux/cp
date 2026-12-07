# object-treeify@5.0.1 (Agent Quickref)

> Stringify Object as tree structure | License: MIT
> Import: `import { ... } from "object-treeify";` | Full types: `src/index.d.cp`

## Functions
- `export fn assertCondition(condition: bool, message: &[]u8): void ! TreeifyError;`
- `export fn defaultRenderFn(allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;`
- `export fn sortEntriesForStack(allocator: std.mem.Allocator, entries: &[]TreeEntry, sort_fn: SortFn?): []TreeEntry ! std.mem.Allocator.Error;`
- `export fn containsPointer(lookup: &[]&TreeNode, target: &TreeNode): bool;`
- `export fn renderNode(render_fn: RenderFn?, allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;`
- `export fn treeifyLines(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![][]u8;`
- `export fn treeify(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![]u8;`
- `export fn freeLines(allocator: std.mem.Allocator, lines: [][]u8);`
