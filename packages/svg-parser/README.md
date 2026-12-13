[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# svg-parser

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Create a JSON-friendly object from an SVG string.

## Install & Import

```bash
cap add svg-parser
```

```cp
import { isValidNameChar } from "svg-parser";
```

## Core Exported API

- `export class Location`
- `export class LocateOptions`
- `export class CroppedLine`
- `export class Property`
- `export class Node`
- `export class Parser`
- `export fn isValidNameChar(c: u8): bool;`
- `export fn isWhitespace(c: u8): bool;`
- `export fn isQuoteMark(c: u8): bool;`
- `export fn hasNonWhitespace(s: &[]u8): bool;`
- `export fn isDoctype(s: &[]u8): bool;`
- `export fn locate(source: &[]u8, index: usize, options: LocateOptions): Location?;`
- `export fn cropLine(alloc: std.mem.Allocator, line: &[]u8, column: usize): !CroppedLine;`
- `export fn getSnippet(alloc: std.mem.Allocator, source: &[]u8, line: usize, column: usize): ![]u8;`
- `export fn parse(alloc: std.mem.Allocator, source: &[]u8): &mut Node ! SvgParseError;`
