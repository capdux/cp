// Pure CP port of polycool::quadratic (crates.io/polycool@0.4.0)
//
// Degree-1 (`Linear`) and Degree-2 (`Quadratic`) polynomials with overflow-safe
// discriminant rescaling and Kahan/Citardauq numerically stable root extraction.

import {
    SCALE_DOWN_515, isFiniteF64, absF64, sqrtF64, copysignF64, minF64, maxF64,
    RootPair, RootsBuf,
} from "./math.cp";

/// A polynomial of degree 1: `coeffs[0] + coeffs[1] * x`.
pub struct Linear {
    coeffs: [2]f64;

    /// Creates a new linear polynomial `c0 + c1 * x`.
    pub static fn new(c0: f64, c1: f64): Linear {
        let arr: [2]f64 = undefined;
        arr[0] = c0;
        arr[1] = c1;
        return Linear { coeffs: arr };
    }

    /// Evaluates the linear polynomial at `x`.
    pub fn eval(x: f64): f64 {
        return _.coeffs[0] + _.coeffs[1] * x;
    }

    /// Returns the largest absolute coefficient.
    pub fn maxAbsCoefficient(): f64 {
        return maxF64(absF64(_.coeffs[0]), absF64(_.coeffs[1]));
    }

    /// Returns true if all coefficients are finite.
    pub fn isFinite(): bool {
        return isFiniteF64(_.coeffs[0]) and isFiniteF64(_.coeffs[1]);
    }

    /// Scales all coefficients by `s`.
    pub fn scale(s: f64): Linear {
        return Linear.new(_.coeffs[0] * s, _.coeffs[1] * s);
    }

    /// Adds another `Linear`.
    pub fn add(rhs: Linear): Linear {
        return Linear.new(_.coeffs[0] + rhs.coeffs[0], _.coeffs[1] + rhs.coeffs[1]);
    }

    /// Subtracts another `Linear`.
    pub fn sub(rhs: Linear): Linear {
        return Linear.new(_.coeffs[0] - rhs.coeffs[0], _.coeffs[1] - rhs.coeffs[1]);
    }
}

/// A polynomial of degree 2: `coeffs[0] + coeffs[1]*x + coeffs[2]*x^2`.
pub struct Quadratic {
    coeffs: [3]f64;

    /// Creates a new quadratic polynomial `c + b*x + a*x^2` from `[c, b, a]`.
    pub static fn new(c0: f64, c1: f64, c2: f64): Quadratic {
        let arr: [3]f64 = undefined;
        arr[0] = c0;
        arr[1] = c1;
        arr[2] = c2;
        return Quadratic { coeffs: arr };
    }

    /// Evaluates this quadratic at `x` using Horner's method.
    pub fn eval(x: f64): f64 {
        return (_.coeffs[2] * x + _.coeffs[1]) * x + _.coeffs[0];
    }

    /// Fast direct evaluation `c0 + c1*x + c2*x*x`.
    pub fn evalOpt(x: f64): f64 {
        return _.coeffs[0] + _.coeffs[1] * x + _.coeffs[2] * x * x;
    }

    /// Returns the derivative as a `Linear` polynomial.
    pub fn deriv(): Linear {
        return Linear.new(_.coeffs[1], 2.0 * _.coeffs[2]);
    }

    /// Divides this quadratic by `(x - root)`, returning the linear quotient.
    pub fn deflate(root: f64): Linear {
        const d1 = _.coeffs[2];
        const d0 = d1 * root + _.coeffs[1];
        return Linear.new(d0, d1);
    }

    /// Returns the largest absolute value of any coefficient.
    pub fn maxAbsCoefficient(): f64 {
        let m = absF64(_.coeffs[0]);
        m = maxF64(m, absF64(_.coeffs[1]));
        m = maxF64(m, absF64(_.coeffs[2]));
        return m;
    }

    /// Returns true if all coefficients are finite.
    pub fn isFinite(): bool {
        return isFiniteF64(_.coeffs[0]) and isFiniteF64(_.coeffs[1]) and isFiniteF64(_.coeffs[2]);
    }

    /// Multiplies all coefficients by `s`.
    pub fn scale(s: f64): Quadratic {
        return Quadratic.new(_.coeffs[0] * s, _.coeffs[1] * s, _.coeffs[2] * s);
    }

    /// Divides all coefficients by `s`.
    pub fn div(s: f64): Quadratic {
        return Quadratic.new(_.coeffs[0] / s, _.coeffs[1] / s, _.coeffs[2] / s);
    }

    /// Adds two quadratics coefficient-wise.
    pub fn add(rhs: Quadratic): Quadratic {
        return Quadratic.new(
            _.coeffs[0] + rhs.coeffs[0],
            _.coeffs[1] + rhs.coeffs[1],
            _.coeffs[2] + rhs.coeffs[2],
        );
    }

    /// Subtracts `rhs` from this quadratic coefficient-wise.
    pub fn sub(rhs: Quadratic): Quadratic {
        return Quadratic.new(
            _.coeffs[0] - rhs.coeffs[0],
            _.coeffs[1] - rhs.coeffs[1],
            _.coeffs[2] - rhs.coeffs[2],
        );
    }

    /// Returns all real roots in increasing order (double roots counted once).
    pub fn roots(): RootsBuf {
        const c = _.coeffs[0];
        const b = _.coeffs[1];
        const a = _.coeffs[2];
        const disc = b * b - 4.0 * a * c;

        if (isFiniteF64(disc)) {
            let ret = RootsBuf.empty();
            if (disc > 0.0) {
                const q = -0.5 * (b + copysignF64(sqrtF64(disc), b));
                const r0 = q / a;
                const r1 = c / q;
                const lo = minF64(r0, r1);
                const hi = maxF64(r0, r1);
                if (isFiniteF64(lo)) ret.push(lo);
                if (isFiniteF64(hi)) ret.push(hi);
            } else if (disc == 0.0) {
                const root = -0.5 * b / a;
                if (isFiniteF64(root)) {
                    ret.push(root);
                } else if (c == 0.0) {
                    ret.push(0.0);
                }
            }
            return ret;
        }

        if (_.isFinite()) {
            return _.scale(SCALE_DOWN_515).roots();
        }
        return RootsBuf.empty();
    }

    /// Returns all real roots in `[lower, upper]` in increasing order.
    pub fn rootsBetween(lower: f64, upper: f64): RootsBuf {
        const all = _.roots();
        let ret = RootsBuf.empty();
        let i: usize = 0;
        while (i < all.len()) {
            const r = all.get(i);
            if (lower <= r and r <= upper) {
                ret.push(r);
            }
            i += 1;
        }
        return ret;
    }

    /// Returns the two distinct roots `(r0, r1)` if and only if the discriminant
    /// is strictly positive.
    pub fn positiveDiscriminantRoots(): RootPair? {
        const c = _.coeffs[0];
        const b = _.coeffs[1];
        const a = _.coeffs[2];
        const disc = b * b - 4.0 * a * c;

        if (isFiniteF64(disc)) {
            if (disc > 0.0) {
                const q = -0.5 * (b + copysignF64(sqrtF64(disc), b));
                const r0 = q / a;
                const r1 = c / q;
                return RootPair { r0: minF64(r0, r1), r1: maxF64(r0, r1) };
            }
            return null;
        }
        return _.positiveDiscriminantRootsScaled();
    }

    fn positiveDiscriminantRootsScaled(): RootPair? {
        if (_.isFinite()) {
            return _.scale(SCALE_DOWN_515).positiveDiscriminantRoots();
        }
        return null;
    }
}
