// Type definitions for CP

export fn isSignPositiveF64(x: f64): bool;
export fn isSignPositiveF32(x: f32): bool;
export fn copySignF64(x: f64, y: f64): f64;
export fn copySignF32(x: f32, y: f32): f32;
export fn shortCircuitF64(x: f64, y: f64): f64?;
export fn shortCircuitF32(x: f32, y: f32): f32?;
export fn nextAfterF64(x: f64, y: f64): f64;
export fn nextAfterF32(x: f32, y: f32): f32;
export fn nextUpF64(x: f64): f64;
export fn nextDownF64(x: f64): f64;
export fn nextUpF32(x: f32): f32;
export fn nextDownF32(x: f32): f32;
export class NextAfterF64 {
    value: f64,
    fn of(v: f64): NextAfterF64;
    fn nextAfter(y: f64): f64;
}

export class NextAfterF32 {
    value: f32,
    fn of(v: f32): NextAfterF32;
    fn nextAfter(y: f32): f32;
}

