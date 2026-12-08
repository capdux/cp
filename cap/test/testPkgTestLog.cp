import * as tl from "../../packages/test-log/src/index.cp";
import { print } from "cap:io";

fn sampleTest(x: i32): i32 {
    return x * 2;
}

pub fn main() !void {
    tl.resetTestLogging();
    if (tl.isInitialized()) return error.ShouldNotBeInit;

    const cfg = tl.TestLogConfig{
        .default_level = tl.LogLevel.fromStr("debug"),
        .enable_trace = true,
        .enable_log = true,
        .include_timestamps = false,
    };
    const res = tl.runWithLogging(i32, cfg, @as(i32, 21), &sampleTest);
    if (res != 42) return error.TestFnMismatch;
    if (!tl.isInitialized()) return error.ExpectedInit;
    if (tl.activeLevel() != .debug) return error.LevelMismatch;
    if (tl.initTestLogging(cfg)) return error.ExpectedIdempotentFalse;

    print("testPkgTestLog: ALL PASSED\n");
}
