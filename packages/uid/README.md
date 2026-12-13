[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# uid

> Version: `2.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A tiny and fast utility to randomize unique IDs of fixed length (default, secure, and single modes).

## Install & Import

```bash
cap add uid
```

```cp
import { byteToHex } from "uid";
```

## Core Exported API

- `export class UidGenerator`
- `export class SecureUidGenerator`
- `export class SingleUidGenerator`
- `export fn byteToHex(b: u8): [2]u8;`
- `export fn uid(alloc: std.mem.Allocator, len: u64): ![]u8;`
- `export fn uidSecure(alloc: std.mem.Allocator, len: u64): ![]u8;`
- `export fn uidSingle(alloc: std.mem.Allocator, len: u64): ![]u8;`
