// Tests for logform (npm/logform@2.7.0)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LogInfo,
    FormatStep,
    MsState,
    ColorizeOptions,
    UncolorizeOptions,
    LabelOptions,
    TimestampOptions,
    PadLevelsOptions,
    MetadataOptions,
    JsonOptions,
    PrettyPrintOptions,
    alignFormat,
    colorize,
    uncolorize,
    label,
    timestamp,
    msFormat,
    padLevels,
    metadata,
    splat,
    simple,
    json as jsonFmt,
    logstash,
    prettyPrint,
    cli,
    printf,
    createFormat,
    combine,
} from "logform";

fn customPrintf(alloc: std.mem.Allocator, info: *const LogInfo): anyerror![]u8 {
    return try std.fmt.allocPrint(alloc, "[{s}] {s}: {s}", .{
        info.getFieldStr("label") orelse "app",
        info.level,
        info.message,
    });
}

fn dropDebugFilter(_: std.mem.Allocator, info: *LogInfo): anyerror!bool {
    return !std.mem.eql(u8, info.raw_level, "debug");
}

test("logform: combine pipeline with label, timestamp, splat, json & simple", () => {
    const alloc = std.testing.allocator;

    let info = try LogInfo.init(alloc, "info", "user %s logged in %d times");
    defer info.deinit(alloc);
    const sp: [2][]const u8 = [ "alice", "3" ];
    try info.setSplat(alloc, &sp);
    try info.setFieldInt(alloc, "uid", 42);

    const steps: [4]FormatStep = [
        splat(),
        label(LabelOptions { label: "auth", message: true }),
        timestamp(TimestampOptions { unix_ms: 1700000000000 }),
        jsonFmt(JsonOptions {}),
    ];
    const pipe = combine(&steps);
    const ok = try pipe.transform(alloc, &info);
    expect(ok).toBe(true);
    expect(std.mem.eql(u8, info.message, "[auth] user alice logged in 3 times")).toBe(true);
    expect(std.mem.indexOf(u8, info.rendered.?, "\"timestamp\":\"2023-11-14T22:13:20Z\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, info.rendered.?, "\"uid\":42") != null).toBe(true);
});

test("logform: colorize, uncolorize, padLevels, align, ms & cli", () => {
    const alloc = std.testing.allocator;

    let ms_state = MsState {};
    let info1 = try LogInfo.init(alloc, "info", "first");
    defer info1.deinit(alloc);
    const steps1: [4]FormatStep = [
        colorize(ColorizeOptions { all: true }),
        padLevels(PadLevelsOptions {}),
        msFormat(&ms_state, 1000),
        simple(),
    ];
    expect(try combine(&steps1).transform(alloc, &info1)).toBe(true);
    expect(std.mem.indexOf(u8, info1.level, "\x1b[32m") != null).toBe(true);
    expect(std.mem.eql(u8, info1.getFieldStr("ms").?, "+0ms")).toBe(true);

    const uncol = uncolorize(UncolorizeOptions {});
    expect(try uncol.transform(alloc, &info1)).toBe(true);
    expect(std.mem.eql(u8, info1.level, "info")).toBe(true);
    expect(std.mem.indexOf(u8, info1.rendered.?, "\x1b[") == null).toBe(true);

    let info2 = try LogInfo.init(alloc, "warn", "second");
    defer info2.deinit(alloc);
    const steps2: [3]FormatStep = [
        alignFormat(),
        msFormat(&ms_state, 1250),
        cli(ColorizeOptions {}, PadLevelsOptions {}),
    ];
    expect(try combine(&steps2).transform(alloc, &info2)).toBe(true);
    expect(std.mem.eql(u8, info2.getFieldStr("ms").?, "+250ms")).toBe(true);
    expect(std.mem.indexOf(u8, info2.rendered.?, "\tsecond") != null).toBe(true);
});

test("logform: metadata, logstash, prettyPrint, printf & custom filter drop", () => {
    const alloc = std.testing.allocator;

    let info = try LogInfo.init(alloc, "error", "boom");
    defer info.deinit(alloc);
    try info.setFieldStr(alloc, "service", "api");
    try info.setFieldInt(alloc, "code", 500);
    const ex: [1][]const u8 = [ "service" ];
    const mstep = metadata(MetadataOptions { fill_except: &ex });
    expect(try mstep.transform(alloc, &info)).toBe(true);
    expect(std.mem.eql(u8, info.getFieldStr("metadata").?, "{\"code\":500}")).toBe(true);

    const ls = logstash();
    expect(try ls.transform(alloc, &info)).toBe(true);
    expect(std.mem.indexOf(u8, info.rendered.?, "\"@message\":\"boom\"") != null).toBe(true);

    const pp = prettyPrint(PrettyPrintOptions {});
    expect(try pp.transform(alloc, &info)).toBe(true);
    expect(std.mem.indexOf(u8, info.rendered.?, "level: 'error'") != null).toBe(true);

    const pf = printf(&customPrintf);
    expect(try pf.transform(alloc, &info)).toBe(true);
    expect(std.mem.eql(u8, info.rendered.?, "[app] error: boom")).toBe(true);

    let dbg = try LogInfo.init(alloc, "debug", "ignored");
    defer dbg.deinit(alloc);
    const filt = createFormat(&dropDebugFilter);
    expect(try filt.transform(alloc, &dbg)).toBe(false);
    expect(dbg.dropped).toBe(true);
});
