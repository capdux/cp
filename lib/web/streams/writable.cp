// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/writable.cp — WritableStream, Controller & DefaultWriter
// ============================================================================

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { StreamError, WritableState, AbortSignal } from "./errors.cp";
import { QueuingStrategy, StrategySnapshot } from "./strategy.cp";
import { ChunkQueue } from "./queue.cp";

pub type WritableWriteFn = fn (chunk: []const u8, ctx: usize) bool;
pub type WritableCloseFn = fn (ctx: usize) bool;
pub type WritableAbortFn = fn (reason: []const u8, ctx: usize) void;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PendingAbortState {
    None,
    InitiatedErroring,
    AlreadyErroring,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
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

/// WHATWG WritableStreamDefaultController
pub struct WritableStreamDefaultController {
    stream: *WritableStream! = undefined,

    fn desiredSize(): f64? {
        unsafe {
            return _.stream.desiredSize();
        }
    }

    fn errorStream(*_, reason: []const u8) {
        unsafe {
            _.stream.startErroring(reason);
        }
    }

    fn signal(*_): *AbortSignal! {
        unsafe {
            return (*_.stream.controller_signal) as *AbortSignal!;
        }
    }
}

pub struct WritableStream {
    allocator: std.mem.Allocator = undefined,
    state: WritableState = WritableState.Writable,
    close_requested: bool = false,
    in_flight_write: bool = false,
    in_flight_close: bool = false,
    start_pending: bool = false,
    pending_abort: PendingAbortState = PendingAbortState.None,
    pending_abort_reason: ([]u8)? = null,
    locked: bool = false,
    backpressure: bool = false,
    auto_drain: bool = true,
    strategy: QueuingStrategy = QueuingStrategy{},
    queue: ChunkQueue = undefined,
    written_bytes: OwnedBytes = undefined,
    stored_error: ([]u8)? = null,
    controller_signal: AbortSignal = AbortSignal{},
    sink: UnderlyingSink = UnderlyingSink{},

    static fn init(allocator: std.mem.Allocator, strategy: QueuingStrategy): WritableStream {
        const bp = StrategySnapshot.init(strategy.high_water_mark, 0.0).appliesBackpressure();
        return WritableStream{
            allocator: allocator,
            state: WritableState.Writable,
            close_requested: false,
            in_flight_write: false,
            in_flight_close: false,
            start_pending: false,
            pending_abort: PendingAbortState.None,
            pending_abort_reason: null,
            locked: false,
            backpressure: bp,
            auto_drain: true,
            strategy: strategy,
            queue: ChunkQueue.init(allocator),
            written_bytes: OwnedBytes.init(allocator),
            stored_error: null,
            controller_signal: AbortSignal.init(allocator),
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
        _.written_bytes.deinit();
        _.controller_signal.deinit();
        if (err_buf := _.stored_error) {
            unsafe {
                _.allocator.free(err_buf);
            }
            _.stored_error = null;
        }
        if (abort_buf := _.pending_abort_reason) {
            unsafe {
                _.allocator.free(abort_buf);
            }
            _.pending_abort_reason = null;
        }
    }

    fn controller(*_): WritableStreamDefaultController {
        unsafe {
            return WritableStreamDefaultController{ stream: _ as *WritableStream! };
        }
    }

    fn isLocked(): bool {
        return _.locked;
    }

    fn isClosed(): bool {
        return _.state == WritableState.Closed;
    }

    fn isErroring(): bool {
        return _.state == WritableState.Erroring;
    }

    fn isErrored(): bool {
        return _.state == WritableState.Errored || _.state == WritableState.Erroring;
    }

    fn isStrictlyErrored(): bool {
        return _.state == WritableState.Errored;
    }

    fn isWritable(): bool {
        return _.state == WritableState.Writable && !_.close_requested;
    }

    fn hasPendingAbort(): bool {
        return _.pending_abort != PendingAbortState.None;
    }

    fn hasInFlightWrite(): bool {
        return _.in_flight_write;
    }

    fn hasInFlightClose(): bool {
        return _.in_flight_close;
    }

    fn hasBackpressure(): bool {
        return _.backpressure;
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

    fn setStoredError(*_, reason: []const u8) {
        if (old_err := _.stored_error) {
            unsafe {
                _.allocator.free(old_err);
            }
            _.stored_error = null;
        }
        if (reason.len > 0) {
            const copied = unsafe { _.allocator.dupe(u8, reason) } catch null;
            _.stored_error = copied;
        }
    }

    fn clearPendingAbort(*_) {
        _.pending_abort = PendingAbortState.None;
        if (buf := _.pending_abort_reason) {
            unsafe {
                _.allocator.free(buf);
            }
            _.pending_abort_reason = null;
        }
    }

    /// WHATWG WritableStreamStartErroring:
    /// Enters `Erroring` state; if no start or in-flight write/close barrier is active,
    /// immediately transitions to `Errored` via `finishErroring()`.
    fn startErroring(*_, reason: []const u8) {
        if (_.state != WritableState.Writable) return;
        _.state = WritableState.Erroring;
        _.backpressure = false;
        _.setStoredError(reason);
        if (!_.start_pending && !_.in_flight_write && !_.in_flight_close) {
            _.finishErroring();
        }
    }

    /// WHATWG WritableStreamFinishErroring:
    /// Completes transition from `Erroring` -> `Errored` once all in-flight barriers clear.
    fn finishErroring(*_) {
        if (_.state != WritableState.Erroring) return;
        if (_.start_pending || _.in_flight_write || _.in_flight_close) return;

        _.state = WritableState.Errored;
        _.queue.clear();
        _.backpressure = false;

        if (_.pending_abort == PendingAbortState.InitiatedErroring) {
            const abort_reason = _.pending_abort_reason ?? _.errorReason();
            if (abort_cb := _.sink.abort) {
                abort_cb(abort_reason, _.sink.ctx);
            }
            _.clearPendingAbort();
        } else if (_.pending_abort == PendingAbortState.AlreadyErroring) {
            // Stream was already erroring before abort(); do not invoke sink.abort
            _.clearPendingAbort();
        }
    }

    /// Direct error helper (preserves backward compatibility while honoring the two-phase state machine).
    fn errorStream(*_, reason: []const u8) {
        if (_.state == WritableState.Closed || _.state == WritableState.Errored) return;
        if (_.state == WritableState.Writable) {
            _.startErroring(reason);
        } else if (_.state == WritableState.Erroring) {
            _.finishErroring();
        }
    }

    /// Marks an asynchronous write operation as in-flight (for race state machine control).
    fn beginInFlightWrite(*_): void ! StreamError {
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) {
            return StreamError.Errored;
        }
        if (_.state == WritableState.Closed || _.close_requested) {
            return StreamError.Closed;
        }
        _.in_flight_write = true;
    }

    /// Settles an in-flight write operation according to WHATWG WritableStreamFinishInFlightWrite(WithError).
    fn finishInFlightWrite(*_, ok: bool): void ! StreamError {
        _.in_flight_write = false;
        if (!ok) {
            if (_.state == WritableState.Writable) {
                _.startErroring("underlying sink write failed");
            } else if (_.state == WritableState.Erroring) {
                _.finishErroring();
            }
            return StreamError.SinkFailed;
        }
        if (_.state == WritableState.Erroring) {
            _.finishErroring();
            return StreamError.Errored;
        }
        _.updateBackpressure();
    }

    /// Marks an asynchronous close operation as in-flight (for race state machine control).
    fn beginInFlightClose(*_): void ! StreamError {
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) {
            return StreamError.Errored;
        }
        if (_.state == WritableState.Closed) {
            return StreamError.Closed;
        }
        _.close_requested = true;
        _.in_flight_close = true;
    }

    /// Settles an in-flight close operation according to WHATWG WritableStreamFinishInFlightClose(WithError).
    /// Key WHATWG invariant: if close fulfills even while `Erroring` (e.g. abort() raced closing),
    /// the stream becomes `Closed`, stored error is cleared, and sink.abort is NOT called.
    fn finishInFlightClose(*_, ok: bool): void ! StreamError {
        _.in_flight_close = false;
        if (ok) {
            if (_.state == WritableState.Erroring) {
                if (old_err := _.stored_error) {
                    unsafe {
                        _.allocator.free(old_err);
                    }
                    _.stored_error = null;
                }
            }
            _.clearPendingAbort();
            _.state = WritableState.Closed;
            _.backpressure = false;
            return;
        }
        // Close rejected
        if (_.state == WritableState.Writable) {
            _.startErroring("underlying sink close failed");
        } else if (_.state == WritableState.Erroring) {
            // Close failed while abort was pending -> reject pending abort without calling sink.abort
            _.clearPendingAbort();
            _.finishErroring();
        }
        return StreamError.SinkFailed;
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
            defer {
                unsafe {
                    _.allocator.free(chunk);
                }
            }
            if (write_cb := _.sink.write) {
                _.in_flight_write = true;
                const ok = write_cb(chunk, _.sink.ctx);
                _.finishInFlightWrite(ok)?;
            } else {
                _.written_bytes.appendSlice(chunk) catch {
                    _.startErroring("out of memory");
                    return StreamError.OutOfMemory;
                };
            }
            drained_bytes += chunk.len;
            if (_.state != WritableState.Writable) {
                break;
            }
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
        if (_.state == WritableState.Errored || _.state == WritableState.Erroring) {
            return StreamError.Errored;
        }
        if (close_cb := _.sink.close) {
            _.in_flight_close = true;
            const ok = close_cb(_.sink.ctx);
            _.finishInFlightClose(ok)?;
        } else {
            _.state = WritableState.Closed;
            _.backpressure = false;
        }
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
        // Reuse existing pending abort if one is already in flight
        if (_.pending_abort != PendingAbortState.None) {
            return;
        }
        const effective = if (reason.len > 0) reason else "aborted";
        _.controller_signal.abort(effective);

        if (_.state == WritableState.Writable) {
            _.pending_abort = PendingAbortState.InitiatedErroring;
            if (old_buf := _.pending_abort_reason) {
                unsafe {
                    _.allocator.free(old_buf);
                }
                _.pending_abort_reason = null;
            }
            _.pending_abort_reason = unsafe { _.allocator.dupe(u8, effective) } catch null;
            _.startErroring(effective);
        } else if (_.state == WritableState.Erroring) {
            _.pending_abort = PendingAbortState.AlreadyErroring;
        }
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
