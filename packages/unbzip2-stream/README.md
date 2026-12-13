[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# unbzip2-stream

> Version: `1.4.3` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming BZip2 decompressor in pure CP (BitIterator, BWT inverse transform, Huffman tables, MTF/RLE, CRC-32 verification) — pure CP port of npm/unbzip2-stream

## Install & Import

```bash
cap add unbzip2-stream
```

```cp
import { decompress } from "unbzip2-stream";
```

## Core Exported API

- `export class Unbzip2Stream`
- `export fn decompress(allocator: std.mem.Allocator, compressed: &[]u8): []u8 ! Bzip2Error;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`unbzip2-stream@1.4.3`) (https://github.com/regular/unbzip2-stream), License: MIT
