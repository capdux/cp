// cap/test/testPkgPolycool.cp — End-to-end test suite for packages/polycool (crates.io/polycool@0.4.0)

const std = @import("std");
import {
    Linear,
    Quadratic,
    Cubic,
    Quartic,
    Quintic,
    Poly6,
    Poly9,
    PolyDyn,
    absF64,
} from "../../packages/polycool/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn assertNear(a: f64, b: f64, tol: f64, msg: []const u8) {
    if (absF64(a - b) > tol) {
        std.debug.print("ASSERT NEAR FAILED ({s}): got {d}, expected {d}\n", .{ msg, a, b });
        std.process.exit(1);
    }
}

fn main() !void {
    const alloc = std.heap.page_allocator;

    // 1. Quadratic: (x - 2)(x - 5) = x^2 - 7x + 10
    const q1 = Quadratic.new(10.0, -7.0, 1.0);
    const q1_roots = q1.roots();
    assertTrue(q1_roots.len() == 2, "quadratic 2 roots");
    assertNear(q1_roots.get(0), 2.0, 1e-12, "q1 root 0");
    assertNear(q1_roots.get(1), 5.0, 1e-12, "q1 root 1");
    assertNear(q1.eval(2.0), 0.0, 1e-12, "q1.eval(2)");
    assertNear(q1.evalOpt(5.0), 0.0, 1e-12, "q1.evalOpt(5)");

    // Quadratic double root: (x - 3)^2 = x^2 - 6x + 9
    const q2 = Quadratic.new(9.0, -6.0, 1.0);
    const q2_roots = q2.roots();
    assertTrue(q2_roots.len() == 1, "quadratic double root counted once");
    assertNear(q2_roots.get(0), 3.0, 1e-12, "q2 double root");

    // Quadratic no real roots: x^2 + 1
    const q3 = Quadratic.new(1.0, 0.0, 1.0);
    assertTrue(q3.roots().len() == 0, "quadratic no real roots");

    // Quadratic huge coefficients overflow rescaling: 1e200 * (x - 1)(x - 4)
    const q_big = Quadratic.new(4.0e200, -5.0e200, 1.0e200);
    const q_big_roots = q_big.roots();
    assertTrue(q_big_roots.len() == 2, "rescaled quadratic 2 roots");
    assertNear(q_big_roots.get(0), 1.0, 1e-12, "q_big root 0");
    assertNear(q_big_roots.get(1), 4.0, 1e-12, "q_big root 1");

    // 2. Cubic: (x - 1)(x - 2)(x - 3) = x^3 - 6x^2 + 11x - 6
    const c1 = Cubic.new(-6.0, 11.0, -6.0, 1.0);
    const c1_roots = c1.rootsBetween(0.0, 5.0, 1e-9);
    assertTrue(c1_roots.len() == 3, "cubic 3 roots");
    assertNear(c1_roots.get(0), 1.0, 1e-8, "c1 root 0");
    assertNear(c1_roots.get(1), 2.0, 1e-8, "c1 root 1");
    assertNear(c1_roots.get(2), 3.0, 1e-8, "c1 root 2");

    // Upstream regression: x^3 on [-1, 1]
    const x_cubed = Cubic.new(0.0, 0.0, 0.0, 1.0);
    const xc_roots = x_cubed.rootsBetween(-1.0, 1.0, 1e-6);
    assertTrue(xc_roots.len() == 1, "x^3 has 1 root");
    assertNear(xc_roots.get(0), 0.0, 1e-6, "x^3 root at 0");

    // 3. Quartic: (x - 1)(x - 2)(x - 3)(x - 4) = x^4 - 10x^3 + 35x^2 - 50x + 24
    const p4 = Quartic.new(24.0, -50.0, 35.0, -10.0, 1.0);
    const p4_roots = p4.rootsBetween(0.0, 5.0, 1e-9);
    assertTrue(p4_roots.len() == 4, "quartic 4 roots");
    assertNear(p4_roots.get(0), 1.0, 1e-8, "p4 root 0");
    assertNear(p4_roots.get(1), 2.0, 1e-8, "p4 root 1");
    assertNear(p4_roots.get(2), 3.0, 1e-8, "p4 root 2");
    assertNear(p4_roots.get(3), 4.0, 1e-8, "p4 root 3");

    // 4. Quintic: (x + 2)(x + 1)(x)(x - 1)(x - 2) = x^5 - 5x^3 + 4x
    const p5 = Quintic.new(0.0, 4.0, 0.0, -5.0, 0.0, 1.0);
    const p5_roots = p5.rootsBetween(-3.0, 3.0, 1e-9);
    assertTrue(p5_roots.len() == 5, "quintic 5 roots");
    assertNear(p5_roots.get(0), -2.0, 1e-8, "p5 root -2");
    assertNear(p5_roots.get(1), -1.0, 1e-8, "p5 root -1");
    assertNear(p5_roots.get(2), 0.0, 1e-8, "p5 root 0");
    assertNear(p5_roots.get(3), 1.0, 1e-8, "p5 root 1");
    assertNear(p5_roots.get(4), 2.0, 1e-8, "p5 root 2");

    // 5. PolyDyn: (x - 1)(x - 2)(x - 3)(x - 4)(x - 5) via multiplication
    const a1: [2]f64 = [-1.0, 1.0];
    const a2: [2]f64 = [-2.0, 1.0];
    const a3: [2]f64 = [-3.0, 1.0];
    const a4: [2]f64 = [-4.0, 1.0];
    const a5: [2]f64 = [-5.0, 1.0];
    let f1 = try PolyDyn.new(alloc, &a1);
    defer f1.deinit();
    let f2 = try PolyDyn.new(alloc, &a2);
    defer f2.deinit();
    let f3 = try PolyDyn.new(alloc, &a3);
    defer f3.deinit();
    let f4 = try PolyDyn.new(alloc, &a4);
    defer f4.deinit();
    let f5 = try PolyDyn.new(alloc, &a5);
    defer f5.deinit();

    let p12 = try f1.mul(f2);
    defer p12.deinit();
    let p123 = try p12.mul(f3);
    defer p123.deinit();
    let p1234 = try p123.mul(f4);
    defer p1234.deinit();
    let p12345 = try p1234.mul(f5);
    defer p12345.deinit();

    assertTrue(p12345.degree() == 5, "PolyDyn degree 5");
    const dyn_roots = try p12345.rootsBetween(0.0, 6.0, 1e-8);
    assertTrue(dyn_roots.len == 5, "PolyDyn 5 roots");
    assertNear(dyn_roots[0], 1.0, 1e-7, "dyn root 1");
    assertNear(dyn_roots[1], 2.0, 1e-7, "dyn root 2");
    assertNear(dyn_roots[2], 3.0, 1e-7, "dyn root 3");
    assertNear(dyn_roots[3], 4.0, 1e-7, "dyn root 4");
    assertNear(dyn_roots[4], 5.0, 1e-7, "dyn root 5");

    // Linear sanity
    const lin = Linear.new(-6.0, 2.0);
    assertNear(lin.eval(3.0), 0.0, 1e-12, "Linear eval");

    std.debug.print("PASS testPkgPolycool (all assertions passed)\n", .{});
}
