// Pure CP port of polycool floating-point utilities & fixed root buffers (crates.io/polycool@0.4.0)

const std = @import("std");

/// Constant `2.0^(-515)` used to rescale polynomials whose discriminants overflow `f64`.
pub const SCALE_DOWN_515: f64 = 9.3326361850321887899008954472382e-156;

/// Returns true if `x` and `y` have strictly different signs (`(x < 0) != (y < 0)`).
pub fn differentSigns(x: f64, y: f64): bool {
    return (x < 0.0) != (y < 0.0);
}

/// Returns true if `x` is neither NaN nor +/-infinity.
pub fn isFiniteF64(x: f64): bool {
    return std.math.isFinite(x);
}

/// Returns true if `x` is NaN.
pub fn isNan(x: f64): bool {
    return std.math.isNan(x);
}

/// Returns the IEEE 754 NaN value.
pub fn nanF64(): f64 {
    return std.math.nan(f64);
}

/// Returns `|x|`.
pub fn absF64(x: f64): f64 {
    return @abs(x);
}

/// Returns `sqrt(x)`.
pub fn sqrtF64(x: f64): f64 {
    return @sqrt(x);
}

/// Returns a value with the magnitude of `mag` and the sign of `sgn`.
pub fn copysignF64(mag: f64, sgn: f64): f64 {
    return std.math.copysign(mag, sgn);
}

/// Returns the minimum of `a` and `b` (ignoring NaN on the other side, matching Rust `f64::min`).
pub fn minF64(a: f64, b: f64): f64 {
    if (isNan(a)) return b;
    if (isNan(b)) return a;
    if (a < b) return a;
    return b;
}

/// Returns the maximum of `a` and `b` (ignoring NaN on the other side, matching Rust `f64::max`).
pub fn maxF64(a: f64, b: f64): f64 {
    if (isNan(a)) return b;
    if (isNan(b)) return a;
    if (a > b) return a;
    return b;
}

/// A pair of ordered real roots `(r0, r1)` with `r0 <= r1`.
pub struct RootPair {
    r0: f64;
    r1: f64;
}

/// A pair `(val, deriv)` returned by joint polynomial + derivative evaluation.
pub struct EvalDeriv {
    value: f64;
    deriv: f64;
}

/// Stack-allocated fixed-capacity root buffer (capacity 10, covering up to degree 9
/// plus an extra upper-endpoint slot during recursive critical-point bracketing).
pub struct RootsBuf {
    data: [10]f64;
    count: usize;

    /// Creates an empty `RootsBuf`.
    pub static fn empty(): RootsBuf {
        return RootsBuf {
            data: [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
            count: 0,
        };
    }

    /// Returns the number of stored roots.
    pub fn len(): usize {
        return _.count;
    }

    /// Returns true if no roots are stored.
    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    /// Clears all stored roots.
    pub fn clear(*_) {
        _.count = 0;
    }

    /// Appends a root to the buffer if capacity permits.
    pub fn push(*_, v: f64) {
        if (_.count < 10) {
            _.data[_.count] = v;
            _.count += 1;
        }
    }

    /// Returns the root at index `idx`.
    pub fn get(idx: usize): f64 {
        return _.data[idx];
    }

    /// Returns a read-only slice of the stored roots.
    pub fn asSlice(): []const f64 {
        return _.data[0.._.count];
    }

    /// Swaps elements at indices `i` and `j`.
    pub fn swap(*_, i: usize, j: usize) {
        const tmp = _.data[i];
        _.data[i] = _.data[j];
        _.data[j] = tmp;
    }

    /// Sorts a 1..3 element buffer where `data[1..]` is already sorted.
    pub fn partialSort3(*_) {
        if (_.count > 1 and _.data[0] > _.data[1]) {
            _.swap(0, 1);
            if (_.count > 2 and _.data[1] > _.data[2]) {
                _.swap(1, 2);
            }
        }
    }
}
