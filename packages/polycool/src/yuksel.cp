// Pure CP port of polycool::yuksel (crates.io/polycool@0.4.0)
//
// Yuksel's robust safeguarded Newton-bisection root-finding algorithm.

import { differentSigns, isFiniteF64, nanF64, absF64 } from "./math.cp";

/// Evaluates a polynomial defined by coefficient slice `coeffs` (constant term first)
/// at `x` using Horner's method.
pub fn evalHornerSlice(coeffs: []const f64, x: f64): f64 {
    if (coeffs.len == 0) return 0.0;
    let acc: f64 = 0.0;
    let i: usize = coeffs.len;
    while (i > 0) {
        i -= 1;
        acc = acc * x + coeffs[i];
    }
    return acc;
}

/// Finds a root of polynomial `f_coeffs` (with derivative `d_coeffs`) inside
/// `[lower_in, upper_in]` where `val_lower` and `val_upper` have opposite signs,
/// stopping once the step size is at most `x_error`.
pub fn findRootPoly(
    f_coeffs: []const f64,
    d_coeffs: []const f64,
    lower_in: f64,
    upper_in: f64,
    val_lower: f64,
    val_upper: f64,
    x_error: f64,
): f64 {
    if (!isFiniteF64(val_lower) or !isFiniteF64(val_upper)) {
        return nanF64();
    }

    let lower = lower_in;
    let upper = upper_in;
    let x = lower + (upper - lower) / 2.0;
    let step = (upper - lower) / 2.0;

    if (absF64(step) <= x_error) {
        return x;
    }

    let iter: usize = 0;
    while (absF64(step) > x_error and isFiniteF64(x) and iter < 256) {
        iter += 1;
        const deriv_x = evalHornerSlice(d_coeffs, x);
        const val_x = evalHornerSlice(f_coeffs, x);

        if (val_x == 0.0) {
            return x;
        }
        const root_in_first_half = differentSigns(val_lower, val_x);
        if (root_in_first_half) {
            upper = x;
        } else {
            lower = x;
        }

        step = -val_x / deriv_x;
        let new_x = x + step;

        if (!(new_x > lower and new_x < upper)) {
            new_x = lower + (upper - lower) / 2.0;
            if (new_x == upper or new_x == lower) {
                return new_x;
            }
        }
        step = new_x - x;
        x = new_x;
    }
    return x;
}

/// Specialized fast Yuksel Newton-bisection solver for cubic polynomials
/// `c0 + c1*x + c2*x^2 + c3*x^3` with derivative `d0 + d1*x + d2*x^2`.
pub fn findRootCubic(
    c: [4]f64,
    d: [3]f64,
    lower_in: f64,
    upper_in: f64,
    val_lower: f64,
    val_upper: f64,
    x_error: f64,
): f64 {
    if (!isFiniteF64(val_lower) or !isFiniteF64(val_upper)) {
        return nanF64();
    }

    let lower = lower_in;
    let upper = upper_in;
    let x = lower + (upper - lower) / 2.0;
    let step = (upper - lower) / 2.0;

    if (absF64(step) <= x_error) {
        return x;
    }

    let iter: usize = 0;
    while (absF64(step) > x_error and isFiniteF64(x) and iter < 256) {
        iter += 1;
        const xx = x * x;
        const xxx = xx * x;
        const deriv_x = d[0] + d[1] * x + d[2] * xx;
        const val_x = c[0] + c[1] * x + c[2] * xx + c[3] * xxx;

        if (val_x == 0.0) {
            return x;
        }
        const root_in_first_half = differentSigns(val_lower, val_x);
        if (root_in_first_half) {
            upper = x;
        } else {
            lower = x;
        }

        step = -val_x / deriv_x;
        let new_x = x + step;

        if (!(new_x > lower and new_x < upper)) {
            new_x = lower + (upper - lower) / 2.0;
            if (new_x == upper or new_x == lower) {
                return new_x;
            }
        }
        step = new_x - x;
        x = new_x;
    }
    return x;
}
