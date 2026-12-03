// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-streams | Synced: 2026-12-03
// ============================================================================
// packages/web-streams/src/readable.cp — ReadableStream, Default & BYOB Readers
// ============================================================================

const std = @import("std");
import { StreamError, ReadableState, StreamReadResult, ByobReadResult } from "./errors.cp";
import { QueuingStrategy, StrategySnapshot } from "./strategy.cp";
import { ChunkQueue } from "./queue.cp";

pub type ReadablePullFn = fn (stream: *ReadableStream, ctx: usize) bool;
pub type ReadableCancelFn = fn (reason: []const u8, ctx: usize) void;

pub struct UnderlyingSource {
    pull: ReadablePullFn? = null,
    cancel: ReadableCancelFn? = null,
    ctx: usize = 0,
    is_byte_stream: bool = false,

    fn setPull(*_, cb: ReadablePullFn) {
        _.pull = cb;
    }

    fn setCancel(*_, cb: ReadableCancelFn) {
        _.cancel = cb;
    }
}

pub struct ReadableStream {
    allocator: std.mem.Allocator = undefined,
    state: ReadableState = ReadableState.Readable,
    close_requested: bool = false,
    disturbed: bool = false,
    locked: bool = false,
    reader_is_byob: bool = false,
    in_pull: bool = false,
    strategy: QueuingStrategy = QueuingStrategy{},
    queue: ChunkQueue = undefined,
    stored_error: ([]u8)? = null,
    source: UnderlyingSource = UnderlyingSource{},

    static fn init(allocator: std.mem.Allocator, strategy: QueuingStrategy): ReadableStream {
        return ReadableStream{
            allocator: allocator,
            state: ReadableState.Readable,
            close_requested: false,
            disturbed: false,
            locked: false,
            reader_is_byob: false,
            in_pull: false,
            strategy: strategy,
            queue: ChunkQueue.init(allocator),
            stored_error: null,
            source: UnderlyingSource{},
        };
    }

    static fn initDefault(allocator: std.mem.Allocator): ReadableStream {
        return ReadableStream.init(allocator, QueuingStrategy{});
    }

    static fn initWithSource(
        allocator: std.mem.Allocator,
        source: UnderlyingSource,
        strategy: QueuingStrategy,
    ): ReadableStream {
        return ReadableStream{
            allocator: allocator,
            state: ReadableState.Readable,
            close_requested: false,
            disturbed: false,
            locked: false,
            reader_is_byob: false,
            in_pull: false,
            strategy: strategy,
            queue: ChunkQueue.init(allocator),
            stored_error: null,
            source: source,
        };
    }

    static fn initByteStream(allocator: std.mem.Allocator, high_water_mark: f64): ReadableStream ! StreamError {
        const strat = QueuingStrategy.byteLength(high_water_mark)?;
        let src = UnderlyingSource{};
        src.is_byte_stream = true;
        return ReadableStream.initWithSource(allocator, src, strat);
    }

    fn deinit(*_) {
        _.queue.deinit();
        if (err_buf := _.stored_error) {
            _.allocator.free(err_buf);
            _.stored_error = null;
        }
    }

    fn isLocked(): bool {
        return _.locked;
    }

    fn isDisturbed(): bool {
        return _.disturbed;
    }

    fn isClosed(): bool {
        return _.state == ReadableState.Closed;
    }

    fn isErrored(): bool {
        return _.state == ReadableState.Errored;
    }

    fn isReadable(): bool {
        return _.state == ReadableState.Readable;
    }

    fn errorReason(): []const u8 {
        if (err_buf := _.stored_error) {
            return err_buf;
        }
        return "";
    }

    /// WHATWG ReadableStreamDefaultController.desiredSize:
    /// - Errored => null
    /// - Closed => 0.0
    /// - Readable => highWaterMark - queueTotalSize
    fn desiredSize(): f64? {
        if (_.state == ReadableState.Errored) return null;
        if (_.state == ReadableState.Closed) return 0.0;
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        return snap.desiredSize();
    }

    fn appliesBackpressure(): bool {
        if (_.state != ReadableState.Readable) return false;
        const snap = StrategySnapshot.init(_.strategy.high_water_mark, _.queue.totalSize());
        return snap.appliesBackpressure();
    }

    fn queueLen(): usize {
        return _.queue.len();
    }

    fn queueTotalSize(): f64 {
        return _.queue.totalSize();
    }

    fn enqueue(*_, chunk: []const u8): void ! StreamError {
        if (_.state != ReadableState.Readable || _.close_requested) {
            return StreamError.InvalidState;
        }
        const chunk_size = _.strategy.size(chunk)?;
        _.queue.enqueue(chunk, chunk_size)?;
    }

    fn close(*_): void ! StreamError {
        if (_.state != ReadableState.Readable || _.close_requested) {
            return StreamError.InvalidState;
        }
        _.close_requested = true;
        if (_.queue.isEmpty()) {
            _.state = ReadableState.Closed;
        }
    }

    fn errorStream(*_, reason: []const u8) {
        if (_.state != ReadableState.Readable) return;
        _.state = ReadableState.Errored;
        _.queue.clear();
        if (old_err := _.stored_error) {
            _.allocator.free(old_err);
            _.stored_error = null;
        }
        if (reason.len > 0) {
            const copied = _.allocator.dupe(u8, reason) catch null;
            _.stored_error = copied;
        }
    }

    fn cancel(*_, reason: []const u8): void ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.cancelInternal(reason);
    }

    fn cancelInternal(*_, reason: []const u8) {
        _.disturbed = true;
        if (_.state == ReadableState.Closed || _.state == ReadableState.Errored) {
            return;
        }
        _.queue.clear();
        _.close_requested = true;
        _.state = ReadableState.Closed;
        if (cancel_cb := _.source.cancel) {
            cancel_cb(reason, _.source.ctx);
        }
    }

    fn pullIfNeeded(*_) {
        if (_.in_pull) return;
        if (_.state != ReadableState.Readable || _.close_requested) return;
        if (!_.queue.isEmpty()) return;
        if (pull_cb := _.source.pull) {
            _.in_pull = true;
            const ok = pull_cb(_, _.source.ctx);
            _.in_pull = false;
            if (!ok && _.state == ReadableState.Readable) {
                _.errorStream("underlying source pull failed");
            }
        }
    }

    fn readInternal(*_): StreamReadResult ! StreamError {
        _.disturbed = true;
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        if (_.queue.isEmpty() && _.state == ReadableState.Readable && !_.close_requested) {
            _.pullIfNeeded();
        }
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        if (chunk := _.queue.dequeueOwned()?) {
            if (_.close_requested && _.queue.isEmpty()) {
                _.state = ReadableState.Closed;
            }
            return StreamReadResult{
                value: chunk,
                done: false,
            };
        }
        if (_.close_requested) {
            _.state = ReadableState.Closed;
        }
        return StreamReadResult{
            value: null,
            done: true,
        };
    }

    fn readIntoInternal(*_, dest: []u8): ByobReadResult ! StreamError {
        if (dest.len == 0) {
            return StreamError.InvalidByobBuffer;
        }
        _.disturbed = true;
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        if (_.queue.isEmpty() && _.state == ReadableState.Readable && !_.close_requested) {
            _.pullIfNeeded();
        }
        if (_.state == ReadableState.Errored) {
            return StreamError.Errored;
        }
        const n = _.queue.dequeueInto(dest);
        if (n > 0) {
            if (_.close_requested && _.queue.isEmpty()) {
                _.state = ReadableState.Closed;
            }
            return ByobReadResult{
                bytes_read: n,
                done: false,
            };
        }
        if (_.close_requested || _.state == ReadableState.Closed) {
            _.state = ReadableState.Closed;
            return ByobReadResult{
                bytes_read: 0,
                done: true,
            };
        }
        return ByobReadResult{
            bytes_read: 0,
            done: false,
        };
    }

    fn getReader(*_): ReadableStreamDefaultReader ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.locked = true;
        _.reader_is_byob = false;
        unsafe {
            const raw: *ReadableStream! = _ as *ReadableStream!;
            return ReadableStreamDefaultReader{
                stream: raw,
                released: false,
            };
        }
    }

    fn getByobReader(*_): ReadableStreamBYOBReader ! StreamError {
        if (_.locked) {
            return StreamError.Locked;
        }
        _.locked = true;
        _.reader_is_byob = true;
        unsafe {
            const raw: *ReadableStream! = _ as *ReadableStream!;
            return ReadableStreamBYOBReader{
                stream: raw,
                released: false,
            };
        }
    }

    /// Frees an owned chunk returned by `ReadableStreamDefaultReader.read()`.
    fn freeChunk(chunk: []u8) {
        _.allocator.free(chunk);
    }
}

pub struct ReadableStreamDefaultReader {
    stream: *ReadableStream! = undefined,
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

    fn read(*_): StreamReadResult ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.readInternal();
        }
    }

    fn cancel(*_, reason: []const u8): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            _.stream.cancelInternal(reason);
        }
    }

    fn releaseLock(*_) {
        if (_.released) return;
        _.released = true;
        unsafe {
            _.stream.locked = false;
            _.stream.reader_is_byob = false;
        }
    }
}

pub struct ReadableStreamBYOBReader {
    stream: *ReadableStream! = undefined,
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

    /// Zero-copy BYOB read directly into caller-provided `dest` buffer.
    fn readInto(*_, dest: []u8): ByobReadResult ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            return _.stream.readIntoInternal(dest);
        }
    }

    fn cancel(*_, reason: []const u8): void ! StreamError {
        if (_.released) {
            return StreamError.NotLocked;
        }
        unsafe {
            _.stream.cancelInternal(reason);
        }
    }

    fn releaseLock(*_) {
        if (_.released) return;
        _.released = true;
        unsafe {
            _.stream.locked = false;
            _.stream.reader_is_byob = false;
        }
    }
}
