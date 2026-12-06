# simple-swizzle@0.2.4 (Agent Quickref)

> Simply swizzle your arguments (npm simple-swizzle 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "simple-swizzle";` | Full types: `src/index.d.cp`

## Functions
- `export fn isArrayish(arg: SwizzleArg): bool;`
- `export fn swizzle(allocator: std.mem.Allocator, args: &[]SwizzleArg): ![]SwizzleValue;`
- `export fn Wrapped(comptime Ret: type): type;`
- `export fn wrap(comptime Ret: type, handler: &(&[]SwizzleValue) => Ret): Wrapped(Ret);`
