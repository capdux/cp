// Pure CP port of polycool::poly_dyn (crates.io/polycool@0.4.0)
//
// Arbitrary runtime-degree polynomial with multiplication, differentiation,
// Horner/power evaluation, and recursive Yuksel root finding.

const std = @import("std");
import { differentSigns, isFiniteF64, absF64, maxF64 } from "./math.cp";
import { Quadratic } from "./quadratic.cp";
import { Cubic } from "./cubic.cp";
import { findRootPoly } from "./yuksel.cp";

/// A polynomial of dynamic (runtime) degree stored in increasing order of degree:
/// `coeffs[0]` is the constant term, `coeffs[1]` is the linear term, etc.
pub struct PolyDyn {
    coeffs: std.ArrayListUnmanaged(f64);
    allocator: std.mem.Allocator;

    /// Creates a new `PolyDyn` copying coefficients from `slice`.
    pub static fn new(allocator: std.mem.Allocator, slice: []const f64): PolyDyn! {
        let list = std.ArrayListUnmanaged(f64).empty;
        errdefer list.deinit(allocator);
        try list.appendSlice(allocator, slice);
        return PolyDyn { coeffs: list, allocator: allocator };
    }

    /// Releases the coefficient storage.
    pub fn deinit(*_) {
        _.coeffs.deinit(_.allocator);
    }

    /// Returns the coefficient slice where `coeffs()[i]` is the coefficient of `x^i`.
    pub fn coeffsSlice(): []const f64 {
        return _.coeffs.items;
    }

    /// Returns the degree of this polynomial (`max(len - 1, 0)`).
    pub fn degree(): usize {
        if (_.coeffs.items.len == 0) return 0;
        return _.coeffs.items.len - 1;
    }

    /// Returns true if all coefficients are finite.
    pub fn isFinite(): bool {
        let i: usize = 0;
        while (i < _.coeffs.items.len) {
            if (!isFiniteF64(_.coeffs.items[i])) return false;
            i += 1;
        }
        return true;
    }

    /// Returns the largest absolute coefficient.
    pub fn maxAbsCoefficient(): f64 {
        let m: f64 = 0.0;
        let i: usize = 0;
        while (i < _.coeffs.items.len) {
            m = maxF64(m, absF64(_.coeffs.items[i]));
            i += 1;
        }
        return m;
    }

    /// Evaluates this polynomial at `x`.
    pub fn eval(x: f64): f64 {
        let ret: f64 = 0.0;
        let x_pow: f64 = 1.0;
        let i: usize = 0;
        while (i < _.coeffs.items.len) {
            ret += _.coeffs.items[i] * x_pow;
            x_pow *= x;
            i += 1;
        }
        return ret;
    }

    /// Multiplies two `PolyDyn` polynomials, returning a newly allocated `PolyDyn`.
    pub fn mul(rhs: PolyDyn): PolyDyn! {
        const n1 = _.coeffs.items.len;
        const n2 = rhs.coeffs.items.len;
        const out_len: usize = if (n1 + n2 > 0) n1 + n2 - 1 else 0;
        let list = std.ArrayListUnmanaged(f64).empty;
        errdefer list.deinit(_.allocator);
        try list.resize(_.allocator, out_len);
        let k: usize = 0;
        while (k < out_len) {
            list.items[k] = 0.0;
            k += 1;
        }
        let i: usize = 0;
        while (i < n1) {
            let j: usize = 0;
            while (j < n2) {
                list.items[i + j] += _.coeffs.items[i] * rhs.coeffs.items[j];
                j += 1;
            }
            i += 1;
        }
        return PolyDyn { coeffs: list, allocator: _.allocator };
    }

    /// Returns the derivative of this polynomial as a newly allocated `PolyDyn`.
    pub fn deriv(): PolyDyn! {
        let list = std.ArrayListUnmanaged(f64).empty;
        errdefer list.deinit(_.allocator);
        if (_.coeffs.items.len > 1) {
            try list.ensureTotalCapacity(_.allocator, _.coeffs.items.len - 1);
            let i: usize = 1;
            while (i < _.coeffs.items.len) {
                try list.append(_.allocator, _.coeffs.items[i] * (i as f64));
                i += 1;
            }
        }
        return PolyDyn { coeffs: list, allocator: _.allocator };
    }

    fn toQuadratic(): Quadratic? {
        if (_.degree() <= 2) {
            const c0 = if (_.coeffs.items.len > 0) _.coeffs.items[0] else 0.0;
            const c1 = if (_.coeffs.items.len > 1) _.coeffs.items[1] else 0.0;
            const c2 = if (_.coeffs.items.len > 2) _.coeffs.items[2] else 0.0;
            return Quadratic.new(c0, c1, c2);
        }
        return null;
    }

    fn toCubic(): Cubic? {
        if (_.degree() <= 3) {
            const c0 = if (_.coeffs.items.len > 0) _.coeffs.items[0] else 0.0;
            const c1 = if (_.coeffs.items.len > 1) _.coeffs.items[1] else 0.0;
            const c2 = if (_.coeffs.items.len > 2) _.coeffs.items[2] else 0.0;
            const c3 = if (_.coeffs.items.len > 3) _.coeffs.items[3] else 0.0;
            return Cubic.new(c0, c1, c2, c3);
        }
        return null;
    }

    /// Finds all real roots in `[lower, upper]` to accuracy `x_error`,
    /// returning an owned slice allocated with `_.allocator`.
    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): []f64! {
        let out = std.ArrayListUnmanaged(f64).empty;
        errdefer out.deinit(_.allocator);
        let scratch = std.ArrayListUnmanaged(f64).empty;
        defer scratch.deinit(_.allocator);
        try _.rootsBetweenWithBuffer(lower, upper, x_error, &out, &scratch);
        return try out.toOwnedSlice(_.allocator);
    }

    /// Finds all real roots in `[lower, upper]` using caller-provided `out` and `scratch` buffers.
    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *std.ArrayListUnmanaged(f64),
        scratch: *std.ArrayListUnmanaged(f64),
    ): void! {
        out.clearRetainingCapacity();
        scratch.clearRetainingCapacity();

        if (q := _.toQuadratic()) {
            const qroots = q.roots();
            let i: usize = 0;
            while (i < qroots.len()) {
                const r = qroots.get(i);
                if (lower <= r and r <= upper) {
                    try out.append(_.allocator, r);
                }
                i += 1;
            }
            return;
        }
        if (c := _.toCubic()) {
            const croots = c.rootsBetween(lower, upper, x_error);
            let i: usize = 0;
            while (i < croots.len()) {
                try out.append(_.allocator, croots.get(i));
                i += 1;
            }
            return;
        }

        let d = try _.deriv();
        defer d.deinit();
        if (!d.isFinite()) {
            return;
        }
        try d.rootsBetweenWithBuffer(lower, upper, x_error, scratch, out);
        try scratch.append(_.allocator, upper);
        out.clearRetainingCapacity();

        let last = lower;
        let last_val = _.eval(last);
        let i: usize = 0;
        while (i < scratch.items.len) {
            const x = scratch.items[i];
            if (x > last and x <= upper) {
                const val = _.eval(x);
                if (differentSigns(last_val, val)) {
                    const r = findRootPoly(
                        _.coeffs.items,
                        d.coeffs.items,
                        last,
                        x,
                        last_val,
                        val,
                        x_error,
                    );
                    try out.append(_.allocator, r);
                }
                last = x;
                last_val = val;
            }
            i += 1;
        }
    }
}
