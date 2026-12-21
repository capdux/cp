import {
    DEFAULT_HIGH_WATER_MARK,
    StreamError,
    StreamState,
    AbortSignal,
    ChunkQueue,
    isReadable,
    isWritable,
} from "./state.cp";
const std = @import("std");

pub struct ReadableOptions {
    pub high_water_mark: usize = DEFAULT_HIGH_WATER_MARK,
    pub encoding: string? = null,
}

pub struct WritableOptions {
    pub high_water_mark: usize = DEFAULT_HIGH_WATER_MARK,
}

pub struct Readable {
    pub allocator: std.mem.Allocator,
    pub state: StreamState,
    pub encoding: string? = null,
    queue: ChunkQueue,

    pub static fn init(allocator: std.mem.Allocator, opts: ReadableOptions): Readable {
        return Readable{
            .allocator = allocator,
            .state = StreamState{
                .readable = true,
                .high_water_mark = opts.high_water_mark,
            },
            .encoding = opts.encoding,
            .queue = ChunkQueue.init(allocator),
        };
    }

    pub static fn fromChunks(allocator: std.mem.Allocator, chunks: []const []const u8): !Readable {
        let r = Readable.init(allocator, ReadableOptions{});
        errdefer r.deinit();
        for (c in chunks) {
            * = try r.push(c);
        }
        r.pushEnd();
        return r;
    }

    pub fn deinit(*_) {
        _.queue.deinit();
    }

    pub fn closed(): bool {
        return !isReadable(&_.state);
    }

    pub fn errored(): string? {
        return _.state.error_msg;
    }

    pub fn setEncoding(*_, enc: []const u8) {
        _.encoding = enc;
    }

    pub fn push(*_, chunk: []const u8): !bool {
        if (_.state.destroyed or _.state.ending) return false;
        try _.queue.pushBack(chunk);
        _.state.buffered_bytes = _.queue.buffered_bytes;
        return _.queue.buffered_bytes < _.state.high_water_mark;
    }

    pub fn pushEnd(*_) {
        _.state.ending = true;
        if (_.queue.len() == 0) {
            _.state.ended = true;
        }
    }

    pub fn unshift(*_, chunk: []const u8): !void {
        if (_.state.destroyed) return;
        try _.queue.pushFront(chunk);
        _.state.buffered_bytes = _.queue.buffered_bytes;
    }

    pub fn read(*_): ([]u8)? {
        if (_.state.destroyed) return null;
        _.state.disturbed = true;
        const item = _.queue.popFront();
        _.state.buffered_bytes = _.queue.buffered_bytes;
        if (item == null and _.state.ending) {
            _.state.ended = true;
        }
        return item;
    }

    pub fn bufferedCount(): usize {
        return _.queue.len();
    }

    pub fn destroy(*_, err_msg: string?) {
        if (_.state.destroyed) return;
        _.state.destroying = true;
        _.state.destroyed = true;
        _.state.ended = true;
        if (err_msg != null) _.state.error_msg = err_msg;
        _.queue.clear();
        _.state.buffered_bytes = 0;
    }

    pub fn applyAbortSignal(*_, sig: *const AbortSignal) {
        if (sig.aborted) {
            _.destroy(sig.reason ?? "AbortError");
        }
    }
}

pub struct Writable {
    pub allocator: std.mem.Allocator,
    pub state: StreamState,
    sink: std.ArrayListUnmanaged(u8),
    chunk_count: usize = 0,

    pub static fn init(allocator: std.mem.Allocator, opts: WritableOptions): Writable {
        return Writable{
            .allocator = allocator,
            .state = StreamState{
                .writable = true,
                .high_water_mark = opts.high_water_mark,
            },
            .sink = .empty,
        };
    }

    pub fn deinit(*_) {
        _.sink.deinit(_.allocator);
    }

    pub fn closed(): bool {
        return !isWritable(&_.state);
    }

    pub fn errored(): string? {
        return _.state.error_msg;
    }

    pub fn write(*_, chunk: []const u8): !bool {
        if (_.state.destroyed or _.state.finishing or _.state.finished) {
            return StreamError.StreamEnded;
        }
        try _.sink.appendSlice(_.allocator, chunk);
        _.chunk_count += 1;
        _.state.buffered_bytes = _.sink.items.len;
        return _.sink.items.len < _.state.high_water_mark;
    }

    pub fn end(*_, final_chunk: string?): !void {
        if (_.state.destroyed) return;
        if (c := final_chunk) {
            * = try _.write(c);
        }
        _.state.finishing = true;
        _.state.finished = true;
    }

    pub fn destroy(*_, err_msg: string?) {
        if (_.state.destroyed) return;
        _.state.destroying = true;
        _.state.destroyed = true;
        _.state.finished = true;
        if (err_msg != null) _.state.error_msg = err_msg;
    }

    pub fn applyAbortSignal(*_, sig: *const AbortSignal) {
        if (sig.aborted) {
            _.destroy(sig.reason ?? "AbortError");
        }
    }

    pub fn writtenBytes(): []const u8 {
        return _.sink.items;
    }

    pub fn writtenChunkCount(): usize {
        return _.chunk_count;
    }

    pub fn takeWritten(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = try unsafe { alloc.dupe(u8, _.sink.items) };
        _.sink.clearRetainingCapacity();
        _.state.buffered_bytes = 0;
        return out;
    }
}

pub fn pipeReadableToWritable(src: *Readable, dst: *Writable): !usize {
    let total: usize = 0;
    while (chunk := src.read()) {
        defer { unsafe { src.allocator.free(chunk); } }
        total += chunk.len;
        * = try dst.write(chunk);
    }
    if (src.state.ended or src.state.ending) {
        try dst.end(null);
    }
    return total;
}
