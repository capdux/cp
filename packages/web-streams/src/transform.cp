// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/transform.cp — TransformStream & Controller
// ============================================================================

const std = @import("std");
import { StreamError, ReadableState, WritableState } from "./errors.cp";
import { QueuingStrategy } from "./strategy.cp";
import { ReadableStream } from "./readable.cp";
import { WritableStream } from "./writable.cp";

pub type TransformFn = fn (chunk: []const u8, controller: *TransformStreamController, ctx: usize) bool;
pub type TransformFlushFn = fn (controller: *TransformStreamController, ctx: usize) bool;

pub struct Transformer {
    transform: TransformFn? = null,
    flush: TransformFlushFn? = null,
    ctx: usize = 0,

    fn setTransform(*_, cb: TransformFn) {
        _.transform = cb;
    }

    fn setFlush(*_, cb: TransformFlushFn) {
        _.flush = cb;
    }
}

pub struct TransformStreamController {
    readable: *ReadableStream! = undefined,

    fn enqueue(*_, chunk: []const u8): void ! StreamError {
        unsafe {
            return _.readable.enqueue(chunk);
        }
    }

    fn terminate(*_): void ! StreamError {
        unsafe {
            return _.readable.close();
        }
    }

    fn errorStream(*_, reason: []const u8) {
        unsafe {
            _.readable.errorStream(reason);
        }
    }

    fn desiredSize(): f64? {
        unsafe {
            return _.readable.desiredSize();
        }
    }
}

pub struct TransformStream {
    allocator: std.mem.Allocator = undefined,
    readable: ReadableStream = undefined,
    writable: WritableStream = undefined,
    transformer: Transformer = Transformer{},
    backpressure: bool = false,
    flushed: bool = false,

    static fn init(
        allocator: std.mem.Allocator,
        transformer: Transformer,
        writable_strategy: QueuingStrategy,
        readable_strategy: QueuingStrategy,
    ): TransformStream {
        let readable = ReadableStream.init(allocator, readable_strategy);
        const bp = readable.appliesBackpressure();
        return TransformStream{
            allocator: allocator,
            readable: readable,
            writable: WritableStream.init(allocator, writable_strategy),
            transformer: transformer,
            backpressure: bp,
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

    fn desiredSize(): f64? {
        return _.readable.desiredSize();
    }

    fn appliesBackpressure(): bool {
        return _.readable.appliesBackpressure();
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
        unsafe {
            let ctrl = TransformStreamController{
                readable: (*_.readable) as *ReadableStream!,
            };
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
        }
        _.backpressure = _.readable.appliesBackpressure();
    }

    fn close(*_): void ! StreamError {
        if (_.writable.isErrored() || _.readable.isErrored()) {
            return StreamError.Errored;
        }
        if (_.flushed) {
            return StreamError.Closed;
        }
        _.flushed = true;
        unsafe {
            let ctrl = TransformStreamController{
                readable: (*_.readable) as *ReadableStream!,
            };
            if (flush_cb := _.transformer.flush) {
                const ok = flush_cb(*ctrl, _.transformer.ctx);
                if (!ok) {
                    _.errorBoth("transform flush failed");
                    return StreamError.TransformFailed;
                }
            }
        }
        if (_.readable.isReadable() && !_.readable.close_requested) {
            _.readable.close() catch {};
        }
        _.writable.close_requested = true;
        _.writable.state = WritableState.Closed;
        _.backpressure = false;
    }

    fn abort(*_, reason: []const u8) {
        _.errorBoth(if (reason.len > 0) reason else "transform aborted");
    }

    fn errorBoth(*_, reason: []const u8) {
        _.readable.errorStream(reason);
        _.writable.errorStream(reason);
        _.backpressure = false;
    }
}
