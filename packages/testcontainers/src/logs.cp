// Container log framing, Docker multiplexed stream codec, and log consumers (src/core/logs.rs).

const std = @import("std");
import { strEq } from "cap:ascii";
import { OwnedBytes, ManagedVec } from "cap:col";
import { TcErr } from "./error.cp";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Logical output stream source for container logs.
pub enum LogSource: u8 {
    StdOut = 1,
    StdErr = 2,
    BothStd = 3,

    pub fn includesStdout(): bool {
        return _ == .StdOut || _ == .BothStd;
    }

    pub fn includesStderr(): bool {
        return _ == .StdErr || _ == .BothStd;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .StdOut => "stdout",
            .StdErr => "stderr",
            .BothStd => "both",
        };
    }
}

/// Single log chunk emitted by a container on stdout or stderr (src/core/logs.rs `LogFrame`).
pub struct LogFrame {
    source: LogSource = .StdOut,
    payload: []u8 = [],

    pub static fn stdout(alloc: std.mem.Allocator, data: []const u8): LogFrame! {
        return LogFrame{ source: .StdOut, payload: dupeBytes(alloc, data)? };
    }

    pub static fn stderr(alloc: std.mem.Allocator, data: []const u8): LogFrame! {
        return LogFrame{ source: .StdErr, payload: dupeBytes(alloc, data)? };
    }

    pub fn clone(alloc: std.mem.Allocator): LogFrame! {
        return LogFrame{
            source: _.source,
            payload: dupeBytes(alloc, _.payload)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.payload.len > 0) { freeBytes(alloc, _.payload); _.payload = []; }
    }

    pub fn bytes(): []const u8 {
        return _.payload;
    }

    pub fn isStdOut(): bool { return _.source == .StdOut; }
    pub fn isStdErr(): bool { return _.source == .StdErr; }

    /// Encode this frame using the Docker Engine 8-byte multiplexed stream header:
    /// `[stream_type: u8, 0, 0, 0, size_be: u32][payload]`.
    pub fn encodeDockerFrame(buf: *OwnedBytes, alloc: std.mem.Allocator): !void {
        if (buf.buf.len == 0) buf.alloc = alloc;
        const stype: u8 = if (_.source == .StdErr) 2 else 1;
        const len_u32: u32 = @intCast(_.payload.len);
        const hdr: [8]u8 = [
            stype, 0, 0, 0,
            @truncate(len_u32 >> 24),
            @truncate(len_u32 >> 16),
            @truncate(len_u32 >> 8),
            @truncate(len_u32),
        ];
        buf.appendSlice(&hdr)?;
        buf.appendSlice(_.payload)?;
    }

    /// Decode a sequence of Docker 8-byte multiplexed frames into a `LogStream`.
    pub static fn decodeDockerStream(alloc: std.mem.Allocator, raw: []const u8): LogStream! {
        let stream = LogStream{ frames: ManagedVec<LogFrame>.init(alloc) };
        errdefer stream.deinit(alloc);
        let pos: usize = 0;
        while (pos < raw.len) {
            if (pos + 8 > raw.len) return TcErr.UnexpectedEof;
            const stype = raw[pos];
            const size: usize = (@as(usize, raw[pos + 4]) << 24) |
                (@as(usize, raw[pos + 5]) << 16) |
                (@as(usize, raw[pos + 6]) << 8) |
                @as(usize, raw[pos + 7]);
            pos += 8;
            if (pos + size > raw.len) return TcErr.UnexpectedEof;
            const src: LogSource = if (stype == 2) .StdErr else .StdOut;
            stream.frames.push(LogFrame{
                source: src,
                payload: dupeBytes(alloc, raw[pos .. pos + size])?,
            })?;
            pos += size;
        }
        return stream;
    }
}

/// Severity level for `LoggingConsumer`.
pub enum ConsumerLogLevel: u8 {
    Trace,
    Debug,
    Info,
    Warn,
    Error,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Trace => "TRACE",
            .Debug => "DEBUG",
            .Info => "INFO",
            .Warn => "WARN",
            .Error => "ERROR",
        };
    }
}

/// Built-in log consumer that formats and captures container stdout/stderr lines
/// with configurable prefix and log levels (src/core/logs/consumer/logging_consumer.rs).
pub struct LoggingConsumer {
    stdout_level: ConsumerLogLevel = .Debug,
    stderr_level: ConsumerLogLevel = .Debug,
    prefix: ([]u8)? = null,
    captured: ManagedVec<[]u8> = ManagedVec<[]u8>.init(std.heap.page_allocator),

    pub static fn init(): LoggingConsumer {
        return LoggingConsumer{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.prefix) { freeBytes(alloc, p); _.prefix = null; }
        for (line of _.captured.items) freeBytes(alloc, line);
        _.captured.deinit();
    }

    pub fn withStdoutLevel(*_, lvl: ConsumerLogLevel): *LoggingConsumer {
        _.stdout_level = lvl;
        return _;
    }

    pub fn withStderrLevel(*_, lvl: ConsumerLogLevel): *LoggingConsumer {
        _.stderr_level = lvl;
        return _;
    }

    pub fn setPrefix(*_, alloc: std.mem.Allocator, prefix: []const u8): !void {
        if (old := _.prefix) freeBytes(alloc, old);
        _.prefix = dupeBytes(alloc, prefix)?;
    }

    pub fn accept(*_, alloc: std.mem.Allocator, frame: LogFrame): !void {
        const lvl = if (frame.isStdErr()) _.stderr_level else _.stdout_level;
        const pfx = _.prefix orelse "container";
        const line = std.fmt.allocPrint(alloc, "[{s}][{s}][{s}] {s}", .{
            lvl.asStr(), pfx, frame.source.asStr(), frame.payload,
        })?;
        if (_.captured.buf.len == 0) _.captured.alloc = alloc;
        _.captured.push(line)?;
    }

    pub fn capturedCount(): usize {
        return _.captured.items.len;
    }
}

/// Buffered stream of container log frames supporting substring search,
/// occurrence counting, and stdout/stderr extraction.
pub struct LogStream {
    frames: ManagedVec<LogFrame> = ManagedVec<LogFrame>.init(std.heap.page_allocator),

    pub static fn init(): LogStream {
        return LogStream{};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*f of _.frames.items) f.deinit(alloc);
        _.frames.deinit();
    }

    pub fn pushStdout(*_, alloc: std.mem.Allocator, msg: []const u8): !void {
        if (_.frames.buf.len == 0) _.frames.alloc = alloc;
        _.frames.push(LogFrame.stdout(alloc, msg)?)?;
    }

    pub fn pushStderr(*_, alloc: std.mem.Allocator, msg: []const u8): !void {
        if (_.frames.buf.len == 0) _.frames.alloc = alloc;
        _.frames.push(LogFrame.stderr(alloc, msg)?)?;
    }

    pub fn len(): usize {
        return _.frames.items.len;
    }

    /// Count how many times `needle` appears across frames matching `source`.
    pub fn countMatches(source: LogSource, needle: []const u8): usize {
        if (needle.len == 0) return 0;
        let matches: usize = 0;
        for (f of _.frames.items) {
            const src_ok = switch (source) {
                .StdOut => f.source == .StdOut,
                .StdErr => f.source == .StdErr,
                .BothStd => true,
            };
            if (!src_ok) continue;
            let search_pos: usize = 0;
            while (search_pos + needle.len <= f.payload.len) {
                if (idx := std.mem.indexOf(u8, f.payload[search_pos..], needle)) {
                    matches += 1;
                    search_pos += idx + needle.len;
                } else {
                    break;
                }
            }
        }
        return matches;
    }

    /// Concatenate all bytes from frames matching `source`.
    pub fn collectBytes(alloc: std.mem.Allocator, source: LogSource): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        errdefer buf.deinit();
        for (f of _.frames.items) {
            const src_ok = switch (source) {
                .StdOut => f.source == .StdOut,
                .StdErr => f.source == .StdErr,
                .BothStd => true,
            };
            if (src_ok) buf.appendSlice(f.payload)?;
        }
        return buf.toOwnedSlice();
    }

    /// Feed all frames in this stream into a `LoggingConsumer`.
    pub fn feedConsumer(alloc: std.mem.Allocator, consumer: *LoggingConsumer): !void {
        for (f of _.frames.items) {
            consumer.accept(alloc, f)?;
        }
    }
}
