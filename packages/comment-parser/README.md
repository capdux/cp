[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# comment-parser

> Version: `1.4.11` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generic JSDoc-like block comment parser, stringifier, inspector, and transforms

## Install & Import

```bash
cap add comment-parser
```

```cp
import { isEmptyComment } from "comment-parser";
```

## Core Exported API

- `export fn isEmptyComment(rest: &[]u8, markers: BlockMarkers): bool;`
- `export fn extractRawBlocks(allocator: std.mem.Allocator, source: &[]u8, opts: ParseOptions): !std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line));`
- `export fn splitBlockSections(allocator: std.mem.Allocator, lines: &[]Line, fence: &[]u8): !std.ArrayListUnmanaged(std.ArrayListUnmanaged(Line));`
- `export fn parse(allocator: std.mem.Allocator, source: &[]u8, opts: ParseOptions): ![]Block;`
- `export fn joinTokens(allocator: std.mem.Allocator, t: Tokens): ![]u8;`
- `export fn stringify(allocator: std.mem.Allocator, block: Block): ![]u8;`
- `export fn tokenFieldValue(t: Tokens, col: usize): &[]u8;`
- `export fn formatRepr(allocator: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn appendPadded(allocator: std.mem.Allocator, buf: &mut std.ArrayListUnmanaged(u8), s: &[]u8, width: usize): !void;`
- `export fn inspect(allocator: std.mem.Allocator, block: Block): ![]u8;`
- `export fn makeSpacesOwned(allocator: std.mem.Allocator, block: &mut Block, count: usize): !&[]u8;`
- `export fn transformIndent(allocator: std.mem.Allocator, block: &mut Block, pos: usize): !void;`
- `export fn transformCrlf(block: &mut Block, use_crlf: bool);`
- `export fn transformAlign(allocator: std.mem.Allocator, block: &mut Block, markers: BlockMarkers): !void;`
