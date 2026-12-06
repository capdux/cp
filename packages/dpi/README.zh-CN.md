[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# dpi

> 版本：`0.1.2` | 许可证：`Apache-2.0 AND MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Types for handling UI scaling and DPI (Pixel trait, LogicalPosition, PhysicalPosition, LogicalSize, PhysicalSize, Position, Size, LogicalUnit, PhysicalUnit, PixelUnit, LogicalInsets, PhysicalInsets, Insets) — 1:1 port of crates.io/dpi

## 安装与导入

```bash
cap add dpi
```

```cp
import { copysign } from "dpi";
```

## 核心导出 API

- `export enum PixelSpace`
- `export fn copysign(x: f64, y: f64): f64;`
- `export fn trunc(x: f64): f64;`
- `export fn round(x: f64): f64;`
- `export fn clampF64(v: f64, lo: f64, hi: f64): f64;`
- `export fn validateScaleFactor(scale_factor: f64): bool;`
- `export fn pixelFromF64ToU8(f: f64): u8;`
- `export fn pixelFromF64ToU16(f: f64): u16;`
- `export fn pixelFromF64ToU32(f: f64): u32;`
- `export fn pixelFromF64ToI8(f: f64): i8;`
- `export fn pixelFromF64ToI16(f: f64): i16;`
- `export fn pixelFromF64ToI32(f: f64): i32;`
- `export fn pixelFromF64ToF32(f: f64): f32;`
- `export fn pixelFromF64ToF64(f: f64): f64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`dpi@0.1.2`)，许可证：Apache-2.0 AND MIT
