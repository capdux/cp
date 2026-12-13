[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# nb

> Version: `1.1.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Minimal and reusable non-blocking I/O layer — 1:1 port of crates.io/nb

## Install & Import

```bash
cap add nb
```

```cp
import { block } from "nb";
```

## Core Exported API

- `export class Infallible`
- `export enum NbErrorKind`
- `export class NbError`
- `export class BlockingResult`
- `export class NbResult`
- `export fn block(op: () => NbResult<T, E>): BlockingResult<T, E>;`
- `export fn blockWith(ctx: &mut Ctx, op: (&mut Ctx) => NbResult<T, E>): BlockingResult<T, E>;`
- `export fn blockWithLimit(ctx: &mut Ctx, max_polls: usize, op: (&mut Ctx) => NbResult<T, E>): NbResult<T, E>;`
