[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# recursive

> Version: `0.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Stack-safe recursive execution helpers and atomic stack-size thresholds in pure CP (1:1 port of crates.io/recursive)

## Install & Import

```bash
cap add recursive
```

```cp
import { setMinimumStackSize } from "recursive";
```

## Core Exported API

- `export class RecursionGuard`
- `export fn setMinimumStackSize(bytes: usize);`
- `export fn getMinimumStackSize(): usize;`
- `export fn setStackAllocationSize(bytes: usize);`
- `export fn getStackAllocationSize(): usize;`
- `export fn resetDefaults();`
- `export fn setMaxRecursionDepth(depth: usize);`
- `export fn getMaxRecursionDepth(): usize;`
- `export fn maybeGrow(comptime R: type, ctx: auto, callback: &(@TypeOf(ctx)) => R): R;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`recursive@0.1.1`) (https://github.com/orlp/recursive), License: MIT
