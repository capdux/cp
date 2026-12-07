// Tests for fern (crates.io/fern@0.7.1)
const std = @import("std");
import { test, expect } from "cap:test";
import { mkdirAll, rmdirRecursive } from "cap:sys";
import {
    Level,
    LevelFilter,
    Metadata,
    Record,
    Dispatch,
    Output,
    FormatCallback,
    Color,
    ColoredLevelConfig,
    stripAnsiSgr,
    InitError,
    SetLoggerError,
    SyslogFacility,
    SyslogSeverity,
    Formatter3164,
    Formatter5424,
    SyslogOutput,
    computePriority,
    DateBased,
    DateTimeParts,
    formatDatePattern,
    setGlobalLogger,
    resetGlobalLogger,
    logGlobal,
    maxLevel,
    hasGlobalLogger,
    logFile,
} from "fern";

fn bracketFormatter(out: *FormatCallback, msg: []const u8, rec: Record) {
    let buf: [256]u8 = undefined;
    const line = std.fmt.bufPrint(&buf, "[{s}][{s}] {s}", .{
        rec.level().asStr(),
        rec.target(),
        msg,
    }) catch msg;
    out.finish(line);
}

fn coloredFormatter(ctx: *anyopaque, out: *FormatCallback, msg: []const u8, rec: Record) {
    const cfg: *const ColoredLevelConfig = unsafe { @ptrCast(@alignCast(ctx)) };
    let lvl_buf: [32]u8 = undefined;
    const colored_lvl = cfg.colorLevelBuf(rec.level(), &lvl_buf) catch rec.level().asStr();
    let line_buf: [256]u8 = undefined;
    const line = std.fmt.bufPrint(&line_buf, "[{s}] {s}", .{ colored_lvl, msg }) catch msg;
    out.finish(line);
}

fn onlyAppTarget(meta: Metadata): bool {
    return std.mem.startsWith(u8, meta.target, "app");
}

test("fern: Dispatch level, levelFor hierarchical prefix matching, format, buffer & channel", () => {
    const alloc = std.testing.allocator;

    let buf = std.ArrayList(u8).empty;
    defer buf.deinit(alloc);

    let queue = std.ArrayList([]u8).empty;
    defer {
        for (item of queue.items) alloc.free(item);
        queue.deinit(alloc);
    }

    let d = Dispatch.init(alloc);
    * = d.level(.warn);
    * = try d.levelFor("hyper", .err);
    * = try d.levelFor("hyper::http", .debug);
    * = d.formatFn(bracketFormatter);
    * = try d.chain(Output.buffer(alloc, &buf, "\n"));
    * = try d.chain(Output.channel(alloc, &queue, ""));

    let compiled = try d.intoLog();
    defer compiled.deinit();

    expect(compiled.maxLevel() == .debug).toBe(true);

    // Default level is warn -> info rejected, warn accepted
    compiled.log(Record.init(.info, "other", "drop-me"));
    compiled.log(Record.init(.warn, "other", "keep-warn"));
    // hyper is err -> warn rejected, err accepted
    compiled.log(Record.init(.warn, "hyper::client", "drop-hyper-warn"));
    compiled.log(Record.init(.err, "hyper::client", "keep-hyper-err"));
    // hyper::http::h1 inherits hyper::http (.debug) -> debug accepted, trace rejected
    compiled.log(Record.init(.debug, "hyper::http::h1", "keep-h1-debug"));
    compiled.log(Record.init(.trace, "hyper::http::h1", "drop-h1-trace"));

    expect(queue.items.len == 3).toBe(true);
    expect(std.mem.eql(u8, queue.items[0], "[WARN][other] keep-warn")).toBe(true);
    expect(std.mem.eql(u8, queue.items[1], "[ERROR][hyper::client] keep-hyper-err")).toBe(true);
    expect(std.mem.eql(u8, queue.items[2], "[DEBUG][hyper::http::h1] keep-h1-debug")).toBe(true);
    expect(std.mem.indexOf(u8, buf.items, "[WARN][other] keep-warn\n") != null).toBe(true);
});

test("fern: nested Dispatch fan-out, SharedDispatch diamond DAG, and metadata filter", () => {
    const alloc = std.testing.allocator;

    let shared_buf = std.ArrayList(u8).empty;
    defer shared_buf.deinit(alloc);

    let shared_builder = Dispatch.init(alloc);
    * = try shared_builder.chain(Output.buffer(alloc, &shared_buf, "\n"));
    let shared = try shared_builder.intoShared();
    defer shared.deinit();

    let branch_a = try Dispatch.create(alloc);
    * = branch_a.level(.info);
    * = try branch_a.filterFn(onlyAppTarget);
    * = try branch_a.chainShared(shared);

    let branch_b = try Dispatch.create(alloc);
    * = branch_b.level(.err);
    * = try branch_b.chainShared(shared);

    let root = Dispatch.init(alloc);
    * = try root.chainDispatch(branch_a);
    * = try root.chainDispatch(branch_b);

    let compiled = try root.intoLog();
    defer compiled.deinit();

    // Info to "app::core" -> only branch_a (1 line)
    compiled.log(Record.init(.info, "app::core", "started"));
    // Info to "lib::net" -> neither branch (0 lines)
    compiled.log(Record.init(.info, "lib::net", "ignored"));
    // Err to "app::core" -> both branch_a and branch_b (2 lines)
    compiled.log(Record.init(.err, "app::core", "boom"));

    expect(std.mem.eql(u8, shared_buf.items, "started\nboom\nboom\n")).toBe(true);
});

test("fern: ColoredLevelConfig, WithFgColor, and stripAnsiSgr", () => {
    const alloc = std.testing.allocator;

    let colors = ColoredLevelConfig.init()
        .withInfo(.green)
        .withDebug(.bright_cyan);

    expect(colors.getColor(.err) == .red).toBe(true);
    expect(colors.getColor(.warn) == .yellow).toBe(true);
    expect(colors.getColor(.info) == .green).toBe(true);
    expect(colors.getColor(.debug) == .bright_cyan).toBe(true);

    let out_buf = std.ArrayList(u8).empty;
    defer out_buf.deinit(alloc);

    let d = Dispatch.init(alloc);
    * = d.formatCtx(unsafe { @ptrCast(&colors) }, coloredFormatter);
    * = try d.chain(Output.buffer(alloc, &out_buf, "\n"));

    let compiled = try d.intoLog();
    defer compiled.deinit();

    compiled.log(Record.init(.info, "ui", "ready"));
    expect(std.mem.eql(u8, out_buf.items, "[\x1b[32mINFO\x1b[0m] ready\n")).toBe(true);

    const stripped = try stripAnsiSgr(alloc, out_buf.items);
    defer alloc.free(stripped);
    expect(std.mem.eql(u8, stripped, "[INFO] ready\n")).toBe(true);
});

test("fern: Syslog RFC 3164 & RFC 5424 outputs, DateBased rotation, and global apply", () => {
    const alloc = std.testing.allocator;

    expect(computePriority(.user, SyslogSeverity.fromLevel(.err)) == 11).toBe(true);

    let sys3164 = try alloc.create(SyslogOutput);
    sys3164.* = SyslogOutput.init3164(alloc, Formatter3164 {
        facility: .user,
        hostname: "node1",
        process: "svc",
        pid: 42,
    });

    let sys5424 = try alloc.create(SyslogOutput);
    sys5424.* = SyslogOutput.init5424(alloc, Formatter5424 {
        facility: .daemon,
        hostname: "node1",
        process: "svc",
        pid: 42,
        msg_id: "ID1",
    });

    let d = Dispatch.init(alloc);
    * = try d.chain(Output.syslog(sys3164));
    * = try d.chain(Output.syslog(sys5424));

    let compiled = try d.intoLog();
    defer compiled.deinit();

    compiled.log(Record.init(.warn, "svc", "disk high"));
    expect(sys3164.messages().len == 1).toBe(true);
    expect(std.mem.eql(u8, sys3164.messages()[0], "<12>node1 svc[42]: disk high")).toBe(true);
    expect(sys5424.messages().len == 1).toBe(true);
    expect(std.mem.eql(u8, sys5424.messages()[0], "<28>1 - node1 svc 42 ID1 - disk high")).toBe(true);

    // DateBased deterministic rotation test
    const base = "/tmp/cp_test_fern_date";
    rmdirRecursive(base) catch {};
    try mkdirAll(base, 0o755);
    defer rmdirRecursive(base) catch {};

    let db = DateBased.init(alloc, "/tmp/cp_test_fern_date/app-", "%F.log").utcTime();
    defer db.deinit();

    // 2026-01-01T00:00:00Z = 1767225600, 2026-01-02T00:00:00Z = 1767312000
    db.logRecordAtEpoch(Record.init(.info, "app", "day1"), 1767225600);
    expect(std.mem.eql(u8, db.activeSuffix(), "2026-01-01.log")).toBe(true);
    db.logRecordAtEpoch(Record.init(.info, "app", "day2"), 1767312000);
    expect(std.mem.eql(u8, db.activeSuffix(), "2026-01-02.log")).toBe(true);

    // Global logger apply() + duplicate SetLoggerError check
    resetGlobalLogger();
    defer resetGlobalLogger();

    let g_buf = std.ArrayList(u8).empty;
    defer g_buf.deinit(alloc);

    let gd = Dispatch.init(alloc);
    * = gd.level(.info);
    * = try gd.chain(Output.buffer(alloc, &g_buf, "\n"));
    let g_compiled = try gd.apply();
    defer g_compiled.deinit();

    expect(hasGlobalLogger()).toBe(true);
    expect(maxLevel() == .info).toBe(true);
    logGlobal(Record.init(.info, "global", "hello-global"));
    expect(std.mem.eql(u8, g_buf.items, "hello-global\n")).toBe(true);

    // Second install must fail with LoggerAlreadySet
    const dup_res = g_compiled.installGlobal();
    expect(dup_res == SetLoggerError.LoggerAlreadySet).toBe(true);

    // InitError formatting
    const ie = InitError.fromSetLogger(SetLoggerError.LoggerAlreadySet);
    expect(ie.isSetLogger()).toBe(true);
    let err_buf: [160]u8 = undefined;
    const err_str = try ie.formatDisplay(&err_buf);
    expect(std.mem.startsWith(u8, err_str, "logging initialization failed:")).toBe(true);
});
