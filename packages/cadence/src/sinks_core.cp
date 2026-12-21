// Core sink abstractions, atomic socket/sink statistics, and built-in test/nop sinks (`cadence::sinks::core`).

const std = @import("std");
import { CadenceError, MetricError, ErrorKind } from "./types.cp";

/// Snapshot of datagram / socket transmission counters.
pub struct SocketStatsSnapshot {
    pub packets_sent: u64,
    pub bytes_sent: u64,
    pub packets_dropped: u64,
    pub bytes_dropped: u64,
    pub packets_blocked: u64,
    pub bytes_blocked: u64,

    pub static fn zero(): SocketStatsSnapshot {
        return SocketStatsSnapshot{
            .packets_sent = 0,
            .bytes_sent = 0,
            .packets_dropped = 0,
            .bytes_dropped = 0,
            .packets_blocked = 0,
            .bytes_blocked = 0,
        };
    }

    pub fn totalPacketsAttempted(): u64 {
        return _.packets_sent + _.packets_dropped + _.packets_blocked;
    }

    pub fn totalBytesAttempted(): u64 {
        return _.bytes_sent + _.bytes_dropped + _.bytes_blocked;
    }
}

/// Atomic counters tracking packets and bytes sent, dropped, or blocked by a socket sink.
pub struct SocketStats {
    packets_sent: std.atomic.Value(u64),
    bytes_sent: std.atomic.Value(u64),
    packets_dropped: std.atomic.Value(u64),
    bytes_dropped: std.atomic.Value(u64),
    packets_blocked: std.atomic.Value(u64),
    bytes_blocked: std.atomic.Value(u64),

    pub static fn init(): SocketStats {
        return SocketStats{
            .packets_sent = std.atomic.Value(u64).init(0),
            .bytes_sent = std.atomic.Value(u64).init(0),
            .packets_dropped = std.atomic.Value(u64).init(0),
            .bytes_dropped = std.atomic.Value(u64).init(0),
            .packets_blocked = std.atomic.Value(u64).init(0),
            .bytes_blocked = std.atomic.Value(u64).init(0),
        };
    }

    pub fn recordSent(*_, byte_count: usize) {
        * = _.packets_sent.fetchAdd(1, .monotonic);
        * = _.bytes_sent.fetchAdd(@intCast(byte_count), .monotonic);
    }

    pub fn recordDropped(*_, byte_count: usize) {
        * = _.packets_dropped.fetchAdd(1, .monotonic);
        * = _.bytes_dropped.fetchAdd(@intCast(byte_count), .monotonic);
    }

    pub fn recordBlocked(*_, byte_count: usize) {
        * = _.packets_blocked.fetchAdd(1, .monotonic);
        * = _.bytes_blocked.fetchAdd(@intCast(byte_count), .monotonic);
    }

    pub fn snapshot(): SocketStatsSnapshot {
        return SocketStatsSnapshot{
            .packets_sent = _.packets_sent.load(.monotonic),
            .bytes_sent = _.bytes_sent.load(.monotonic),
            .packets_dropped = _.packets_dropped.load(.monotonic),
            .bytes_dropped = _.bytes_dropped.load(.monotonic),
            .packets_blocked = _.packets_blocked.load(.monotonic),
            .bytes_blocked = _.bytes_blocked.load(.monotonic),
        };
    }

    pub fn reset(*_) {
        _.packets_sent.store(0, .monotonic);
        _.bytes_sent.store(0, .monotonic);
        _.packets_dropped.store(0, .monotonic);
        _.bytes_dropped.store(0, .monotonic);
        _.packets_blocked.store(0, .monotonic);
        _.bytes_blocked.store(0, .monotonic);
    }
}

/// High-level statistics reported by any `MetricSink` implementation.
pub struct SinkStats {
    pub socket: SocketStatsSnapshot,
    pub queue_len: usize,
    pub queue_dropped: u64,
    pub flush_count: u64,

    pub static fn zero(): SinkStats {
        return SinkStats{
            .socket = SocketStatsSnapshot.zero(),
            .queue_len = 0,
            .queue_dropped = 0,
            .flush_count = 0,
        };
    }

    pub static fn fromSocket(sock: SocketStatsSnapshot): SinkStats {
        return SinkStats{
            .socket = sock,
            .queue_len = 0,
            .queue_dropped = 0,
            .flush_count = 0,
        };
    }
}

/// Polymorphic StatsD metric sink interface (mirrors `cadence::MetricSink`).
pub struct MetricSink {
    pub ctx: *anyopaque,
    pub emit_fn: *const fn (ctx: *anyopaque, metric: []const u8) CadenceError!usize,
    pub flush_fn: *const fn (ctx: *anyopaque) CadenceError!void,
    pub stats_fn: *const fn (ctx: *anyopaque) SinkStats,

    /// Emits a formatted StatsD metric string to the sink, returning bytes written.
    pub fn emit(metric: []const u8): CadenceError!usize {
        return _.emit_fn(_.ctx, metric);
    }

    /// Flushes any buffered metrics in the sink.
    pub fn flush(): CadenceError!void {
        try _.flush_fn(_.ctx);
    }

    /// Returns a snapshot of sink transmission statistics.
    pub fn stats(): SinkStats {
        return _.stats_fn(_.ctx);
    }
}

/// No-op metric sink that silently discards all emitted metrics.
pub struct NopMetricSink {
    emitted: u64,

    pub static fn init(): NopMetricSink {
        return NopMetricSink{ .emitted = 0 };
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        _.emitted += 1;
        return metric.len;
    }

    pub fn flush(*_): CadenceError!void {}

    pub fn stats(): SinkStats {
        return SinkStats.zero();
    }

    pub fn emittedCount(): u64 {
        return _.emitted;
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *NopMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *NopMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *NopMetricSink = @ptrCast(@alignCast(ctx));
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

/// Deterministic error-injecting sink (mirrors `cadence::test::ErrorMetricSink`).
pub struct ErrorMetricSink {
    err_kind: ErrorKind,
    fail_on_emit: bool,
    fail_on_flush: bool,
    attempts: u64,

    pub static fn init(kind: ErrorKind): ErrorMetricSink {
        return ErrorMetricSink{
            .err_kind = kind,
            .fail_on_emit = true,
            .fail_on_flush = true,
            .attempts = 0,
        };
    }

    pub static fn alwaysIoError(): ErrorMetricSink {
        return ErrorMetricSink.init(ErrorKind.IoError);
    }

    fn toError(): CadenceError {
        return switch (_.err_kind) {
            .InvalidInput => CadenceError.InvalidInput,
            .IoError => CadenceError.IoError,
            .QueueFull => CadenceError.QueueFull,
            .Disconnected => CadenceError.Disconnected,
            .EncodingError => CadenceError.EncodingError,
            .InvalidAddress => CadenceError.InvalidAddress,
        };
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        _.attempts += 1;
        if (_.fail_on_emit) {
            return _.toError();
        }
        return metric.len;
    }

    pub fn flush(*_): CadenceError!void {
        if (_.fail_on_flush) {
            return _.toError();
        }
    }

    pub fn stats(): SinkStats {
        return SinkStats.zero();
    }

    pub fn attemptCount(): u64 {
        return _.attempts;
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *ErrorMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *ErrorMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *ErrorMetricSink = @ptrCast(@alignCast(ctx));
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

/// In-memory capturing sink that stores every emitted StatsD metric line for inspection.
pub struct MemoryMetricSink {
    allocator: std.mem.Allocator,
    entries: std.ArrayList([]u8),
    sock_stats: SocketStats,
    flushes: u64,

    pub static fn init(alloc: std.mem.Allocator): MemoryMetricSink {
        return MemoryMetricSink{
            .allocator = alloc,
            .entries = .empty,
            .sock_stats = SocketStats.init(),
            .flushes = 0,
        };
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        const dup = unsafe { _.allocator.dupe(u8, metric) } catch return CadenceError.OutOfMemory;
        _.entries.append(_.allocator, dup) catch {
            unsafe { _.allocator.free(dup); }
            return CadenceError.OutOfMemory;
        };
        _.sock_stats.recordSent(metric.len);
        return metric.len;
    }

    pub fn flush(*_): CadenceError!void {
        _.flushes += 1;
    }

    pub fn stats(): SinkStats {
        return SinkStats{
            .socket = _.sock_stats.snapshot(),
            .queue_len = _.entries.items.len,
            .queue_dropped = 0,
            .flush_count = _.flushes,
        };
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn get(index: usize): ([]const u8)? {
        if (index >= _.entries.items.len) return null;
        return _.entries.items[index];
    }

    pub fn last(): ([]const u8)? {
        if (_.entries.items.len == 0) return null;
        return _.entries.items[_.entries.items.len - 1];
    }

    pub fn clear(*_) {
        for (i of 0.._.entries.items.len) {
            unsafe { _.allocator.free(_.entries.items[i]); }
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn deinit(*_) {
        _.clear();
        _.entries.deinit(_.allocator);
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *MemoryMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *MemoryMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *MemoryMetricSink = @ptrCast(@alignCast(ctx));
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
