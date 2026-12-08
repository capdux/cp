// cap/test/testPkgPrettyEnvLogger.cp — Tests for pretty-env-logger package
import {
    Level,
    LevelFilter,
    LogRecord,
    SetLoggerStatus,
    formattedBuilder,
    formattedTimedBuilder,
    coloredLevel,
    resetMaxTargetWidth,
    resetGlobalLoggerForTest,
    tryInit,
    tryInitTimed,
    tryInitCustomEnv,
} from "pretty-env-logger";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

pub fn main(): !void {
    // 1. LevelFilter parsing and ranking
    assertTrue(LevelFilter.fromStr("trace") == LevelFilter.Trace);
    assertTrue(LevelFilter.fromStr("DEBUG") == LevelFilter.Debug);
    assertTrue(LevelFilter.fromStr("  Info ") == LevelFilter.Info);
    assertTrue(LevelFilter.fromStr("warn") == LevelFilter.Warn);
    assertTrue(LevelFilter.fromStr("error") == LevelFilter.Error);
    assertTrue(LevelFilter.fromStr("off") == LevelFilter.Off);
    assertTrue(LevelFilter.fromStr("invalid") == null);
    assertTrue(Level.Error.toFilter().rank() < Level.Trace.toFilter().rank());

    // 2. parseFilters and module filtering
    let b = formattedBuilder();
    * = b.parseFilters("warn,my_app=debug,my_app::net=trace");
    assertTrue(b.enabled(Level.Error, "other"));
    assertTrue(b.enabled(Level.Warn, "other"));
    assertTrue(!b.enabled(Level.Info, "other"));
    assertTrue(b.enabled(Level.Debug, "my_app::core"));
    assertTrue(!b.enabled(Level.Trace, "my_app::core"));
    assertTrue(b.enabled(Level.Trace, "my_app::net::tcp"));

    // 3. Colored formatting and target width alignment
    resetMaxTargetWidth();
    let out1: [512]u8 = undefined;
    const s1 = b.formatRecord(LogRecord{
        level: Level.Info,
        target: "app::http",
        args: "listening on :8080",
    }, out1[0..]);
    assertTrue(std.mem.indexOf(u8, s1, "INFO ") != null);
    assertTrue(std.mem.indexOf(u8, s1, "app::http") != null);
    assertTrue(std.mem.indexOf(u8, s1, " > listening on :8080\n") != null);
    assertTrue(std.mem.indexOf(u8, s1, "\x1b[") != null);

    b.use_colors = false;
    let out2: [512]u8 = undefined;
    const s2 = b.formatRecord(LogRecord{
        level: Level.Warn,
        target: "db",
        args: "slow query",
    }, out2[0..]);
    assertTrue(std.mem.eql(u8, s2, " WARN  db        > slow query\n"));

    // 4. Timed formatting and global tryInit once
    resetMaxTargetWidth();
    let tb = formattedTimedBuilder();
    tb.use_colors = false;
    let out3: [512]u8 = undefined;
    const line = tb.formatRecord(LogRecord{
        level: Level.Error,
        target: "svc",
        args: "boom",
        timestamp_ms: 1700000000123,
    }, out3[0..]);
    assertTrue(std.mem.indexOf(u8, line, "2023-11-14T22:13:20.123Z ERROR svc > boom\n") != null);

    const cl = coloredLevel(Level.Trace);
    assertTrue(std.mem.eql(u8, cl.label, "TRACE"));

    resetGlobalLoggerForTest();
    assertTrue(tryInit() == SetLoggerStatus.Ok);
    assertTrue(tryInitTimed() == SetLoggerStatus.AlreadyInitialized);
    resetGlobalLoggerForTest();
    assertTrue(tryInitCustomEnv("NON_EXISTENT_LOG_VAR_12345") == SetLoggerStatus.Ok);
}
