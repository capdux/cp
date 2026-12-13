[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# strict-num

> Version: `0.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Collection of bounded finite numeric types (FiniteF32/64, PositiveF32/64, NonZeroPositiveF32/64, NormalizedF32/64) with Ord, Hash, ApproxEq, and Serde support in pure CP (ported 1:1 from Rust strict-num 0.2.0)

## Install & Import

```bash
cap add strict-num
```

```cp
import { isFiniteF32 } from "strict-num";
```

## Core Exported API

- `export enum Ordering`
- `export class F32Margin`
- `export class F64Margin`
- `export class FiniteF32`
- `export class FiniteF64`
- `export class PositiveF32`
- `export class PositiveF64`
- `export class NonZeroPositiveF32`
- `export class NonZeroPositiveF64`
- `export class NormalizedF32`
- `export class NormalizedF64`
- `export fn isFiniteF32(n: f32): bool;`
- `export fn isFiniteF64(n: f64): bool;`
- `export fn f32ToBits(n: f32): u32;`
- `export fn f64ToBits(n: f64): u64;`
- `export fn clampF32(min_val: f32, val: f32, max_val: f32): f32;`
- `export fn clampF64(min_val: f64, val: f64, max_val: f64): f64;`
- `export fn hashU32(bits: u32): u64;`
- `export fn hashU64(bits: u64): u64;`
- `export fn approxEqUlpsF32(a: f32, b: f32, ulps: i32): bool;`
- `export fn approxEqF32(a: f32, b: f32, margin: F32Margin): bool;`
- `export fn approxEqUlpsF64(a: f64, b: f64, ulps: i64): bool;`
- `export fn approxEqF64(a: f64, b: f64, margin: F64Margin): bool;`
