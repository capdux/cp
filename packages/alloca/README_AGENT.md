# alloca@0.4.0 (Agent Quickref)

> Scoped stack buffer allocation (withAlloca / withAllocaZeroed / alloca) in pure CP (1:1 port of crates.io/alloca) | License: MIT
> Import: `import { ... } from "alloca";` | Full types: `src/index.d.cp`

## Functions
- `export fn withAlloca(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;`
- `export fn withAllocaZeroed(comptime R: type, size: usize, ctx: auto, callback: &(@TypeOf(ctx), []u8) => R): R;`
- `export fn alloca(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;`
- `export fn allocaZeroed(comptime T: type, comptime R: type, ctx: auto, callback: &(@TypeOf(ctx), &mut T) => R): R;`
