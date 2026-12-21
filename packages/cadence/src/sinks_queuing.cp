// Queuing metric sink (`cadence::sinks::queuing`): decouples metric producers
// from downstream I/O by buffering metrics in a `SyncQueue` with optional
// bounded capacity, error handler callback, and explicit or batched draining.

const std = @import("std");
import { CadenceError } from "./types.cp";
import { SyncQueue } from "./sync.cp";
import { MetricSink, SinkStats } from "./sinks_core.cp";

/// Callback invoked when forwarding a queued metric to the wrapped sink fails.
pub type SinkErrorHandler = *const fn (ctx: *anyopaque?, err: CadenceError) void;

/// Builder for configuring a `QueuingMetricSink`.
pub struct QueuingMetricSinkBuilder {
    wrapped: MetricSink,
    capacity: usize?,
    error_handler: SinkErrorHandler?,
    error_ctx: *anyopaque?,
    auto_flush_on_drain: bool,

    pub static fn init(wrapped: MetricSink): QueuingMetricSinkBuilder {
        return QueuingMetricSinkBuilder{
            .wrapped = wrapped,
            .capacity = null,
            .error_handler = null,
            .error_ctx = null,
            .auto_flush_on_drain = true,
        };
    }

    /// Sets an upper bound on the number of queued metrics before `QueueFull` is returned.
    pub fn withCapacity(*_, cap: usize): *QueuingMetricSinkBuilder {
        _.capacity = cap;
        return _;
    }

    /// Registers an error callback invoked when the wrapped sink returns an error during drain.
    pub fn withErrorHandler(*_, handler: SinkErrorHandler, ctx: *anyopaque?): *QueuingMetricSinkBuilder {
        _.error_handler = handler;
        _.error_ctx = ctx;
        return _;
    }

    /// Controls whether `drainAll()` automatically calls `wrapped.flush()` after draining.
    pub fn withAutoFlush(*_, enabled: bool): *QueuingMetricSinkBuilder {
        _.auto_flush_on_drain = enabled;
        return _;
    }

    /// Constructs the `QueuingMetricSink`.
    pub fn build(alloc: std.mem.Allocator): !QueuingMetricSink {
        return QueuingMetricSink.initFull(
            alloc,
            _.wrapped,
            _.capacity,
            _.error_handler,
            _.error_ctx,
            _.auto_flush_on_drain,
        );
    }
}

/// Metric sink wrapper that enqueues emitted metrics into a thread-safe `SyncQueue`
/// and forwards them to a wrapped `MetricSink` on drain/flush.
pub struct QueuingMetricSink {
    allocator: std.mem.Allocator,
    wrapped: MetricSink,
    queue: SyncQueue,
    error_handler: SinkErrorHandler?,
    error_ctx: *anyopaque?,
    auto_flush_on_drain: bool,
    forwarded_count: u64,
    error_count: u64,

    pub static fn fromSink(alloc: std.mem.Allocator, wrapped: MetricSink): !QueuingMetricSink {
        return QueuingMetricSink.initFull(alloc, wrapped, null, null, null, true);
    }

    pub static fn withCapacity(alloc: std.mem.Allocator, wrapped: MetricSink, capacity: usize): !QueuingMetricSink {
        return QueuingMetricSink.initFull(alloc, wrapped, capacity, null, null, true);
    }

    pub static fn builder(wrapped: MetricSink): QueuingMetricSinkBuilder {
        return QueuingMetricSinkBuilder.init(wrapped);
    }

    pub static fn initFull(
        alloc: std.mem.Allocator,
        wrapped: MetricSink,
        capacity: usize?,
        error_handler: SinkErrorHandler?,
        error_ctx: *anyopaque?,
        auto_flush_on_drain: bool,
    ): !QueuingMetricSink {
        const q = try SyncQueue.init(alloc, capacity);
        return QueuingMetricSink{
            .allocator = alloc,
            .wrapped = wrapped,
            .queue = q,
            .error_handler = error_handler,
            .error_ctx = error_ctx,
            .auto_flush_on_drain = auto_flush_on_drain,
            .forwarded_count = 0,
            .error_count = 0,
        };
    }

    /// Non-blocking emit: copies `metric` into the internal queue.
    /// Returns `CadenceError.QueueFull` if bounded capacity is exceeded.
    pub fn emit(*_, metric: []const u8): CadenceError!usize {
        try _.queue.pushCopy(metric);
        return metric.len;
    }

    /// Drains a single queued metric to the wrapped sink.
    /// Returns `true` if an item was popped and processed, `false` if the queue was empty.
    pub fn drainOne(*_): bool {
        const item = _.queue.tryPop() ?? return false;
        defer { unsafe { _.allocator.free(item); } }

        * = _.wrapped.emit(item) catch |e| {
            _.error_count += 1;
            if (cb := _.error_handler) {
                cb(_.error_ctx, e);
            }
            return true;
        };
        _.forwarded_count += 1;
        return true;
    }

    /// Drains up to `max_items` queued metrics to the wrapped sink, returning how many were processed.
    pub fn drainBatch(*_, max_items: usize): usize {
        let processed: usize = 0;
        while (processed < max_items) {
            if (!_.drainOne()) break;
            processed += 1;
        }
        return processed;
    }

    /// Drains all currently queued metrics to the wrapped sink and optionally flushes it.
    pub fn drainAll(*_): usize {
        let processed: usize = 0;
        while (_.drainOne()) {
            processed += 1;
        }
        if (_.auto_flush_on_drain) {
            _.wrapped.flush() catch |e| {
                _.error_count += 1;
                if (cb := _.error_handler) {
                    cb(_.error_ctx, e);
                }
            };
        }
        return processed;
    }

    /// Drains all queued metrics and flushes the wrapped sink.
    pub fn flush(*_): CadenceError!void {
        * = _.drainAll();
        try _.wrapped.flush();
    }

    /// Returns combined statistics from the wrapped sink and internal queue.
    pub fn stats(*_): SinkStats {
        let s = _.wrapped.stats();
        s.queue_len = _.queue.count();
        s.queue_dropped = _.queue.droppedCount();
        return s;
    }

    /// Returns the number of metrics currently waiting in the queue.
    pub fn queuedCount(*_): usize {
        return _.queue.count();
    }

    /// Returns total metrics successfully forwarded to the wrapped sink.
    pub fn forwardedCount(): u64 {
        return _.forwarded_count;
    }

    /// Returns total errors encountered while forwarding to the wrapped sink.
    pub fn errorCount(): u64 {
        return _.error_count;
    }

    /// Closes the queue and drains all remaining metrics before freeing resources.
    pub fn deinit(*_) {
        _.queue.close();
        * = _.drainAll();
        _.queue.deinit();
    }

    static fn vtableEmit(ctx: *anyopaque, metric: []const u8): CadenceError!usize {
        unsafe {
            let ptr: *QueuingMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.emit(metric);
        }
    }

    static fn vtableFlush(ctx: *anyopaque): CadenceError!void {
        unsafe {
            let ptr: *QueuingMetricSink = @ptrCast(@alignCast(ctx));
            return ptr.flush();
        }
    }

    static fn vtableStats(ctx: *anyopaque): SinkStats {
        unsafe {
            let ptr: *QueuingMetricSink = @ptrCast(@alignCast(ctx));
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
