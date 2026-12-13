[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# create-require

> Version: `1.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Normalized Node.js createRequire filename resolution and module lookup path builder (migrated from npm/create-require@1.1.1)

## Install & Import

```bash
cap add create-require
```

```cp
import { isDir } from "create-require";
```

## Core Exported API

- `export class RequireContext`
- `export fn isDir(target_path: &[]u8): bool;`
- `export fn joinAlloc(allocator: std.mem.Allocator, a: &[]u8, b: &[]u8): ![]u8;`
- `export fn nodeModulePaths(allocator: std.mem.Allocator, from_dir: &[]u8): !std.ArrayList([]u8);`
- `export fn createRequire(allocator: std.mem.Allocator, filename: (&[]u8)?): !RequireContext;`
