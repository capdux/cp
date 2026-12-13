[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# object-treeify

> Version: `5.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Stringify Object as tree structure

## Install & Import

```bash
cap add object-treeify
```

```cp
import { assertCondition } from "object-treeify";
```

## Core Exported API

- `export class TreeEntry`
- `export class TreeifyOptions`
- `export class StackItem`
- `export fn assertCondition(condition: bool, message: &[]u8): void ! TreeifyError;`
- `export fn defaultRenderFn(allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;`
- `export fn sortEntriesForStack(allocator: std.mem.Allocator, entries: &[]TreeEntry, sort_fn: SortFn?): []TreeEntry ! std.mem.Allocator.Error;`
- `export fn containsPointer(lookup: &[]&TreeNode, target: &TreeNode): bool;`
- `export fn renderNode(render_fn: RenderFn?, allocator: std.mem.Allocator, node: &TreeNode): ([]u8)? ! std.mem.Allocator.Error;`
- `export fn treeifyLines(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![][]u8;`
- `export fn treeify(allocator: std.mem.Allocator, tree: &TreeNode, opts: TreeifyOptions): ![]u8;`
- `export fn freeLines(allocator: std.mem.Allocator, lines: [][]u8);`
