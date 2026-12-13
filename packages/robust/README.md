[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# robust

> Version: `1.2.0` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Jonathan Richard Shewchuk's adaptive-precision floating-point predicates for computational geometry (orient2d, orient3d, incircle, insphere) — 1:1 pure CP port of crates.io/robust

## Install & Import

```bash
cap add robust
```

```cp
import { absF64 } from "robust";
```

## Core Exported API

- `export class Coord`
- `export class Coord3D`
- `export class F2`
- `export class F3`
- `export class F4`
- `export fn absF64(x: f64): f64;`
- `export fn split(a: f64): F2;`
- `export fn twoProductTail(a: f64, b: f64, x: f64): f64;`
- `export fn twoProduct(a: f64, b: f64): F2;`
- `export fn twoProductPresplit(a: f64, b: f64, bhi: f64, blo: f64): F2;`
- `export fn twoDiffTail(a: f64, b: f64, x: f64): f64;`
- `export fn twoDiff(a: f64, b: f64): F2;`
- `export fn twoSumTail(a: f64, b: f64, x: f64): f64;`
- `export fn twoSum(a: f64, b: f64): F2;`
- `export fn fastTwoSumTail(a: f64, b: f64, x: f64): f64;`
- `export fn fastTwoSum(a: f64, b: f64): F2;`
- `export fn squareTail(a: f64, x: f64): f64;`
- `export fn square(a: f64): F2;`
- `export fn twoOneDiff(a1: f64, a0: f64, b: f64): F3;`
- `export fn twoTwoDiff(a1: f64, a0: f64, b1: f64, b0: f64): F4;`
- `export fn twoOneSum(a1: f64, a0: f64, b: f64): F3;`
- `export fn twoTwoSum(a1: f64, a0: f64, b1: f64, b0: f64): F4;`
- `export fn twoOneProduct(a1: f64, a0: f64, b: f64): F4;`
- `export fn estimate(e: &[]f64): f64;`
- `export fn scaleExpansionZeroelim(e: &[]f64, b: f64, h: []f64): usize;`
- `export fn fastExpansionSumZeroelim(e: &[]f64, f: &[]f64, h: []f64): usize;`
- `export fn orient2d(pa: Coord, pb: Coord, pc: Coord): f64;`
- `export fn orient3d(pa: Coord3D, pb: Coord3D, pc: Coord3D, pd: Coord3D): f64;`
- `export fn incircle(pa: Coord, pb: Coord, pc: Coord, pd: Coord): f64;`
- `export fn insphere(pa: Coord3D, pb: Coord3D, pc: Coord3D, pd: Coord3D, pe: Coord3D): f64;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`robust@1.2.0`) (https://github.com/georust/robust), License: MIT OR Apache-2.0
