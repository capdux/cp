[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# randombytes

> Version: `2.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

CSPRNG random byte generator with max-bytes validation and chunked generation

## Install & Import

```bash
cap add randombytes
```

```cp
import { randomBytesInto } from "randombytes";
```

## Core Exported API

- `export fn randomBytesInto(buf: []u8): !void;`
- `export fn randomBytes(allocator: std.mem.Allocator, size: u64): ![]u8;`
- `export fn freeBytes(allocator: std.mem.Allocator, bytes: []u8);`
