[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# impl-serde

> Version: `0.5.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Hex serde serialization and deserialization for fixed-size uint and byte arrays in pure CP (1:1 port of crates.io/impl-serde)

## Install & Import

```bash
cap add impl-serde
```

```cp
import { toHex } from "impl-serde";
```

## Core Exported API

- `export class LengthSpec`
- `export class HexDecodeErrorDetail`
- `export fn toHex(allocator: std.mem.Allocator, bytes: &[]u8, skip_leading_zero: bool): ![]u8;`
- `export fn toHexRaw(v: []u8, bytes: &[]u8, skip_leading_zero: bool): &[]u8;`
- `export fn hexDigitValue(byte: u8): u8?;`
- `export fn isHexWhitespace(byte: u8): bool;`
- `export fn fromHex(allocator: std.mem.Allocator, input: &[]u8): ![]u8;`
- `export fn fromHexRaw(v: &[]u8, out: []u8): !usize;`
- `export fn serializeRaw(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn serializeUint(allocator: std.mem.Allocator, bytes: &[]u8): ![]u8;`
- `export fn deserializeCheckLen(allocator: std.mem.Allocator, input: &[]u8, spec: LengthSpec, require_prefix: bool): ![]u8;`
- `export fn deserializeFixed(comptime N: usize, input: &[]u8, allow_short_uint: bool): ![N]u8;`
- `export fn UintSerde(comptime limbs: usize): type;`
- `export fn FixedHashSerde(comptime len: usize): type;`
- `export fn u64ToHex(allocator: std.mem.Allocator, value: u64): ![]u8;`
- `export fn hexToU64(input: &[]u8): !u64;`
- `export fn isValidHex(input: &[]u8, require_prefix: bool): bool;`
- `export fn stripHexPrefix(input: &[]u8): &[]u8;`
- `export fn u128ToHex(allocator: std.mem.Allocator, value: u128): ![]u8;`
- `export fn hexToU128(input: &[]u8): !u128;`
- `export fn deserializeCheckLenInto(input: &[]u8, dst: []u8, spec: LengthSpec, require_prefix: bool): !usize;`
- `export fn serializeRawInto(buf: []u8, bytes: &[]u8): !&[]u8;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`impl-serde@0.5.0`) (https://github.com/paritytech/parity-common), License: MIT OR Apache-2.0
