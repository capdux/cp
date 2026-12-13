[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stringify-object

> Version: `7.0.0` | License: `BSD-2-Clause` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Stringify an object/array like JSON.stringify just without all the double-quotes. (npm stringify-object 1:1 port in pure CP)

## Install & Import

```bash
cap add stringify-object
```

```cp
import { isIdentifier } from "stringify-object";
```

## Core Exported API

- `export class StringifyOptions`
- `export fn isIdentifier(name: &[]u8): bool;`
- `export fn isRegexpTag(to_string_tag: &[]u8): bool;`
- `export fn quoteJsString(alloc: std.mem.Allocator, input: &[]u8, single_quotes: bool): ![]u8;`
- `export fn replaceAllAlloc(alloc: std.mem.Allocator, src: &[]u8, needle: &[]u8, repl: &[]u8): ![]u8;`
- `export fn expandWhitespace(alloc: std.mem.Allocator, raw: &[]u8, opts: StringifyOptions, pad: &[]u8, next_pad: &[]u8): ![]u8;`
- `export fn formatNumber(alloc: std.mem.Allocator, v: f64): ![]u8;`
- `export fn hasSeen(seen: &[]usize, addr: usize): bool;`
- `export fn stringifyRec(alloc: std.mem.Allocator, input: &JsonValue, opts: StringifyOptions, pad: &[]u8, seen: &mut std.ArrayList(usize)): []u8 ! AnyErr;`
- `export fn stringifyObject(alloc: std.mem.Allocator, input: &JsonValue, opts: StringifyOptions): ![]u8;`
- `export fn stringifyJson(alloc: std.mem.Allocator, json_src: &[]u8, opts: StringifyOptions): ![]u8;`
