// cap/test/testPkgSimpleLogger.cp — Tests for simple-logger package
import {
    Level,
    LevelFilter,
    UtcOffset,
    Metadata,
    Record,
    ModuleLevel,
    SetLoggerStatus,
    SimpleLogger,
    init as initLogger,
    initUtc,
    initWithLevel,
    resetGlobalLoggerForTest,
    globalMaxLevel,
} from "simple-logger";

const std = @import("std");

fn assertTrue(cond: bool) {
    if (!cond) @panic("assertion failed");
}

fn makeMeta(target: []const u8, level: Level): Metadata {
    return Metadata{ level: level, target: target };
}

pub fn main(): !void {
    // 1. Upstream test_module_levels_allowlist
    let allow = SimpleLogger.new();
    * = allow.withLevel(LevelFilter.Off);
    * = allow.withModuleLevel("my_crate", LevelFilter.Info);
    assertTrue(allow.enabled(makeMeta("my_crate", Level.Info)));
    assertTrue(allow.enabled(makeMeta("my_crate::module", Level.Info)));
    assertTrue(!allow.enabled(makeMeta("my_crate::module", Level.Debug)));
    assertTrue(!allow.enabled(makeMeta("not_my_crate", Level.Debug)));
    assertTrue(!allow.enabled(makeMeta("not_my_crate::module", Level.Error)));
    assertTrue(allow.maxLevel() == LevelFilter.Info);

    // 2. Upstream test_module_levels_denylist & specificity sorting
    let deny = SimpleLogger.new();
    * = deny.withLevel(LevelFilter.Debug);
    * = deny.withModuleLevel("my_crate", LevelFilter.Trace);
    * = deny.withModuleLevel("my_crate::quiet", LevelFilter.Error);
    assertTrue(deny.enabled(makeMeta("my_crate", Level.Trace)));
    assertTrue(deny.enabled(makeMeta("my_crate::loud", Level.Trace)));
    assertTrue(!deny.enabled(makeMeta("my_crate::quiet", Level.Warn)));
    assertTrue(deny.enabled(makeMeta("my_crate::quiet", Level.Error)));
    assertTrue(deny.enabled(makeMeta("other", Level.Debug)));
    assertTrue(!deny.enabled(makeMeta("other", Level.Trace)));

    // 3. Formatting without colors, with UTC timestamps
    let logger = SimpleLogger.new();
    * = logger.withColors(false);
    * = logger.withUtcTimestamps();
    let buf: [512]u8 = undefined;
    const s1 = logger.formatRecord(Record{
        metadata: makeMeta("app::net", Level.Warn),
        args: "connection reset",
        timestamp_ms: 1700000000123,
    }, buf[0..]);
    assertTrue(std.mem.eql(u8, s1, "2023-11-14T22:13:20.123Z WARN  [app::net] connection reset"));

    // 4. Formatting with static UTC offset + threads + custom format
    const offset = UtcOffset.fromHms(8, 0, 0) ?? @panic("valid offset");
    * = logger.withUtcOffset(offset);
    * = logger.withThreads(true);
    let buf2: [512]u8 = undefined;
    const s2 = logger.formatRecord(Record{
        metadata: makeMeta("worker", Level.Error),
        args: "disk full",
        thread_name: "io-1",
        timestamp_ms: 1700000000456,
    }, buf2[0..]);
    assertTrue(std.mem.eql(u8, s2, "2023-11-15T06:13:20.456+08:00 ERROR [worker@io-1] disk full"));

    // 5. Colored output & withoutTimestamps
    * = logger.withoutTimestamps();
    * = logger.withThreads(false);
    * = logger.withColors(true);
    let buf3: [512]u8 = undefined;
    const s3 = logger.formatRecord(Record{
        metadata: makeMeta("svc", Level.Info),
        args: "ready",
    }, buf3[0..]);
    assertTrue(std.mem.indexOf(u8, s3, "\x1b[36mINFO \x1b[0m [svc] ready") != null);

    // 6. Global init shortcuts
    resetGlobalLoggerForTest();
    assertTrue(initWithLevel(Level.Warn) == SetLoggerStatus.Ok);
    assertTrue(globalMaxLevel() == LevelFilter.Warn);
    assertTrue(initLogger() == SetLoggerStatus.AlreadyInitialized);
    resetGlobalLoggerForTest();
    assertTrue(initUtc() == SetLoggerStatus.Ok);
}
