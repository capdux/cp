# nonempty@0.12.0 (Agent Quickref)

> Correct by construction non-empty vector | License: MIT
> Import: `import { ... } from "nonempty";` | Full types: `src/index.d.cp`

## Functions
- `export fn nonempty1(comptime T: type, alloc: std.mem.Allocator, a: T): NonEmpty<T>;`
- `export fn nonempty2(comptime T: type, alloc: std.mem.Allocator, a: T, b: T): NonEmpty<T>;`
- `export fn nonempty3(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T): NonEmpty<T>;`
- `export fn nonempty4(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T): NonEmpty<T>;`
- `export fn nonempty5(comptime T: type, alloc: std.mem.Allocator, a: T, b: T, c: T, d: T, e: T): NonEmpty<T>;`
- `export fn nonemptyFrom(comptime T: type, alloc: std.mem.Allocator, head: T, tail: &[]T): NonEmpty<T>;`
