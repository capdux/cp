// Pure CP port of polycool::poly higher-degree fixed polynomials (crates.io/polycool@0.4.0)
//
// Provides `Quartic` (deg 4), `Quintic` (deg 5), `Poly6` (deg 6), `Poly7` (deg 7),
// `Poly8` (deg 8), and `Poly9` (deg 9) with recursive critical-point bracketing
// and Yuksel's safeguarded Newton-bisection root finder.

import { differentSigns, isFiniteF64, absF64, maxF64, RootsBuf } from "./math.cp";
import { Cubic } from "./cubic.cp";
import { evalHornerSlice, findRootPoly } from "./yuksel.cp";

fn maxAbsSlice(coeffs: []const f64): f64 {
    let m: f64 = 0.0;
    let i: usize = 0;
    while (i < coeffs.len) {
        m = maxF64(m, absF64(coeffs[i]));
        i += 1;
    }
    return m;
}

fn allFiniteSlice(coeffs: []const f64): bool {
    let i: usize = 0;
    while (i < coeffs.len) {
        if (!isFiniteF64(coeffs[i])) return false;
        i += 1;
    }
    return true;
}

fn bracketAndSolve(
    f_coeffs: []const f64,
    d_coeffs: []const f64,
    lower: f64,
    upper: f64,
    x_error: f64,
    out: *RootsBuf,
    scratch: *RootsBuf,
) {
    scratch.push(upper);
    out.clear();
    let last = lower;
    let last_val = evalHornerSlice(f_coeffs, last);

    let i: usize = 0;
    while (i < scratch.len()) {
        const x = scratch.get(i);
        const val = evalHornerSlice(f_coeffs, x);
        if (differentSigns(last_val, val)) {
            out.push(findRootPoly(f_coeffs, d_coeffs, last, x, last_val, val, x_error));
        }
        last = x;
        last_val = val;
        i += 1;
    }
}

/// A polynomial of degree 4: `c0 + c1*x + ... + c4*x^4`.
pub struct Quartic {
    coeffs: [5]f64;

    pub static fn new(c0: f64, c1: f64, c2: f64, c3: f64, c4: f64): Quartic {
        let arr: [5]f64 = undefined;
        arr[0] = c0; arr[1] = c1; arr[2] = c2; arr[3] = c3; arr[4] = c4;
        return Quartic { coeffs: arr };
    }

    pub fn eval(x: f64): f64 {
        const c = _.coeffs;
        return evalHornerSlice(&c, x);
    }

    pub fn maxAbsCoefficient(): f64 {
        const c = _.coeffs;
        return maxAbsSlice(&c);
    }

    pub fn isFinite(): bool {
        const c = _.coeffs;
        return allFiniteSlice(&c);
    }

    pub fn deriv(): Cubic {
        return Cubic.new(
            _.coeffs[1],
            2.0 * _.coeffs[2],
            3.0 * _.coeffs[3],
            4.0 * _.coeffs[4],
        );
    }

    pub fn deflate(root: f64): Cubic {
        const d3 = _.coeffs[4];
        const d2 = d3 * root + _.coeffs[3];
        const d1 = d2 * root + _.coeffs[2];
        const d0 = d1 * root + _.coeffs[1];
        return Cubic.new(d0, d1, d2, d3);
    }

    pub fn scale(s: f64): Quartic {
        return Quartic.new(
            _.coeffs[0] * s, _.coeffs[1] * s, _.coeffs[2] * s,
            _.coeffs[3] * s, _.coeffs[4] * s,
        );
    }

    pub fn add(rhs: Quartic): Quartic {
        return Quartic.new(
            _.coeffs[0] + rhs.coeffs[0], _.coeffs[1] + rhs.coeffs[1],
            _.coeffs[2] + rhs.coeffs[2], _.coeffs[3] + rhs.coeffs[3],
            _.coeffs[4] + rhs.coeffs[4],
        );
    }

    pub fn sub(rhs: Quartic): Quartic {
        return Quartic.new(
            _.coeffs[0] - rhs.coeffs[0], _.coeffs[1] - rhs.coeffs[1],
            _.coeffs[2] - rhs.coeffs[2], _.coeffs[3] - rhs.coeffs[3],
            _.coeffs[4] - rhs.coeffs[4],
        );
    }

    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        const d = _.deriv();
        if (!d.isFinite()) return;
        d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        bracketAndSolve(&_.coeffs, &d.coeffs, lower, upper, x_error, out, scratch);
    }
}

/// A polynomial of degree 5: `c0 + c1*x + ... + c5*x^5`.
pub struct Quintic {
    coeffs: [6]f64;

    pub static fn new(c0: f64, c1: f64, c2: f64, c3: f64, c4: f64, c5: f64): Quintic {
        let arr: [6]f64 = undefined;
        arr[0] = c0; arr[1] = c1; arr[2] = c2; arr[3] = c3; arr[4] = c4; arr[5] = c5;
        return Quintic { coeffs: arr };
    }

    pub fn eval(x: f64): f64 {
        const c = _.coeffs;
        return evalHornerSlice(&c, x);
    }

    pub fn maxAbsCoefficient(): f64 {
        const c = _.coeffs;
        return maxAbsSlice(&c);
    }

    pub fn isFinite(): bool {
        const c = _.coeffs;
        return allFiniteSlice(&c);
    }

    pub fn deriv(): Quartic {
        return Quartic.new(
            _.coeffs[1], 2.0 * _.coeffs[2], 3.0 * _.coeffs[3],
            4.0 * _.coeffs[4], 5.0 * _.coeffs[5],
        );
    }

    pub fn deflate(root: f64): Quartic {
        const d4 = _.coeffs[5];
        const d3 = d4 * root + _.coeffs[4];
        const d2 = d3 * root + _.coeffs[3];
        const d1 = d2 * root + _.coeffs[2];
        const d0 = d1 * root + _.coeffs[1];
        return Quartic.new(d0, d1, d2, d3, d4);
    }

    pub fn scale(s: f64): Quintic {
        return Quintic.new(
            _.coeffs[0] * s, _.coeffs[1] * s, _.coeffs[2] * s,
            _.coeffs[3] * s, _.coeffs[4] * s, _.coeffs[5] * s,
        );
    }

    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        const d = _.deriv();
        if (!d.isFinite()) return;
        d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        bracketAndSolve(&_.coeffs, &d.coeffs, lower, upper, x_error, out, scratch);
    }
}

/// A polynomial of degree 6 (`Poly<7>`).
pub struct Poly6 {
    coeffs: [7]f64;

    pub static fn new(coeffs: [7]f64): Poly6 {
        return Poly6 { coeffs: coeffs };
    }

    pub fn eval(x: f64): f64 {
        const c = _.coeffs;
        return evalHornerSlice(&c, x);
    }

    pub fn maxAbsCoefficient(): f64 {
        const c = _.coeffs;
        return maxAbsSlice(&c);
    }

    pub fn isFinite(): bool {
        const c = _.coeffs;
        return allFiniteSlice(&c);
    }

    pub fn deriv(): Quintic {
        return Quintic.new(
            _.coeffs[1], 2.0 * _.coeffs[2], 3.0 * _.coeffs[3],
            4.0 * _.coeffs[4], 5.0 * _.coeffs[5], 6.0 * _.coeffs[6],
        );
    }

    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        const d = _.deriv();
        if (!d.isFinite()) return;
        d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        bracketAndSolve(&_.coeffs, &d.coeffs, lower, upper, x_error, out, scratch);
    }
}

/// A polynomial of degree 7 (`Poly<8>`).
pub struct Poly7 {
    coeffs: [8]f64;

    pub static fn new(coeffs: [8]f64): Poly7 {
        return Poly7 { coeffs: coeffs };
    }

    pub fn eval(x: f64): f64 {
        const c = _.coeffs;
        return evalHornerSlice(&c, x);
    }

    pub fn maxAbsCoefficient(): f64 {
        const c = _.coeffs;
        return maxAbsSlice(&c);
    }

    pub fn isFinite(): bool {
        const c = _.coeffs;
        return allFiniteSlice(&c);
    }

    pub fn deriv(): Poly6 {
        return Poly6.new([
            _.coeffs[1], 2.0 * _.coeffs[2], 3.0 * _.coeffs[3],
            4.0 * _.coeffs[4], 5.0 * _.coeffs[5], 6.0 * _.coeffs[6],
            7.0 * _.coeffs[7],
        ]);
    }

    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        const d = _.deriv();
        if (!d.isFinite()) return;
        d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        bracketAndSolve(&_.coeffs, &d.coeffs, lower, upper, x_error, out, scratch);
    }
}

/// A polynomial of degree 8 (`Poly<9>`).
pub struct Poly8 {
    coeffs: [9]f64;

    pub static fn new(coeffs: [9]f64): Poly8 {
        return Poly8 { coeffs: coeffs };
    }

    pub fn eval(x: f64): f64 {
        const c = _.coeffs;
        return evalHornerSlice(&c, x);
    }

    pub fn maxAbsCoefficient(): f64 {
        const c = _.coeffs;
        return maxAbsSlice(&c);
    }

    pub fn isFinite(): bool {
        const c = _.coeffs;
        return allFiniteSlice(&c);
    }

    pub fn deriv(): Poly7 {
        return Poly7.new([
            _.coeffs[1], 2.0 * _.coeffs[2], 3.0 * _.coeffs[3],
            4.0 * _.coeffs[4], 5.0 * _.coeffs[5], 6.0 * _.coeffs[6],
            7.0 * _.coeffs[7], 8.0 * _.coeffs[8],
        ]);
    }

    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        const d = _.deriv();
        if (!d.isFinite()) return;
        d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        bracketAndSolve(&_.coeffs, &d.coeffs, lower, upper, x_error, out, scratch);
    }
}

/// A polynomial of degree 9 (`Poly<10>`).
pub struct Poly9 {
    coeffs: [10]f64;

    pub static fn new(coeffs: [10]f64): Poly9 {
        return Poly9 { coeffs: coeffs };
    }

    pub fn eval(x: f64): f64 {
        const c = _.coeffs;
        return evalHornerSlice(&c, x);
    }

    pub fn maxAbsCoefficient(): f64 {
        const c = _.coeffs;
        return maxAbsSlice(&c);
    }

    pub fn isFinite(): bool {
        const c = _.coeffs;
        return allFiniteSlice(&c);
    }

    pub fn deriv(): Poly8 {
        return Poly8.new([
            _.coeffs[1], 2.0 * _.coeffs[2], 3.0 * _.coeffs[3],
            4.0 * _.coeffs[4], 5.0 * _.coeffs[5], 6.0 * _.coeffs[6],
            7.0 * _.coeffs[7], 8.0 * _.coeffs[8], 9.0 * _.coeffs[9],
        ]);
    }

    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        const d = _.deriv();
        if (!d.isFinite()) return;
        d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        bracketAndSolve(&_.coeffs, &d.coeffs, lower, upper, x_error, out, scratch);
    }
}
