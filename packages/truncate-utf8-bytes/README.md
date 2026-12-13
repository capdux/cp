[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# truncate-utf8-bytes

> Version: `1.0.2` | License: `WTFPL` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Truncate string to given length in bytes without splitting multi-byte UTF-8 sequences (npm truncate-utf8-bytes 1:1 port in pure CP)

## Install & Import

```bash
cap add truncate-utf8-bytes
```

```cp
import { truncate } from "truncate-utf8-bytes";
```

## Core Exported API

- `export fn truncate(input: &[]u8, byteLength: usize): &[]u8;`
- `export fn truncateFast(input: &[]u8, byteLength: usize): &[]u8;`
- `export fn truncateAlloc(alloc: std.mem.Allocator, input: &[]u8, byteLength: usize): ![]u8;`
- `export fn truncatedByteLen(input: &[]u8, byteLength: usize): usize;`
- `export fn isTruncated(input: &[]u8, byteLength: usize): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`truncate-utf8-bytes@1.0.2`) (https://github.com/parshap/truncate-utf8-bytes), License: WTFPL
