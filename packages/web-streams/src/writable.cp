// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/writable.cp — WritableStream & DefaultWriter
// ============================================================================

const std = @import("std");
import { StreamError, WritableState } from "./errors.cp";
import { QueuingStrategy, StrategySnapshot } from "./strategy.cp";
import { ChunkQueue } from "./queue.cp";

pub type WritableWriteFn = fn (chunk: []const u8, ctx: usize) bool;
pub type WritableCloseFn = fn (ctx: usize) bool;
pub type WritableAbortFn = fn (reason: []const u8, ctx: usize) void;

pub struct UnderlyingSink {
    write: WritableWriteFn? = null,
    close: WritableCloseFn? = null,
    abort: WritableAbortFn? = null,
    ctx: usize = 0,

    fn setWrite(*_, cb: WritableWriteFn) {
        _.write = cb;
    }

    fn setClose(*_, cb: WritableCloseFn) {
        _.close = cb;
    }

    fn setAbort(*_, cb: WritableAbortFn) {
        _.abort = cb;
    }
}

pub struct WritableStream {
    allocator: std.mem.Allocator = undefined,
    state: WritableState = WritableState.Writable,
    close_requested: bool = false,
    locked: bool = false,
    backpressure: bool = false,
    auto_drain: bool = true,
    strategy: QueuingStrategy = QueuingStrategy{},
    queue: ChunkQueue = undefined,
    written_bytes: std.ArrayListUnmanaged(u8) = .{},
    stored_error: ([]u8)? = null,
    sink: UnderlyingSink = UnderlyingSink{},

    static fn init(allocator: std.mem.Allocator, strategy: QueuingStrategy): WritableStream {
        const bp = StrategySnapshot.init(strategy.high_water_mark, 0.0).appliesBackpressure();
        return WritableStream{
            allocator: allocator,
            state: WritableState.Writable,
            close_requested: false,
            locked: false,
            backpressure: bp,
            auto_drain: true,
            strategy: strategy,
            queue: ChunkQueue.init(allocator),
            written_bytes: .{},
            stored_error: null,
            sink: UnderlyingSink{},
        };
    }

    static fn initDefault(allocator: std.mem.Allocator): WritableStream {
        return WritableStream.init(allocator, QueuingStrategy{});
    }

    static fn initWithSink(
        allocator: std.mem.Allocator,
        sink: UnderlyingSink,
        strategy: QueuingStrategy,
    ): WritableStream {
        let ws = WritableStream.init(allocator, strategy);
        ws.sink = sink;
        return ws;
    }

    /// Creates a buffered WritableStream (`auto_drain = false`) where chunks stay queued until `drain()` is called,
    /// enabling deterministic backpressure and `writer.ready()` observation.
    static fn initBuffered(allocator: std.mem.Allocator, strategy: QueuingStrategy): WritableStream {
        let ws = WritableStream.init(allocator, strategy);
        ws.auto_drain = false;
        return ws;
    }

    fn deinit(*_) {
        _.queue.deinit();
        _.written_bytes.deinit(_.allocator);
        if (err_buf := _.stored_error) {
            _.allocator.free(err_buf);
            _.stored_error = null;
        }
    }

    fn isLocked(): bool {
        return _.locked;
    }

    fn isClosed(): bool {
        return _.state == WritableState.Closed;
    }

    fn isErrored(): bool {
        return _.state == WritableState.Errored || _.state == WritableState.Erroring;
    }

    fn isWritable(): bool {
        return _.state == WritableState.Writable && !_.close_requested;
    }

    fn errorReason(): []const u8 {
        if (err_buf := _.stored_error) {
            return err_buf;
        }
        return "";
    }

    fn collected(): []const u8 {
        return _.written_bytes.items;
    }

    fn queueLen(): usize {
        return _.queue.len();
    }

    /// WHATWG WritableStreamDefaultController.desiredSize:
    /// - Errored / Erroring => null
    /// - Closed => 0.0
    /// - Writable => highWaterMark - queueTotalSize
    fn desiredSize(): f64? {
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) return null;
        if (_.state == WritableState.Closed) return 0.0;
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        return snap.desiredSize();
    }

    fn isReady(): bool {
        if (_.state != WritableState.Writable || _.close_requested) return false;
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        return snap.hasCapacity();
    }

    fn updateBackpressure(*_) {
        if (_.state != WritableState.Writable) {
            _.backpressure = false;
            return;
        }
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        _.backpressure = snap.appliesBackpressure();
    }

    fn errorStream(*_, reason: []const u8) {
        if (_.state == WritableState.Closed || _.state == WritableState.Errored) return;
        _.state = WritableState.Errored;
        _.queue.clear();
        _.backpressure = false;
        if (old_err := _.stored_error) {
            _.allocator.free(old_err);
            _.stored_error = null;
        }
        if (reason.len > 0) {
            const copied = _.allocator.dupe(u8, reason) catch null;
            _.stored_error = copied;
        }
    }

    fn writeInternal(*_, chunk: []const u8): void ! StreamError {
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) {
            return StreamError.Errored;
        }
        if (_.state == WritableState.Closed || _.close_requested) {
            return StreamError.Closed;
        }
        const chunk_size = _.strategy.size(chunk)?;
        _.queue.enqueue(chunk, chunk_size)?;
        _.updateBackpressure();
        if (_.auto_drain) {
            * = _.drain()?;
        }
    }

    /// Drains all currently queued chunks into the underlying sink (or internal collector).
    fn drain(*_): usize ! StreamError {
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) {
            return StreamError.Errored;
        }
        let drained_bytes: usize = 0;
        while (chunk := _.queue.dequeueOwned()?) {
            defer _.allocator.free(chunk);
            if (write_cb := _.sink.write) {
                const ok = write_cb(chunk, _.sink.ctx);
                if (!ok) {
                    _.errorStream("underlying sink write failed");
                    return StreamError.SinkFailed;
                }
            } else {
                _.written_bytes.appendSlice(_.allocator, chunk) catch {
                    _.errorStream("out of memory");
                    return StreamError.OutOfMemory;
                };
            }
            drained_bytes += chunk.len;
        }
        _.updateBackpressure();
        return drained_bytes;
    }

    fn close(*_): void ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.closeInternal()?;
    }

    fn closeInternal(*_): void ! StreamError {
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) {
            return StreamError.Errored;
        }
        if (_.state == WritableState.Closed || _.close_requested) {
            return StreamError.Closed;
        }
        _.close_requested = true;
        if (!_.queue.isEmpty()) {
            * = _.drain()?;
        }
        if (close_cb := _.sink.close) {
            const ok = close_cb(_.sink.ctx);
            if (!ok) {
                _.errorStream("underlying sink close failed");
                return StreamError.SinkFailed;
            }
        }
        _.state = WritableState.Closed;
        _.backpressure = false;
    }

    fn abort(*_, reason: []const u8): void ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.abortInternal(reason);
    }

    fn abortInternal(*_, reason: []const u8) {
        if (_.state == WritableState.Closed || _.state == WritableState.Errored) {
            return;
        }
        _.state = WritableState.Erroring;
        _.queue.clear();
        if (abort_cb := _.sink.abort) {
            abort_cb(reason, _.sink.ctx);
        }
        _.errorStream(if (reason.len > 0) reason else "aborted");
    }

    fn getWriter(*_): WritableStreamDefaultWriter ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.locked = true;
        unsafe {
            const raw: *WritableStream! = _ as *WritableStream!;
            return WritableStreamDefaultWriter{
                stream: raw,
                released: false,
            };
        }
    }
}

pub struct WritableStreamDefaultWriter {
    stream: *WritableStream! = undefined,
    released: bool = true,

    fn isLocked(): bool {
        return !_.released;
    }

    fn isClosed(): bool {
        if (_.released) return false;
        unsafe {
            return _.stream.isClosed();
        }
    }

    fn ready(): bool {
        if (_.released) return false;
        unsafe {
            return _.stream.isReady();
        }
    }

    fn desiredSize(): f64? {
        if (_.released) return null;
        unsafe {
            return _.stream.desiredSize();
        }
    }

    fn write(*_, chunk: []const u8): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.writeInternal(chunk);
        }
    }

    fn close(*_): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.closeInternal();
        }
    }

    fn abort(*_, reason: []const u8): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            _.stream.abortInternal(reason);
        }
    }

    fn releaseLock(*_) {
        if (_.released) return;
        _.released = true;
        unsafe {
            _.stream.locked = false;
        }
    }
}
