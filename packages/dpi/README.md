[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# dpi

> Version: `0.1.2` | License: `Apache-2.0 AND MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Types for handling UI scaling and DPI (Pixel trait, LogicalPosition, PhysicalPosition, LogicalSize, PhysicalSize, Position, Size, LogicalUnit, PhysicalUnit, PixelUnit, LogicalInsets, PhysicalInsets, Insets) — 1:1 port of crates.io/dpi

## Install & Import

```bash
cap add dpi
```

```cp
import { copysign } from "dpi";
```

## Core Exported API

- `export error DpiError { InvalidScaleFactor }`
- `export trait Pixel`
- `export enum PixelSpace`
- `export class LogicalUnit`
- `export class PhysicalUnit`
- `export class PhysicalUnitF64`
- `export class PixelUnit`
- `export class LogicalPosition`
- `export class PhysicalPosition`
- `export class PhysicalPositionF64`
- `export class Position`
- `export class LogicalSize`
- `export class PhysicalSize`
- `export class PhysicalSizeF64`
- `export class Size`
- `export class LogicalInsets`
- `export class PhysicalInsets`
- `export class Insets`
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
## Upstream Source & License

- **Upstream**: `crates.io` (`dpi@0.1.2`) (https://github.com/rust-windowing/winit), License: Apache-2.0 AND MIT
