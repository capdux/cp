# unique-string@3.0.0 (Agent Quickref)

> Generate a unique random string (npm unique-string 1:1 port in pure CP) | License: MIT
> Import: `import { ... } from "unique-string";` | Full types: `src/index.d.cp`

## Functions
- `export fn encodeHexInto(raw_bytes: &[]u8, out: []u8): usize;`
- `export fn uniqueStringBuf(): [32]u8;`
- `export fn uniqueStringInto(out: []u8): []u8;`
- `export fn uniqueString(allocator: std.mem.Allocator): ![]u8;`
- `export fn uniqueStringWithLength(allocator: std.mem.Allocator, length: usize): ![]u8;`
- `export fn uniqueStringFromBytes(allocator: std.mem.Allocator, raw_bytes: &[]u8, length: usize): ![]u8;`
- `export fn isValidUniqueString(value: &[]u8): bool;`
