[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# fast-querystring

> Version: `1.1.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A fast alternative to legacy querystring module

## Install & Import

```bash
cap add fast-querystring
```

```cp
import { appendHexByte } from "fast-querystring";
```

## Core Exported API

- `export class ParsedEntry`
- `export class ParsedQuery`
- `export enum PrimitiveKind`
- `export class PrimitiveValue`
- `export class QueryInputEntry`
- `export fn appendHexByte(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), byte: u8): !void;`
- `export fn encodeString(allocator: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn hexVal(ch: u8): u8?;`
- `export fn fastDecode(allocator: std.mem.Allocator, input: &[]u8): !([]u8)?;`
- `export fn replacePlusWithSpace(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parse(allocator: std.mem.Allocator, input: &[]u8): !ParsedQuery;`
- `export fn getAsPrimitive(allocator: std.mem.Allocator, value: PrimitiveValue): ![]u8;`
- `export fn stringify(allocator: std.mem.Allocator, entries: &[]QueryInputEntry): ![]u8;`
