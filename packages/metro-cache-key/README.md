[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# metro-cache-key

> Version: `0.88.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Compute deterministic MD5 cache keys across an ordered list of files reusing cap:fs and cap:crypto (migrated from npm/metro-cache-key@0.88.1)

## Install & Import

```bash
cap add metro-cache-key
```

```cp
import { getCacheKey } from "metro-cache-key";
```

## Core Exported API

- `export fn getCacheKey(allocator: std.mem.Allocator, files: &[]&[]u8): ![]u8;`
