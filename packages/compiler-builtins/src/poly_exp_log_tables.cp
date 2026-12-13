// packages/compiler-builtins/src/poly_exp_log_tables.cp — Minimax Polynomial Evaluators & Range-Reduction Kernels (ExpLogPoly)

const std = @import("std");

pub fn evalHornerF64(x: f64, coeffs: []const f64): f64 {
    let acc: f64 = 0.0;
    let i: usize = coeffs.len;
    while (i > 0) {
        i -= 1;
        acc = @mulAdd(f64, acc, x, coeffs[i]);
    }
    return acc;
}

pub fn evalExpLogPolyExpP(x: f64): f64 {
    let acc: f64 = 4.1381367970572385e-08;
    acc = @mulAdd(f64, acc, x, -1.6533902205465252e-06);
    acc = @mulAdd(f64, acc, x, 6.613756321437934e-05);
    acc = @mulAdd(f64, acc, x, -0.0027777777777015593);
    acc = @mulAdd(f64, acc, x, 0.16666666666666602);
    return acc;
}

pub fn evalExpLogPolyExpm1Q(x: f64): f64 {
    let acc: f64 = -2.0109921818362437e-07;
    acc = @mulAdd(f64, acc, x, 4.008217827329362e-06);
    acc = @mulAdd(f64, acc, x, -7.93650757867488e-05);
    acc = @mulAdd(f64, acc, x, 0.0015873015872548146);
    acc = @mulAdd(f64, acc, x, -0.03333333333333313);
    return acc;
}

pub fn evalExpLogPolyLogLg(x: f64): f64 {
    let acc: f64 = 0.14798198605116586;
    acc = @mulAdd(f64, acc, x, 0.15313837699209373);
    acc = @mulAdd(f64, acc, x, 0.1818357216161805);
    acc = @mulAdd(f64, acc, x, 0.22222198432149784);
    acc = @mulAdd(f64, acc, x, 0.2857142874366239);
    acc = @mulAdd(f64, acc, x, 0.3999999999940942);
    acc = @mulAdd(f64, acc, x, 0.6666666666666735);
    return acc;
}

pub fn evalExpLogPolyLog1pLp(x: f64): f64 {
    let acc: f64 = 0.15313837699209373;
    acc = @mulAdd(f64, acc, x, 0.1818357216161805);
    acc = @mulAdd(f64, acc, x, 0.22222198432149784);
    acc = @mulAdd(f64, acc, x, 0.2857142874366239);
    acc = @mulAdd(f64, acc, x, 0.3999999999940942);
    acc = @mulAdd(f64, acc, x, 0.6666666666666735);
    return acc;
}

pub fn evalExpLogPolyCbrtP(x: f64): f64 {
    let acc: f64 = -0.006944444444444444;
    acc = @mulAdd(f64, acc, x, 0.015432098765432098);
    acc = @mulAdd(f64, acc, x, -0.041666666666666664);
    acc = @mulAdd(f64, acc, x, 0.16666666666666666);
    acc = @mulAdd(f64, acc, x, 1.5);
    return acc;
}
