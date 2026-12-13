[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# maybe-rayon

> Version: `0.1.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Either acts as rayon or creates a single-threaded facade with ThreadPool, Scope, join, and parallel iterator/slice adapters

## Install & Import

```bash
cap add maybe-rayon
```

```cp
import { scope } from "maybe-rayon";
```

## Core Exported API

- `export class ThreadPoolBuilder`
- `export class ThreadPool`
- `export class Scope`
- `export class JoinPair`
- `export class ParSliceIter`
- `export class ParSliceIterMut`
- `export class ParChunksExact`
- `export fn scope(comptime R: type, op: (&mut Scope) => R): R;`
- `export fn scopeWith(comptime Ctx: type, comptime R: type, ctx: Ctx, op: (&mut Scope, Ctx) => R): R;`
- `export fn parForEach(comptime T: type, slice: &[]T, f: (T) => void);`
- `export fn parMap(comptime T: type, comptime U: type, slice: &[]T, out: []U, f: (T) => U): usize;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`maybe-rayon@0.1.1`) (https://github.com/shssoichiro/maybe-rayon), License: MIT
