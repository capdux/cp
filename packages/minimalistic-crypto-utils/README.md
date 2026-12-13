[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# minimalistic-crypto-utils

> Version: `1.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Minimalistic tools for JS crypto modules

## Install & Import

```bash
cap add minimalistic-crypto-utils
```

```cp
import { toArrayBytes } from "minimalistic-crypto-utils";
```

## Core Exported API

- `export fn toArrayBytes(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;`
- `export fn toArray(alloc: std.mem.Allocator, msg: &[]u8, enc: (&[]u8)?): ![]u8;`
- `export fn zero2(alloc: std.mem.Allocator, word: &[]u8): ![]u8;`
- `export fn toHex(alloc: std.mem.Allocator, msg: &[]u8): ![]u8;`
- `export fn encode(alloc: std.mem.Allocator, arr: &[]u8, enc: (&[]u8)?): ![]u8;`
