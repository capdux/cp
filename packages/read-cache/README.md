[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# read-cache

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Reads and caches the entire contents of a file until it is modified (mtime-based cache invalidation).

## Install & Import

```bash
cap add read-cache
```

```cp
import { getIo } from "read-cache";
```

## Core Exported API

- `export class CacheItem`
- `export class ReadCache`
- `export fn getIo(): std.Io;`
- `export fn resolvePath(path: &[]u8, buf: []u8): &[]u8;`
- `export fn convert(alloc: std.mem.Allocator, content: &[]u8, encoding: (&[]u8)?): ![]u8;`
