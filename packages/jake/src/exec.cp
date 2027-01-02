import { JakeError } from "./logger.cp";
import { ManagedVec, OwnedBytes } from "cap:col";
const std = @import("std");

pub fn nowUnixNs(): i64 {
    let ts: std.os.linux.timespec = .{ sec: 0, nsec: 0 };
    zig {
        _ = std.os.linux.clock_gettime(.REALTIME, &ts);
    }
    return @as(i64, @intCast(ts.sec)) * 1000000000 + @as(i64, @intCast(ts.nsec));
}

pub struct ExecOptions {
    pub print_stdout: bool = false,
    pub print_stderr: bool = false,
    pub break_on_error: bool = true,
    pub cwd: []const u8 = "",
}

pub struct ExecResult {
    pub exit_code: u8 = 0,
    pub stdout: []u8 = "",
    pub stderr: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.stdout.len > 0) unsafe { allocator.free(_.stdout); }
        if (_.stderr.len > 0) unsafe { allocator.free(_.stderr); }
        _.stdout = "";
        _.stderr = "";
    }

    pub fn ok(): bool {
        return _.exit_code == 0;
    }
}

pub fn quoteShellArg(allocator: std.mem.Allocator, arg: []const u8): ![]u8 {
    let needs_quote = arg.len == 0;
    for (c of arg) {
        if (c == ' ' || c == '\t' || c == '\'' || c == '"' || c == '$' || c == '`' || c == '\\' || c == ';' || c == '&' || c == '|') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) {
        let plain = try OwnedBytes.fromSlice(allocator, arg);
        return try plain.toOwnedSlice();
    }
    let out = OwnedBytes.init(allocator);
    try out.appendByte('\'');
    for (c of arg) {
        if (c == '\'') {
            try out.appendSlice("'\\''");
        } else {
            try out.appendByte(c);
        }
    }
    try out.appendByte('\'');
    return try out.toOwnedSlice();
}

pub fn formatCommandLine(allocator: std.mem.Allocator, argv: []const []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (i of 0..argv.len) {
        const idx = @as(usize, @intCast(i));
        if (idx > 0) try out.appendByte(' ');
        const q = try quoteShellArg(allocator, argv[idx]);
        defer { unsafe { allocator.free(q); } }
        try out.appendSlice(q);
    }
    return try out.toOwnedSlice();
}

pub struct Exec {
    pub cmds: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),
    pub options: ExecOptions = ExecOptions{},
    pub results: ManagedVec<ExecResult> = ManagedVec<ExecResult>.init(std.heap.page_allocator),
    pub completed: bool = false,

    pub static fn init(allocator: std.mem.Allocator, initial_cmds: []const []const u8, opts: ExecOptions): !Exec {
        let e = Exec{
            cmds: ManagedVec<[]u8>.init(allocator),
            options: opts,
            results: ManagedVec<ExecResult>.init(allocator),
            completed: false,
        };
        errdefer e.deinit(allocator);
        for (c of initial_cmds) {
            try e.append(allocator, c);
        }
        return e;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (c of _.cmds.items) unsafe { allocator.free(c); }
        _.cmds.deinit();
        for (i of 0.._.results.items.len) {
            _.results.items[@as(usize, @intCast(i))].deinit(allocator);
        }
        _.results.deinit();
    }

    pub fn append(*_, allocator: std.mem.Allocator, cmd: []const u8): !void {
        if (_.cmds.buf.len == 0) _.cmds.alloc = allocator;
        let dup = try OwnedBytes.fromSlice(allocator, cmd);
        try _.cmds.push(try dup.toOwnedSlice());
    }

    pub fn run(*_, allocator: std.mem.Allocator): !void {
        if (_.results.buf.len == 0) _.results.alloc = allocator;
        for (cmd of _.cmds.items) {
            const res = try runShellCommand(allocator, cmd, _.options);
            const ok = res.ok();
            try _.results.push(res);
            if (!ok && _.options.break_on_error) {
                return JakeError.CommandFailed;
            }
        }
        _.completed = true;
    }
}

pub fn runShellCommand(allocator: std.mem.Allocator, cmd: []const u8, opts: ExecOptions): !ExecResult {
    const argv: [3][]const u8 = ["/bin/sh", "-c", cmd];
    const run_res = try std.process.Child.run(.{
        allocator: allocator,
        argv: &argv,
        cwd: if (opts.cwd.len > 0) opts.cwd else null,
    });
    const code: u8 = switch (run_res.term) {
        .Exited(c) => c,
        else => 1,
    };
    return ExecResult{
        exit_code: code,
        stdout: run_res.stdout,
        stderr: run_res.stderr,
    };
}

/// Generate a RFC 4122-style pseudo-random UUID v4 string (matching `jake.uuid()`).
pub fn generateUuid(allocator: std.mem.Allocator, seed: u64): ![]u8 {
    let s = if (seed == 0) @as(u64, @intCast(nowUnixNs())) else seed;
    let bytes: [16]u8 = undefined;
    for (i of 0..16) {
        const idx = @as(usize, @intCast(i));
        s = s *% 6364136223846793005 +% 1442695040888963407;
        bytes[idx] = @as(u8, @intCast((s >> 32) & 0xFF));
    }
    bytes[6] = (bytes[6] & 0x0F) | 0x40;
    bytes[8] = (bytes[8] & 0x3F) | 0x80;
    const hex = "0123456789abcdef";
    let out = OwnedBytes.init(allocator);
    try out.reserve(36);
    for (i of 0..16) {
        const idx = @as(usize, @intCast(i));
        if (idx == 4 || idx == 6 || idx == 8 || idx == 10) {
            try out.appendByte('-');
        }
        try out.appendByte(hex[(bytes[idx] >> 4) & 0x0F]);
        try out.appendByte(hex[bytes[idx] & 0x0F]);
    }
    return try out.toOwnedSlice();
}
