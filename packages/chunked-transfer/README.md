[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# chunked-transfer

> Version: `1.5.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Encoder and decoder for HTTP chunked transfer coding (RFC 7230 § 4.1) — 1:1 port of crates.io/chunked_transfer

## Install & Import

```bash
cap add chunked-transfer
```

```cp
import { isAsciiWhitespace } from "chunked-transfer";
```

## Core Exported API

- `export error ChunkedError { InvalidInput, UnexpectedEof, ChunkSizeOverflow, BufferTooSmall }`
- `export class DecoderError`
- `export trait ChunkRead`
- `export trait ChunkWrite`
- `export class SliceReader implements ChunkRead`
- `export class Decoder implements ChunkRead`
- `export class Encoder implements ChunkWrite`
- `export fn isAsciiWhitespace(b: u8): bool;`
- `export fn hexDigitValue(b: u8): u8?;`
- `export fn parseHexChunkSize(bytes: &[]u8): usize ! ChunkedError;`
- `export fn formatHexHeader(value: usize, out: []u8): usize;`
- `export fn encodeChunked(data: &[]u8, chunk_size: usize): []u8 ! ChunkedError;`
- `export fn decodeChunked(encoded: &[]u8): []u8 ! ChunkedError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`chunked_transfer@1.5.0`) (https://github.com/frewsxcv/rust-chunked-transfer), License: MIT OR Apache-2.0
