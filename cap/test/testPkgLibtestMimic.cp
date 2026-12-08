// cap/test/testPkgLibtestMimic.cp — Tests for libtest-mimic package

const std = @import("std");
import {
    ColorSetting,
    FormatSetting,
    ParseArgsErrorKind,
    Arguments,
    TestInfo,
    Measurement,
    Failed,
    Conclusion,
    Trial,
    TestRunResult,
    IgnorableRunResult,
    BenchRunResult,
    fmtWithThousandSep,
    utf8CharCount,
    runToBuffer,
} from "libtest-mimic";

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

fn passingTest(): TestRunResult {
    return TestRunResult.pass();
}

fn failingTest(): TestRunResult {
    return TestRunResult.fail("boom: expected 1 == 2");
}

fn ignorableRunner(raw_ctx: *anyopaque): IgnorableRunResult {
    const flag: *const bool = unsafe { @ptrCast(@alignCast(raw_ctx)) };
    if (flag.*) {
        return IgnorableRunResult.ignore("requires GPU");
    }
    return IgnorableRunResult.pass();
}

fn sampleBench(test_mode: bool): BenchRunResult {
    if (test_mode) {
        return BenchRunResult.testModeOk();
    }
    return BenchRunResult.measured(1234567, 4200);
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Thousand separator & UTF-8 counting
    const s1 = try fmtWithThousandSep(alloc, 1234567);
    defer alloc.free(s1);
    assertTrue(std.mem.eql(u8, s1, "1,234,567"));

    const s0 = try fmtWithThousandSep(alloc, 0);
    defer alloc.free(s0);
    assertTrue(std.mem.eql(u8, s0, "0"));

    assertTrue(utf8CharCount("hello") == 5);
    assertTrue(utf8CharCount("a\xc3\xa9b") == 3);

    // 2. CLI argument parsing & conflict checks
    const argv1: [8][]const u8 = [
        "harness",
        "--color=never",
        "--format",
        "json",
        "--skip",
        "slow",
        "--test-threads=1",
        "my_filter",
    ];
    const r1 = Arguments.fromSlice(alloc, &argv1);
    switch (r1) {
        .ok => |a_val| {
            let a = a_val;
            defer a.deinit(alloc);
            assertTrue(a.effectiveColor() == ColorSetting.Never);
            assertTrue(a.effectiveFormat() == FormatSetting.Json);
            assertTrue(a.test_threads.? == 1);
            assertTrue(a.skip.items.len == 1);
            assertTrue(std.mem.eql(u8, a.skip.items[0], "slow"));
            assertTrue(std.mem.eql(u8, a.filter.?, "my_filter"));
        },
        .err => @panic("expected ok parse"),
    }

    const argv_conflict: [3][]const u8 = [ "harness", "--test", "--bench" ];
    const r_conf = Arguments.fromSlice(alloc, &argv_conflict);
    switch (r_conf) {
        .ok => @panic("expected conflict"),
        .err => |e| assertTrue(e.kind == ParseArgsErrorKind.ConflictingFlags),
    }

    // 3. Pretty run with pass, fail, ignored, runtime-ignored, bench
    let skip_gpu = true;
    const trials: [5]Trial = [
        Trial.testFn("alpha_pass", passingTest),
        Trial.testFn("beta_fail", failingTest).withKind("unit"),
        Trial.testFn("gamma_ignored", passingTest).withIgnoredFlag(true),
        Trial.ignorableTest("delta_runtime_ign", &skip_gpu, ignorableRunner),
        Trial.benchFn("eps_bench", sampleBench),
    ];

    let args_pretty = Arguments.defaultValue();
    defer args_pretty.deinit(alloc);
    args_pretty.color = ColorSetting.Never;

    let rep1 = try runToBuffer(alloc, &args_pretty, &trials);
    defer rep1.deinit(alloc);
    assertTrue(rep1.conclusion.num_passed == 2); // alpha_pass + eps_bench in test_mode
    assertTrue(rep1.conclusion.num_failed == 1);
    assertTrue(rep1.conclusion.num_ignored == 2); // gamma_ignored + delta_runtime_ign
    assertTrue(rep1.conclusion.num_measured == 0);
    assertTrue(rep1.conclusion.exitCode() == 101);
    assertTrue(std.mem.indexOf(u8, rep1.output, "running 5 tests") != null);
    assertTrue(std.mem.indexOf(u8, rep1.output, "ignored (requires GPU)") != null);
    assertTrue(std.mem.indexOf(u8, rep1.output, "boom: expected 1 == 2") != null);

    // 4. Bench mode + JSON output
    let args_bench = Arguments.defaultValue();
    defer args_bench.deinit(alloc);
    args_bench.bench = true;
    args_bench.format = FormatSetting.Json;
    args_bench.color = ColorSetting.Never;

    let rep_bench = try runToBuffer(alloc, &args_bench, &trials);
    defer rep_bench.deinit(alloc);
    assertTrue(rep_bench.conclusion.num_measured == 1);
    assertTrue(rep_bench.conclusion.num_ignored == 4);
    assertTrue(rep_bench.conclusion.exitCode() == 0);
    assertTrue(std.mem.indexOf(u8, rep_bench.output, "\"type\": \"bench\"") != null);
    assertTrue(std.mem.indexOf(u8, rep_bench.output, "\"median\": 1234567") != null);

    // 5. --list mode with filter & --skip
    let args_list = Arguments.defaultValue();
    defer args_list.deinit(alloc);
    args_list.list = true;
    args_list.filter = "beta";

    let rep_list = try runToBuffer(alloc, &args_list, &trials);
    defer rep_list.deinit(alloc);
    assertTrue(std.mem.indexOf(u8, rep_list.output, "[unit] beta_fail: test\n") != null);
    assertTrue(std.mem.indexOf(u8, rep_list.output, "alpha_pass") == null);

    // 6. Terse / quiet mode
    let args_terse = Arguments.defaultValue();
    defer args_terse.deinit(alloc);
    args_terse.quiet = true;
    args_terse.color = ColorSetting.Never;
    args_terse.run_tests = true;

    let rep_terse = try runToBuffer(alloc, &args_terse, &trials);
    defer rep_terse.deinit(alloc);
    assertTrue(std.mem.indexOf(u8, rep_terse.output, ".Fiii") != null);

    // Verify Failed/Conclusion helpers
    assertTrue(Failed.withoutMessage().message() == null);
    assertTrue(Conclusion.empty().exitCode() == 0);
    assertTrue(TestInfo.init("x", false).is_bench == false);
    assertTrue((Measurement { avg: 10, variance: 2 }).avg == 10);
}
