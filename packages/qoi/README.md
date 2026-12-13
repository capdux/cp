[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# qoi

> Version: `0.4.1` | License: `MIT/Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fast pure-CP encoder and decoder for the QOI (Quite Okay Image) format — 1:1 port of crates.io/qoi

## Install & Import

```bash
cap add qoi
```

```cp
import { colorSpaceFromU8 } from "qoi";
```

## Core Exported API

- `export enum QoiErrorKind`
- `export class QoiError`
- `export enum ColorSpace`
- `export class ColorSpaceResult`
- `export enum Channels`
- `export class ChannelsResult`
- `export class HeaderResult`
- `export class Header`
- `export class Pixel`
- `export class SizeResult`
- `export class EncodeVecResult`
- `export class DecodeVecResult`
- `export class EncoderResult`
- `export class DecoderResult`
- `export class Encoder`
- `export class Decoder`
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

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`qoi@0.4.1`) (https://github.com/aldanor/qoi-rust), License: MIT/Apache-2.0
