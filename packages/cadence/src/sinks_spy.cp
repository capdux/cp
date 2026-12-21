// Spy sinks (`cadence::sinks::spy`): `SpyMetricSink` and `BufferedSpyMetricSink`.
// Emits metrics into a shared thread-safe `SyncQueue` so callers/tests can inspect
// exact StatsD datagram payloads in FIFO order.

const std = @import("std");
import { CadenceError } from "./types.cp";
import { ByteWriter, MultiLineWriter } from "./io.cp";
import { SyncQueue } from "./sync.cp";
import { MetricSink, SinkStats, SocketStats } from "./sinks_core.cp";

/// Receiver handle paired with `SpyMetricSink` or `BufferedSpyMetricSink`.
pub struct SpyReceiver {
    queue: *SyncQueue,
    allocator: std.mem.Allocator,

    /// Pops the next captured datagram payload, or returns `null` if empty.
    /// Caller owns the returned slice and must free it with `rx.freePayload(buf)`.
    pub fn tryRecv(*_): ([]u8)? {
        return _.queue.tryPop();
    }

    /// Frees a payload previously returned by `tryRecv()`.
    pub fn freePayload(payload: []u8) {
        unsafe { _.allocator.free(payload); }
    }

    /// Returns the number of captured datagrams waiting in the queue.
    pub fn pendingCount(*_): usize {
        return _.queue.count();
    }

    /// Returns true if no datagrams are currently queued.
    pub fn isEmpty(*_): bool {
        return _.queue.isEmpty();
    }
}

/// Unbuffered spy sink that forwards every emitted metric as an individual payload
/// into its paired `SpyReceiver` queue.
pub struct SpyMetricSink {
    allocator: std.mem.Allocator,
    queue: *SyncQueue,
    sock_stats: SocketStats,
    flushes: u64,

    /// Creates a `SpyMetricSink` with optional bounded queue capacity (`null` = unbounded).
    pub static fn init(alloc: std.mem.Allocator, capacity: usize?): !SpyMetricSink {
        let q = try unsafe { alloc.create(SyncQueue) };
        errdefer { unsafe { alloc.destroy(q); } }
        q.* = try SyncQueue.init(alloc, capacity);
        return SpyMetricSink{
            .allocator = alloc,
            .queue = q,
            .sock_stats = SocketStats.init(),
            .flushes = 0,
        };
    }

    /// Returns a `SpyReceiver` handle reading from this sink's queue.
    pub fn receiver(*_): SpyReceiver {
        return SpyReceiver{
            .queue = _.queue,
            .allocator = _.allocator,
        };
    }

    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        _.queue.pushCopy(metric) catch |e| {
            _.sock_stats.recordDropped(metric.len);
            return e;
        };
        _.sock_stats.recordSent(metric.len);
        return metric.len;
    }

    pub fn flush(*_): CadenceError!void {
        _.flushes += 1;
    }

    pub fn stats(*_): SinkStats {
        return SinkStats{
            .socket = _.sock_stats.snapshot(),
            .queue_len = _.queue.count(),
            .queue_dropped = _.queue.droppedCount(),
            .flush_count = _.flushes,
        };
    }

    pub fn deinit(*_) {
        _.queue.close();
        _.queue.deinit();
        unsafe { _.allocator.destroy(_.queue); }
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *SpyMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *SpyMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *SpyMetricSink = @ptrCast(@alignCast(ctx));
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

/// Internal adapter bridging `MultiLineWriter` to a `SyncQueue` for `BufferedSpyMetricSink`.
struct SpyQueueWriter {
    queue: *SyncQueue,
    sock_stats: *SocketStats,

    static fn writeBytes(ctx: *anyopaque, data: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *SpyQueueWriter = @ptrCast(@alignCast(ctx));
            ptr.queue.pushCopy(data) catch |e| {
                ptr.sock_stats.recordDropped(data.len);
                return e;
            };
            ptr.sock_stats.recordSent(data.len);
            return data.len;
        }
    }

    static fn flushBytes(_: *anyopaque): CadenceError!void {}

    fn asByteWriter(*_): ByteWriter {
        return ByteWriter{
            .ctx = _,
            .write_fn = writeBytes,
            .flush_fn = flushBytes,
        };
    }
}

/// Buffered spy sink that batches multiple newline-delimited metrics up to `buffer_size`
/// bytes via `MultiLineWriter` before pushing each batched datagram to `SpyReceiver`.
pub struct BufferedSpyMetricSink {
    allocator: std.mem.Allocator,
    queue: *SyncQueue,
    sock_stats: *SocketStats,
    adapter: *SpyQueueWriter,
    writer: MultiLineWriter,

    pub static fn init(
        alloc: std.mem.Allocator,
        queue_capacity: usize?,
        buffer_size: usize,
    ): !BufferedSpyMetricSink {
        let q = try unsafe { alloc.create(SyncQueue) };
        errdefer { unsafe { alloc.destroy(q); } }
        q.* = try SyncQueue.init(alloc, queue_capacity);
        errdefer q.deinit();

        let st = try unsafe { alloc.create(SocketStats) };
        errdefer { unsafe { alloc.destroy(st); } }
        st.* = SocketStats.init();

        let adapter = try unsafe { alloc.create(SpyQueueWriter) };
        errdefer { unsafe { alloc.destroy(adapter); } }
        adapter.* = SpyQueueWriter{
            .queue = q,
            .sock_stats = st,
        };

        const writer = try MultiLineWriter.init(alloc, adapter.asByteWriter(), buffer_size);
        return BufferedSpyMetricSink{
            .allocator = alloc,
            .queue = q,
            .sock_stats = st,
            .adapter = adapter,
            .writer = writer,
        };
    }

    pub fn receiver(*_): SpyReceiver {
        return SpyReceiver{
            .queue = _.queue,
            .allocator = _.allocator,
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

    pub fn stats(*_): SinkStats {
        return SinkStats{
            .socket = _.sock_stats.snapshot(),
            .queue_len = _.queue.count(),
            .queue_dropped = _.queue.droppedCount(),
            .flush_count = _.writer.flushCount(),
        };
    }

    pub fn deinit(*_) {
        _.writer.deinit();
        _.queue.close();
        _.queue.deinit();
        unsafe { _.allocator.destroy(_.adapter); }
        unsafe { _.allocator.destroy(_.sock_stats); }
        unsafe { _.allocator.destroy(_.queue); }
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *BufferedSpyMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *BufferedSpyMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *BufferedSpyMetricSink = @ptrCast(@alignCast(ctx));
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
