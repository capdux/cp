# recursive@0.1.1 (Agent Quickref)

> Stack-safe recursive execution helpers and atomic stack-size thresholds in pure CP (1:1 port of crates.io/recursive) | License: MIT
> Import: `import { ... } from "recursive";` | Full types: `src/index.d.cp`

## Functions
- `export fn setMinimumStackSize(bytes: usize);`
- `export fn getMinimumStackSize(): usize;`
- `export fn setStackAllocationSize(bytes: usize);`
- `export fn getStackAllocationSize(): usize;`
- `export fn resetDefaults();`
- `export fn setMaxRecursionDepth(depth: usize);`
- `export fn getMaxRecursionDepth(): usize;`
- `export fn maybeGrow(comptime R: type, ctx: auto, callback: &(@TypeOf(ctx)) => R): R;`
