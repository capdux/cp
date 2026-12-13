[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unreachable

> Version: `1.0.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

An unreachable code optimization hint and unchecked unwrap helpers for optionals and results (pure CP 1:1 port of crates.io/unreachable).

## Install & Import

```bash
cap add unreachable
```

```cp
import { unreachableHint } from "unreachable";
```

## Core Exported API

- `export class UncheckedOptionExt`
- `export class UncheckedResultExt`
- `export fn unreachableHint(): noreturn;`
- `export fn unreachableUnchecked(): noreturn;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`unreachable@1.0.0`) (https://github.com/reem/rust-unreachable.git), License: MIT / Apache-2.0
