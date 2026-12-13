[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# rlp

> Version: `0.6.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Ethereum Recursive Length Prefix (RLP) binary encoder and decoder — pure CP port of crates.io/rlp

## Install & Import

```bash
cap add rlp
```

```cp
import { encodeBytes } from "rlp";
```

## Core Exported API

- `export fn encodeBytes(alloc: std.mem.Allocator, data: &[]u8): []u8 ! EncoderError;`
- `export fn encodeString(alloc: std.mem.Allocator, text: &[]u8): []u8 ! EncoderError;`
- `export fn encodeBool(alloc: std.mem.Allocator, value: bool): []u8 ! EncoderError;`
- `export fn encodeUint(alloc: std.mem.Allocator, comptime T: type, value: T): []u8 ! EncoderError;`
- `export fn encodeU64(alloc: std.mem.Allocator, value: u64): []u8 ! EncoderError;`
- `export fn encodeListBytes(alloc: std.mem.Allocator, items: &[]&[]u8): []u8 ! EncoderError;`
- `export fn encodeListU64(alloc: std.mem.Allocator, items: &[]u64): []u8 ! EncoderError;`
- `export fn decodeBytes(bytes: &[]u8): &[]u8 ! DecoderError;`
- `export fn decodeBool(bytes: &[]u8): bool ! DecoderError;`
- `export fn decodeUint(comptime T: type, bytes: &[]u8): T ! DecoderError;`
- `export fn decodeU64(bytes: &[]u8): u64 ! DecoderError;`
- `export fn decodeListBytes(alloc: std.mem.Allocator, bytes: &[]u8): std.ArrayList([]const u8) ! DecoderError;`
- `export fn decodeListU64(alloc: std.mem.Allocator, bytes: &[]u8): std.ArrayList(u64) ! DecoderError;`
- `export fn validateRlp(bytes: &[]u8): void ! DecoderError;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`rlp@0.6.1`) (https://github.com/paritytech/parity-common), License: MIT OR Apache-2.0
