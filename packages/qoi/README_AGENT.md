# qoi@0.4.1 (Agent Quickref)

> Fast pure-CP encoder and decoder for the QOI (Quite Okay Image) format — 1:1 port of crates.io/qoi | License: MIT/Apache-2.0
> Import: `import { ... } from "qoi";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum QoiErrorKind`
- `export enum ColorSpace`
- `export enum Channels`

## Functions
- `export fn colorSpaceFromU8(raw: u8): ColorSpaceResult;`
- `export fn channelsFromU8(raw: u8): ChannelsResult;`
- `export fn saturatingMulUsize(a: usize, b: usize): usize;`
- `export fn readBeU32(data: &[]u8, offset: usize): u32;`
- `export fn writeBeU32(buf: []u8, offset: usize, val: u32);`
- `export fn isValidPadding(data: &[]u8, offset: usize): bool;`
- `export fn writePadding(buf: []u8, offset: usize);`
- `export fn encodeMaxLen(width: u32, height: u32, channels: Channels): usize;`
- `export fn encodeMaxLenU8(width: u32, height: u32, channels: u8): usize;`
- `export fn encodePixelsInto(out: []u8, start_pos: usize, data: &[]u8, channels: Channels): usize;`
- `export fn encodeToBuf(buf: []u8, data: &[]u8, width: u32, height: u32): SizeResult;`
- `export fn encodeToVec(data: &[]u8, width: u32, height: u32): EncodeVecResult;`
- `export fn decodePixelsSlice(data: &[]u8, start_pos: usize, out: []u8, dst_channels: u8, src_channels: u8): SizeResult;`
- `export fn decodeHeader(data: &[]u8): HeaderResult;`
- `export fn decodeToBuf(buf: []u8, data: &[]u8): HeaderResult;`
- `export fn decodeToVec(data: &[]u8): DecodeVecResult;`
