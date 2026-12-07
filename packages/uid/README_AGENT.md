# uid@2.0.2 (Agent Quickref)

> A tiny and fast utility to randomize unique IDs of fixed length (default, secure, and single modes). | License: MIT
> Import: `import { ... } from "uid";` | Full types: `src/index.d.cp`

## Functions
- `export fn byteToHex(b: u8): [2]u8;`
- `export fn uid(alloc: std.mem.Allocator, len: u64): ![]u8;`
- `export fn uidSecure(alloc: std.mem.Allocator, len: u64): ![]u8;`
- `export fn uidSingle(alloc: std.mem.Allocator, len: u64): ![]u8;`
