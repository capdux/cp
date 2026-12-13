[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# alloca

> Version: `0.4.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Scoped stack buffer allocation (withAlloca / withAllocaZeroed / alloca) in pure CP (1:1 port of crates.io/alloca)

## Install & Import

```bash
cap add alloca
```

```cp
import { withAlloca } from "alloca";
```

## Core Exported API

- `export fn withAlloca(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;`
- `export fn withAllocaZeroed(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;`
- `export fn alloca(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;`
- `export fn allocaZeroed(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`alloca@0.4.0`) (https://github.com/playXE/alloca-rs), License: MIT
