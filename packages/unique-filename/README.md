[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unique-filename

> Version: `6.0.0` | License: `ISC` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Generate a unique filename for use in temporary directories or caches

## Install & Import

```bash
cap add unique-filename
```

```cp
import { uniqueFilename } from "unique-filename";
```

## Core Exported API

- `export fn uniqueFilename(allocator: std.mem.Allocator, filepath: &[]u8, prefix: (&[]u8)?, uniq: (&[]u8)?): ![]u8;`
- `export fn uniqueTempFile(allocator: std.mem.Allocator, filepath: &[]u8): ![]u8;`
