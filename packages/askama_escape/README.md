[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# askama_escape

> Version: `0.16.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

HTML and text escaping extracted from Askama — 1:1 pure CP port of crates.io/askama_escape

## Install & Import

```bash
cap add askama_escape
```

```cp
import { isAsciiStr } from "askama_escape";
```

## Core Exported API

- `export class AsciiChar`
- `export class AsciiStr`
- `export class EscapeTable`
- `export enum EscaperKind`
- `export class Html`
- `export class Text`
- `export class Escaped`
- `export fn isAsciiStr(src: &[]u8): bool;`
- `export fn newSized8(src: &[]u8): [8]AsciiChar;`
- `export fn getEscaped(byte: u8): [2]u8?;`
- `export fn writeEscapedStr(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;`
- `export fn writeEscapedChar(out: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;`
- `export fn escapedHtmlLen(src: &[]u8): usize;`
- `export fn needsHtmlEscape(src: &[]u8): bool;`
- `export fn escape(src: &[]u8, kind: EscaperKind): Escaped;`
- `export fn escapeHtml(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, src: &[]u8): !void;`
- `export fn escapeHtmlToString(allocator: std.mem.Allocator, src: &[]u8): ![]u8;`
- `export fn escapeHtmlChar(dest: &mut std.ArrayListUnmanaged(u8), allocator: std.mem.Allocator, cp: u21): !void;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`askama_escape@0.16.1`) (https://github.com/askama-rs/askama), License: MIT OR Apache-2.0
