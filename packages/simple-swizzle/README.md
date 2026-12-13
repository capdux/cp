[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# simple-swizzle

> Version: `0.2.4` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Simply swizzle your arguments (npm simple-swizzle 1:1 port in pure CP)

## Install & Import

```bash
cap add simple-swizzle
```

```cp
import { isArrayish } from "simple-swizzle";
```

## Core Exported API

- `export fn isArrayish(arg: SwizzleArg): bool;`
- `export fn swizzle(allocator: std.mem.Allocator, args: &[]SwizzleArg): ![]SwizzleValue;`
- `export fn Wrapped(comptime Ret: type): type;`
- `export fn wrap(comptime Ret: type, handler: &(&[]SwizzleValue) => Ret): Wrapped(Ret);`
