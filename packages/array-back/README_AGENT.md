# array-back@6.2.3 (Agent Quickref)

> Normalize scalar, optional, or slice input into an owned array in pure CP (port of 75lb/array-back) | License: MIT
> Import: `import { ... } from "array-back";` | Full types: `src/index.d.cp`

## Functions
- `export fn ArrayInput(comptime T: type): type;`
- `export fn empty(comptime T: type, alloc: std.mem.Allocator): ![]T;`
- `export fn fromScalar(comptime T: type, alloc: std.mem.Allocator, value: T): ![]T;`
- `export fn fromOptional(comptime T: type, alloc: std.mem.Allocator, input: T?): ![]T;`
- `export fn fromSlice(comptime T: type, alloc: std.mem.Allocator, items: &[]T): ![]T;`
- `export fn fromOptionalSlice(comptime T: type, alloc: std.mem.Allocator, input: (&[]T)?): ![]T;`
- `export fn arrayify(comptime T: type, alloc: std.mem.Allocator, input: ArrayInput(T)): ![]T;`
