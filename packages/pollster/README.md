[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pollster

> Version: `1.0.3` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Synchronously block the thread until a future completes (1:1 port of crates.io/pollster)

## Install & Import

```bash
cap add pollster
```

```cp
import { Poll } from "pollster";
```

## Core Exported API

- `export class Signal`
- `export class Waker`
- `export class Context`
- `export fn Poll(comptime T: type): type;`
- `export fn Ready(comptime T: type): type;`
- `export fn blockOn(comptime T: type, fut_ptr: auto): T;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`pollster@1.0.3`) (https://github.com/zesterer/pollster), License: MIT OR Apache-2.0
