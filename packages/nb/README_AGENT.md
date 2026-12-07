# nb@1.1.0 (Agent Quickref)

> Minimal and reusable non-blocking I/O layer — 1:1 port of crates.io/nb | License: MIT OR Apache-2.0
> Import: `import { ... } from "nb";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum NbErrorKind`

## Functions
- `export fn block(op: () => NbResult<T, E>): BlockingResult<T, E>;`
- `export fn blockWith(ctx: &mut Ctx, op: (&mut Ctx) => NbResult<T, E>): BlockingResult<T, E>;`
- `export fn blockWithLimit(ctx: &mut Ctx, max_polls: usize, op: (&mut Ctx) => NbResult<T, E>): NbResult<T, E>;`
