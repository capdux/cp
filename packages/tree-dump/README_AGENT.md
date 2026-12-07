# tree-dump@1.1.0 (Agent Quickref)

> Unicode box-drawing hierarchical tree, binary tree, and indented JSON formatter | License: Apache-2.0
> Import: `import { ... } from "tree-dump";` | Full types: `src/index.d.cp`

## Functions
- `export fn pushLine(a: std.mem.Allocator, out: &mut std.ArrayList(u8), tab: &[]u8, pfx: &[]u8, body: &[]u8): !void;`
- `export fn printTree(a: std.mem.Allocator, tab: &[]u8, children: &[]TreeNode?): ![]u8;`
- `export fn printBinary(a: std.mem.Allocator, tab: &[]u8, left: TreeNode?, right: TreeNode?): ![]u8;`
- `export fn printJson(a: std.mem.Allocator, tab: &[]u8, jsonText: &[]u8): ![]u8;`
