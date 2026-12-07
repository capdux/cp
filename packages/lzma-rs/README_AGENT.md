# lzma-rs@0.3.0 (Agent Quickref)

> Pure CP codecs for LZMA, LZMA2, and XZ — 1:1 port of crates.io/lzma-rs | License: MIT
> Import: `import { ... } from "lzma-rs";` | Full types: `src/index.d.cp`

## Functions
- `export fn lzmaDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzmaDecompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &DecompressOptions): []u8 ! Error;`
- `export fn lzmaCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzmaCompressWithOptions(allocator: std.mem.Allocator, input: &[]u8, options: &CompressOptions): []u8 ! Error;`
- `export fn lzma2Decompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn lzma2Compress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzDecompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzCompress(allocator: std.mem.Allocator, input: &[]u8): []u8 ! Error;`
- `export fn xzCompressWithCheck(allocator: std.mem.Allocator, input: &[]u8, check_method: CheckMethod): []u8 ! Error;`
