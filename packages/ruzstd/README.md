[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# ruzstd

> Version: `0.9.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Pure CP implementation of Zstandard (RFC 8878) compression and decompression — port of crates.io/ruzstd

## Install & Import

```bash
cap add ruzstd
```

```cp
import { compress } from "ruzstd";
```

## Core Exported API

- `export fn compress(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decompress(alloc: std.mem.Allocator, compressed: &[]u8): ![]u8;`
