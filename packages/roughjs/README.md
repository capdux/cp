[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# roughjs

> Version: `4.6.6` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Sketchy hand-drawn graphics generator with deterministic PRNG, hachure/cross-hatch/zigzag/dashed/dots fillers, SVG path parser, RoughGenerator, and RoughSVG

## Install & Import

```bash
cap add roughjs
```

```cp
import { opsToPath } from "roughjs";
```

## Core Exported API

- `export class RoughGenerator`
- `export class RoughSVG`
- `export fn opsToPath(alloc: std.mem.Allocator, drawing: OpSet, fixed_decimals: i32): ![]u8;`
