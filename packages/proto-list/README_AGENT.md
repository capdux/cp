# proto-list@1.2.4 (Agent Quickref)

> A list of objects bound by prototype-chain lookup semantics | License: ISC
> Import: `import { ... } from "proto-list";` | Full types: `src/index.d.cp`

## Functions
- `export fn emptyLayer(): Layer;`
- `export fn collectKeys(allocator: std.mem.Allocator, layer: Layer, seen: &mut std.StringHashMapUnmanaged(void), out: &mut std.ArrayList([]const u8)): !void;`
