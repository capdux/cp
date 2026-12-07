[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# anser

> 版本：`2.3.6` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

A low level parser for ANSI sequences (HTML, JSON, text, 256-color palette, truecolor, linkify, escapeForHtml).

## 安装与导入

```bash
cap add anser
```

```cp
import { freeJsonEntries } from "anser";
```

## 核心导出 API

- `export fn freeJsonEntries(alloc: std.mem.Allocator, entries: []AnserJsonEntry);`
- `export fn setOptString(alloc: std.mem.Allocator, slot: &mut ([]u8)?, value: (&[]u8)?): !void;`
- `export fn escapeForHtmlImpl(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn isHexDigit(c: u8): bool;`
- `export fn isLinkChar(c: u8): bool;`
- `export fn linkifyImpl(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn matchCsi(text: &[]u8): CsiMatch?;`
- `export fn jsParseInt(s: &[]u8): i32?;`
- `export fn applyReverseDecoration(alloc: std.mem.Allocator, entry: &mut AnserJsonEntry, use_classes: bool): !void;`
- `export fn escapeForHtml(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn linkify(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
- `export fn ansiToHtml(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]u8;`
- `export fn ansiToJson(alloc: std.mem.Allocator, txt: &[]u8, options: AnserOptions): ![]AnserJsonEntry;`
- `export fn ansiToText(alloc: std.mem.Allocator, txt: &[]u8): ![]u8;`
