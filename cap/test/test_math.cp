const std = @import("std");
import { test, expect_eq } from "cap:test";
import { print } from "cap:io";

fn main() {
    // Test constants
    let pi: f64 = std.math.pi;
    let e: f64 = std.math.e;
    expect_eq(pi > 3.14 && pi < 3.15, true);
    expect_eq(e > 2.71 && e < 2.72, true);

    // Basic ops
    let a: f64 = @abs(0.0 - 5.5);
    expect_eq(a, 5.5);

    let c: f64 = @ceil(1.2);
    expect_eq(c, 2.0);

    let f: f64 = @floor(1.8);
    expect_eq(f, 1.0);

    let r: f64 = @round(1.5);
    expect_eq(r, 2.0);

    let t: f64 = @trunc(1.9);
    expect_eq(t, 1.0);

    // Min/Max
    let m1: f64 = @max(10.0, 20.0);
    expect_eq(m1, 20.0);

    let m2: f64 = @min(10.0, 20.0);
    expect_eq(m2, 10.0);

    // Complex ops
    let sq: f64 = @sqrt(9.0);
    expect_eq(sq, 3.0);

    let pw: f64 = std.math.pow(f64, 2.0, 3.0);
    expect_eq(pw, 8.0);

    let lg: f64 = std.math.log(f64, std.math.e, e);
    expect_eq(lg > 0.999 && lg < 1.001, true);

    let lg10: f64 = std.math.log10(100.0);
    expect_eq(lg10, 2.0);

    let lg2: f64 = std.math.log2(8.0);
    expect_eq(lg2, 3.0);

    @print("🎉 All Math methods verified successfully!");
}
