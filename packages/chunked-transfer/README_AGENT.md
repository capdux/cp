# chunked-transfer@1.5.0 (Agent Quickref)

> Encoder and decoder for HTTP chunked transfer coding (RFC 7230 § 4.1) — 1:1 port of crates.io/chunked_transfer | License: MIT OR Apache-2.0
> Import: `import { ... } from "chunked-transfer";` | Full types: `src/index.d.cp`

## Functions
- `export fn isAsciiWhitespace(b: u8): bool;`
- `export fn hexDigitValue(b: u8): u8?;`
- `export fn parseHexChunkSize(bytes: &[]u8): usize ! ChunkedError;`
- `export fn formatHexHeader(value: usize, out: []u8): usize;`
- `export fn encodeChunked(data: &[]u8, chunk_size: usize): []u8 ! ChunkedError;`
- `export fn decodeChunked(encoded: &[]u8): []u8 ! ChunkedError;`
