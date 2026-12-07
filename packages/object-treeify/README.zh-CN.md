[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# object-treeify

> 版本：`5.0.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Stringify Object as tree structure

## 安装与导入

```bash
cap add object-treeify
```

```cp
import { assertCondition } from "object-treeify";
```

## 核心导出 API

- `export fn assertCondition(condition: bool, message: &[]u8): void ! TreeifyError;`
- `export fn defaultRenderFn(allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;`
- `export fn sortEntriesForStack(allocator: std.mem.Allocator, entries: &[]TreeEntry, sort_fn: SortFn?): []TreeEntry ! std.mem.Allocator.Error;`
- `export fn containsPointer(lookup: &[]&TreeNode, target: &TreeNode): bool;`
- `export fn renderNode(render_fn: RenderFn?, allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;`
- `export fn treeifyLines(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![][]u8;`
- `export fn treeify(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![]u8;`
- `export fn freeLines(allocator: std.mem.Allocator, lines: [][]u8);`
