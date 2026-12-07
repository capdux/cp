# binary@0.3.0 (Agent Quickref)

> Unpack multibyte binary values from buffers and streams declaratively | License: MIT
> Import: `import { ... } from "binary";` | Full types: `src/index.d.cp`

## Functions
- `export fn decodeLEu(bytes: &[]u8): u64;`
- `export fn decodeBEu(bytes: &[]u8): u64;`
- `export fn decodeLEs(bytes: &[]u8): i64;`
- `export fn decodeBEs(bytes: &[]u8): i64;`
- `export fn parse(alloc: std.mem.Allocator, data: &[]u8): !BinaryParser;`
- `export fn stream(alloc: std.mem.Allocator): BinaryStream;`
