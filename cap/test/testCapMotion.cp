// Comprehensive standalone verification test for `@cap/motion` (Blood pkg/motion 1:1 port).
// Run via: cap run cap/test/testCapMotion.cp
// Verified with `cpc brief --strict-raii` (0 violations) and `std.heap.DebugAllocator` (0 leaks).

const std = @import("std");
import {
    Ease, EaseEval, EASE_SLOPE_MAX, BACK_OVERSHOOT, clamp01,
    bezierSolve, bezierEndSlope, bezierEval, easeEval, easeAt,
    curveWindow, snapWindow, whipWindow,
    Spring, Token, TAU, omega, zeta, flat, Value, rest, retarget, moving, advance,
    Pose, Form, Segment, MAX_SETTLE, segment, pose, sample, retargetAt,
    settleWithin, settleAfter, settling,
    INSTANT, SNAP, SETTLE, REFLOW, GLIDE, MORPH, POP, DRIFT, SWIFT, LEAD, TRAIL, CAMERA,
    tokenByName,
    Odometer, OdometerWheel, OdometerFaces, OdometerBrake,
    FlowError, Knot, Mark, Reach, Pulse,
} from "../../packages/@cap/motion/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn nearF32(a: f32, b: f32, tol: f32): bool {
    return @abs(a - b) <= tol;
}

fn nearF64(a: f64, b: f64, tol: f64): bool {
    return @abs(a - b) <= tol;
}

// ── 1. Easing Curves, Derivatives, Bezier Solver & Eased Windows ───────────────────────────────

fn testAllEasingCurves()! {
    const curves: [23]Ease = [
        .Linear,
        .Smoothstep,
        .CubicIn,
        .CubicOut,
        .CubicInOut,
        .ExpoOut,
        .QuadOut,
        .QuadInOut,
        .QuartOut,
        .QuartInOut,
        .QuintOut,
        .QuintInOut,
        .ExpoIn,
        .ExpoInOut,
        .CircOut,
        .CircInOut,
        .BackOut,
        Ease.snap(),
        Ease.whip(),
        Ease.glide(),
        Ease.crisp(),
        Ease.exit(),
        Ease.bezier(0.25, 0.1, 0.25, 1.0),
    ];

    const nan_f32: f32 = std.math.nan(f32);
    const h: f32 = 1.0e-3;
    const sample_us: [7]f32 = [0.05, 0.2, 0.35, 0.5, 0.65, 0.8, 0.95];

    let idx: usize = 0;
    while (idx < curves.len) : (idx += 1) {
        const e = curves[idx];
        // Boundary clamping (0, 1, <0, >1, NaN)
        assertTrue(easeAt(e, 0.0) == 0.0, "ease at 0.0 must be 0.0")?;
        assertTrue(easeAt(e, -0.5) == 0.0, "ease at -0.5 must be 0.0")?;
        assertTrue(easeAt(e, nan_f32) == 0.0, "ease at NaN must be 0.0")?;
        assertTrue(easeAt(e, 1.0) == 1.0, "ease at 1.0 must be 1.0")?;
        assertTrue(easeAt(e, 1.5) == 1.0, "ease at 1.5 must be 1.0")?;

        const ev0 = easeEval(e, 0.0);
        const ev1 = easeEval(e, 1.0);
        assertTrue(std.math.isFinite(ev0.slope) && @abs(ev0.slope) <= EASE_SLOPE_MAX, "start slope bounded")?;
        assertTrue(std.math.isFinite(ev1.slope) && @abs(ev1.slope) <= EASE_SLOPE_MAX, "end slope bounded")?;

        // Central finite-difference check of closed-form slope
        let si: usize = 0;
        while (si < sample_us.len) : (si += 1) {
            const u = sample_us[si];
            // Skip u=0.5 for CircInOut where tangent is vertical
            if (idx == 15 && u == 0.5) continue;
            const ev = easeEval(e, u);
            const fd = (easeAt(e, u + h) - easeAt(e, u - h)) / (2.0 * h);
            const tol: f32 = @max(@as(f32, 0.05), @abs(ev.slope) * 0.03);
            assertTrue(nearF32(ev.slope, fd, tol), "ease slope matches finite difference")?;
        }
    }

    // BackOut overshoot peak (~5.7% past 1.0)
    let peak: f32 = 0.0;
    let step: usize = 1;
    while (step < 200) : (step += 1) {
        const v = easeAt(.BackOut, (step as f32) / 200.0);
        if (v > peak) peak = v;
    }
    assertTrue(peak > 1.05 && peak < 1.065, "BackOut peaks ~5.7% past target")?;

    // CircOut vertical tangent at u=0 reports EASE_SLOPE_MAX
    assertTrue(easeEval(.CircOut, 0.0).slope == EASE_SLOPE_MAX, "CircOut start slope == EASE_SLOPE_MAX")?;
    assertTrue(easeEval(.CircInOut, 0.5).slope == EASE_SLOPE_MAX, "CircInOut mid slope == EASE_SLOPE_MAX")?;

    // Bezier small-derivative slope regressions (ease_slope_tests.blood)
    const s_flat = bezierEval(1.0e-20, 0.0, 0.0, 1.0, 0.0).slope;
    assertTrue(@abs(s_flat) < 1.0e-4, "bezierEval flat small-derivative slope near 0")?;

    const s_out = bezierEval(1.0e-20, 0.0, 0.0, 0.58, 1.0).slope;
    assertTrue(nearF32(s_out, 1.0 / 0.58, 0.05), "bezierEval nonzero small-derivative slope preserved")?;

    const s_steep = bezierEval(1.0e-30, 0.0, 0.0, 0.0, 1.0).slope;
    assertTrue(s_steep == EASE_SLOPE_MAX, "bezierEval steep small-derivative clamps to EASE_SLOPE_MAX")?;

    // Bezier endpoint slopes with subnormal / negative zero / NaN handles
    const sub1: f32 = @as(f32, @bitCast(@as(u32, 1)));
    const sub2: f32 = @as(f32, @bitCast(@as(u32, 2)));
    const neg0: f32 = @as(f32, @bitCast(@as(u32, 0x8000_0000)));
    assertTrue(easeEval(Ease.bezier(1.0e-10, 2.0e-10, 0.5, 0.5), 0.0).slope == 2.0, "short handle slope 2.0")?;
    assertTrue(easeEval(Ease.bezier(sub1, sub2, 0.5, 0.5), 0.0).slope == 2.0, "subnormal handle slope 2.0")?;
    assertTrue(easeEval(Ease.bezier(0.0, 1.0e-10, 0.5, 0.5), 0.0).slope == EASE_SLOPE_MAX, "vertical +handle")?;
    assertTrue(easeEval(Ease.bezier(0.0, -1.0e-10, 0.5, 0.5), 0.0).slope == -EASE_SLOPE_MAX, "vertical -handle")?;
    assertTrue(easeEval(Ease.bezier(0.0, 0.0, 1.0e-10, 3.0e-10), 0.0).slope == 3.0, "fallback handle slope 3.0")?;
    assertTrue(easeEval(Ease.bezier(neg0, neg0, 0.5, 0.25), 0.0).slope == 0.5, "neg0 fallback slope 0.5")?;
    assertTrue(easeEval(Ease.bezier(0.0, 0.0, 0.0, 0.0), 0.0).slope == 1.0, "degenerate zero handles -> 1.0")?;
    assertTrue(easeEval(Ease.bezier(0.0, nan_f32, 0.5, 0.25), 0.0).slope == 0.5, "NaN handle fallback -> 0.5")?;

    const near_end = Ease.bezier(0.5, 0.5, @as(f32, @bitCast(@as(u32, 0x3f7f_ffff))), @as(f32, @bitCast(@as(u32, 0x3f7f_fffe))));
    assertTrue(easeEval(near_end, 1.0).slope == 2.0, "near-1 endpoint slope 2.0")?;
    assertTrue(bezierEndSlope(1.0e-300, 1.0, 0.5, 0.5) == EASE_SLOPE_MAX, "f64 tiny dx -> EASE_SLOPE_MAX")?;
    assertTrue(bezierEndSlope(1.0e-300, 1.0e-300, 0.5, 0.5) == 1.0, "f64 equal tiny -> 1.0")?;
    assertTrue(bezierEndSlope(@as(f64, @bitCast(@as(u64, 1))), @as(f64, @bitCast(@as(u64, 2))), 0.5, 0.5) == 2.0, "f64 subnormal slope 2.0")?;

    // Bezier solve subnormal / near-one / extreme small root precision
    const prev1: f32 = @as(f32, @bitCast(@as(u32, 0x3f7f_ffff)));
    assertTrue(easeAt(Ease.bezier(0.0, 0.0, 1.0, 1.0), 1.0e-36) == 1.0e-36, "diag 1e-36 exact")?;
    assertTrue(easeAt(Ease.bezier(0.0, 0.0, 1.0, 1.0), sub1) == sub1, "diag subnormal exact")?;
    assertTrue(easeAt(Ease.bezier(0.0, 0.0, 1.0, 1.0), prev1) == prev1, "diag prev1 exact")?;

    const small_u: f32 = 1.0e-36;
    const small_t: f64 = @sqrt((small_u as f64) / 3.0);
    const want_slope: f32 = (small_t / (2.0 * (1.0 - small_t))) as f32;
    const got_slope: f32 = easeEval(Ease.bezier(0.0, 0.0, 1.0, 0.0), small_u).slope;
    assertTrue(@abs(got_slope - want_slope) <= want_slope * 1.0e-6, "non-diagonal 1e-36 root slope")?;

    const want_bits: u64 = @as(u64, @bitCast(@as(f64, 1.0e-100)));
    const got_bits: u64 = @as(u64, @bitCast(bezierSolve(1.0e-300, 0.0, 0.0)));
    const ulps: u64 = if (got_bits > want_bits) got_bits - want_bits else want_bits - got_bits;
    assertTrue(ulps <= 4, "bezierSolve 1e-300 within 4 ULPs")?;
    assertTrue(bezierSolve(0.0, 0.0, 1.0) == 0.0, "bezierSolve(0) == 0")?;
    assertTrue(bezierSolve(1.0, 0.0, 1.0) == 1.0, "bezierSolve(1) == 1")?;
    assertTrue(bezierSolve(std.math.nan(f64), 0.0, 1.0) == 0.0, "bezierSolve(NaN) == 0")?;

    // Eased windows & u64 overflow safety
    const max_u64: u64 = std.math.maxInt(u64);
    assertTrue(snapWindow(50, 100, 200) == 0.0, "snapWindow before start")?;
    assertTrue(snapWindow(300, 100, 200) == 1.0, "snapWindow at end")?;
    assertTrue(snapWindow(200, 100, 200) > 0.8, "snapWindow midpoint high arrival")?;
    assertTrue(nearF32(whipWindow(200, 100, 200), 0.5, 1.0e-5), "whipWindow symmetric midpoint ~0.5")?;
    assertTrue(curveWindow(max_u64, max_u64 - 10, 100, .Linear) < 1.0, "curveWindow u64 wrap-safe")?;
    assertTrue(curveWindow(101, 100, 0, .Linear) == 1.0, "curveWindow dur=0 snaps to 1")?;
    assertTrue(clamp01(-1.0) == 0.0 && clamp01(2.0) == 1.0 && clamp01(nan_f32) == 0.0, "clamp01 bounds")?;
}

// ── 2. Motion Tokens ───────────────────────────────────────────────────────────────────────────

fn testMotionTokens()! {
    assertTrue(SNAP.enter.duration == 0.25 && SNAP.enter.bounce == 0.0, "SNAP.enter matches preset")?;
    assertTrue(SNAP.exit.duration == 0.2 && SNAP.exit.bounce == 0.0, "SNAP.exit matches preset")?;
    assertTrue(MORPH.enter.duration == 0.3 && MORPH.enter.bounce == 0.16, "MORPH.enter matches preset")?;
    assertTrue(MORPH.exit.duration == 0.27 && MORPH.exit.bounce == 0.08, "MORPH.exit matches preset")?;
    assertTrue(POP.enter.duration == 0.25 && POP.enter.bounce == 0.15, "POP.enter matches preset")?;
    assertTrue(POP.exit.duration == 0.2 && POP.exit.bounce == 0.05, "POP.exit matches preset")?;
    assertTrue(CAMERA.enter.duration == 1.2 && DRIFT.enter.duration == 0.85, "CAMERA & DRIFT durations")?;
    assertTrue(INSTANT.enter.duration == 0.1 && REFLOW.enter.duration == 0.4, "INSTANT & REFLOW durations")?;
    assertTrue(GLIDE.enter.duration == 0.28 && SWIFT.enter.duration == 0.2, "GLIDE & SWIFT durations")?;
    assertTrue(LEAD.enter.duration == 0.15 && TRAIL.enter.duration == 0.22, "LEAD & TRAIL durations")?;
    assertTrue(zeta(flat(MORPH.enter)) == 1.0, "flat removes bounce -> critical zeta 1.0")?;

    const names: [12][]const u8 = [
        "instant", "snap", "settle", "reflow", "glide", "morph",
        "pop", "drift", "swift", "lead", "trail", "camera",
    ];
    let i: usize = 0;
    while (i < names.len) : (i += 1) {
        assertTrue(tokenByName(names[i]) != null, "tokenByName resolves preset")?;
    }
    assertTrue(tokenByName("unknown_preset") == null, "tokenByName returns null for unknown")?;
}

// ── 3. Closed-Form Springs (Under / Critical / Over / Taper / Retarget / Settle) ───────────────

fn afterAt(s: Spring, fps: u64, seconds: f32): Value {
    let m: Value = rest(0.0);
    retarget(*m, 100.0);
    const dt: f32 = 1.0 / (fps as f32);
    const frames: u64 = (seconds * (fps as f32) + 0.5) as u64;
    let i: u64 = 0;
    while (i < frames) : (i += 1) {
        * = advance(*m, s, dt, 0.0);
    }
    return m;
}

fn testSpringsAllRegimes()! {
    const nan_f32: f32 = std.math.nan(f32);
    const inf_f32: f32 = std.math.inf(f32);

    // Parameter clamping
    assertTrue(nearF32(omega(Spring.init(0.0, 0.0)), TAU / 0.01, 1.0e-3), "omega clamps duration <= 0.01")?;
    assertTrue(nearF32(omega(Spring.init(nan_f32, 0.0)), TAU / 0.01, 1.0e-3), "omega clamps NaN duration")?;
    assertTrue(nearF32(omega(Spring.init(1.0e9, 0.0)), TAU / 1.0e6, 1.0e-8), "omega clamps duration > 1e6")?;
    assertTrue(zeta(Spring.init(0.3, nan_f32)) == 1.0, "zeta NaN bounce -> 1.0")?;
    assertTrue(nearF32(zeta(Spring.init(0.3, 5.0)), 0.001, 1.0e-6), "zeta bounce > 0.999 clamped")?;
    assertTrue(nearF32(zeta(Spring.init(0.3, -5.0)), 1000.0, 1.0), "zeta bounce < -0.999 clamped")?;

    // 1) Critically damped token lands without overshoot in ~duration
    let crit_m = rest(0.0);
    retarget(*crit_m, 100.0);
    let overshot: bool = false;
    let frames_settled: u64 = 0;
    let fi: u64 = 0;
    while (fi < 125) : (fi += 1) {
        const still = advance(*crit_m, SETTLE.enter, 0.016, 0.5);
        if (crit_m.x > 100.0) overshot = true;
        if (!still && frames_settled == 0) frames_settled = fi + 1;
    }
    assertTrue(!overshot, "critically damped SETTLE must not overshoot")?;
    assertTrue(crit_m.x == 100.0 && crit_m.v == 0.0, "SETTLE lands exactly at 100.0")?;
    assertTrue(frames_settled >= 15 && frames_settled <= 26, "SETTLE settles in 15..26 frames")?;

    // 2) Frame-rate invariance across 30 / 60 / 120 fps on bouncy MORPH.enter
    const a30 = afterAt(MORPH.enter, 30, 0.4);
    const b60 = afterAt(MORPH.enter, 60, 0.4);
    const c120 = afterAt(MORPH.enter, 120, 0.4);
    assertTrue(nearF32(a30.x, b60.x, 0.001) && nearF32(a30.x, c120.x, 0.001), "fps invariant x")?;
    assertTrue(nearF32(a30.v, b60.v, 0.01) && nearF32(a30.v, c120.v, 0.01), "fps invariant v")?;

    // 3) Underdamped, critically damped, and overdamped (including high-zeta bounce=-0.99)
    //    closed-form velocity matches finite difference of position
    const regime_springs: [5]Spring = [
        Spring.init(0.35, 0.5),     // Underdamped
        Spring.init(0.35, 0.999),   // Extreme underdamped (exercises C2 quintic taper)
        Spring.init(0.35, 0.0),     // Critically damped
        Spring.init(0.35, -0.5),    // Overdamped
        Spring.init(0.35, -0.99),   // High-zeta overdamped (rationalized roots)
    ];
    let ri: usize = 0;
    while (ri < regime_springs.len) : (ri += 1) {
        const sp = regime_springs[ri];
        const seg = segment(sp, 0.0, 25.0, 100.0);
        // t <= 0 preserves (x0, v0)
        const p0 = pose(seg, 0.0);
        const pneg = pose(seg, -0.2);
        assertTrue(p0.x == 0.0 && p0.v == 25.0, "pose at t=0 exact")?;
        assertTrue(pneg.x == 0.0 && pneg.v == 25.0, "pose at t<0 exact")?;

        // Derivative check at interior times (including inside taper window 3.0..4.0)
        const ts: [5]f32 = [0.05, 0.25, 0.8, 3.25, 3.75];
        let ti: usize = 0;
        while (ti < ts.len) : (ti += 1) {
            const t = ts[ti];
            const dt: f32 = 1.0e-3;
            const pm = pose(seg, t - dt);
            const pp = pose(seg, t + dt);
            const pc = pose(seg, t);
            const fd = (pp.x - pm.x) / (2.0 * dt);
            const tol: f32 = @max(@as(f32, 0.25), @abs(pc.v) * 0.02);
            assertTrue(nearF32(pc.v, fd, tol), "spring closed-form velocity matches finite diff")?;
        }

        // Lands cleanly at MAX_SETTLE and +Inf
        const pend = pose(seg, MAX_SETTLE);
        const pinf = pose(seg, inf_f32);
        assertTrue(pend.x == 100.0 && pend.v == 0.0, "pose at MAX_SETTLE == (target, 0)")?;
        assertTrue(pinf.x == 100.0 && pinf.v == 0.0, "pose at +Inf == (target, 0)")?;

        // settleWithin rigorous upper-bound check
        const ep: f32 = 0.05;
        const ev: f32 = 0.5;
        const st = settleWithin(seg, ep, ev);
        assertTrue(st >= 0.0 && st <= MAX_SETTLE, "settleWithin in [0, MAX_SETTLE]")?;
        const check_offsets: [4]f32 = [0.0, 0.05, 0.2, 0.5];
        let ci: usize = 0;
        while (ci < check_offsets.len) : (ci += 1) {
            const pt = pose(seg, st + check_offsets[ci]);
            assertTrue(@abs(pt.x - 100.0) <= ep + 1.0e-3, "settled position within ep")?;
            assertTrue(@abs(pt.v) <= ev + 1.0e-2, "settled speed within ev")?;
        }
    }

    // 4) Mid-flight retargeting preserves exact (x, v) without jump
    const s_ret = Spring.init(0.32, 0.0);
    let mv = rest(0.0);
    retarget(*mv, 100.0);
    * = advance(*mv, s_ret, 0.08, 0.5);
    const mid_x = mv.x;
    retarget(*mv, 0.0);
    * = advance(*mv, s_ret, 0.016, 0.5);
    assertTrue(mid_x > 10.0 && mid_x < 90.0, "mid-flight position intermediate")?;
    assertTrue(mv.x > mid_x && mv.v > 0.0, "retarget preserves forward momentum before reversing")?;

    const seg1 = segment(MORPH.enter, 0.0, 0.0, 100.0);
    const p_mid = pose(seg1, 0.12);
    const seg2 = retargetAt(MORPH.enter, seg1, 0.12, 20.0);
    const p_join = pose(seg2, 0.0);
    assertTrue(p_join.x == p_mid.x && p_join.v == p_mid.v, "retargetAt keeps exact (x, v)")?;

    // 5) Non-finite input safety & settling helper
    const bad_seg = segment(Spring.init(nan_f32, 0.0), 10.0, 5.0, 50.0);
    assertTrue(pose(bad_seg, 0.5).x == 50.0 && pose(bad_seg, 0.5).v == 0.0, "non-finite spring -> Rest")?;
    assertTrue(settleAfter(bad_seg, 0.01) == 0.0, "Rest segment settles at 0.0")?;
    const unit_settle = settling(SETTLE.enter, 0.005);
    assertTrue(unit_settle > 0.1 && unit_settle < 1.5, "settling(SETTLE.enter, 0.005) reasonable")?;
}

// ── 4. Odometer Digit Roller ───────────────────────────────────────────────────────────────────

fn testOdometer(alloc: std.mem.Allocator)! {
    const nan_f32: f32 = std.math.nan(f32);
    const inf_f32: f32 = std.math.inf(f32);

    // Invalid bounds return null (zero leaks)
    assertTrue(Odometer.init(alloc, 0, 0, 0.5) == null, "columns=0 rejected")?;
    assertTrue(Odometer.init(alloc, 0, 21, 0.5) == null, "columns=21 rejected")?;
    assertTrue(Odometer.init(alloc, 10, 1, 0.5) == null, "value overflow 1 col rejected")?;
    assertTrue(Odometer.init(alloc, 1000, 3, 0.5) == null, "value overflow 3 col rejected")?;
    const bad_durs: [6]f32 = [0.009, 10.001, -1.0, nan_f32, inf_f32, -inf_f32];
    let bi: usize = 0;
    while (bi < bad_durs.len) : (bi += 1) {
        assertTrue(Odometer.init(alloc, 0, 2, bad_durs[bi]) == null, "bad duration rejected")?;
        assertTrue(Odometer.withSpring(alloc, 0, 2, Spring.init(bad_durs[bi], 0.0)) == null, "withSpring bad dur rejected")?;
    }

    // Boundary u64::MAX across 20 columns
    {
        let lo = Odometer.init(alloc, 9, 1, 0.01).?;
        assertTrue(lo.target() == 9 && std.mem.eql(u8, lo.label(), "9") && lo.wheels().len == 1, "lo odometer ok")?;
        let hi = Odometer.withSpring(alloc, std.math.maxInt(u64), 20, Spring.init(10.0, 0.0)).?;
        assertTrue(hi.target() == std.math.maxInt(u64), "hi target max u64")?;
        assertTrue(std.mem.eql(u8, hi.label(), "18446744073709551615") && hi.wheels().len == 20, "hi label & cols")?;
    }

    // Decimal carry 199 -> 200 and cascade delay on 999 -> 1000
    {
        let o = Odometer.init(alloc, 199, 4, 0.5).?;
        assertTrue(!o.isMoving(), "starts at rest")?;
        assertTrue(o.set(200, false), "set 200")?;
        assertTrue(o.wheels()[0].phase.to == 10.0 && o.wheels()[1].phase.to == 10.0 && o.wheels()[2].phase.to == 2.0, "carry targets")?;
        assertTrue(o.advance(1.0 / 60.0), "carry advancing")?;
        const f0 = o.wheels()[0].faces();
        assertTrue(f0.first == 9 && f0.second == 0 && f0.fraction > 0.0, "units face 9->0")?;
        assertTrue(nearF32(o.wheels()[2].faces().fraction, f0.fraction, 1.0e-5), "hundreds synced with units")?;
        assertTrue(o.wheels()[3].faces().reveal == 0.0, "thousands hidden")?;

        assertTrue(o.set(999, true) && o.set(1000, false), "999 -> 1000")?;
        assertTrue(o.advance(0.06) && o.wheels()[3].faces().reveal == 0.0, "new column delayed")?;
        assertTrue(o.advance(0.02) && o.wheels()[3].faces().reveal > 0.0, "new column reveals after delay")?;
        assertTrue(!o.advance(1.0) && o.wheels()[3].faces().first == 1, "thousands settles at 1")?;
        assertTrue(!o.set(10000, false) && std.mem.eql(u8, o.label(), "1000"), "overflow rejected keeping label")?;
    }

    // Reversal preserves (x, v) and crosses zero backwards
    {
        let o = Odometer.init(alloc, 10, 2, 0.5).?;
        assertTrue(o.set(19, false) && o.advance(0.012), "moving up toward 19")?;
        const before = o.wheels()[0].phase;
        assertTrue(before.v > 0.0, "positive velocity before reversal")?;
        assertTrue(o.set(18, false), "reverse to 18")?;
        const after = o.wheels()[0].phase;
        assertTrue(before.v == after.v && before.x == after.x && after.to == -2.0, "reversal keeps (x, v) & targets -2")?;
        assertTrue(o.advance(0.1), "mid reversal")?;
        const both = o.wheels()[0].faces();
        assertTrue((both.first == 8 || both.first == 9) && both.second == (both.first + 1) % 10, "faces valid left of zero")?;
        assertTrue(!o.advance(1.0) && o.wheels()[0].faces().first == 8, "settles at 8")?;
    }

    // 87-interval ramp burst + finish(0.26) -> settles cleanly at 4812
    {
        let o = Odometer.init(alloc, 0, 4, 0.5).?;
        let i: u64 = 0;
        while (i < 88) : (i += 1) {
            const x: f32 = (i as f32) / 87.0;
            const n: u64 = (4812.0 * x * x * (3.0 - 2.0 * x)) as u64;
            const more = o.advance(1.0 / 60.0);
            assertTrue(more == o.isMoving(), "advance return matches isMoving")?;
            assertTrue(o.set(n, false), "ramp set ok")?;
            const ws = o.wheels();
            let wi: usize = 0;
            while (wi < ws.len) : (wi += 1) {
                const f = ws[wi].faces();
                assertTrue(@abs(ws[wi].phase.to - ws[wi].phase.x) < 15.0, "no runaway lap queue")?;
                assertTrue(f.fraction >= 0.0 && f.fraction < 1.0 && f.first < 10 && f.second < 10, "valid faces")?;
                assertTrue(ws[wi].phase.v >= -0.005 && ws[wi].phase.v < 75.0, "bounded wheel velocity")?;
            }
        }
        o.finish(0.26);
        let fi: usize = 0;
        while (fi < 16) : (fi += 1) {
            * = o.advance(1.0 / 60.0);
        }
        assertTrue(std.mem.eql(u8, o.label(), "4812") && !o.advance(0.016) && !o.isMoving(), "4812 settled")?;
        const expected: [4]u64 = [2, 1, 8, 4];
        let ei: usize = 0;
        while (ei < 4) : (ei += 1) {
            const w = o.wheels()[ei];
            const f = w.faces();
            const want = OdometerFaces{ first: expected[ei], second: (expected[ei] + 1) % 10, fraction: 0.0, reveal: 1.0 };
            assertTrue(f.eql(want) && w.phase.v == 0.0, "4812 exact final face")?;
        }
    }

    // Active Hermite brake keeps isMoving true until span elapses & reduced update snaps
    {
        let b = Odometer.init(alloc, 5, 1, 0.5).?;
        b.wheelsMut()[0].brake = OdometerBrake{ start_x: 5.0, speed: 0.0, elapsed: 0.0, span: 0.2 };
        assertTrue(b.isMoving(), "brake active -> isMoving")?;
        assertTrue(b.advance(0.1) && b.isMoving(), "mid brake -> isMoving")?;
        assertTrue(!b.advance(0.1) && !b.isMoving(), "brake finished -> settled")?;
        assertTrue(!b.update(7, 1.0 / 60.0, true) && std.mem.eql(u8, b.label(), "7"), "reduced update snaps")?;
    }

    // Odometer.withSpring matches exact spring without legacy scaling (including bouncy + NaN bounce)
    {
        const bouncy = Spring.init(0.30, 0.5);
        let bo = Odometer.withSpring(alloc, 0, 2, bouncy).?;
        let bref = rest(0.0);
        retarget(*bref, 1.0);
        * = bo.set(1, false);
        assertTrue(bo.advance(1.0 / 60.0), "withSpring bouncy advancing")?;
        * = advance(*bref, bouncy, 1.0 / 60.0, 0.0005);
        assertTrue(bo.wheels()[0].phase.x == bref.x && bo.wheels()[0].phase.v == bref.v, "withSpring exact match")?;

        let nan_o = Odometer.withSpring(alloc, 0, 4, Spring.init(0.30, nan_f32)).?;
        * = nan_o.update(1234, 1.0 / 30.0, false);
        assertTrue(std.math.isFinite(nan_o.wheels()[0].phase.x), "NaN bounce stays finite")?;
    }
}

// ── 5. Flow Reaches & Pulses ───────────────────────────────────────────────────────────────────

fn testFlowReachesAndPulses(alloc: std.mem.Allocator)! {
    // 1) Straight single-guide reach + drag multiplier + fork on shared clock
    const origin = Knot{ x: 0.0, y: 0.0, radius: 4.0, drag: 1.0 }.start();
    const g1: [1]Knot = [Knot{ x: 10.0, y: 0.0, radius: 4.0, drag: 1.0 }];
    {
        let r1 = origin.through(alloc, g1[0..])?;
        assertTrue(r1.count() == 2, "single guide has 2 marks")?;
        assertTrue(nearF32(r1.last().distance, 10.0, 1.0e-5), "unit drag distance == 10")?;

        // Fork narrower branch at midpoint without resetting distance
        const mid = r1.fraction(0.5);
        assertTrue(nearF32(mid.distance, 5.0, 1.0e-5) && nearF32(mid.site.x, 5.0, 1.0e-5), "midpoint exact")?;
        const forked = mid.fork(2.0);
        assertTrue(forked.distance == mid.distance && forked.site.radius == 2.0, "fork preserves distance & narrows radius")?;

        // Multi-guide cubic reach with drag=2.0
        const g2: [2]Knot = [
            Knot{ x: 10.0, y: 5.0, radius: 2.0, drag: 2.0 },
            Knot{ x: 20.0, y: 5.0, radius: 1.0, drag: 2.0 },
        ];
        let r2 = forked.through(alloc, g2[0..])?;
        assertTrue(r2.count() == 1 + 2 * 8, "2 guides -> 17 marks")?;
        assertTrue(r2.first().distance == forked.distance, "branch starts at fork distance")?;
        assertTrue(r2.last().distance > forked.distance + 20.0, "drag=2 increases measured distance")?;

        // Clamping outside branch
        assertTrue(r2.at(-100.0).distance == r2.first().distance, "at(<first) clamps to first")?;
        assertTrue(r2.at(1.0e6).distance == r2.last().distance, "at(>last) clamps to last")?;
        assertTrue(r2.fraction(-0.5).distance == r2.first().distance, "fraction(<0) clamps to first")?;
        assertTrue(r2.fraction(1.5).distance == r2.last().distance, "fraction(>1) clamps to last")?;

        // Pulse forward, upstream (negative speed), and exact inversion
        const p = Pulse.between(r2.first(), 1.0, r2.last(), 3.0)?;
        assertTrue(p.speed() > 0.0, "forward pulse positive speed")?;
        assertTrue(nearF32(p.at(1.0), r2.first().distance, 1.0e-4), "pulse at depart_s == first")?;
        assertTrue(nearF32(p.at(3.0), r2.last().distance, 1.0e-4), "pulse at arrive_s == last")?;
        assertTrue(nearF64(p.when(r2.last()), 3.0, 1.0e-5), "pulse.when(last) == arrive_s")?;

        const d_mid = p.at(2.0);
        const m_mid = r2.at(d_mid);
        assertTrue(nearF64(p.when(m_mid), 2.0, 1.0e-5), "pulse when(at(t)) inverts t")?;

        // Upstream negative speed pulse
        const up = Pulse.cross(r2.last(), 5.0, -10.0)?;
        assertTrue(up.speed() == -10.0 && up.at(6.0) < r2.last().distance, "upstream pulse moves backward")?;
    }

    // 2) Exact-endpoint interpolation regression (flow_interp_tests.blood)
    {
        const ma = Mark{ site: Knot{ x: 0.0, y: 0.0, radius: 1.0, drag: 1.0 }, distance: -1.0 };
        const mb = Mark{ site: Knot{ x: 2.0, y: 0.0, radius: 1.0e-20, drag: 1.0e-10 }, distance: 1.0e-10 };
        const marks1: [2]Mark = [ma, mb];
        let r = Reach.fromMarks(alloc, marks1[0..])?;
        const mid = r.at(0.0);
        assertTrue(mid.site.radius >= 1.0e-20 && mid.site.drag >= 1.0e-10, "endpoint interp preserves positive radius/drag")?;

        const mc = Mark{ site: Knot{ x: 2.0, y: 0.0, radius: 0.5, drag: 0.5 }, distance: 1.0e-17 };
        const marks2: [2]Mark = [ma, mc];
        let r2 = Reach.fromMarks(alloc, marks2[0..])?;
        assertTrue(r2.fraction(1.0).distance == 1.0e-17, "fraction(1.0) exact last")?;
        assertTrue(r2.fraction(0.0).distance == -1.0, "fraction(0.0) exact first")?;
    }

    // 3) Invalid inputs cleanly return FlowError.Timeline
    const empty_guides: [0]Knot = [];
    let rejected_empty: bool = false;
    * = origin.through(alloc, empty_guides[0..]) catch er => {
        if (er == FlowError.Timeline) rejected_empty = true;
    };
    assertTrue(rejected_empty, "empty guides -> Timeline")?;
}

fn testFlowRejections(alloc: std.mem.Allocator)! {
    const origin = Knot{ x: 0.0, y: 0.0, radius: 1.0, drag: 1.0 }.start();
    const dup: [1]Knot = [Knot{ x: 0.0, y: 0.0, radius: 1.0, drag: 1.0 }];
    let rejected_dup: bool = false;
    * = origin.through(alloc, dup[0..]) catch { rejected_dup = true; };
    assertTrue(rejected_dup, "duplicate zero-span guide rejected")?;

    let rejected_zero_speed: bool = false;
    * = Pulse.cross(origin, 0.0, 0.0) catch { rejected_zero_speed = true; };
    assertTrue(rejected_zero_speed, "zero pulse speed rejected")?;

    let rejected_bad_elapsed: bool = false;
    const end_m = Mark{ site: Knot{ x: 5.0, y: 0.0, radius: 1.0, drag: 1.0 }, distance: 5.0 };
    * = Pulse.between(origin, 2.0, end_m, 2.0) catch { rejected_bad_elapsed = true; };
    assertTrue(rejected_bad_elapsed, "non-positive elapsed rejected")?;
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();

    testAllEasingCurves()?;
    testMotionTokens()?;
    testSpringsAllRegimes()?;
    testOdometer(alloc)?;
    testFlowReachesAndPulses(alloc)?;
    testFlowRejections(alloc)?;

    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok, "DebugAllocator detected 0 memory leaks")?;

    std.debug.print("ALL @cap/motion TESTS PASSED (easing, springs, tokens, odometer, flow, 0 leaks)\n", .{});
}
