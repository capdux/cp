[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# core-maths

> 版本：`0.1.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Extension trait CoreFloat and pure-CP f32/f64 math functions (floor, ceil, round, trunc, fract, sqrt, cbrt, hypot, exp, exp2, ln, log2, log10, powf, powi, sin, cos, tan, asin, acos, atan, atan2, sinh, cosh, tanh, asinh, acosh, atanh) — 1:1 port of crates.io/core_maths

## 安装与导入

```bash
cap add core-maths
```

```cp
import { floor } from "core-maths";
```

## 核心导出 API

- `export fn floor(x: f64): f64;`
- `export fn ceil(x: f64): f64;`
- `export fn round(x: f64): f64;`
- `export fn trunc(x: f64): f64;`
- `export fn fract(x: f64): f64;`
- `export fn abs(x: f64): f64;`
- `export fn signum(x: f64): f64;`
- `export fn copysign(x: f64, sign: f64): f64;`
- `export fn mulAdd(x: f64, a: f64, b: f64): f64;`
- `export fn divEuclid(x: f64, rhs: f64): f64;`
- `export fn remEuclid(x: f64, rhs: f64): f64;`
- `export fn powi(x: f64, n: i32): f64;`
- `export fn powf(x: f64, n: f64): f64;`
- `export fn sqrt(x: f64): f64;`
- `export fn exp(x: f64): f64;`
- `export fn exp2(x: f64): f64;`
- `export fn ln(x: f64): f64;`
- `export fn log(x: f64, base: f64): f64;`
- `export fn log2(x: f64): f64;`
- `export fn log10(x: f64): f64;`
- `export fn cbrt(x: f64): f64;`
- `export fn hypot(x: f64, other: f64): f64;`
- `export fn sin(x: f64): f64;`
- `export fn cos(x: f64): f64;`
- `export fn sinCos(x: f64): SinCos64;`
- `export fn tan(x: f64): f64;`
- `export fn asin(x: f64): f64;`
- `export fn acos(x: f64): f64;`
- `export fn atan(x: f64): f64;`
- `export fn atan2(y: f64, x: f64): f64;`
- `export fn expM1(x: f64): f64;`
- `export fn ln1p(x: f64): f64;`
- `export fn sinh(x: f64): f64;`
- `export fn cosh(x: f64): f64;`
- `export fn tanh(x: f64): f64;`
- `export fn asinh(x: f64): f64;`
- `export fn acosh(x: f64): f64;`
- `export fn atanh(x: f64): f64;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`core_maths@0.1.1`)，许可证：MIT
