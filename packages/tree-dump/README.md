[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# tree-dump

> Version: `1.1.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unicode box-drawing hierarchical tree, binary tree, and indented JSON formatter

## Install & Import

```bash
cap add tree-dump
```

```cp
import { pushLine } from "tree-dump";
```

## Core Exported API

- `export class TreeNode`
- `export fn pushLine(a: std.mem.Allocator, out: &mut std.ArrayList(u8), tab: &[]u8, pfx: &[]u8, body: &[]u8): !void;`
- `export fn printTree(a: std.mem.Allocator, tab: &[]u8, children: &[]TreeNode?): ![]u8;`
- `export fn printBinary(a: std.mem.Allocator, tab: &[]u8, left: TreeNode?, right: TreeNode?): ![]u8;`
- `export fn printJson(a: std.mem.Allocator, tab: &[]u8, jsonText: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`tree-dump@1.1.0`) (https://github.com/streamich/tree-dump), License: Apache-2.0
