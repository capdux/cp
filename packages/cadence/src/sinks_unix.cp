// Unix domain datagram sinks (`cadence::sinks::unix`): `UnixMetricSink` and
// `BufferedUnixMetricSink`, supporting configurable socket paths, transport hooks,
// and MTU-safe multi-line batching.

const std = @import("std");
import { CadenceError } from "./types.cp";
import { ByteWriter, MultiLineWriter } from "./io.cp";
import { MetricSink, SinkStats, SocketStats } from "./sinks_core.cp";

pub const DEFAULT_UNIX_BUFFER_SIZE: usize = 512;
pub const MAX_UNIX_PATH_LEN: usize = 104;

/// Optional transport callback for Unix domain datagram delivery.
pub type UnixTransportFn = *const fn (ctx: *anyopaque?, socket_path: []const u8, data: []const u8) CadenceError!usize;

/// Unbuffered Unix domain datagram metric sink.
pub struct UnixMetricSink {
    allocator: std.mem.Allocator,
    path: []u8,
    transport_fn: UnixTransportFn?,
    transport_ctx: *anyopaque?,
    sock_stats: SocketStats,
    flushes: u64,
    open: bool,

    pub static fn init(alloc: std.mem.Allocator, socket_path: []const u8): !UnixMetricSink {
        if (socket_path.len == 0 || socket_path.len > MAX_UNIX_PATH_LEN) {
            return CadenceError.InvalidAddress;
        }
        const dup = try unsafe { alloc.dupe(u8, socket_path) };
        return UnixMetricSink{
            .allocator = alloc,
            .path = dup,
            .transport_fn = null,
            .transport_ctx = null,
            .sock_stats = SocketStats.init(),
            .flushes = 0,
            .open = true,
        };
    }

    pub static fn withTransport(
        alloc: std.mem.Allocator,
        socket_path: []const u8,
        cb: UnixTransportFn,
        ctx: *anyopaque?,
    ): !UnixMetricSink {
        let sink = try UnixMetricSink.init(alloc, socket_path);
        sink.transport_fn = cb;
        sink.transport_ctx = ctx;
        return sink;
    }

    pub fn socketPath(): []const u8 {
        return _.path;
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        if (!_.open) {
            _.sock_stats.recordDropped(metric.len);
            return CadenceError.Disconnected;
        }
        if (cb := _.transport_fn) {
            const sent = cb(_.transport_ctx, _.path, metric) catch |e| {
                _.sock_stats.recordDropped(metric.len);
                return e;
            };
            _.sock_stats.recordSent(sent);
            return sent;
        }
        _.sock_stats.recordSent(metric.len);
        return metric.len;
    }

    pub fn flush(*_): CadenceError!void {
        _.flushes += 1;
    }

    pub fn stats(): SinkStats {
        return SinkStats{
            .socket = _.sock_stats.snapshot(),
            .queue_len = 0,
            .queue_dropped = 0,
            .flush_count = _.flushes,
        };
    }

    pub fn close(*_) {
        _.open = false;
    }

    pub fn deinit(*_) {
        _.open = false;
        unsafe { _.allocator.free(_.path); }
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *UnixMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *UnixMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *UnixMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.stats();
        }
    }

    pub fn asSink(*_): MetricSink {
        return MetricSink{
            .ctx = _,
            .emit_fn = vtableEmit,
            .flush_fn = vtableFlush,
            .stats_fn = vtableStats,
        };
    }
}

struct UnixWriterAdapter {
    sink: *UnixMetricSink,

    static fn writeBytes(ctx: *anyopaque, data: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *UnixWriterAdapter = @ptrCast(@alignCast(ctx));
            return ptr.sink.emit(data);
        }
    }

    static fn flushBytes(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *UnixWriterAdapter = @ptrCast(@alignCast(ctx));
            return ptr.sink.flush();
        }
    }

    fn asByteWriter(*_): ByteWriter {
        return ByteWriter{
            .ctx = _,
            .write_fn = writeBytes,
            .flush_fn = flushBytes,
        };
    }
}

/// Buffered Unix domain datagram sink that batches multiple newline-delimited metrics
/// into a single datagram up to `capacity` bytes (default 512).
pub struct BufferedUnixMetricSink {
    allocator: std.mem.Allocator,
    unix: *UnixMetricSink,
    adapter: *UnixWriterAdapter,
    writer: MultiLineWriter,

    pub static fn init(alloc: std.mem.Allocator, socket_path: []const u8): !BufferedUnixMetricSink {
        return BufferedUnixMetricSink.withCapacity(alloc, socket_path, DEFAULT_UNIX_BUFFER_SIZE, null, null);
    }

    pub static fn withCapacity(
        alloc: std.mem.Allocator,
        socket_path: []const u8,
        capacity: usize,
        transport_fn: UnixTransportFn?,
        transport_ctx: *anyopaque?,
    ): !BufferedUnixMetricSink {
        let unix = try unsafe { alloc.create(UnixMetricSink) };
        errdefer { unsafe { alloc.destroy(unix); } }
        unix.* = try UnixMetricSink.init(alloc, socket_path);
        errdefer unix.deinit();
        unix.transport_fn = transport_fn;
        unix.transport_ctx = transport_ctx;

        let adapter = try unsafe { alloc.create(UnixWriterAdapter) };
        errdefer { unsafe { alloc.destroy(adapter); } }
        adapter.* = UnixWriterAdapter{ .sink = unix };

        const writer = try MultiLineWriter.init(alloc, adapter.asByteWriter(), capacity);
        return BufferedUnixMetricSink{
            .allocator = alloc,
            .unix = unix,
            .adapter = adapter,
            .writer = writer,
        };
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        return _.writer.writeMetricLine(metric);
    }

    pub fn flush(*_): CadenceError!void {
        try _.writer.flush();
    }

    pub fn bufferedLen(): usize {
        return _.writer.bufferedLen();
    }

    pub fn stats(): SinkStats {
        let s = _.unix.stats();
        s.flush_count = _.writer.flushCount();
        return s;
    }

    pub fn deinit(*_) {
        _.writer.deinit();
        _.unix.deinit();
        unsafe { _.allocator.destroy(_.adapter); }
        unsafe { _.allocator.destroy(_.unix); }
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *BufferedUnixMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *BufferedUnixMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *BufferedUnixMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.stats();
        }
    }

    pub fn asSink(*_): MetricSink {
        return MetricSink{
            .ctx = _,
            .emit_fn = vtableEmit,
            .flush_fn = vtableFlush,
            .stats_fn = vtableStats,
        };
    }
}
