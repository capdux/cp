const std = @import("std");
import { ServerRequest, ServerResponse } from "./types.cp";
import { blue, bold, gray, green, red, yellow } from "./utils.cp";

pub struct LoggerOptions {
    pub batch: bool = true,
    pub colors: bool = true,
    pub max_batch_bytes: usize = 16384,
}

pub fn formatStatusBadge(allocator: std.mem.Allocator, code: u16, use_colors: bool): ![]u8 {
    let code_buf: [16]u8 = undefined;
    const code_str = std.fmt.bufPrint(&code_buf, "{d}", .{code}) catch "0";
    if (!use_colors) {
        return std.fmt.allocPrint(allocator, "[{s}]", .{code_str});
    }
    const colored = if (code < 200)
        try blue(allocator, code_str)
    else if (code < 300)
        try green(allocator, code_str)
    else if (code < 400)
        try yellow(allocator, code_str)
    else
        try red(allocator, code_str);
    defer { unsafe { allocator.free(colored); } }
    return std.fmt.allocPrint(allocator, "[{s}]", .{colored});
}

pub fn formatTimestampHMS(buf: *[16]u8, epoch_secs: i64): []const u8 {
    const secs_day: u64 = @intCast(@mod(epoch_secs, 86400));
    const h = secs_day / 3600;
    const m = (secs_day % 3600) / 60;
    const s = secs_day % 60;
    return std.fmt.bufPrint(buf, "[{d:0>2}:{d:0>2}:{d:0>2}]", .{ h, m, s }) catch "[00:00:00]";
}

pub fn formatAccessLogLine(
    allocator: std.mem.Allocator,
    epoch_secs: i64,
    method: []const u8,
    url: []const u8,
    status: u16,
    duration_ms: f64,
    use_colors: bool,
): ![]u8 {
    let ts_buf: [16]u8 = undefined;
    const ts_raw = formatTimestampHMS(&ts_buf, epoch_secs);

    let dur_buf: [32]u8 = undefined;
    const dur_raw = std.fmt.bufPrint(&dur_buf, "({d:.2}ms)", .{duration_ms}) catch "(0.00ms)";

    const status_badge = try formatStatusBadge(allocator, status, use_colors);
    defer { unsafe { allocator.free(status_badge); } }

    if (!use_colors) {
        return std.fmt.allocPrint(allocator, "{s} {s} {s} {s} {s}\n", .{
            ts_raw,
            method,
            url,
            status_badge,
            dur_raw,
        });
    }

    const ts_c = try gray(allocator, ts_raw);
    defer { unsafe { allocator.free(ts_c); } }
    const method_c = try bold(allocator, method);
    defer { unsafe { allocator.free(method_c); } }
    const url_c = try blue(allocator, url);
    defer { unsafe { allocator.free(url_c); } }
    const dur_c = try gray(allocator, dur_raw);
    defer { unsafe { allocator.free(dur_c); } }

    return std.fmt.allocPrint(allocator, "{s} {s} {s} {s} {s}\n", .{
        ts_c,
        method_c,
        url_c,
        status_badge,
        dur_c,
    });
}

pub struct AccessLogger {
    pub options: LoggerOptions = LoggerOptions{},
    pub pending: std.ArrayList(u8) = .empty,
    pub flushed_history: std.ArrayList(u8) = .empty,
    pub flush_count: usize = 0,
    pub line_count: usize = 0,
    pub draining: bool = false,
    pub cached_second: i64 = -1,
    pub cached_time: [16]u8 = undefined,
    pub cached_time_len: usize = 0,

    pub static fn init(options: LoggerOptions): AccessLogger {
        return AccessLogger{ options: options };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pending.deinit(allocator);
        _.flushed_history.deinit(allocator);
    }

    pub fn cachedTimestamp(*_, epoch_secs: i64): []const u8 {
        if (epoch_secs != _.cached_second) {
            _.cached_second = epoch_secs;
            const formatted = formatTimestampHMS(&_.cached_time, epoch_secs);
            _.cached_time_len = formatted.len;
        }
        return _.cached_time[0.._.cached_time_len];
    }

    pub fn logRequest(
        *_,
        allocator: std.mem.Allocator,
        req: *const ServerRequest,
        res: *const ServerResponse,
        duration_ms: f64,
        epoch_secs: i64,
    ): !void {
        const line = try formatAccessLogLine(
            allocator,
            epoch_secs,
            req.method,
            req.url,
            res.status,
            duration_ms,
            _.options.colors,
        );
        defer { unsafe { allocator.free(line); } }
        try _.emit(allocator, line);
    }

    pub fn emit(*_, allocator: std.mem.Allocator, line: []const u8): !void {
        try _.pending.appendSlice(allocator, line);
        _.line_count += 1;
        if (!_.options.batch || _.pending.items.len >= _.options.max_batch_bytes) {
            if (!_.draining) {
                try _.flush(allocator);
            }
        }
    }

    pub fn flush(*_, allocator: std.mem.Allocator): !usize {
        if (_.draining || _.pending.items.len == 0) return 0;
        const n = _.pending.items.len;
        try _.flushed_history.appendSlice(allocator, _.pending.items);
        _.pending.clearRetainingCapacity();
        _.flush_count += 1;
        return n;
    }

    pub fn flushSync(*_, allocator: std.mem.Allocator): !usize {
        _.draining = false;
        return _.flush(allocator);
    }

    pub fn onDrain(*_, allocator: std.mem.Allocator): !usize {
        _.draining = false;
        if (_.pending.items.len > 0) {
            return _.flush(allocator);
        }
        return 0;
    }

    pub fn pendingBytes(): usize {
        return _.pending.items.len;
    }

    pub fn flushedOutput(): []const u8 {
        return _.flushed_history.items;
    }
}
