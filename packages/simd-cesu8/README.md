[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# simd-cesu8

> Version: `1.2.0` | License: `Apache-2.0 OR MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

SIMD-accelerated CESU-8 and Java Modified UTF-8 (MUTF-8) encoder, decoder, and validator — 1:1 port of crates.io/simd_cesu8

## Install & Import

```bash
cap add simd-cesu8
```

```cp
import { isValidUtf8 } from "simd-cesu8";
```

## Core Exported API

- `export class DecodingError`
- `export enum CowKind`
- `export class DecodeResult`
- `export class EncodeResult`
- `export enum Flavor`
- `export class DecodeOptions`
- `export class Mutf8`
- `export class Cesu8`
- `export fn isValidUtf8(bytes: &[]u8): bool;`
- `export fn fallbackContainsUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn fallbackContainsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn u64RepeatU8(b: u8): u64;`
- `export fn wordContainsNullByte(word: u64): bool;`
- `export fn wordContainsUtf84ByteCharHeader(word: u64): bool;`
- `export fn wordContainsNullOrUtf84ByteCharHeader(word: u64): bool;`
- `export fn loadU64Le(bytes: &[]u8, offset: usize): u64;`
- `export fn wordScanContainsUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn wordScanContainsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn simdContainsUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn simdContainsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn containsUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn containsNullOrUtf84ByteCharHeader(bytes: &[]u8): bool;`
- `export fn decodeSurrogate(second: u8, third: u8): u32;`
- `export fn encodeCodePoint4(code_point: u32): [4]u8;`
- `export fn decodeSurrogatePair(second: u8, third: u8, fifth: u8, sixth: u8): [4]u8;`
- `export fn toSurrogatePair(code_point: u32): [2]u16;`
- `export fn encodeSurrogate(surrogate: u16): [3]u8;`
- `export fn internalDecodedLen(bytes: &[]u8, options: DecodeOptions): usize?;`
- `export fn internalDecodeInto(bytes: &[]u8, options: DecodeOptions, out: []u8): DecodeResult;`
- `export fn internalEncodedLen(value: &[]u8, flavor: Flavor): usize;`
- `export fn internalEncodeInto(value: &[]u8, flavor: Flavor, out: []u8): EncodeResult;`
- `export fn decodeLossyStrict(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn decodeLossy(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn decodeStrict(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn decode(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn encode(value: &[]u8, out: []u8): EncodeResult;`
- `export fn encodeInto(value: &[]u8, out: []u8): EncodeResult;`
- `export fn needsEncoded(value: &[]u8): bool;`
- `export fn encodedLen(value: &[]u8): usize;`
- `export fn isValidCesu8(bytes: &[]u8): bool;`
- `export fn mutf8DecodeLossyStrict(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn mutf8DecodeLossy(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn mutf8DecodeStrict(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn mutf8Decode(bytes: &[]u8, out: []u8): DecodeResult;`
- `export fn mutf8Encode(value: &[]u8, out: []u8): EncodeResult;`
- `export fn mutf8EncodeInto(value: &[]u8, out: []u8): EncodeResult;`
- `export fn mutf8NeedsEncoded(value: &[]u8): bool;`
- `export fn mutf8EncodedLen(value: &[]u8): usize;`
- See [src/index.d.cp](./src/index.d.cp) for full signatures.

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`simd_cesu8@1.2.0`) (https://github.com/seancroach/simd_cesu8), License: Apache-2.0 OR MIT
