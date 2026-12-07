[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# tree-dump

> 版本：`1.1.0` | 许可证：`Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Unicode box-drawing hierarchical tree, binary tree, and indented JSON formatter

## 安装与导入

```bash
cap add tree-dump
```

```cp
import { pushLine } from "tree-dump";
```

## 核心导出 API

- `export fn pushLine(a: std.mem.Allocator, out: &mut std.ArrayList(u8), tab: &[]u8, pfx: &[]u8, body: &[]u8): !void;`
- `export fn printTree(a: std.mem.Allocator, tab: &[]u8, children: &[]TreeNode?): ![]u8;`
- `export fn printBinary(a: std.mem.Allocator, tab: &[]u8, left: TreeNode?, right: TreeNode?): ![]u8;`
- `export fn printJson(a: std.mem.Allocator, tab: &[]u8, jsonText: &[]u8): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`tree-dump@1.1.0`)，许可证：Apache-2.0
