// packages/compiler-builtins/src/poly_trig_tables.cp — Minimax Polynomial Evaluators & Range-Reduction Kernels (TrigPoly)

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

pub fn evalTrigPolySinP(x: f64): f64 {
    let acc: f64 = 1.58969099521155e-10;
    acc = @mulAdd(f64, acc, x, -2.5050760253406863e-08);
    acc = @mulAdd(f64, acc, x, 2.7557313707070068e-06);
    acc = @mulAdd(f64, acc, x, -0.0001984126982985795);
    acc = @mulAdd(f64, acc, x, 0.00833333333332249);
    acc = @mulAdd(f64, acc, x, -0.16666666666666632);
    return acc;
}

pub fn evalTrigPolyCosP(x: f64): f64 {
    let acc: f64 = -1.1359647557788195e-11;
    acc = @mulAdd(f64, acc, x, 2.087572321298175e-09);
    acc = @mulAdd(f64, acc, x, -2.7557314351390663e-07);
    acc = @mulAdd(f64, acc, x, 2.480158728947673e-05);
    acc = @mulAdd(f64, acc, x, -0.001388888888887411);
    acc = @mulAdd(f64, acc, x, 0.0416666666666666);
    return acc;
}

pub fn evalTrigPolyTanP(x: f64): f64 {
    let acc: f64 = 0.0035920791075913124;
    acc = @mulAdd(f64, acc, x, 0.0088632398235993);
    acc = @mulAdd(f64, acc, x, 0.021869488294859542);
    acc = @mulAdd(f64, acc, x, 0.05396825397622605);
    acc = @mulAdd(f64, acc, x, 0.13333333333320124);
    acc = @mulAdd(f64, acc, x, 0.3333333333333341);
    return acc;
}

pub fn evalTrigPolyAtanP(x: f64): f64 {
    let acc: f64 = -0.0769187620504483;
    acc = @mulAdd(f64, acc, x, 0.09090887133436507);
    acc = @mulAdd(f64, acc, x, -0.11111110405462356);
    acc = @mulAdd(f64, acc, x, 0.14285714272503466);
    acc = @mulAdd(f64, acc, x, -0.19999999999876483);
    acc = @mulAdd(f64, acc, x, 0.3333333333333293);
    return acc;
}

pub fn evalTrigPolyAsinP(x: f64): f64 {
    let acc: f64 = 3.479331075960212e-05;
    acc = @mulAdd(f64, acc, x, 0.0007915349942898145);
    acc = @mulAdd(f64, acc, x, -0.04005553450067941);
    acc = @mulAdd(f64, acc, x, 0.20121253213486293);
    acc = @mulAdd(f64, acc, x, -0.3255658186224009);
    acc = @mulAdd(f64, acc, x, 0.16666666666666666);
    return acc;
}
