[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# node-html-parser

> 版本：`9.0.15` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A very fast HTML parser, generating a simplified DOM, with basic element query support

## 安装与导入

```bash
cap add node-html-parser
```

```cp
import { findTagEnd } from "node-html-parser";
```

## 核心导出 API

- `export fn findTagEnd(data: &[]u8, start: usize): usize?;`
- `export fn findClosingTag(data: &[]u8, tag: &[]u8, start_pos: usize): usize?;`
- `export fn reparentChildren(arena: std.mem.Allocator, source: &mut Node, parent: &mut Node): !void;`
- `export fn baseParse(arena: std.mem.Allocator, data: &[]u8, options: ParseOptions, out_stack: &mut std.ArrayListUnmanaged(*Node)): !&mut Node;`
- `export fn parse(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !ParsedDocument;`
- `export fn valid(allocator: std.mem.Allocator, data: &[]u8, options: ParseOptions): !bool;`
