import { StreamError, DEFAULT_HIGH_WATER_MARK } from "./state.cp";
import { Readable, ReadableOptions, Writable, WritableOptions, pipeReadableToWritable } from "./node_streams.cp";
import { Transform, TransformChunkFn } from "./duplex_transform.cp";
const std = @import("std");

pub struct CountQueuingStrategy {
    pub high_water_mark: usize = 1,

    pub fn size(chunk: []const u8): usize {
        * = chunk;
        return 1;
    }
}

pub struct ByteLengthQueuingStrategy {
    pub high_water_mark: usize = DEFAULT_HIGH_WATER_MARK,

    pub fn size(chunk: []const u8): usize {
        return chunk.len;
    }
}

pub struct ReadResult {
    pub value: ([]u8)? = null,
    pub done: bool = false,
}

pub struct ReadableStreamDefaultController {
    stream: *ReadableStream,

    pub fn desiredSize(): isize {
        const hwm: isize = @intCast(_.stream.inner.state.high_water_mark);
        const buf: isize = @intCast(_.stream.inner.state.buffered_bytes);
        return hwm - buf;
    }

    pub fn enqueue(*_, chunk: []const u8): !void {
        * = try _.stream.inner.push(chunk);
    }

    pub fn close(*_) {
        _.stream.inner.pushEnd();
    }

    pub fn errorStream(*_, msg: []const u8) {
        _.stream.inner.destroy(msg);
    }
}

pub struct ReadableStreamDefaultReader {
    stream: (*ReadableStream)?,
    pub released: bool = false,

    pub fn read(*_): !ReadResult {
        const st = _.stream ?? return StreamError.StreamLocked;
        if (st.inner.state.error_msg != null) return StreamError.StreamErrored;
        if (st.inner.state.destroyed) return ReadResult{ .value = null, .done = true };
        if (chunk := st.inner.read()) {
            return ReadResult{ .value = chunk, .done = false };
        }
        return ReadResult{ .value = null, .done = true };
    }

    pub fn releaseLock(*_) {
        if (st := _.stream) {
            st.locked = false;
        }
        _.stream = null;
        _.released = true;
    }

    pub fn cancel(*_, reason: string?) {
        if (st := _.stream) {
            st.inner.destroy(reason ?? "Stream was cancelled");
        }
    }
}

pub struct ReadableStream {
    pub inner: Readable,
    pub locked: bool = false,

    pub static fn init(allocator: std.mem.Allocator, high_water_mark: usize): ReadableStream {
        return ReadableStream{
            .inner = Readable.init(allocator, ReadableOptions{ .high_water_mark = high_water_mark }),
        };
    }

    pub static fn fromReadable(r: Readable): ReadableStream {
        return ReadableStream{ .inner = r };
    }

    pub static fn fromChunks(allocator: std.mem.Allocator, chunks: []const []const u8): !ReadableStream {
        return ReadableStream{ .inner = try Readable.fromChunks(allocator, chunks) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn controller(*_): ReadableStreamDefaultController {
        return ReadableStreamDefaultController{ .stream = _ };
    }

    pub fn getReader(*_): !ReadableStreamDefaultReader {
        if (_.locked) return StreamError.StreamLocked;
        _.locked = true;
        return ReadableStreamDefaultReader{ .stream = _ };
    }

    pub fn cancel(*_, reason: string?): !void {
        if (_.locked) return StreamError.StreamLocked;
        _.inner.destroy(reason ?? "Stream was cancelled");
    }

    pub fn isErrored(): bool {
        return _.inner.state.error_msg != null;
    }

    pub fn isDisturbed(): bool {
        return _.inner.state.disturbed;
    }

    pub fn tee(*_, allocator: std.mem.Allocator): ![2]ReadableStream {
        if (_.locked) return StreamError.StreamLocked;
        let a = ReadableStream.init(allocator, _.inner.state.high_water_mark);
        errdefer a.deinit();
        let b = ReadableStream.init(allocator, _.inner.state.high_water_mark);
        errdefer b.deinit();
        while (chunk := _.inner.read()) {
            defer { unsafe { _.inner.allocator.free(chunk); } }
            * = try a.inner.push(chunk);
            * = try b.inner.push(chunk);
        }
        if (_.inner.state.ending or _.inner.state.ended) {
            a.inner.pushEnd();
            b.inner.pushEnd();
        }
        const out: [2]ReadableStream = [a, b];
        return out;
    }

    pub fn pipeTo(*_, dst: *WritableStream): !usize {
        if (_.locked or dst.locked) return StreamError.StreamLocked;
        return try pipeReadableToWritable(&_.inner, &dst.inner);
    }
}

pub struct WritableStreamDefaultWriter {
    stream: (*WritableStream)?,
    pub released: bool = false,

    pub fn desiredSize(): isize {
        const st = _.stream ?? return 0;
        const hwm: isize = @intCast(st.inner.state.high_water_mark);
        const buf: isize = @intCast(st.inner.state.buffered_bytes);
        return hwm - buf;
    }

    pub fn write(*_, chunk: []const u8): !void {
        const st = _.stream ?? return StreamError.StreamLocked;
        if (st.inner.state.error_msg != null) return StreamError.StreamErrored;
        * = try st.inner.write(chunk);
    }

    pub fn close(*_): !void {
        const st = _.stream ?? return StreamError.StreamLocked;
        try st.inner.end(null);
    }

    pub fn abort(*_, reason: string?) {
        if (st := _.stream) {
            st.inner.destroy(reason ?? "Stream was aborted");
        }
    }

    pub fn releaseLock(*_) {
        if (st := _.stream) {
            st.locked = false;
        }
        _.stream = null;
        _.released = true;
    }
}

pub struct WritableStreamDefaultController {
    stream: *WritableStream,

    pub fn errorStream(*_, msg: []const u8) {
        _.stream.inner.destroy(msg);
    }
}

pub struct WritableStream {
    pub inner: Writable,
    pub locked: bool = false,

    pub static fn init(allocator: std.mem.Allocator, high_water_mark: usize): WritableStream {
        return WritableStream{
            .inner = Writable.init(allocator, WritableOptions{ .high_water_mark = high_water_mark }),
        };
    }

    pub static fn fromWritable(w: Writable): WritableStream {
        return WritableStream{ .inner = w };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn controller(*_): WritableStreamDefaultController {
        return WritableStreamDefaultController{ .stream = _ };
    }

    pub fn getWriter(*_): !WritableStreamDefaultWriter {
        if (_.locked) return StreamError.StreamLocked;
        _.locked = true;
        return WritableStreamDefaultWriter{ .stream = _ };
    }

    pub fn abort(*_, reason: string?): !void {
        if (_.locked) return StreamError.StreamLocked;
        _.inner.destroy(reason ?? "Stream was aborted");
    }

    pub fn close(*_): !void {
        if (_.locked) return StreamError.StreamLocked;
        try _.inner.end(null);
    }

    pub fn isErrored(): bool {
        return _.inner.state.error_msg != null;
    }
}

pub struct TransformStreamDefaultController {
    stream: *TransformStream,

    pub fn desiredSize(): isize {
        const hwm: isize = @intCast(_.stream.inner.state.high_water_mark);
        const buf: isize = @intCast(_.stream.inner.state.buffered_bytes);
        return hwm - buf;
    }

    pub fn enqueue(*_, chunk: []const u8): !void {
        * = try _.stream.inner.write(chunk);
    }

    pub fn terminate(*_): !void {
        try _.stream.inner.end(null);
    }

    pub fn errorStream(*_, msg: []const u8) {
        _.stream.inner.destroy(msg);
    }
}

pub struct TransformStream {
    pub inner: Transform,

    pub static fn init(allocator: std.mem.Allocator, tf: TransformChunkFn?, ctx: (*anyopaque)?): TransformStream {
        return TransformStream{ .inner = Transform.init(allocator, tf, ctx) };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn controller(*_): TransformStreamDefaultController {
        return TransformStreamDefaultController{ .stream = _ };
    }

    pub fn write(*_, chunk: []const u8): !bool {
        return try _.inner.write(chunk);
    }

    pub fn read(*_): ([]u8)? {
        return _.inner.read();
    }

    pub fn end(*_): !void {
        try _.inner.end(null);
    }
}
