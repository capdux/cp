[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# lebe

> 版本：`0.5.3` | 许可证：`BSD-3-Clause` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Tiny, dead simple, high performance endianness conversions with a generic API — 1:1 port of crates.io/lebe

## 安装与导入

```bash
cap add lebe
```

```cp
import { isLittleEndian } from "lebe";
```

## 核心导出 API

- `export enum Endianness`
- `export fn isLittleEndian(): bool;`
- `export fn isBigEndian(): bool;`
- `export fn nativeEndianness(): Endianness;`
- `export fn swapBytesU8(v: u8): u8;`
- `export fn swapBytesI8(v: i8): i8;`
- `export fn swapBytesU16(v: u16): u16;`
- `export fn swapBytesI16(v: i16): i16;`
- `export fn swapBytesU32(v: u32): u32;`
- `export fn swapBytesI32(v: i32): i32;`
- `export fn swapBytesU64(v: u64): u64;`
- `export fn swapBytesI64(v: i64): i64;`
- `export fn swapBytesU128(v: u128): u128;`
- `export fn swapBytesI128(v: i128): i128;`
- `export fn swapBytesF32(v: f32): f32;`
- `export fn swapBytesF64(v: f64): f64;`
- `export fn u16ToLe(v: u16): u16;`
- `export fn u16ToBe(v: u16): u16;`
- `export fn u16FromLe(v: u16): u16;`
- `export fn u16FromBe(v: u16): u16;`
- `export fn i16ToLe(v: i16): i16;`
- `export fn i16ToBe(v: i16): i16;`
- `export fn i16FromLe(v: i16): i16;`
- `export fn i16FromBe(v: i16): i16;`
- `export fn u32ToLe(v: u32): u32;`
- `export fn u32ToBe(v: u32): u32;`
- `export fn u32FromLe(v: u32): u32;`
- `export fn u32FromBe(v: u32): u32;`
- `export fn i32ToLe(v: i32): i32;`
- `export fn i32ToBe(v: i32): i32;`
- `export fn i32FromLe(v: i32): i32;`
- `export fn i32FromBe(v: i32): i32;`
- `export fn u64ToLe(v: u64): u64;`
- `export fn u64ToBe(v: u64): u64;`
- `export fn u64FromLe(v: u64): u64;`
- `export fn u64FromBe(v: u64): u64;`
- `export fn i64ToLe(v: i64): i64;`
- `export fn i64ToBe(v: i64): i64;`
- `export fn i64FromLe(v: i64): i64;`
- `export fn i64FromBe(v: i64): i64;`
- `export fn u128ToLe(v: u128): u128;`
- 完整签名请参阅 [src/index.d.cp](./src/index.d.cp)

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`lebe@0.5.3`)，许可证：BSD-3-Clause
