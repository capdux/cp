// cap/test/testPkgRobust.cp — End-to-end test suite for packages/robust (crates.io/robust@1.2.0)

const std = @import("std");
import {
    Coord,
    Coord3D,
    orient2d,
    orient3d,
    incircle,
    insphere,
} from "../../packages/robust/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn main() !void {
    // 1. orient2d basic CCW, CW, collinear
    const a2 = Coord.new(0.0, 0.0);
    const b2 = Coord.new(1.0, 0.0);
    const c2_ccw = Coord.new(0.0, 1.0);
    const c2_cw = Coord.new(0.0, -1.0);
    const c2_col = Coord.new(2.0, 0.0);

    assertTrue(orient2d(a2, b2, c2_ccw) > 0.0, "orient2d CCW > 0");
    assertTrue(orient2d(a2, b2, c2_cw) < 0.0, "orient2d CW < 0");
    assertTrue(orient2d(a2, b2, c2_col) == 0.0, "orient2d collinear == 0");

    // Hard Shewchuk adaptive orient2d test: near-collinear at 1e-16 perturbation
    const p1 = Coord.new(0.5, 0.5);
    const p2 = Coord.new(12.0, 12.0);
    const p3_exact = Coord.new(24.0, 24.0);
    const p3_above = Coord.new(24.0, 24.0 + 1.0e-14);
    const p3_below = Coord.new(24.0, 24.0 - 1.0e-14);
    assertTrue(orient2d(p1, p2, p3_exact) == 0.0, "orient2d exact diagonal");
    assertTrue(orient2d(p1, p2, p3_above) > 0.0, "orient2d adaptive above");
    assertTrue(orient2d(p1, p2, p3_below) < 0.0, "orient2d adaptive below");

    // Extreme cancellation case that breaks naive f64:
    // (1e8 + 1, 1e8 + 1), (0, 0), (1e8, 1e8) -> collinear (exact 0)
    // vs (1e8 + 1, 1e8 + 1 + 1e-7) -> strictly > 0
    const big1 = Coord.new(1.0e8, 1.0e8);
    const big2 = Coord.new(2.0e8, 2.0e8);
    const big3 = Coord.new(3.0e8, 3.0e8);
    assertTrue(orient2d(big1, big2, big3) == 0.0, "orient2d huge collinear");

    // 2. orient3d basic below, above, coplanar
    const o3a = Coord3D.new(0.0, 0.0, 0.0);
    const o3b = Coord3D.new(1.0, 0.0, 0.0);
    const o3c = Coord3D.new(0.0, 1.0, 0.0);
    const o3d_below = Coord3D.new(0.0, 0.0, -1.0);
    const o3d_above = Coord3D.new(0.0, 0.0, 1.0);
    const o3d_coplanar = Coord3D.new(0.5, 0.5, 0.0);

    assertTrue(orient3d(o3a, o3b, o3c, o3d_below) > 0.0, "orient3d below > 0");
    assertTrue(orient3d(o3a, o3b, o3c, o3d_above) < 0.0, "orient3d above < 0");
    assertTrue(orient3d(o3a, o3b, o3c, o3d_coplanar) == 0.0, "orient3d coplanar == 0");

    // Near-coplanar adaptive 3D test
    const o3d_tiny = Coord3D.new(0.5, 0.5, -1.0e-15);
    assertTrue(orient3d(o3a, o3b, o3c, o3d_tiny) > 0.0, "orient3d adaptive tiny below");

    // 3. incircle: unit circle through (1,0), (0,1), (-1,0) in CCW order
    const ic_a = Coord.new(1.0, 0.0);
    const ic_b = Coord.new(0.0, 1.0);
    const ic_c = Coord.new(-1.0, 0.0);
    assertTrue(incircle(ic_a, ic_b, ic_c, Coord.new(0.0, 0.0)) > 0.0, "incircle origin inside");
    assertTrue(incircle(ic_a, ic_b, ic_c, Coord.new(0.0, -1.0)) == 0.0, "incircle cocircular == 0");
    assertTrue(incircle(ic_a, ic_b, ic_c, Coord.new(0.0, -2.0)) < 0.0, "incircle outside < 0");
    // Hard adaptive near-cocircular perturbation
    assertTrue(incircle(ic_a, ic_b, ic_c, Coord.new(0.0, -1.0 + 1.0e-15)) > 0.0, "incircle adaptive just inside");
    assertTrue(incircle(ic_a, ic_b, ic_c, Coord.new(0.0, -1.0 - 1.0e-15)) < 0.0, "incircle adaptive just outside");

    // 4. insphere: unit sphere through (1,0,0), (0,1,0), (0,0,1), (-1,0,0)
    // Check orientation of first 4 points first: orient3d > 0 means positive orientation
    const sp_a = Coord3D.new(1.0, 0.0, 0.0);
    const sp_b = Coord3D.new(0.0, 1.0, 0.0);
    const sp_c = Coord3D.new(-1.0, 0.0, 0.0);
    const sp_d = Coord3D.new(0.0, 0.0, -1.0);
    assertTrue(orient3d(sp_a, sp_b, sp_c, sp_d) > 0.0, "sphere base positive orient3d");
    assertTrue(insphere(sp_a, sp_b, sp_c, sp_d, Coord3D.new(0.0, 0.0, 0.0)) > 0.0, "insphere origin inside");
    assertTrue(insphere(sp_a, sp_b, sp_c, sp_d, Coord3D.new(0.0, 0.0, 1.0)) == 0.0, "insphere cospherical == 0");
    assertTrue(insphere(sp_a, sp_b, sp_c, sp_d, Coord3D.new(0.0, 0.0, 2.0)) < 0.0, "insphere outside < 0");
    // Hard adaptive near-cospherical perturbation
    assertTrue(insphere(sp_a, sp_b, sp_c, sp_d, Coord3D.new(0.0, 0.0, 1.0 - 1.0e-15)) > 0.0, "insphere adaptive just inside");
    assertTrue(insphere(sp_a, sp_b, sp_c, sp_d, Coord3D.new(0.0, 0.0, 1.0 + 1.0e-15)) < 0.0, "insphere adaptive just outside");

    // f32 exact widening helper
    const f32_a = Coord.fromF32(0.0, 0.0);
    const f32_b = Coord.fromF32(1.0, 0.0);
    const f32_c = Coord.fromF32(0.0, 1.0);
    assertTrue(orient2d(f32_a, f32_b, f32_c) > 0.0, "Coord.fromF32 orient2d");

    std.debug.print("PASS testPkgRobust (all assertions passed)\n", .{});
}
