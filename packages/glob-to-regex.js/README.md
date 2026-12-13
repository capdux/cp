[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# glob-to-regex.js

> Version: `1.3.1` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Convert glob patterns to regular expression strings with brace expansion, character classes, and extglob support

## Install & Import

```bash
cap add glob-to-regex.js
```

```cp
import { appendLiteral } from "glob-to-regex.js";
```

## Core Exported API

- `export class ToRegexOptions`
- `export class RegexPattern`
- `export class RegExpLiteral`
- `export fn appendLiteral(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ch: u8): !void;`
- `export fn posixClass(name: &[]u8): (&[]u8)?;`
- `export fn classEnd(pattern: &[]u8, i: usize): usize?;`
- `export fn appendMember(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), ch: u8): !void;`
- `export fn classSource(alloc: std.mem.Allocator, pattern: &[]u8, i: usize, end: usize): ![]u8;`
- `export fn groupEnd(pattern: &[]u8, start_i: usize): usize?;`
- `export fn splitAlts(alloc: std.mem.Allocator, body: &[]u8): ![]&[]u8;`
- `export fn isExtglobPrefix(code: u8): bool;`
- `export fn altsSource(alloc: std.mem.Allocator, alts: &[]&[]u8, extglob: bool, nodot: bool, tail: &[]u8, seg_start: bool): ![]u8;`
- `export fn extglobSource(alloc: std.mem.Allocator, kind: u8, alts: &[]&[]u8, extglob: bool, nodot: bool, tail: &[]u8, seg_start: bool): ![]u8;`
- `export fn compile(alloc: std.mem.Allocator, pattern: &[]u8, extglob: bool, nodot: bool, tail: &[]u8, seg_start: bool): ![]u8;`
- `export fn closingBrace(pattern: &[]u8, open: usize): usize?;`
- `export fn commaSplit(alloc: std.mem.Allocator, body: &[]u8): !([]&[]u8)?;`
- `export fn isPaddedInt(s: &[]u8): bool;`
- `export fn rangeOf(alloc: std.mem.Allocator, body: &[]u8, max: usize): !([][]u8)?;`
- `export fn freeStringList(alloc: std.mem.Allocator, list: [][]u8);`
- `export fn expandInto(alloc: std.mem.Allocator, pattern: &[]u8, out: &mut std.ArrayListUnmanaged([]u8), max: usize): !void;`
- `export fn expandBraces(alloc: std.mem.Allocator, pattern: &[]u8, max: usize): ![][]u8;`
- `export fn toRegex(alloc: std.mem.Allocator, pattern: &[]u8, opts: ToRegexOptions): !RegexPattern;`
- `export fn parseRegExpLiteral(pat: &[]u8): RegExpLiteral?;`
