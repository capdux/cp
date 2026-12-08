# multiversion-no-op@1.0.0 (Agent Quickref)

> No-op multiversion target dispatcher stub in pure CP (1:1 port of crates.io/multiversion_no_op) | License: Apache-2.0 OR MIT
> Import: `import { ... } from "multiversion-no-op";` | Full types: `src/index.d.cp`

## Functions
- `export fn dispatch(comptime R: type, ctx: auto, func: &(@TypeOf(ctx)) => R): R;`
- `export fn multiversion(comptime R: type, targets: &[]TargetSpec, ctx: auto, func: &(@TypeOf(ctx)) => R): R;`
- `export fn selectedTarget(): TargetSpec;`
- `export fn isDynamicDispatchActive(): bool;`
