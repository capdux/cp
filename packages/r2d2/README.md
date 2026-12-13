[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# r2d2

> Version: `0.8.10` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A generic, thread-safe connection pool (Pool, Builder, PooledConnection, State, Config, Extensions, HandleEvent) — 1:1 port of crates.io/r2d2

## Install & Import

```bash
cap add r2d2
```

```cp
import { Conn } from "r2d2";
```

## Core Exported API

- `export enum PoolError`
- `export class Error`
- `export class State`
- `export fn Conn(comptime C: type): type;`
- `export fn IdleConn(comptime C: type): type;`
- `export fn PooledConnection(comptime M: type): type;`
- `export fn Pool(comptime M: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`r2d2@0.8.10`) (https://github.com/sfackler/r2d2), License: MIT/Apache-2.0
