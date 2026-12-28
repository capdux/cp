// Standalone verification test for Blood Top 7 Assets #7b (cap:bench stats) & #5b (cap:security capsAudit)
// Run via: cap run cap/test/testBenchStatsAndCaps.cp

const std = @import("std");
import {
    lgamma,
    betai,
    welchTwoSidedPValue,
    welchTest,
    SampleStats,
    BootstrapCi,
    ScheduleOrder,
    buildSchedule,
    StatVerdict,
    judgeBenchmark,
    DEFAULT_BOOTSTRAP_SEED,
} from "cap:bench";
import {
    CapKind,
    CapsManifestPolicy,
    parseManifestCaps,
    auditSourceCaps,
} from "cap:security";

fn assertTrue(cond: bool, msg: []const u8)! {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        return err.TestAssertionFailed;
    }
}

fn absDiff(a: f64, b: f64): f64 {
    const d = a - b;
    return if (d < 0.0) -d else d;
}

pub fn main()! {
    const alloc = std.heap.page_allocator;

    // 1. Exact Welch Student-t p-value accuracy
    const p_zero = welchTwoSidedPValue(0.0, 19.0);
    assertTrue(absDiff(p_zero, 1.0) < 1e-12, "t=0 must yield p=1.0")?;

    const p_crit19 = welchTwoSidedPValue(2.093, 19.0);
    assertTrue(absDiff(p_crit19, 0.05) < 0.0005, "t=2.093 df=19 must yield p ~= 0.05")?;

    const p_neg = welchTwoSidedPValue(-2.093, 19.0);
    assertTrue(absDiff(p_neg, p_crit19) < 1e-12, "two-sided p-value must be symmetric")?;

    const p_extreme = welchTwoSidedPValue(10.0, 20.0);
    assertTrue(p_extreme < 0.0001 && p_extreme > 0.0, "t=10 df=20 must yield 0 < p < 0.0001")?;

    const lg1 = lgamma(1.0);
    assertTrue(absDiff(lg1, 0.0) < 1e-12, "lgamma(1.0) must be 0.0")?;
    const b_half = betai(1.0, 1.0, 0.5);
    assertTrue(absDiff(b_half, 0.5) < 1e-12, "betai(1, 1, 0.5) must be 0.5")?;

    // 2. ABBA schedule order ([0, 1, 1, 0, 0, 1, 1, 0]) + Balanced/Sequential/Random
    const abba = buildSchedule(alloc, ScheduleOrder.Abba, 2, 4, 42)?;
    assertTrue(abba.len == 8, "ABBA 2x4 must have 8 slots")?;
    const expected_abba: [8]usize = [0, 1, 1, 0, 0, 1, 1, 0];
    let i: usize = 0;
    while (i < 8) : (i += 1) {
        assertTrue(abba.buf[i] == expected_abba[i], "ABBA slot mismatch")?;
    }

    const balanced = buildSchedule(alloc, ScheduleOrder.Balanced, 3, 2, 42)?;
    assertTrue(balanced.len == 6, "Balanced 3x2 must have 6 slots")?;

    const seq = buildSchedule(alloc, ScheduleOrder.Sequential, 2, 3, 42)?;
    assertTrue(seq.len == 6 && seq.buf[0] == 0 && seq.buf[2] == 0 && seq.buf[3] == 1, "Sequential schedule mismatch")?;

    const rand_a = buildSchedule(alloc, ScheduleOrder.Random, 4, 3, 999)?;
    const rand_b = buildSchedule(alloc, ScheduleOrder.Random, 4, 3, 999)?;
    assertTrue(rand_a.len == 12 && rand_b.len == 12, "Random 4x3 must have 12 slots")?;
    i = 0;
    while (i < 12) : (i += 1) {
        assertTrue(rand_a.buf[i] == rand_b.buf[i], "Random schedule must be deterministic for same seed")?;
    }

    // 3. SampleStats: median, MAD, IQR, CV, outlier_count, is_noisy
    const clean_data: [8]f64 = [100.0, 100.5, 99.5, 100.2, 99.8, 100.1, 99.9, 100.0];
    const clean_stats = SampleStats.compute(alloc, clean_data[0..])?;
    assertTrue(clean_stats.n == 8, "clean n == 8")?;
    assertTrue(absDiff(clean_stats.median, 100.0) < 0.01, "clean median ~= 100")?;
    assertTrue(clean_stats.mad < 0.5, "clean MAD < 0.5")?;
    assertTrue(clean_stats.iqr < 1.0, "clean IQR < 1.0")?;
    assertTrue(clean_stats.cv_pct < 1.0, "clean CV < 1%")?;
    assertTrue(clean_stats.outlier_count == 0, "clean outlier_count == 0")?;
    assertTrue(!clean_stats.is_noisy, "clean sample must not be noisy")?;

    const outlier_data: [8]f64 = [10.0, 10.1, 9.9, 10.0, 10.2, 9.8, 10.0, 50.0];
    const outlier_stats = SampleStats.compute(alloc, outlier_data[0..])?;
    assertTrue(outlier_stats.outlier_count == 1, "extreme outlier (> Q3 + 3*IQR) must be detected")?;
    assertTrue(outlier_stats.is_noisy, "sample with extreme outlier must be NOISY")?;

    // 4. Bootstrap 95% CI (paired & independent determinism)
    const fast_cand: [8]f64 = [50.0, 50.2, 49.8, 50.1, 49.9, 50.0, 50.1, 49.9];
    const ci_paired = BootstrapCi.paired(alloc, clean_data[0..], fast_cand[0..], 2000, DEFAULT_BOOTSTRAP_SEED)?;
    assertTrue(ci_paired.median_ratio > 1.95 && ci_paired.median_ratio < 2.05, "paired speedup ~= 2.0x")?;
    assertTrue(ci_paired.lo <= ci_paired.median_ratio && ci_paired.median_ratio <= ci_paired.hi, "paired CI must bracket median")?;

    // 5. judgeBenchmark:
    // 5a. Real slowdown -> StatVerdict.Slower + should_fail_regression == true
    const slow_cand: [8]f64 = [130.0, 130.5, 129.5, 130.2, 129.8, 130.1, 129.9, 130.0];
    const slow_rep = judgeBenchmark(alloc, clean_data[0..], slow_cand[0..], 5.0, DEFAULT_BOOTSTRAP_SEED)?;
    assertTrue(slow_rep.verdict == StatVerdict.Slower, "real 30% slowdown must be Slower")?;
    assertTrue(slow_rep.should_fail_regression, "real 30% slowdown > 5% gate must fail regression")?;
    assertTrue(slow_rep.welch.p_value < 0.0001, "real slowdown p-value must be < 0.0001")?;

    // 5b. Noisy host -> StatVerdict.InconclusiveNoisy + should_fail_regression == false
    const noisy_base: [8]f64 = [70.0, 140.0, 85.0, 130.0, 95.0, 125.0, 80.0, 150.0];
    const noisy_cand: [8]f64 = [75.0, 145.0, 80.0, 135.0, 90.0, 130.0, 85.0, 155.0];
    const noisy_rep = judgeBenchmark(alloc, noisy_base[0..], noisy_cand[0..], 5.0, DEFAULT_BOOTSTRAP_SEED)?;
    assertTrue(noisy_rep.verdict == StatVerdict.InconclusiveNoisy, "noisy host must be InconclusiveNoisy")?;
    assertTrue(!noisy_rep.should_fail_regression, "noisy host must never fail regression")?;

    // 5c. Skewed mean-vs-median disagreement -> StatVerdict.MixedInconclusive + should_fail_regression == false
    // base: mean=100, median=100; cand: 12x 90 + 8x 160 -> median=90 (-10% faster), mean=118 (+18% slower, p < 0.05)
    const skew_base: [20]f64 = [
        100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0,
        100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0, 100.0,
    ];
    const skew_cand: [20]f64 = [
        90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0, 90.0,
        90.0, 90.0, 160.0, 160.0, 160.0, 160.0, 160.0, 160.0, 160.0, 160.0,
    ];
    const skew_w = welchTest(skew_base[0..], skew_cand[0..]);
    assertTrue(skew_w.significant && skew_w.t_stat < 0.0, "skewed series must have significant Welch t < 0")?;
    const mixed_rep = judgeBenchmark(alloc, skew_base[0..], skew_cand[0..], 0.0, DEFAULT_BOOTSTRAP_SEED)?;
    assertTrue(mixed_rep.verdict == StatVerdict.MixedInconclusive, "mean-vs-median disagreement must be MixedInconclusive")?;
    assertTrue(!mixed_rep.should_fail_regression, "MixedInconclusive must NEVER trigger regression")?;

    // 6. cap:security capsAudit: manifest parsing + source capability scanning
    const strict_policy = parseManifestCaps("{\"name\": \"pure-pkg\", \"caps\": [\"clock\"]}");
    assertTrue(!strict_policy.unrestricted, "explicit caps must not be unrestricted")?;
    assertTrue(strict_policy.allows(CapKind.Clock), "clock must be allowed")?;
    assertTrue(!strict_policy.allows(CapKind.Fs), "fs must be denied")?;
    assertTrue(!strict_policy.allows(CapKind.Ffi), "ffi must be denied")?;
    assertTrue(!strict_policy.allows(CapKind.Unsafe), "unsafe must be denied")?;

    const bad_src =
        "import { readFile } from \"cap:fs\";\n" ++
        "extern fn c_helper(): i32;\n" ++
        "const c = @cImport({});\n" ++
        "fn danger() {\n" ++
        "    unsafe { const x: i32 = 1; * = x; }\n" ++
        "}\n";
    const bad_report = auditSourceCaps(alloc, bad_src, strict_policy)?;
    assertTrue(!bad_report.passed, "bad_src must fail capability audit")?;
    assertTrue(bad_report.hasKind(CapKind.Fs), "must detect denied cap:fs")?;
    assertTrue(bad_report.hasKind(CapKind.Ffi), "must detect denied extern/@cImport")?;
    assertTrue(bad_report.hasKind(CapKind.Unsafe), "must detect denied unsafe")?;
    assertTrue(bad_report.findingCount() >= 4, "must report all 4 violations")?;

    // Allowed source (including commented-out cap:fs and string literal mentioning unsafe)
    const allowed_policy = parseManifestCaps("{\"name\": \"net-clock\", \"caps\": [\"net\", \"clock\"]}");
    const ok_src =
        "// import { readFile } from \"cap:fs\";\n" ++
        "import { now } from \"cap:time\";\n" ++
        "import { fetch } from \"cap:http\";\n" ++
        "pub fn greet(): []const u8 {\n" ++
        "    return \"never use unsafe { } or zig { } here\";\n" ++
        "}\n";
    const ok_report = auditSourceCaps(alloc, ok_src, allowed_policy)?;
    assertTrue(ok_report.passed && ok_report.findingCount() == 0, "allowed source must pass capability audit")?;

    // Unrestricted manifest (caps omitted)
    const open_policy = parseManifestCaps("{\"name\": \"host-tool\"}");
    assertTrue(open_policy.unrestricted && open_policy.allows(CapKind.Fs), "omitted caps must be unrestricted")?;
    const open_report = auditSourceCaps(alloc, bad_src, open_policy)?;
    assertTrue(open_report.passed, "unrestricted policy must pass")?;

    std.debug.print("PASS: testBenchStatsAndCaps (Student-t p-value, ABBA, SampleStats, Bootstrap95, Judge, CapsAudit)\n", .{});
}
