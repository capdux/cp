// packages/compiler-builtins/src/poly_special_tables.cp — Minimax Polynomial Evaluators & Range-Reduction Kernels (SpecialPoly)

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

pub fn evalSpecialPolyErfP(x: f64): f64 {
    let acc: f64 = -2.3763016656650163e-05;
    acc = @mulAdd(f64, acc, x, -0.005770270296489442);
    acc = @mulAdd(f64, acc, x, -0.02848174957559851);
    acc = @mulAdd(f64, acc, x, -0.3250421072470015);
    acc = @mulAdd(f64, acc, x, 0.12837916709551256);
    return acc;
}

pub fn evalSpecialPolyErfcQ(x: f64): f64 {
    let acc: f64 = -3.960228278775368e-06;
    acc = @mulAdd(f64, acc, x, 0.00013249473800432164);
    acc = @mulAdd(f64, acc, x, 0.005081306281875766);
    acc = @mulAdd(f64, acc, x, 0.0650222499887673);
    acc = @mulAdd(f64, acc, x, 0.39791722395915535);
    return acc;
}

pub fn evalSpecialPolyLgammaA(x: f64): f64 {
    let acc: f64 = 0.007385550860814029;
    acc = @mulAdd(f64, acc, x, 0.020580808432516733);
    acc = @mulAdd(f64, acc, x, 0.06735230105312927);
    acc = @mulAdd(f64, acc, x, 0.3224670334241136);
    acc = @mulAdd(f64, acc, x, 0.07721566490153287);
    return acc;
}

pub fn evalSpecialPolyJ0R(x: f64): f64 {
    let acc: f64 = -184.9052456;
    acc = @mulAdd(f64, acc, x, 77392.33017);
    acc = @mulAdd(f64, acc, x, -11214424.18);
    acc = @mulAdd(f64, acc, x, 651619640.7);
    acc = @mulAdd(f64, acc, x, -13362590354.0);
    acc = @mulAdd(f64, acc, x, 57568490574.0);
    return acc;
}

pub fn evalSpecialPolyJ1R(x: f64): f64 {
    let acc: f64 = -30.16036606;
    acc = @mulAdd(f64, acc, x, 15704.4826);
    acc = @mulAdd(f64, acc, x, -2972611.439);
    acc = @mulAdd(f64, acc, x, 242396853.1);
    acc = @mulAdd(f64, acc, x, -7895059235.0);
    acc = @mulAdd(f64, acc, x, 72362614232.0);
    return acc;
}
