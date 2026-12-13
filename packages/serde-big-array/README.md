[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# serde-big-array

> Version: `0.5.1` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Fixed-size big array [N]T serialization/deserialization & Array(N, T) wrapper for CP — pure CP port of crates.io/serde-big-array

## Install & Import

```bash
cap add serde-big-array
```

```cp
import { PartiallyInitialized } from "serde-big-array";
```

## Core Exported API

- `export enum BigArrayError`
- `export fn PartiallyInitialized(comptime T: type, comptime N: usize): type;`
- `export fn writeJsonElement(comptime T: type, allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: T): !void;`
- `export fn decodeJsonElement(comptime T: type, allocator: std.mem.Allocator, jv: JsonValue): !T;`
- `export fn BigArray(comptime N: usize, comptime T: type): type;`
- `export fn Array(comptime N: usize, comptime T: type): type;`
- `export fn serializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, arr: &[N]T): ![]u8;`
- `export fn deserializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, src: &[]u8): ![N]T;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`serde-big-array@0.5.1`) (https://github.com/est31/serde-big-array), License: MIT OR Apache-2.0
