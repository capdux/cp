# arr-union@3.1.0 (Agent Quickref)

> Combines a list of arrays, returning a single array with unique values, using strict equality for comparisons. | License: MIT
> Import: `import { ... } from "arr-union";` | Full types: `src/index.d.cp`

## Functions
- `export fn contains(comptime T: type, items: &[]T, needle: T): bool;`
- `export fn containsString(items: &[]&[]u8, needle: &[]u8): bool;`
- `export fn arrUnionInto(comptime T: type, alloc: std.mem.Allocator, init: &mut std.ArrayListUnmanaged(T), arrays: &[]&[]T): !void;`
- `export fn arrUnion(comptime T: type, alloc: std.mem.Allocator, arrays: &[]&[]T): ![]T;`
- `export fn arrUnionStrings(alloc: std.mem.Allocator, arrays: &[]&[]&[]u8): ![]&[]u8;`
