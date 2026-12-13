[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# buffer-indexof-polyfill

> Version: `1.0.2` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Buffer.indexOf and Buffer.lastIndexOf byte/subslice search polyfill in pure CP

## Install & Import

```bash
cap add buffer-indexof-polyfill
```

```cp
import { normalizeForwardOffset } from "buffer-indexof-polyfill";
```

## Core Exported API

- `export fn normalizeForwardOffset(len: usize, offset: isize): usize;`
- `export fn normalizeBackwardOffset(len: usize, needle_len: usize, offset: isize?): isize;`
- `export fn initBufferByte(value: u8): [1]u8;`
- `export fn initBuffer(value: &[]u8): &[]u8;`
- `export fn indexOf(haystack: &[]u8, value: &[]u8, offset: isize): isize;`
- `export fn indexOfByte(haystack: &[]u8, value: u8, offset: isize): isize;`
- `export fn lastIndexOf(haystack: &[]u8, value: &[]u8, offset: isize?): isize;`
- `export fn lastIndexOfByte(haystack: &[]u8, value: u8, offset: isize?): isize;`
- `export fn includes(haystack: &[]u8, value: &[]u8, offset: isize): bool;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `npm` (`buffer-indexof-polyfill@1.0.2`) (https://github.com/sarosia/buffer-indexof-polyfill), License: MIT
