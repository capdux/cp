[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# lodash.truncate

> Version: `4.4.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

The lodash method _.truncate exported as a module

## Install & Import

```bash
cap add lodash.truncate
```

```cp
import { isComboMark } from "lodash.truncate";
```

## Core Exported API

- `export enum SeparatorKind`
- `export class Separator`
- `export class TruncateOptions`
- `export class Atom`
- `export enum AtomKind`
- `export class ParsedAtom`
- `export class RegexMatch`
- `export fn isComboMark(cp: u32): bool;`
- `export fn isVariationSelector(cp: u32): bool;`
- `export fn isFitzpatrick(cp: u32): bool;`
- `export fn isRegionalIndicator(cp: u32): bool;`
- `export fn hasUnicode(input: &[]u8): bool;`
- `export fn nextUnicodeSymbolEnd(input: &[]u8, offset: usize): usize;`
- `export fn asciiSize(input: &[]u8): usize;`
- `export fn unicodeSize(input: &[]u8): usize;`
- `export fn stringSize(input: &[]u8): usize;`
- `export fn asciiToArray(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn unicodeToArray(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn stringToArray(allocator: std.mem.Allocator, input: &[]u8): ![]&[]u8;`
- `export fn baseSlice(allocator: std.mem.Allocator, items: &[]&[]u8, start_in: i64, end_in: i64): ![]&[]u8;`
- `export fn castSlice(allocator: std.mem.Allocator, items: &[]&[]u8, start: i64, end_opt: i64?): ![]&[]u8;`
- `export fn isBadHex(s: &[]u8): bool;`
- `export fn isBinaryStr(s: &[]u8): bool;`
- `export fn isOctalStr(s: &[]u8): bool;`
- `export fn toNumberFromString(input: &[]u8): f64;`
- `export fn toFinite(value: f64): f64;`
- `export fn toInteger(value: f64): i64;`
- `export fn parseAtom(pat: &[]u8, idx: usize): ParsedAtom;`
- `export fn matchAtom(pat: &[]u8, atom: Atom, c: u8): bool;`
- `export fn matchBranchHere(pat: &[]u8, p_idx: usize, p_end: usize, text: &[]u8, t_idx: usize): usize?;`
- `export fn regexExecFrom(pattern: &[]u8, text: &[]u8, start_at: usize): RegexMatch?;`
- `export fn regexSearch(pattern: &[]u8, text: &[]u8): usize?;`
- `export fn regexLastMatchIndex(pattern: &[]u8, text: &[]u8): usize?;`
- `export fn joinSlices(allocator: std.mem.Allocator, slices: &[]&[]u8): ![]u8;`
- `export fn truncate(allocator: std.mem.Allocator, input: &[]u8, options: TruncateOptions): ![]u8;`
- `export fn truncateDefault(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
