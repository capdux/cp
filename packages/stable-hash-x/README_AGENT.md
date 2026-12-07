# stable-hash-x@0.2.0 (Agent Quickref)

> A fork of stable-hash with ESM and TypeScript support. | License: MIT
> Import: `import { ... } from "stable-hash-x";` | Full types: `src/index.d.cp`

## Functions
- `export fn fieldKeyDesc(_: void, a: JsonField, b: JsonField): bool;`
- `export fn writeHash(alloc: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), val: JsonValue): !void;`
- `export fn stableHash(alloc: std.mem.Allocator, val: JsonValue): ![]u8;`
- `export fn hash(alloc: std.mem.Allocator, val: JsonValue): ![]u8;`
- `export fn stableHashJson(alloc: std.mem.Allocator, src: &[]u8): ![]u8;`
