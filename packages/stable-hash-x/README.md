[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# stable-hash-x

> Version: `0.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A fork of stable-hash with ESM and TypeScript support.

## Install & Import

```bash
cap add stable-hash-x
```

```cp
import { fieldKeyDesc } from "stable-hash-x";
```

## Core Exported API

- `export fn fieldKeyDesc(_: void, a: JsonField, b: JsonField): bool;`
- `export fn writeHash(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: JsonValue): !void;`
- `export fn stableHash(alloc: std.mem.Allocator, val: JsonValue): ![]u8;`
- `export fn hash(alloc: std.mem.Allocator, val: JsonValue): ![]u8;`
- `export fn stableHashJson(alloc: std.mem.Allocator, src: &[]u8): ![]u8;`
