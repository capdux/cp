[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# find-root

> Version: `1.1.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Find the closest package directory by walking up parent directories

## Install & Import

```bash
cap add find-root
```

```cp
import { defaultCheck } from "find-root";
```

## Core Exported API

- `export fn defaultCheck(dir: &[]u8): bool;`
- `export fn findRoot(alloc: std.mem.Allocator, start: &[]u8): []u8 ! FindRootError;`
- `export fn findRootWithCheck(alloc: std.mem.Allocator, start: &[]u8, check: CheckFn): []u8 ! FindRootError;`
