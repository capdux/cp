[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# qoi

> 版本：`0.4.1` | 许可证：`MIT/Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fast pure-CP encoder and decoder for the QOI (Quite Okay Image) format — 1:1 port of crates.io/qoi

## 安装与导入

```bash
cap add qoi
```

```cp
import { colorSpaceFromU8 } from "qoi";
```

## 核心导出 API

- `export enum QoiErrorKind`
- `export enum ColorSpace`
- `export enum Channels`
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
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`qoi@0.4.1`)，许可证：MIT/Apache-2.0
