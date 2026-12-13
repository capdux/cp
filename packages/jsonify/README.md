[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# jsonify

> Version: `0.0.1` | License: `Public Domain` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JSON parse and stringify with reviver, replacer, custom indent, and Crockford escaping

## Install & Import

```bash
cap add jsonify
```

```cp
import { isValid } from "jsonify";
```

## Core Exported API

- `export class SyntaxErrorInfo`
- `export class ParseResult`
- `export class StringifyOptions`
- `export fn isValid(text: &[]u8): bool;`
- `export fn parse(alloc: std.mem.Allocator, text: &[]u8): JsonValue ! AnyErr;`
- `export fn parseWithOptions(alloc: std.mem.Allocator, text: &[]u8, opts: JsonParseOptions): JsonValue ! AnyErr;`
- `export fn deinitValue(alloc: std.mem.Allocator, val: JsonValue);`
- `export fn locateSyntaxError(text: &[]u8): SyntaxErrorInfo;`
- `export fn parseSafe(alloc: std.mem.Allocator, text: &[]u8): ParseResult;`
- `export fn walkRevive(alloc: std.mem.Allocator, key: &[]u8, val: JsonValue, reviver: &(std.mem.Allocator, &[]u8, JsonValue) => JsonValue? ! AnyErr): JsonValue? ! AnyErr;`
- `export fn parseWithReviver(alloc: std.mem.Allocator, text: &[]u8, reviver: &(std.mem.Allocator, &[]u8, JsonValue) => JsonValue? ! AnyErr): JsonValue? ! AnyErr;`
- `export fn stringify(alloc: std.mem.Allocator, value: JsonValue): []u8 ! AnyErr;`
- `export fn stringifyPretty(alloc: std.mem.Allocator, value: JsonValue, indent: usize): []u8 ! AnyErr;`
- `export fn isCrockfordEscapableCodepoint(cp: u21): bool;`
- `export fn appendHex4(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, code: u16): void ! AnyErr;`
- `export fn quoteString(alloc: std.mem.Allocator, s: &[]u8, escape_unicode_controls: bool): []u8 ! AnyErr;`
- `export fn appendIndent(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, unit: &[]u8, depth: usize): void ! AnyErr;`
- `export fn formatNumber(out: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, num: f64): void ! AnyErr;`
- `export fn stringifyNode(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), key: &[]u8, raw_val: JsonValue, opts: StringifyOptions, indent_unit: &[]u8, depth: usize): bool ! AnyErr;`
- `export fn stringifyWithOptions(alloc: std.mem.Allocator, value: JsonValue, opts: StringifyOptions): []u8 ! AnyErr;`
