// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/transform.cp — TransformStream, Controller & IdentityTransformStream
// ============================================================================

const std = @import("std");
import { StreamError, ReadableState, WritableState, StreamReadResult } from "./errors.cp";
import { QueuingStrategy } from "./strategy.cp";
import { ReadableStream } from "./readable.cp";
import { WritableStream } from "./writable.cp";

pub type TransformFn = fn (chunk: []const u8, controller: *TransformStreamController, ctx: usize) bool;
pub type TransformFlushFn = fn (controller: *TransformStreamController, ctx: usize) bool;
pub type TransformCancelFn = fn (reason: []const u8, ctx: usize) void;

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Transformer {
    transform: TransformFn? = null,
    flush: TransformFlushFn? = null,
    cancel: TransformCancelFn? = null,
    ctx: usize = 0,

    fn setTransform(*_, cb: TransformFn) {
        _.transform = cb;
    }

    fn setFlush(*_, cb: TransformFlushFn) {
        _.flush = cb;
    }

    fn setCancel(*_, cb: TransformCancelFn) {
        _.cancel = cb;
    }
}

pub struct TransformStreamController {
    readable: *ReadableStream! = undefined,
    writable: (*WritableStream!)? = null,
    transform_stream: (*TransformStream!)? = null,

    fn enqueue(*_, chunk: []const u8): void ! StreamError {
        unsafe {
            _.readable.enqueue(chunk)?;
            if (ts := _.transform_stream) {
                ts.syncBackpressure();
            }
        }
    }

    /// WHATWG TransformStreamDefaultControllerTerminate:
    /// Closes the readable side and errors the writable side with a TypeError/termination reason.
    fn terminate(*_): void ! StreamError {
        unsafe {
            if (_.readable.isReadable() && !_.readable.close_requested) {
                _.readable.close()?;
            }
            if (ws := _.writable) {
                if (ws.isWritable() || ws.isErroring()) {
                    ws.errorStream("transform stream terminated");
                }
            }
            if (ts := _.transform_stream) {
                ts.setBackpressure(false);
            }
        }
    }

    /// WHATWG TransformStreamDefaultControllerError:
    /// Propagates the error to BOTH readable and writable sides.
    fn errorStream(*_, reason: []const u8) {
        unsafe {
            _.readable.errorStream(reason);
            if (ws := _.writable) {
                ws.errorStream(reason);
            }
            if (ts := _.transform_stream) {
                ts.setBackpressure(false);
            }
        }
    }

    fn desiredSize(): f64? {
        unsafe {
            return _.readable.desiredSize();
        }
    }
}

fn transformReadablePullHook(stream: *ReadableStream, ctx: usize): bool {
    * = stream;
    if (ctx == 0) return true;
    unsafe {
        const ts = ctx as *TransformStream!;
        // Readable side pulled: relieve backpressure on writable side if readable has capacity
        ts.relieveBackpressureOnPull();
    }
    return true;
}

pub struct TransformStream {
    allocator: std.mem.Allocator = undefined,
    readable: ReadableStream = undefined,
    writable: WritableStream = undefined,
    transformer: Transformer = Transformer{},
    backpressure: bool = false,
    backpressure_change_count: usize = 0,
    pull_relieved_count: usize = 0,
    flushed: bool = false,

    static fn init(
        allocator: std.mem.Allocator,
        transformer: Transformer,
        writable_strategy: QueuingStrategy,
        readable_strategy: QueuingStrategy,
    ): TransformStream {
        let readable = ReadableStream.init(allocator, readable_strategy);
        let writable = WritableStream.init(allocator, writable_strategy);
        const bp = readable.appliesBackpressure();
        writable.backpressure = bp;
        return TransformStream{
            allocator: allocator,
            readable: readable,
            writable: writable,
            transformer: transformer,
            backpressure: bp,
            backpressure_change_count: 0,
            pull_relieved_count: 0,
            flushed: false,
        };
    }

    static fn initDefault(allocator: std.mem.Allocator, transformer: Transformer): TransformStream {
        return TransformStream.init(allocator, transformer, QueuingStrategy{}, QueuingStrategy{});
    }

    static fn initIdentity(allocator: std.mem.Allocator): TransformStream {
        return TransformStream.init(allocator, Transformer{}, QueuingStrategy{}, QueuingStrategy{});
    }

    fn deinit(*_) {
        _.readable.deinit();
        _.writable.deinit();
    }

    /// Attaches the readable-side pull hook so reads from `ts.readable` automatically
    /// relieve backpressure on `ts.writable`. Call once `TransformStream` is at a stable address.
    fn attachBackpressureHook(*_) {
        _.readable.source.setPull(transformReadablePullHook);
        unsafe {
            _.readable.source.ctx = (_ as *TransformStream!) as usize;
        }
    }

    fn setBackpressure(*_, new_bp: bool) {
        if (_.backpressure != new_bp) {
            _.backpressure = new_bp;
            _.backpressure_change_count += 1;
        }
        _.writable.backpressure = new_bp;
    }

    fn syncBackpressure(*_) {
        if (!_.readable.isReadable()) {
            _.setBackpressure(false);
            return;
        }
        _.setBackpressure(_.readable.appliesBackpressure());
    }

    fn relieveBackpressureOnPull(*_) {
        if (_.backpressure && !_.readable.appliesBackpressure()) {
            _.setBackpressure(false);
            _.pull_relieved_count += 1;
        }
    }

    fn controller(*_): TransformStreamController {
        unsafe {
            return TransformStreamController{
                readable: (*_.readable) as *ReadableStream!,
                writable: (*_.writable) as *WritableStream!,
                transform_stream: _ as *TransformStream!,
            };
        }
    }

    fn desiredSize(): f64? {
        return _.readable.desiredSize();
    }

    fn appliesBackpressure(): bool {
        return _.backpressure || _.readable.appliesBackpressure();
    }

    /// Returns whether the writable side is ready to accept more chunks without backpressure.
    fn isWritableReady(): bool {
        if (!_.writable.isWritable()) return false;
        return !_.backpressure && !_.readable.appliesBackpressure();
    }

    /// Reads one chunk from the readable side and automatically relieves writable-side backpressure
    /// when readable queue drops below highWaterMark.
    fn pullReadable(*_): StreamReadResult ! StreamError {
        const res = _.readable.readInternal()?;
        const was_bp = _.backpressure;
        _.syncBackpressure();
        if (was_bp && !_.backpressure) {
            _.pull_relieved_count += 1;
        }
        return res;
    }

    fn write(*_, chunk: []const u8): void ! StreamError {
        if (_.writable.isErrored() || _.readable.isErrored()) {
            return StreamError.Errored;
        }
        if (_.writable.isClosed() || _.writable.close_requested) {
            return StreamError.Closed;
        }
        if (_.readable.isClosed() || _.readable.close_requested) {
            return StreamError.Closed;
        }
        let ctrl = _.controller();
        if (tf := _.transformer.transform) {
            const ok = tf(chunk, *ctrl, _.transformer.ctx);
            if (!ok) {
                _.errorBoth("transform callback failed");
                return StreamError.TransformFailed;
            }
        } else {
            // Identity pass-through transform
            ctrl.enqueue(chunk) catch e => {
                _.errorBoth("identity enqueue failed");
                return e;
            };
        }
        _.syncBackpressure();
    }

    fn close(*_): void ! StreamError {
        if (_.writable.isErrored() || _.readable.isErrored()) {
            return StreamError.Errored;
        }
        if (_.flushed) {
            return StreamError.Closed;
        }
        _.flushed = true;
        let ctrl = _.controller();
        if (flush_cb := _.transformer.flush) {
            const ok = flush_cb(*ctrl, _.transformer.ctx);
            if (!ok) {
                _.errorBoth("transform flush failed");
                return StreamError.TransformFailed;
            }
        }
        if (_.readable.isReadable() && !_.readable.close_requested) {
            _.readable.close() catch {};
        }
        _.writable.close_requested = true;
        _.writable.state = WritableState.Closed;
        _.setBackpressure(false);
    }

    fn terminate(*_): void ! StreamError {
        let ctrl = _.controller();
        return ctrl.terminate();
    }

    fn abort(*_, reason: []const u8) {
        if (cancel_cb := _.transformer.cancel) {
            cancel_cb(reason, _.transformer.ctx);
        }
        _.errorBoth(if (reason.len > 0) reason else "transform aborted");
    }

    /// Errors both readable and writable sides with the same reason.
    fn errorBoth(*_, reason: []const u8) {
        _.readable.errorStream(reason);
        _.writable.errorStream(reason);
        _.setBackpressure(false);
    }
}

/// WHATWG IdentityTransformStream: zero-transformation pass-through TransformStream.
pub struct IdentityTransformStream {
    inner: TransformStream = undefined,

    static fn init(allocator: std.mem.Allocator): IdentityTransformStream {
        return IdentityTransformStream{
            inner: TransformStream.initIdentity(allocator),
        };
    }

    static fn initWithStrategies(
        allocator: std.mem.Allocator,
        writable_strategy: QueuingStrategy,
        readable_strategy: QueuingStrategy,
    ): IdentityTransformStream {
        return IdentityTransformStream{
            inner: TransformStream.init(allocator, Transformer{}, writable_strategy, readable_strategy),
        };
    }

    fn deinit(*_) {
        _.inner.deinit();
    }

    fn asTransform(*_): *TransformStream {
        return *_.inner;
    }

    fn readable(*_): *ReadableStream {
        return *_.inner.readable;
    }

    fn writable(*_): *WritableStream {
        return *_.inner.writable;
    }

    fn write(*_, chunk: []const u8): void ! StreamError {
        return _.inner.write(chunk);
    }

    fn close(*_): void ! StreamError {
        return _.inner.close();
    }

    fn abort(*_, reason: []const u8) {
        _.inner.abort(reason);
    }

    fn pullReadable(*_): StreamReadResult ! StreamError {
        return _.inner.pullReadable();
    }

    fn appliesBackpressure(): bool {
        return _.inner.appliesBackpressure();
    }

    fn isWritableReady(): bool {
        return _.inner.isWritableReady();
    }
}
