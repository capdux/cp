[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# similar-asserts

> Version: `2.0.0` | License: `Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Enhanced assertion diffing using similar and ANSI styling with structured Debug and Serde-style formatting

## Install & Import

```bash
cap add similar-asserts
```

```cp
import { truncateStr } from "similar-asserts";
```

## Core Exported API

- `export error AssertError { AssertionFailed }`
- `export class DiffConfig`
- `export class TruncateResult`
- `export class NewlineKinds`
- `export class SimpleDiff`
- `export fn truncateStr(s: &[]u8, max_chars: usize): TruncateResult;`
- `export fn trailingNewline(s: &[]u8): &[]u8;`
- `export fn detectNewlines(s: &[]u8): NewlineKinds;`
- `export fn newlinesMatter(left: &[]u8, right: &[]u8): bool;`
- `export fn renderVisibleNewlines(alloc: std.mem.Allocator, s: &[]u8): ![]u8;`
- `export fn countUtf8Chars(s: &[]u8): usize;`
- `export fn appendStyled(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), style: AnsiStyle, text: &[]u8, colored: bool): !void;`
- `export fn splitLinesRaw(alloc: std.mem.Allocator, text: &[]u8): ![]&[]u8;`
- `export fn checkEqLabeled(comptime T: type, alloc: std.mem.Allocator, left_label: &[]u8, left_val: T, right_label: &[]u8, right_val: T, hint: &[]u8, config: DiffConfig): !([]u8)?;`
- `export fn checkEq(comptime T: type, alloc: std.mem.Allocator, left_val: T, right_val: T, config: DiffConfig): !([]u8)?;`
- `export fn checkStrEq(alloc: std.mem.Allocator, left_label: &[]u8, left_str: &[]u8, right_label: &[]u8, right_str: &[]u8, hint: &[]u8, config: DiffConfig): !([]u8)?;`
- `export fn checkSerdeEq(comptime T: type, alloc: std.mem.Allocator, left_label: &[]u8, left_val: T, right_label: &[]u8, right_val: T, hint: &[]u8, config: DiffConfig): !([]u8)?;`
