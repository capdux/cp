# wat@1.264.0 (Agent Quickref)

> WebAssembly Text Format (WAT) detector, lexer, parser, and binary encoder in pure CP (1:1 port of crates.io/wat) | License: Apache-2.0 WITH LLVM-exception OR Apache-2.0 OR MIT
> Import: `import { ... } from "wat";` | Full types: `src/index.d.cp`

## Functions
- `export fn writeUleb128(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), value: u32): !void;`
- `export fn appendSection(allocator: std.mem.Allocator, out: &mut std.ArrayListUnmanaged(u8), sec_id: u8, payload: &[]u8): !void;`
- `export fn parseStr(allocator: std.mem.Allocator, wat: &[]u8): ![]u8;`
- `export fn parseBytes(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn parseFile(allocator: std.mem.Allocator, file_path: &[]u8): ![]u8;`
