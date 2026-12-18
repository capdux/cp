// cap/test/test_matmul.cp
import { expect_eq } from "cap:test";

fn matmul2x2(a: [4]f64, b: [4]f64): [4]f64 {
    return [
        a[0] * b[0] + a[1] * b[2],
        a[0] * b[1] + a[1] * b[3],
        a[2] * b[0] + a[3] * b[2],
        a[2] * b[1] + a[3] * b[3],
    ];
}

fn main() {
    @print("--- High Performance MatMul Test ---");
    let a: [4]f64 = [1.0, 2.0, 3.0, 4.0];
    let b: [4]f64 = [5.0, 6.0, 7.0, 8.0];
    let out = matmul2x2(a, b);

    expect_eq(out[0], 19.0);
    expect_eq(out[1], 22.0);
    expect_eq(out[2], 43.0);
    expect_eq(out[3], 50.0);
    @print("MatMul 2x2 verified: [19, 22, 43, 50]");
}
