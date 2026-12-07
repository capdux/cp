# unbzip2-stream@1.4.3 (Agent Quickref)

> Streaming BZip2 decompressor in pure CP (BitIterator, BWT inverse transform, Huffman tables, MTF/RLE, CRC-32 verification) — pure CP port of npm/unbzip2-stream | License: MIT
> Import: `import { ... } from "unbzip2-stream";` | Full types: `src/index.d.cp`

## Functions
- `export fn decompress(allocator: std.mem.Allocator, compressed: &[]u8): []u8 ! Bzip2Error;`
