[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# serde-big-array

> 版本：`0.5.1` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Fixed-size big array [N]T serialization/deserialization & Array(N, T) wrapper for CP — pure CP port of crates.io/serde-big-array

## 安装与导入

```bash
cap add serde-big-array
```

```cp
import { PartiallyInitialized } from "serde-big-array";
```

## 核心导出 API

- `export enum BigArrayError`
- `export fn PartiallyInitialized(comptime T: type, comptime N: usize): type;`
- `export fn writeJsonElement(comptime T: type, allocator: std.mem.Allocator, out: &mut std.ArrayList(u8), val: T): !void;`
- `export fn decodeJsonElement(comptime T: type, allocator: std.mem.Allocator, jv: JsonValue): !T;`
- `export fn BigArray(comptime N: usize, comptime T: type): type;`
- `export fn Array(comptime N: usize, comptime T: type): type;`
- `export fn serializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, arr: &[N]T): ![]u8;`
- `export fn deserializeBigArray(comptime N: usize, comptime T: type, allocator: std.mem.Allocator, src: &[]u8): ![N]T;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`serde-big-array@0.5.1`)，许可证：MIT OR Apache-2.0
