// Pure CP port of polycool::cubic (crates.io/polycool@0.4.0)
//
// Degree-3 (`Cubic`) polynomial with critical-point bracketing, Yuksel's
// safeguarded Newton solver, and quadratic deflation for the remaining roots.

import {
    SCALE_DOWN_515, differentSigns, isFiniteF64, nanF64, absF64, sqrtF64,
    copysignF64, minF64, maxF64, RootPair, EvalDeriv, RootsBuf,
} from "./math.cp";
import { Quadratic } from "./quadratic.cp";
import { findRootCubic } from "./yuksel.cp";

/// A polynomial of degree 3: `c0 + c1*x + c2*x^2 + c3*x^3`.
pub struct Cubic {
    coeffs: [4]f64;

    /// Creates a new cubic polynomial from `[c0, c1, c2, c3]`.
    pub static fn new(c0: f64, c1: f64, c2: f64, c3: f64): Cubic {
        let arr: [4]f64 = undefined;
        arr[0] = c0;
        arr[1] = c1;
        arr[2] = c2;
        arr[3] = c3;
        return Cubic { coeffs: arr };
    }

    /// Evaluates this cubic at `x` using Horner's method.
    pub fn eval(x: f64): f64 {
        return ((_.coeffs[3] * x + _.coeffs[2]) * x + _.coeffs[1]) * x + _.coeffs[0];
    }

    /// Fast direct evaluation `c0 + c1*x + c2*x^2 + c3*x^3`.
    pub fn evalOpt(x: f64): f64 {
        const xx = x * x;
        const xxx = xx * x;
        return _.coeffs[0] + _.coeffs[1] * x + _.coeffs[2] * xx + _.coeffs[3] * xxx;
    }

    /// Evaluates this cubic and its derivative jointly at `x`.
    pub fn evalWithDerivOpt(d: Quadratic, x: f64): EvalDeriv {
        const xx = x * x;
        const xxx = xx * x;
        return EvalDeriv {
            value: _.coeffs[0] + _.coeffs[1] * x + _.coeffs[2] * xx + _.coeffs[3] * xxx,
            deriv: d.coeffs[0] + d.coeffs[1] * x + d.coeffs[2] * xx,
        };
    }

    /// Computes the derivative as a `Quadratic`.
    pub fn deriv(): Quadratic {
        return Quadratic.new(
            _.coeffs[1],
            2.0 * _.coeffs[2],
            3.0 * _.coeffs[3],
        );
    }

    /// Divides this cubic by `(x - root)`, returning the `Quadratic` quotient.
    pub fn deflate(root: f64): Quadratic {
        const d2 = _.coeffs[3];
        const d1 = d2 * root + _.coeffs[2];
        const d0 = d1 * root + _.coeffs[1];
        return Quadratic.new(d0, d1, d2);
    }

    /// Returns the largest absolute value of any coefficient.
    pub fn maxAbsCoefficient(): f64 {
        let m = absF64(_.coeffs[0]);
        m = maxF64(m, absF64(_.coeffs[1]));
        m = maxF64(m, absF64(_.coeffs[2]));
        m = maxF64(m, absF64(_.coeffs[3]));
        return m;
    }

    /// Returns true if all coefficients are finite.
    pub fn isFinite(): bool {
        return isFiniteF64(_.coeffs[0]) and isFiniteF64(_.coeffs[1])
            and isFiniteF64(_.coeffs[2]) and isFiniteF64(_.coeffs[3]);
    }

    /// Scales all coefficients by `s`.
    pub fn scale(s: f64): Cubic {
        return Cubic.new(_.coeffs[0] * s, _.coeffs[1] * s, _.coeffs[2] * s, _.coeffs[3] * s);
    }

    /// Divides all coefficients by `s`.
    pub fn div(s: f64): Cubic {
        return Cubic.new(_.coeffs[0] / s, _.coeffs[1] / s, _.coeffs[2] / s, _.coeffs[3] / s);
    }

    /// Adds two cubics coefficient-wise.
    pub fn add(rhs: Cubic): Cubic {
        return Cubic.new(
            _.coeffs[0] + rhs.coeffs[0],
            _.coeffs[1] + rhs.coeffs[1],
            _.coeffs[2] + rhs.coeffs[2],
            _.coeffs[3] + rhs.coeffs[3],
        );
    }

    /// Subtracts `rhs` from this cubic coefficient-wise.
    pub fn sub(rhs: Cubic): Cubic {
        return Cubic.new(
            _.coeffs[0] - rhs.coeffs[0],
            _.coeffs[1] - rhs.coeffs[1],
            _.coeffs[2] - rhs.coeffs[2],
            _.coeffs[3] - rhs.coeffs[3],
        );
    }

    /// Computes the two critical points of this cubic when the derivative
    /// discriminant is strictly positive, in increasing order.
    fn criticalPoints(): RootPair? {
        const a = 3.0 * _.coeffs[3];
        const b_2 = _.coeffs[2];
        const c = _.coeffs[1];
        const disc_4 = b_2 * b_2 - a * c;

        if (!isFiniteF64(disc_4)) {
            if (_.isFinite()) {
                return _.scale(SCALE_DOWN_515).criticalPoints();
            }
            return null;
        }

        if (disc_4 > 0.0) {
            const q = -(b_2 + copysignF64(sqrtF64(disc_4), b_2));
            const r0 = q / a;
            const r1 = c / q;
            return RootPair { r0: minF64(r0, r1), r1: maxF64(r0, r1) };
        }
        return null;
    }

    fn oneRoot(lower: f64, upper: f64, lower_val: f64, upper_val: f64, x_error: f64): f64 {
        const d = _.deriv();
        if (!d.isFinite()) {
            return nanF64();
        }
        return findRootCubic(_.coeffs, d.coeffs, lower, upper, lower_val, upper_val, x_error);
    }

    fn firstRoot(lower: f64, upper: f64, x_error: f64): f64? {
        if (cp := _.criticalPoints()) {
            const endpoints: [3]f64 = [cp.r0, cp.r1, upper];
            let last = lower;
            let last_val = _.eval(last);
            let i: usize = 0;
            while (i < 3) {
                const x = endpoints[i];
                if (x > last and x <= upper) {
                    const val = _.eval(x);
                    if (differentSigns(last_val, val)) {
                        return _.oneRoot(last, x, last_val, val, x_error);
                    }
                    last = x;
                    last_val = val;
                }
                i += 1;
            }
            return null;
        }
        const lower_val = _.eval(lower);
        const upper_val = _.eval(upper);
        if (differentSigns(lower_val, upper_val)) {
            return _.oneRoot(lower, upper, lower_val, upper_val, x_error);
        }
        return null;
    }

    /// Computes all roots in `[lower, upper]` to accuracy `x_error`, in increasing order.
    pub fn rootsBetween(lower: f64, upper: f64, x_error: f64): RootsBuf {
        let ret = RootsBuf.empty();
        let scratch = RootsBuf.empty();
        _.rootsBetweenWithBuffer(lower, upper, x_error, &ret, &scratch);
        return ret;
    }

    /// Computes all roots in `[lower, upper]` into `out`, reusing `scratch`.
    pub fn rootsBetweenWithBuffer(
        lower: f64,
        upper: f64,
        x_error: f64,
        out: *RootsBuf,
        scratch: *RootsBuf,
    ) {
        * = scratch;
        if (r := _.firstRoot(lower, upper, x_error)) {
            out.push(r);
            const quad = _.deflate(r);
            if (pair := quad.positiveDiscriminantRoots()) {
                if (lower <= pair.r0 and pair.r0 <= upper) {
                    out.push(pair.r0);
                }
                if (lower <= pair.r1 and pair.r1 <= upper) {
                    out.push(pair.r1);
                }
                if (lower <= pair.r0 and pair.r0 < r) {
                    out.partialSort3();
                }
            }
        }
    }
}
