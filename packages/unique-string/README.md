[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unique-string

> Version: `3.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate a unique random string (npm unique-string 1:1 port in pure CP)

## Install & Import

```bash
cap add unique-string
```

```cp
import { encodeHexInto } from "unique-string";
```

## Core Exported API

- `export fn encodeHexInto(raw_bytes: &[]u8, out: []u8): usize;`
- `export fn uniqueStringBuf(): [32]u8;`
- `export fn uniqueStringInto(out: []u8): []u8;`
- `export fn uniqueString(allocator: std.mem.Allocator): ![]u8;`
- `export fn uniqueStringWithLength(allocator: std.mem.Allocator, length: usize): ![]u8;`
- `export fn uniqueStringFromBytes(allocator: std.mem.Allocator, raw_bytes: &[]u8, length: usize): ![]u8;`
- `export fn isValidUniqueString(value: &[]u8): bool;`
