[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# protobuf-support

> 版本：`3.7.2` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Supporting code for protobuf (lexer, tokenizer, text format escaping, JSON field naming, topological sort) in pure CP — 1:1 port of crates.io/protobuf-support

## 安装与导入

```bash
cap add protobuf-support
```

```cp
import { jsonName } from "protobuf-support";
```

## 核心导出 API

- `export fn jsonName(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn escapeBytesTo(alloc: std.mem.Allocator, bytes: &[]u8, out: &mut std.ArrayList(u8)): !void;`
- `export fn quoteBytesTo(alloc: std.mem.Allocator, bytes: &[]u8, out: &mut std.ArrayList(u8)): !void;`
- `export fn escapeBytes(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn quoteBytes(alloc: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn topoContains(list: &[]&[]u8, needle: &[]u8): bool;`
- `export fn topoFindDeps(nodes: &[]TopoNode, key: &[]u8): &[]&[]u8;`
- `export fn topoVisit(alloc: std.mem.Allocator, nodes: &[]TopoNode, key: &[]u8, result: &mut std.ArrayList([]const u8), stack: &mut std.ArrayList([]const u8)): !void;`
- `export fn toposort(alloc: std.mem.Allocator, nodes: &[]TopoNode): ![]&[]u8;`
