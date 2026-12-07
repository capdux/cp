# classcat@5.0.5 (Agent Quickref)

> Build a class attribute string quickly. | License: MIT
> Import: `import { ... } from "classcat";` | Full types: `src/index.d.cp`

## Functions
- `export fn appendClass(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), names: ClassValue): void ! std.mem.Allocator.Error;`
- `export fn cc(allocator: std.mem.Allocator, names: ClassValue): ![]u8;`
- `export fn classcat(allocator: std.mem.Allocator, names: ClassValue): ![]u8;`
- `export fn ccArray(allocator: std.mem.Allocator, items: &[]ClassValue): ![]u8;`
- `export fn ccObject(allocator: std.mem.Allocator, entries: &[]ClassEntry): ![]u8;`
