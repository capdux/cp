# float-next-after@2.0.0 (Agent Quickref)

> IEEE 754 next_after for f32 and f64 — next representable floating-point value toward target (1:1 port of crates.io/float_next_after) | License: MIT
> Import: `import { ... } from "float-next-after";` | Full types: `src/index.d.cp`

## Functions
- `export fn isSignPositiveF64(x: f64): bool;`
- `export fn isSignPositiveF32(x: f32): bool;`
- `export fn copySignF64(x: f64, y: f64): f64;`
- `export fn copySignF32(x: f32, y: f32): f32;`
- `export fn shortCircuitF64(x: f64, y: f64): f64?;`
- `export fn shortCircuitF32(x: f32, y: f32): f32?;`
- `export fn nextAfterF64(x: f64, y: f64): f64;`
- `export fn nextAfterF32(x: f32, y: f32): f32;`
- `export fn nextUpF64(x: f64): f64;`
- `export fn nextDownF64(x: f64): f64;`
- `export fn nextUpF32(x: f32): f32;`
- `export fn nextDownF32(x: f32): f32;`
