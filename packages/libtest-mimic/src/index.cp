// Source: crates.io/libtest-mimic@0.8.2 (https://github.com/LukasKalbertodt/libtest-mimic, MIT/Apache-2.0) | Upstream LOC: 1205 -> CP LOC: 1388 (115.2%)
//
// Custom test & benchmark harness mimicking Rust's built-in `libtest`.
// Ported 1:1 from crates.io/libtest-mimic@0.8.2 to pure CP.

const std = @import("std");

import {
    ColorSetting,
    UnstableFlags,
    FormatSetting,
    ParseArgsErrorKind,
    ParseArgsError,
    ParseArgsResult,
    Arguments,
    strContains,
} from "./args.cp";
import {
    AnsiColor,
    TestInfo,
    Measurement,
    Failed,
    Outcome,
    Conclusion,
    FailureRecord,
    Printer,
    utf8CharCount,
    fmtWithThousandSep,
    writeJsonEscaped,
    colorOfOutcome,
} from "./printer.cp";

export {
    ColorSetting,
    UnstableFlags,
    FormatSetting,
    ParseArgsErrorKind,
    ParseArgsError,
    ParseArgsResult,
    Arguments,
    AnsiColor,
    TestInfo,
    Measurement,
    Failed,
    Outcome,
    Conclusion,
    FailureRecord,
    Printer,
    utf8CharCount,
    fmtWithThousandSep,
    writeJsonEscaped,
    colorOfOutcome,
};

/// Whether a test ran to completion or was ignored at runtime.
pub enum Completion {
    completed: void,
    ignored: ([]const u8)?,

    pub static fn ok(): Completion {
        return Completion.completed;
    }

    pub static fn ignoredNoReason(): Completion {
        return Completion { ignored: null };
    }

    pub static fn ignoredWith(reason: []const u8): Completion {
        return Completion { ignored: reason };
    }
}

/// Result of a standard test runner callback.
pub enum TestRunResult {
    ok: void,
    err: Failed,

    pub static fn pass(): TestRunResult {
        return TestRunResult.ok;
    }

    pub static fn fail(msg: []const u8): TestRunResult {
        return TestRunResult { err: Failed.fromMessage(msg) };
    }

    pub static fn failNoMsg(): TestRunResult {
        return TestRunResult { err: Failed.withoutMessage() };
    }
}

/// Result of an ignorable test runner callback.
pub enum IgnorableRunResult {
    ok: Completion,
    err: Failed,

    pub static fn pass(): IgnorableRunResult {
        return IgnorableRunResult { ok: Completion.ok() };
    }

    pub static fn ignore(reason: ([]const u8)?): IgnorableRunResult {
        return IgnorableRunResult { ok: Completion { ignored: reason } };
    }

    pub static fn fail(msg: []const u8): IgnorableRunResult {
        return IgnorableRunResult { err: Failed.fromMessage(msg) };
    }
}

/// Result of a benchmark runner callback.
pub enum BenchRunResult {
    ok: Measurement?,
    err: Failed,

    pub static fn measured(avg: u64, variance: u64): BenchRunResult {
        return BenchRunResult { ok: Measurement { avg: avg, variance: variance } };
    }

    pub static fn testModeOk(): BenchRunResult {
        return BenchRunResult { ok: null };
    }

    pub static fn fail(msg: []const u8): BenchRunResult {
        return BenchRunResult { err: Failed.fromMessage(msg) };
    }
}

pub type TestRunnerFn = *const fn (*anyopaque) TestRunResult;
pub type IgnorableRunnerFn = *const fn (*anyopaque) IgnorableRunResult;
pub type BenchRunnerFn = *const fn (*anyopaque, bool) BenchRunResult;
pub type SimpleTestFn = *const fn () TestRunResult;
pub type SimpleBenchFn = *const fn (bool) BenchRunResult;

pub enum TrialRunner {
    test_ctx: struct { f: TestRunnerFn, ctx: *anyopaque },
    ignorable_ctx: struct { f: IgnorableRunnerFn, ctx: *anyopaque },
    bench_ctx: struct { f: BenchRunnerFn, ctx: *anyopaque },
    simple_test: SimpleTestFn,
    simple_bench: SimpleBenchFn,
}

/// A single test or benchmark trial.
pub struct Trial {
    pub runner: TrialRunner,
    pub info: TestInfo,

    /// Creates a stateless test with the given name and function.
    pub static fn testFn(trial_name: []const u8, f: SimpleTestFn): Trial {
        return Trial {
            runner: TrialRunner { simple_test: f },
            info: TestInfo.init(trial_name, false),
        };
    }

    /// Creates a context-carrying test with the given name and runner.
    pub static fn testWithCtx(trial_name: []const u8, ctx: *anyopaque, f: TestRunnerFn): Trial {
        return Trial {
            runner: TrialRunner { test_ctx: .{ .f = f, .ctx = ctx } },
            info: TestInfo.init(trial_name, false),
        };
    }

    /// Creates a test whose runner may decide to ignore itself at runtime.
    pub static fn ignorableTest(trial_name: []const u8, ctx: *anyopaque, f: IgnorableRunnerFn): Trial {
        return Trial {
            runner: TrialRunner { ignorable_ctx: .{ .f = f, .ctx = ctx } },
            info: TestInfo.init(trial_name, false),
        };
    }

    /// Creates a stateless benchmark trial.
    pub static fn benchFn(trial_name: []const u8, f: SimpleBenchFn): Trial {
        return Trial {
            runner: TrialRunner { simple_bench: f },
            info: TestInfo.init(trial_name, true),
        };
    }

    /// Creates a context-carrying benchmark trial.
    pub static fn benchWithCtx(trial_name: []const u8, ctx: *anyopaque, f: BenchRunnerFn): Trial {
        return Trial {
            runner: TrialRunner { bench_ctx: .{ .f = f, .ctx = ctx } },
            info: TestInfo.init(trial_name, true),
        };
    }

    /// Sets the kind label printed in brackets before the trial name.
    pub fn withKind(k: []const u8): Trial {
        return Trial {
            runner: _.runner,
            info: TestInfo {
                name: _.info.name,
                kind: k,
                is_ignored: _.info.is_ignored,
                is_bench: _.info.is_bench,
            },
        };
    }

    /// Marks whether this trial has the ignored flag set.
    pub fn withIgnoredFlag(is_ignored: bool): Trial {
        return Trial {
            runner: _.runner,
            info: TestInfo {
                name: _.info.name,
                kind: _.info.kind,
                is_ignored: is_ignored,
                is_bench: _.info.is_bench,
            },
        };
    }

    pub fn name(): []const u8 {
        return _.info.name;
    }

    pub fn kind(): []const u8 {
        return _.info.kind;
    }

    pub fn hasIgnoredFlag(): bool {
        return _.info.is_ignored;
    }

    pub fn isTest(): bool {
        return !_.info.is_bench;
    }

    pub fn isBench(): bool {
        return _.info.is_bench;
    }
}

/// Returns `true` if `trial` should be ignored according to `args`.
pub fn isTrialIgnored(args: *const Arguments, trial: *const Trial): bool {
    return (trial.info.is_ignored && !args.ignored && !args.include_ignored) ||
        (trial.info.is_bench && args.run_tests) ||
        (!trial.info.is_bench && args.bench);
}

/// Returns `true` if `trial` should be filtered out according to `args`.
pub fn isTrialFilteredOut(alloc: std.mem.Allocator, args: *const Arguments, trial: *const Trial): !bool {
    const test_name = trial.info.name;
    let full_name_buf = std.ArrayList(u8).empty;
    defer full_name_buf.deinit(alloc);
    try trial.info.formatNameWithKind(alloc, &full_name_buf);
    const full_name = full_name_buf.items;

    if (flt := args.filter) {
        if (args.exact) {
            if (!std.mem.eql(u8, test_name, flt) && !std.mem.eql(u8, full_name, flt)) {
                return true;
            }
        } else {
            if (!strContains(full_name, flt)) {
                return true;
            }
        }
    }

    for (skip_flt of args.skip.items) {
        if (args.exact) {
            if (std.mem.eql(u8, test_name, skip_flt) || std.mem.eql(u8, full_name, skip_flt)) {
                return true;
            }
        } else {
            if (strContains(full_name, skip_flt)) {
                return true;
            }
        }
    }

    if (args.ignored && !trial.info.is_ignored) {
        return true;
    }

    return false;
}

/// Executes a single trial runner and converts its result into an `Outcome`.
pub fn runSingle(runner: TrialRunner, test_mode: bool): Outcome {
    return switch (runner) {
        .simple_test => |f| switch (f()) {
            .ok => Outcome.passed,
            .err => |e| Outcome { failed: e },
        },
        .test_ctx => |tc| switch (tc.f(tc.ctx)) {
            .ok => Outcome.passed,
            .err => |e| Outcome { failed: e },
        },
        .ignorable_ctx => |ic| switch (ic.f(ic.ctx)) {
            .ok => |comp| switch (comp) {
                .completed => Outcome.passed,
                .ignored => |reason| Outcome { runtime_ignored: reason },
            },
            .err => |e| Outcome { failed: e },
        },
        .simple_bench => |f| switch (f(test_mode)) {
            .err => |e| Outcome { failed: e },
            .ok => |m_opt| if (test_mode)
                Outcome.passed
            else if (m := m_opt)
                Outcome { measured: m }
            else
                Outcome { failed: Failed.fromMessage("bench runner returned `Ok(None)` in bench mode") },
        },
        .bench_ctx => |bc| switch (bc.f(bc.ctx, test_mode)) {
            .err => |e| Outcome { failed: e },
            .ok => |m_opt| if (test_mode)
                Outcome.passed
            else if (m := m_opt)
                Outcome { measured: m }
            else
                Outcome { failed: Failed.fromMessage("bench runner returned `Ok(None)` in bench mode") },
        },
    };
}

/// Result of `runToBuffer`: both the `Conclusion` and the captured formatted output.
pub struct RunReport {
    pub conclusion: Conclusion,
    pub output: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.output);
    }
}

/// Runs all trials according to `args` and returns the conclusion along with
/// the rendered harness output buffer.
pub fn runToBuffer(
    alloc: std.mem.Allocator,
    args: *const Arguments,
    trials: []const Trial,
): !RunReport {
    let conclusion = Conclusion.empty();

    let kept_trials = std.ArrayList(Trial).empty;
    defer kept_trials.deinit(alloc);
    let kept_infos = std.ArrayList(TestInfo).empty;
    defer kept_infos.deinit(alloc);

    for (t of trials) {
        if (try isTrialFilteredOut(alloc, args, &t)) {
            conclusion.num_filtered_out += 1;
        } else {
            try kept_trials.append(alloc, t);
            try kept_infos.append(alloc, t.info);
        }
    }

    let printer = Printer.init(args, kept_infos.items);
    errdefer printer.deinit(alloc);

    if (args.list) {
        try printer.printList(alloc, kept_infos.items, args.ignored);
        const out_slice = try printer.buf.toOwnedSlice(alloc);
        return RunReport {
            conclusion: Conclusion.empty(),
            output: out_slice,
        };
    }

    try printer.printTitle(alloc, @as(u64, @intCast(kept_trials.items.len)));

    let failed_tests = std.ArrayList(FailureRecord).empty;
    defer failed_tests.deinit(alloc);

    const test_mode = !args.bench;

    for (t of kept_trials.items) {
        try printer.printTest(alloc, &t.info);
        const outcome: Outcome = if (isTrialIgnored(args, &t))
            Outcome.ignored
        else
            runSingle(t.runner, test_mode);

        try printer.printSingleOutcome(alloc, &t.info, outcome);

        switch (outcome) {
            .passed => conclusion.num_passed += 1,
            .failed => |f| {
                try failed_tests.append(alloc, FailureRecord { info: t.info, msg: f.msg });
                conclusion.num_failed += 1;
            },
            .ignored => conclusion.num_ignored += 1,
            .runtime_ignored => conclusion.num_ignored += 1,
            .measured => conclusion.num_measured += 1,
        }
    }

    if (failed_tests.items.len > 0) {
        try printer.printFailures(alloc, failed_tests.items);
    }

    try printer.printSummary(alloc, &conclusion, 0.00);

    const out_slice = try printer.buf.toOwnedSlice(alloc);
    return RunReport {
        conclusion: conclusion,
        output: out_slice,
    };
}

/// Runs all trials and writes the formatted output to the configured logfile or stdout.
pub fn run(alloc: std.mem.Allocator, args: *const Arguments, trials: []const Trial): !Conclusion {
    let report = try runToBuffer(alloc, args, trials);
    defer report.deinit(alloc);
    if (path := args.logfile) {
        const file = try std.fs.cwd().createFile(path, .{});
        defer file.close();
        try file.writeAll(report.output);
    }
    return report.conclusion;
}
