# r2d2@0.8.10 (Agent Quickref)

> A generic, thread-safe connection pool (Pool, Builder, PooledConnection, State, Config, Extensions, HandleEvent) — 1:1 port of crates.io/r2d2 | License: MIT/Apache-2.0
> Import: `import { ... } from "r2d2";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum PoolError`

## Functions
- `export fn Conn(comptime C: type): type;`
- `export fn IdleConn(comptime C: type): type;`
- `export fn PooledConnection(comptime M: type): type;`
- `export fn Pool(comptime M: type): type;`
