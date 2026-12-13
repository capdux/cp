// Type definitions for CP

export fn differentSigns(x: f64, y: f64): bool;
export fn isFiniteF64(x: f64): bool;
export fn isNan(x: f64): bool;
export fn nanF64(): f64;
export fn absF64(x: f64): f64;
export fn sqrtF64(x: f64): f64;
export fn copysignF64(mag: f64, sgn: f64): f64;
export fn minF64(a: f64, b: f64): f64;
export fn maxF64(a: f64, b: f64): f64;
export class RootPair {
    r0: f64,
    r1: f64,
}

export class EvalDeriv {
    value: f64,
    deriv: f64,
}

export class RootsBuf {
    data: [10]f64,
    count: usize,
    fn empty(): RootsBuf;
    fn len(): usize;
    fn isEmpty(): bool;
    fn clear(_: auto);
    fn push(_: auto, v: f64);
    fn get(idx: usize): f64;
    fn asSlice(): &[]f64;
    fn swap(_: auto, i: usize, j: usize);
    fn partialSort3(_: auto);
}

export fn evalHornerSlice(coeffs: &[]f64, x: f64): f64;
export fn findRootPoly(f_coeffs: &[]f64, d_coeffs: &[]f64, lower_in: f64, upper_in: f64, val_lower: f64, val_upper: f64, x_error: f64): f64;
export fn findRootCubic(c: [4]f64, d: [3]f64, lower_in: f64, upper_in: f64, val_lower: f64, val_upper: f64, x_error: f64): f64;
export class Linear {
    coeffs: [2]f64,
    fn new(c0: f64, c1: f64): Linear;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn scale(s: f64): Linear;
    fn add(rhs: Linear): Linear;
    fn sub(rhs: Linear): Linear;
}

export class Quadratic {
    coeffs: [3]f64,
    fn new(c0: f64, c1: f64, c2: f64): Quadratic;
    fn eval(x: f64): f64;
    fn evalOpt(x: f64): f64;
    fn deriv(): Linear;
    fn deflate(root: f64): Linear;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn scale(s: f64): Quadratic;
    fn div(s: f64): Quadratic;
    fn add(rhs: Quadratic): Quadratic;
    fn sub(rhs: Quadratic): Quadratic;
    fn roots(): RootsBuf;
    fn rootsBetween(lower: f64, upper: f64): RootsBuf;
    fn positiveDiscriminantRoots(): RootPair?;
    fn positiveDiscriminantRootsScaled(): RootPair?;
}

export class Cubic {
    coeffs: [4]f64,
    fn new(c0: f64, c1: f64, c2: f64, c3: f64): Cubic;
    fn eval(x: f64): f64;
    fn evalOpt(x: f64): f64;
    fn evalWithDerivOpt(d: Quadratic, x: f64): EvalDeriv;
    fn deriv(): Quadratic;
    fn deflate(root: f64): Quadratic;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn scale(s: f64): Cubic;
    fn div(s: f64): Cubic;
    fn add(rhs: Cubic): Cubic;
    fn sub(rhs: Cubic): Cubic;
    fn criticalPoints(): RootPair?;
    fn oneRoot(lower: f64, upper: f64, lower_val: f64, upper_val: f64, x_error: f64): f64;
    fn firstRoot(lower: f64, upper: f64, x_error: f64): f64?;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class Quartic {
    coeffs: [5]f64,
    fn new(c0: f64, c1: f64, c2: f64, c3: f64, c4: f64): Quartic;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn deriv(): Cubic;
    fn deflate(root: f64): Cubic;
    fn scale(s: f64): Quartic;
    fn add(rhs: Quartic): Quartic;
    fn sub(rhs: Quartic): Quartic;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class Quintic {
    coeffs: [6]f64,
    fn new(c0: f64, c1: f64, c2: f64, c3: f64, c4: f64, c5: f64): Quintic;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn deriv(): Quartic;
    fn deflate(root: f64): Quartic;
    fn scale(s: f64): Quintic;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class Poly6 {
    coeffs: [7]f64,
    fn new(coeffs: [7]f64): Poly6;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn deriv(): Quintic;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class Poly7 {
    coeffs: [8]f64,
    fn new(coeffs: [8]f64): Poly7;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn deriv(): Poly6;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class Poly8 {
    coeffs: [9]f64,
    fn new(coeffs: [9]f64): Poly8;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn deriv(): Poly7;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class Poly9 {
    coeffs: [10]f64,
    fn new(coeffs: [10]f64): Poly9;
    fn eval(x: f64): f64;
    fn maxAbsCoefficient(): f64;
    fn isFinite(): bool;
    fn deriv(): Poly8;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut RootsBuf, scratch: &mut RootsBuf);
}

export class PolyDyn {
    coeffs: std.ArrayListUnmanaged(f64),
    allocator: std.mem.Allocator,
    fn new(allocator: std.mem.Allocator, slice: &[]f64): !PolyDyn;
    fn deinit(_: auto);
    fn coeffsSlice(): &[]f64;
    fn degree(): usize;
    fn isFinite(): bool;
    fn maxAbsCoefficient(): f64;
    fn eval(x: f64): f64;
    fn mul(rhs: PolyDyn): !PolyDyn;
    fn deriv(): !PolyDyn;
    fn toQuadratic(): Quadratic?;
    fn toCubic(): Cubic?;
    fn rootsBetween(lower: f64, upper: f64, x_error: f64): ![]f64;
    fn rootsBetweenWithBuffer(lower: f64, upper: f64, x_error: f64, out: &mut std.ArrayListUnmanaged(f64), scratch: &mut std.ArrayListUnmanaged(f64)): !void;
}

