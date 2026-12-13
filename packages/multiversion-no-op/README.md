[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# multiversion-no-op

> Version: `1.0.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

No-op multiversion target dispatcher stub in pure CP (1:1 port of crates.io/multiversion_no_op)

## Install & Import

```bash
cap add multiversion-no-op
```

```cp
import { dispatch } from "multiversion-no-op";
```

## Core Exported API

- `export class TargetSpec`
- `export fn dispatch(comptime R: type, ctx: auto, func: &(@TypeOf(ctx)) => R): R;`
- `export fn multiversion(comptime R: type, targets: &[]TargetSpec, ctx: auto, func: &(@TypeOf(ctx)) => R): R;`
- `export fn selectedTarget(): TargetSpec;`
- `export fn isDynamicDispatchActive(): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`multiversion_no_op@1.0.0`) (https://github.com/hsivonen/multiversion_no_op), License: Apache-2.0 OR MIT
