[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# snake-case

> Version: `4.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Transform into a lower case string with underscores between words

## Install & Import

```bash
cap add snake-case
```

```cp
import { isLowerCodepoint } from "snake-case";
```

## Core Exported API

- `export class Options`
- `export fn isLowerCodepoint(cp: u21): bool;`
- `export fn isUpperCodepoint(cp: u21): bool;`
- `export fn isDigitCodepoint(cp: u21): bool;`
- `export fn isLetterCodepoint(cp: u21): bool;`
- `export fn isWordCodepoint(cp: u21): bool;`
- `export fn toLowerCodepoint(cp: u21, locale: &[]u8): u21;`
- `export fn decodeCodepoints(allocator: std.mem.Allocator, input: &[]u8): ![]u21;`
- `export fn encodeCodepoint(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), cp: u21): !void;`
- `export fn toLower(allocator: std.mem.Allocator, input: &[]u8, locale: &[]u8): ![]u8;`
- `export fn split(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![][]u8;`
- `export fn freeWords(allocator: std.mem.Allocator, words: [][]u8);`
- `export fn containsByte(haystack: &[]u8, needle: u8): bool;`
- `export fn snakeCaseWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: Options): ![]u8;`
- `export fn snakeCase(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
