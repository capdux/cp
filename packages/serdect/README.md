[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# serdect

> Version: `0.4.3` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Constant-time hex/binary serialization helpers for arrays and slices (reusing base16ct) — 1:1 port of crates.io/serdect

## Install & Import

```bash
cap add serdect
```

```cp
import { zeroizeBytes } from "serdect";
```

## Core Exported API

- `export enum Ordering`
- `export class BufferSerializer`
- `export class SliceDeserializer`
- `export class ExactLength`
- `export class UpperBound`
- `export fn zeroizeBytes(buf: []u8);`
- `export fn cmpByteSlices(a: &[]u8, b: &[]u8): Ordering;`
- `export fn hashByteSlice(bytes: &[]u8): u64;`
- `export fn encodeHexBuf(comptime UPPERCASE: bool, value: &[]u8, out: []u8): !&[]u8;`
- `export fn serializeHex(comptime UPPERCASE: bool, value: &[]u8, serializer: auto): !void;`
- `export fn commonSerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn commonSerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn visitStrIntoBuf(comptime LengthPolicy: type, hex_str: &[]u8, buffer: []u8): !&[]u8;`
- `export fn visitBytesIntoBuf(comptime LengthPolicy: type, raw: &[]u8, buffer: []u8): !&[]u8;`
- `export fn visitStrIntoAlloc(alloc: std.mem.Allocator, hex_str: &[]u8): ![]u8;`
- `export fn arraySerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn arraySerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn arrayDeserializeHexOrBin(buffer: []u8, deserializer: auto): !&[]u8;`
- `export fn ArrayHexOrBin(comptime N: usize, comptime UPPERCASE: bool): type;`
- `export fn ArrayHexLowerOrBin(comptime N: usize): type;`
- `export fn ArrayHexUpperOrBin(comptime N: usize): type;`
- `export fn sliceSerializeHexLowerOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn sliceSerializeHexUpperOrBin(value: &[]u8, serializer: auto): !void;`
- `export fn sliceDeserializeHexOrBin(buffer: []u8, deserializer: auto): !&[]u8;`
- `export fn sliceDeserializeHexOrBinVec(alloc: std.mem.Allocator, deserializer: auto): ![]u8;`
- `export fn SliceHexOrBin(comptime UPPERCASE: bool): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`serdect@0.4.3`) (https://github.com/RustCrypto/formats), License: Apache-2.0 OR MIT
