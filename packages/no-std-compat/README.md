[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# no-std-compat

> Version: `0.4.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

no_std compatibility prelude and core/alloc module re-exports in pure CP (1:1 port of crates.io/no-std-compat)

## Install & Import

```bash
cap add no-std-compat
```

```cp
import { Vec } from "no-std-compat";
```

## Core Exported API

- `export class String`
- `export fn Vec(comptime T: type): type;`
- `export fn Box(comptime T: type): type;`
- `export fn Arc(comptime T: type): type;`
- `export fn noopPrint(msg: &[]u8);`
- `export fn dbgValue(comptime T: type, val: T): T;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`no-std-compat@0.4.1`) (https://gitlab.com/jD91mZM2/no-std-compat), License: MIT
