# polycool@0.4.0 (Agent Quickref)

> Numerical polynomial root-finding (Quadratic, Cubic, Quartic, Quintic..Degree-9 & PolyDyn via Yuksel's robust Newton-bisection algorithm) — 1:1 pure CP port of crates.io/polycool | License: MIT OR Apache-2.0
> Import: `import { ... } from "polycool";` | Full types: `src/index.d.cp`

## Types & Constants
- `export class RootPair`
- `export class EvalDeriv`
- `export class RootsBuf`
- `export class Linear`
- `export class Quadratic`
- `export class Cubic`
- `export class Quartic`
- `export class Quintic`
- `export class Poly6`
- `export class Poly7`
- `export class Poly8`
- `export class Poly9`
- `export class PolyDyn`

## Functions
- `export fn differentSigns(x: f64, y: f64): bool;`
- `export fn isFiniteF64(x: f64): bool;`
- `export fn isNan(x: f64): bool;`
- `export fn nanF64(): f64;`
- `export fn absF64(x: f64): f64;`
- `export fn sqrtF64(x: f64): f64;`
- `export fn copysignF64(mag: f64, sgn: f64): f64;`
- `export fn minF64(a: f64, b: f64): f64;`
- `export fn maxF64(a: f64, b: f64): f64;`
- `export fn evalHornerSlice(coeffs: &[]f64, x: f64): f64;`
- `export fn findRootPoly(f_coeffs: &[]f64, d_coeffs: &[]f64, lower_in: f64, upper_in: f64, val_lower: f64, val_upper: f64, x_error: f64): f64;`
- `export fn findRootCubic(c: [4]f64, d: [3]f64, lower_in: f64, upper_in: f64, val_lower: f64, val_upper: f64, x_error: f64): f64;`
