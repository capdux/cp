[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pvtsutils

> Version: `1.3.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Typed-array, BufferSource, hex, base64, base64url, UTF-8 and UTF-16 converter utilities. (npm pvtsutils 1:1 port in pure CP)

## Install & Import

```bash
cap add pvtsutils
```

```cp
import { assign } from "pvtsutils";
```

## Core Exported API

- `export class BufferSource`
- `export class BufferSourceConverter`
- `export class Utf8Converter`
- `export class Utf16Converter`
- `export class Convert`
- `export class PropEntry`
- `export fn assign(alloc: std.mem.Allocator, target: &mut std.ArrayList(PropEntry), sources: &[]&[]PropEntry): !void;`
- `export fn combine(alloc: std.mem.Allocator, buffers: &[]&[]u8): ![]u8;`
- `export fn isEqual(bytes1: &[]u8, bytes2: &[]u8): bool;`
