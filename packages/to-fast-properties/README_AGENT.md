# to-fast-properties@4.0.0 (Agent Quickref)

> Force fast-mode property layout normalization on objects and maps | License: MIT
> Import: `import { ... } from "to-fast-properties";` | Full types: `src/index.d.cp`

## Functions
- `export fn toFastProperties(comptime T: type, value: T): T;`
- `export fn toFastMap(comptime V: type, map: &mut std.StringArrayHashMap(V), allocator: std.mem.Allocator): !void;`
