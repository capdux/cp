// Tests for roarr (npm/roarr@7.21.7)
const std = @import("std");
import { test, expect } from "cap:test";
import { JSON } from "cap:json";
import {
    Roarr,
    RoarrLogger,
    LogLevels,
    getLogLevelName,
    parseLogLevelName,
    isTruthy,
    ContextField,
    PrintfArg,
    formatPrintf,
} from "roarr";

test("roarr: log levels, getLogLevelName, parseLogLevelName, isTruthy", () => {
    expect(std.mem.eql(u8, getLogLevelName(LogLevels.trace), "trace")).toBe(true);
    expect(std.mem.eql(u8, getLogLevelName(LogLevels.debug), "debug")).toBe(true);
    expect(std.mem.eql(u8, getLogLevelName(LogLevels.info), "info")).toBe(true);
    expect(std.mem.eql(u8, getLogLevelName(LogLevels.warn), "warn")).toBe(true);
    expect(std.mem.eql(u8, getLogLevelName(LogLevels.err), "error")).toBe(true);
    expect(std.mem.eql(u8, getLogLevelName(LogLevels.fatal), "fatal")).toBe(true);
    expect(parseLogLevelName("WARN").?).toBe(LogLevels.warn);
    expect(isTruthy("true")).toBe(true);
    expect(isTruthy("1")).toBe(true);
    expect(isTruthy("false")).toBe(false);
    expect(isTruthy(null)).toBe(false);
});

test("roarr: structured JSON line logging, child context, levels, printf", () => {
    const alloc = std.testing.allocator;
    const base_ctx: [1]ContextField = [ContextField.str("app", "demo")];
    let log = try Roarr.withContext(alloc, &base_ctx);
    defer log.deinit();
    log.setFixedTime(1700000000000);

    try log.trace("trace msg");
    try log.debug("debug msg");
    const args: [2]PrintfArg = [PrintfArg.str("alice"), PrintfArg.int(42)];
    try log.infoFmt("user %s logged in #%d", &args);
    try log.warn("careful \"quotes\"");
    try log.err("failed");
    try log.fatal("crash");

    expect(log.lines().len).toBe(6);
    for (line of log.lines()) {
        expect(JSON.validate(line)).toBe(true);
    }

    const line2 = log.lines()[2];
    expect(std.mem.indexOf(u8, line2, "\"message\":\"user alice logged in #42\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, line2, "\"app\":\"demo\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, line2, "\"logLevel\":30") != null).toBe(true);
    expect(std.mem.indexOf(u8, line2, "\"version\":\"2.0.0\"") != null).toBe(true);

    const child_ctx: [2]ContextField = [
        ContextField.str("module", "auth"),
        ContextField.boolean("secure", true),
    ];
    let child = try log.child(&child_ctx);
    defer child.deinit();
    try child.setSequenceRoot("req-1");
    try child.info("child event");
    const cl = child.lastLine().?;
    expect(JSON.validate(cl)).toBe(true);
    expect(std.mem.indexOf(u8, cl, "\"module\":\"auth\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, cl, "\"app\":\"demo\"") != null).toBe(true);
    expect(std.mem.indexOf(u8, cl, "\"sequence\":\"req-1.0\"") != null).toBe(true);
});

test("roarr: once deduplication and mock logger", () => {
    const alloc = std.testing.allocator;
    let log = Roarr.create(alloc);
    defer log.deinit();

    try log.warnOnce("deprecated api");
    try log.warnOnce("deprecated api");
    try log.warnOnce("deprecated api");
    expect(log.lines().len).toBe(1);

    let mock = Roarr.mock(alloc);
    defer mock.deinit();
    try mock.info("ignored");
    try mock.fatal("also ignored");
    expect(mock.lines().len).toBe(0);
});
