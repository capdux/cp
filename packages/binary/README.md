[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# binary

> Version: `0.3.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Unpack multibyte binary values from buffers and streams declaratively

## Install & Import

```bash
cap add binary
```

```cp
import { decodeLEu } from "binary";
```

## Core Exported API

- `export class BinaryParser`
- `export class BinaryStream`
- `export fn decodeLEu(bytes: &[]u8): u64;`
- `export fn decodeBEu(bytes: &[]u8): u64;`
- `export fn decodeLEs(bytes: &[]u8): i64;`
- `export fn decodeBEs(bytes: &[]u8): i64;`
- `export fn parse(alloc: std.mem.Allocator, data: &[]u8): !BinaryParser;`
- `export fn stream(alloc: std.mem.Allocator): BinaryStream;`
