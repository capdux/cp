[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# pvutils

> Version: `2.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

PKI/ASN.1 byte, hex, base64, UTC date, two's complement and buffer utilities. (npm pvutils 1:1 port in pure CP)

## Install & Import

```bash
cap add pvutils
```

```cp
import { getUTCDate } from "pvutils";
```

## Core Exported API

- `export class ParamEntry`
- `export class BufferCheckState`
- `export fn getUTCDate(timestamp_ms: i64, tz_offset_minutes: i32): i64;`
- `export fn getParametersValue(params: &[]ParamEntry, name: &[]u8, default_value: &[]u8): &[]u8;`
- `export fn bufferToHexCodes(alloc: std.mem.Allocator, input: &[]u8, offset: usize, length: usize?, insert_space: bool): ![]u8;`
- `export fn checkBufferParams(state: &mut BufferCheckState, input: &[]u8, input_offset: isize, input_length: isize): bool;`
- `export fn utilFromBase(input: &[]u8, input_base: u6): u64;`
- `export fn utilToBase(alloc: std.mem.Allocator, value: u64, base: u6, reserved: isize): ![]u8;`
- `export fn utilConcatBuf(alloc: std.mem.Allocator, buffers: &[]&[]u8): ![]u8;`
- `export fn utilConcatView(alloc: std.mem.Allocator, views: &[]&[]u8): ![]u8;`
- `export fn utilDecodeTC(alloc: std.mem.Allocator, value_hex: &[]u8, warnings: &mut std.ArrayList([]const u8)): !i64;`
- `export fn utilEncodeTC(alloc: std.mem.Allocator, value: i64): ![]u8;`
- `export fn isEqualBuffer(a: &[]u8, b: &[]u8): bool;`
- `export fn padNumber(alloc: std.mem.Allocator, input_number: u64, full_length: usize): ![]u8;`
- `export fn toBase64(alloc: std.mem.Allocator, input: &[]u8, use_url_template: bool, skip_padding: bool, skip_leading_zeros: bool): ![]u8;`
- `export fn fromBase64(alloc: std.mem.Allocator, input: &[]u8, use_url_template: bool, cut_tail_zeros: bool): ![]u8;`
- `export fn arrayBufferToString(alloc: std.mem.Allocator, buffer: &[]u8): ![]u8;`
- `export fn stringToArrayBuffer(alloc: std.mem.Allocator, str: &[]u8): ![]u8;`
- `export fn nearestPowerOf2(length: usize): usize;`
- `export fn clearProps(entries: &mut std.ArrayList(ParamEntry), props: &[]&[]u8);`
