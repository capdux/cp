[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# hex-conservative

> Version: `1.3.0` | License: `CC0-1.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

A hex encoding and decoding crate with a conservative MSRV and dependency policy.

## Install & Import

```bash
cap add hex-conservative
```

```cp
import { decodeToVec } from "hex-conservative";
```

## Core Exported API

- `export class DecodeVecResult`
- `export class DecodeFixedSliceResult`
- `export class DecodeArrayResult`
- `export fn decodeToVec(alloc: std.mem.Allocator, hex: &[]u8): !DecodeVecResult;`
- `export fn decodeToSlice(hex: &[]u8, dest: []u8): DecodeFixedSliceResult;`
- `export fn decodeToArray4(hex: &[]u8): DecodeArrayResult<[4]u8>;`
- `export fn decodeToArray16(hex: &[]u8): DecodeArrayResult<[16]u8>;`
- `export fn decodeToArray20(hex: &[]u8): DecodeArrayResult<[20]u8>;`
- `export fn decodeToArray32(hex: &[]u8): DecodeArrayResult<[32]u8>;`
- `export fn decodeToArray64(hex: &[]u8): DecodeArrayResult<[64]u8>;`
