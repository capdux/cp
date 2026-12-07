// Tests for loglevel (npm/loglevel@1.9.2)
const std = @import("std");
import { test, expect } from "cap:test";
import {
    LogLevel,
    levels,
    LevelError,
    LogFn,
    LogRegistry,
    parseLevel,
    normalizeLevel,
    levelName,
} from "loglevel";

struct CaptureSink {
    count: usize = 0,
    last_method: [16]u8 = [0; 16],
    last_method_len: usize = 0,
    last_logger: [32]u8 = [0; 32],
    last_logger_len: usize = 0,
    last_msg: [128]u8 = [0; 128],
    last_msg_len: usize = 0,
}

fn captureLogFn(
    ctx: (*anyopaque)?,
    method_name: []const u8,
    _level: LogLevel,
    logger_name: ([]const u8)?,
    msg: []const u8,
) {
    const raw = ctx orelse return;
    let sink: *CaptureSink = unsafe { @ptrCast(@alignCast(raw)) };
    sink.count += 1;
    const mlen = @min(method_name.len, sink.last_method.len);
    @memcpy(sink.last_method[0..mlen], method_name[0..mlen]);
    sink.last_method_len = mlen;
    if (ln := logger_name) {
        const llen = @min(ln.len, sink.last_logger.len);
        @memcpy(sink.last_logger[0..llen], ln[0..llen]);
        sink.last_logger_len = llen;
    } else {
        sink.last_logger_len = 0;
    }
    const msglen = @min(msg.len, sink.last_msg.len);
    @memcpy(sink.last_msg[0..msglen], msg[0..msglen]);
    sink.last_msg_len = msglen;
}

fn captureFactory(
    _method_name: []const u8,
    _level: LogLevel,
    _logger_name: ([]const u8)?,
): LogFn {
    return captureLogFn;
}

test("loglevel: level parsing and default WARN level", () => {
    const alloc = std.testing.allocator;
    expect((try parseLevel("trace")) == levels.TRACE).toBe(true);
    expect((try parseLevel("DEBUG")) == levels.DEBUG).toBe(true);
    expect((try normalizeLevel("3")) == levels.WARN).toBe(true);
    expect(std.mem.eql(u8, levelName(levels.SILENT), "SILENT")).toBe(true);

    let sink = CaptureSink {};
    let reg = try LogRegistry.init(alloc, captureFactory, unsafe { @ptrCast(&sink) });
    defer reg.deinit();

    expect(reg.getLevel() == LogLevel.WARN).toBe(true);
    reg.trace("t");
    reg.debug("d");
    reg.info("i");
    expect(sink.count == 0).toBe(true);

    reg.warn("w");
    expect(sink.count == 1).toBe(true);
    expect(std.mem.eql(u8, sink.last_method[0..sink.last_method_len], "warn")).toBe(true);
    expect(std.mem.eql(u8, sink.last_msg[0..sink.last_msg_len], "w")).toBe(true);

    reg.err("e");
    expect(sink.count == 2).toBe(true);
    expect(std.mem.eql(u8, sink.last_method[0..sink.last_method_len], "error")).toBe(true);
});

test("loglevel: enableAll, disableAll, setLevelByName, log alias", () => {
    const alloc = std.testing.allocator;
    let sink = CaptureSink {};
    let reg = try LogRegistry.init(alloc, captureFactory, unsafe { @ptrCast(&sink) });
    defer reg.deinit();

    reg.enableAll(false);
    expect(reg.getLevel() == LogLevel.TRACE).toBe(true);
    reg.trace("tr");
    reg.log("lg");
    expect(sink.count == 2).toBe(true);
    expect(std.mem.eql(u8, sink.last_method[0..sink.last_method_len], "debug")).toBe(true);

    reg.disableAll(false);
    reg.err("silenced");
    expect(sink.count == 2).toBe(true);

    try reg.setLevelByName("info", true);
    expect(reg.getLevel() == LogLevel.INFO).toBe(true);
    expect(std.mem.eql(u8, reg.store.get("loglevel").?, "INFO")).toBe(true);
});

test("loglevel: named loggers, inheritance, rebuild cascade, resetLevel", () => {
    const alloc = std.testing.allocator;
    let sink = CaptureSink {};
    let reg = try LogRegistry.init(alloc, captureFactory, unsafe { @ptrCast(&sink) });
    defer reg.deinit();

    let auth = try reg.getLogger("auth");
    let same_auth = try reg.getLogger("auth");
    expect(auth == same_auth).toBe(true);
    expect(reg.loggerCount() == 1).toBe(true);
    expect(auth.getLevel() == LogLevel.WARN).toBe(true);

    auth.info("hidden");
    expect(sink.count == 0).toBe(true);

    // Parent changes level + rebuild cascades to child with no user/default level
    reg.setLevel(LogLevel.INFO, false);
    reg.rebuild();
    expect(auth.getLevel() == LogLevel.INFO).toBe(true);
    auth.info("visible");
    expect(sink.count == 1).toBe(true);
    expect(std.mem.eql(u8, sink.last_logger[0..sink.last_logger_len], "auth")).toBe(true);

    // Child overrides level with persistence, then resets
    auth.setLevel(LogLevel.ERROR, true);
    expect(std.mem.eql(u8, reg.store.get("loglevel:auth").?, "ERROR")).toBe(true);
    auth.warn("blocked");
    expect(sink.count == 1).toBe(true);

    auth.resetLevel();
    expect(reg.store.get("loglevel:auth") == null).toBe(true);
    expect(auth.getLevel() == LogLevel.INFO).toBe(true);
});
