# take-mut@0.2.2 (Agent Quickref)

> Take a T from a mutable pointer temporarily, transform or recover it, with scoped multi-hole tracking (migrated from crates.io/take_mut@0.2.2) | License: MIT
> Import: `import { ... } from "take-mut";` | Full types: `src/index.d.cp`

## Functions
- `export fn take(comptime T: type, ptr: &mut T, transform: &(T) => T);`
- `export fn takeWithCtx(comptime T: type, comptime Ctx: type, ptr: &mut T, ctx: Ctx, transform: &(Ctx, T) => T);`
- `export fn takeOrRecover(comptime T: type, ptr: &mut T, recover: &() => T, transform: &(T) => !T): !void;`
- `export fn takeOrRecoverWithCtx(comptime T: type, comptime Ctx: type, ptr: &mut T, ctx: Ctx, recover: &(Ctx) => T, transform: &(Ctx, T) => !T): !void;`
- `export fn replace(comptime T: type, ptr: &mut T, new_val: T): T;`
- `export fn takeReturning(comptime T: type, comptime R: type, ptr: &mut T, transform: &(T) => struct { next: T, result: R }): R;`
