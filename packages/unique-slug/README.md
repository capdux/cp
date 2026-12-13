[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unique-slug

> Version: `7.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate a unique character string suitible for use in files and URLs (MurmurHash3 / random 8-hex slug)

## Install & Import

```bash
cap add unique-slug
```

```cp
import { formatHex8 } from "unique-slug";
```

## Core Exported API

- `export class MurmurHash3`
- `export fn formatHex8(value: u32): [8]u8;`
- `export fn uniqueSlugBuf(uniq: (&[]u8)?): [8]u8;`
- `export fn uniqueSlug(allocator: std.mem.Allocator, uniq: (&[]u8)?): ![]u8;`
