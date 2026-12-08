// Type definitions for CP

import { ColorSetting, UnstableFlags, FormatSetting, ParseArgsErrorKind, ParseArgsError, ParseArgsResult, Arguments, strContains } from "./args.cp";
import { AnsiColor, TestInfo, Measurement, Failed, Outcome, Conclusion, FailureRecord, Printer, utf8CharCount, fmtWithThousandSep, writeJsonEscaped, colorOfOutcome } from "./printer.cp";
export enum Completion {
    completed,
    ignored
}

export enum TestRunResult {
    ok,
    err
}

export enum IgnorableRunResult {
    ok,
    err
}

export enum BenchRunResult {
    ok,
    err
}

export enum TrialRunner {
    test_ctx,
    ignorable_ctx,
    bench_ctx,
    simple_test,
    simple_bench
}

export class Trial {
    runner: TrialRunner,
    info: TestInfo,
    fn testFn(trial_name: &[]u8, f: SimpleTestFn): Trial;
    fn testWithCtx(trial_name: &[]u8, ctx: &mut anyopaque, f: TestRunnerFn): Trial;
    fn ignorableTest(trial_name: &[]u8, ctx: &mut anyopaque, f: IgnorableRunnerFn): Trial;
    fn benchFn(trial_name: &[]u8, f: SimpleBenchFn): Trial;
    fn benchWithCtx(trial_name: &[]u8, ctx: &mut anyopaque, f: BenchRunnerFn): Trial;
    fn withKind(k: &[]u8): Trial;
    fn withIgnoredFlag(is_ignored: bool): Trial;
    fn name(): &[]u8;
    fn kind(): &[]u8;
    fn hasIgnoredFlag(): bool;
    fn isTest(): bool;
    fn isBench(): bool;
}

export fn isTrialIgnored(args: &Arguments, trial: &Trial): bool;
export fn isTrialFilteredOut(alloc: std.mem.Allocator, args: &Arguments, trial: &Trial): !bool;
export fn runSingle(runner: TrialRunner, test_mode: bool): Outcome;
export class RunReport {
    conclusion: Conclusion,
    output: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn runToBuffer(alloc: std.mem.Allocator, args: &Arguments, trials: &[]Trial): !RunReport;
export fn run(alloc: std.mem.Allocator, args: &Arguments, trials: &[]Trial): !Conclusion;
