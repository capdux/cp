// Tests for bs-logger (npm/bs-logger@0.2.6)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LogLevels, LogContexts, ContextEntry, FormatterRegistry,
    LogTargetMock, LoggerOptions, DEFAULT_LOG_TARGET,
    logLevelNameFor, parseLogLevel, parseLogTargets,
    formatSimple, formatJson, createLogger, createLoggerMock,
    resetSequence, lastSequenceNumber, LogMessage
} from "bs-logger";

fn prefixTranslator(alloc: std.mem.Allocator, msg: *LogMessage): anyerror!void {
    const updated = try std.fmt.allocPrint(alloc, "[tr] {s}", .{msg.text});
    alloc.free(msg.text);
    msg.text = updated;
}

test("bs-logger: log levels, scale mapping, and parsing", () => {
    expect(LogLevels.trace).toBe(10);
    expect(LogLevels.debug).toBe(20);
    expect(LogLevels.info).toBe(30);
    expect(LogLevels.warn).toBe(40);
    expect(LogLevels.err).toBe(50);
    expect(LogLevels.fatal).toBe(60);
    expect(LogLevels.lower).toBe(10);
    expect(LogLevels.higher).toBe(60);

    expect(std.mem.eql(u8, logLevelNameFor(null), "trace")).toBe(true);
    expect(std.mem.eql(u8, logLevelNameFor(15), "trace")).toBe(true);
    expect(std.mem.eql(u8, logLevelNameFor(25), "debug")).toBe(true);
    expect(std.mem.eql(u8, logLevelNameFor(40), "warn")).toBe(true);
    expect(std.mem.eql(u8, logLevelNameFor(99), "fatal")).toBe(true);

    expect(parseLogLevel("INFO").?).toBe(30);
    expect(parseLogLevel("error").?).toBe(50);
    expect(parseLogLevel("  42 ").?).toBe(42);
    expect(parseLogLevel("bogus") == null).toBe(true);
});

test("bs-logger: target parsing, formatters, mock logger, child, and translator", () => {
    const alloc = std.testing.allocator;
    let reg = try FormatterRegistry.init(alloc);
    defer reg.deinit(alloc);

    let targets = try parseLogTargets(alloc, "stdout:info,app\\,1.log+:warn%json", &reg);
    defer {
        for (i of 0..targets.items.len) targets.items[i].deinit(alloc);
        targets.deinit(alloc);
    }
    expect(targets.items.len).toBe(2);
    expect(targets.items[0].kind == .Stdout).toBe(true);
    expect(targets.items[0].min_level).toBe(30);
    expect(std.mem.eql(u8, targets.items[0].format_name, "simple")).toBe(true);
    expect(targets.items[1].kind == .File).toBe(true);
    expect(targets.items[1].append).toBe(true);
    expect(std.mem.eql(u8, targets.items[1].path, "app,1.log")).toBe(true);
    expect(targets.items[1].min_level).toBe(40);

    resetSequence(1);
    let mock = LogTargetMock.init(LogLevels.info);
    defer mock.deinit(alloc);

    const base_ctx: [2]ContextEntry = [
        ContextEntry { key: LogContexts.package, value: "demo" },
        ContextEntry { key: LogContexts.namespace, value: "core" },
    ];
    let logger = try createLoggerMock(alloc, &reg, &mock, &base_ctx);
    defer logger.deinit(alloc);

    try logger.debug(alloc, "filtered out");
    try logger.info(alloc, "hello");
    try logger.warn(alloc, "careful");
    expect(lastSequenceNumber()).toBe(3);
    expect(mock.messages.items.len).toBe(2);
    expect(mock.countLevel(LogLevels.info, null)).toBe(1);
    expect(mock.countLevel(LogLevels.info, LogLevels.warn)).toBe(2);
    expect(std.mem.eql(u8, mock.lastLine().?, "[level:40] careful\n")).toBe(true);

    // Formatters
    const simple = try formatSimple(alloc, &mock.messages.items[0]);
    defer alloc.free(simple);
    expect(std.mem.eql(u8, simple, "demo[core] (INFO) hello")).toBe(true);

    const json_str = try formatJson(alloc, &mock.messages.items[0]);
    defer alloc.free(json_str);
    expect(std.mem.indexOf(u8, json_str, "\"message\":\"hello\"") != null).toBe(true);

    // Child with translator
    let child = try logger.childWithTranslator(alloc, prefixTranslator);
    defer child.deinit(alloc);
    try child.err(alloc, "boom");
    expect(std.mem.eql(u8, mock.lastLine().?, "[level:50] [tr] boom\n")).toBe(true);
    expect(std.mem.eql(u8, DEFAULT_LOG_TARGET, "stderr:40")).toBe(true);
});
