# ruzstd@0.9.1 (Agent Quickref)

> Pure CP implementation of Zstandard (RFC 8878) compression and decompression — port of crates.io/ruzstd | License: MIT
> Import: `import { ... } from "ruzstd";` | Full types: `src/index.d.cp`

## Functions
- `export fn compress(alloc: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn decompress(alloc: std.mem.Allocator, compressed: &[]u8): ![]u8;`
