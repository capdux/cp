import { DEFAULT_HIGH_WATER_MARK, StreamError, StreamState, ChunkQueue } from "./state.cp";
import { Readable, Writable } from "./node_streams.cp";
const std = @import("std");

pub struct DuplexOptions {
    pub high_water_mark: usize = DEFAULT_HIGH_WATER_MARK,
}

pub struct Duplex {
    pub allocator: std.mem.Allocator,
    pub state: StreamState,
    read_q: ChunkQueue,
    write_q: ChunkQueue,
    pub peer: (*Duplex)? = null,

    pub static fn init(allocator: std.mem.Allocator, opts: DuplexOptions): Duplex {
        return Duplex{
            .allocator = allocator,
            .state = StreamState{
                .readable = true,
                .writable = true,
                .high_water_mark = opts.high_water_mark,
            },
            .read_q = ChunkQueue.init(allocator),
            .write_q = ChunkQueue.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.read_q.deinit();
        _.write_q.deinit();
    }

    pub fn push(*_, chunk: []const u8): !bool {
        if (_.state.destroyed or _.state.ending) return false;
        try _.read_q.pushBack(chunk);
        _.state.buffered_bytes = _.read_q.buffered_bytes;
        return _.read_q.buffered_bytes < _.state.high_water_mark;
    }

    pub fn pushEnd(*_) {
        _.state.ending = true;
        if (_.read_q.len() == 0) _.state.ended = true;
    }

    pub fn unshift(*_, chunk: []const u8): !void {
        if (_.state.destroyed) return;
        try _.read_q.pushFront(chunk);
        _.state.buffered_bytes = _.read_q.buffered_bytes;
    }

    pub fn read(*_): ([]u8)? {
        if (_.state.destroyed) return null;
        _.state.disturbed = true;
        const item = _.read_q.popFront();
        _.state.buffered_bytes = _.read_q.buffered_bytes;
        if (item == null and _.state.ending) _.state.ended = true;
        return item;
    }

    pub fn write(*_, chunk: []const u8): !bool {
        if (_.state.destroyed or _.state.finishing) return StreamError.StreamEnded;
        if (p := _.peer) {
            return try p.push(chunk);
        }
        try _.write_q.pushBack(chunk);
        return _.write_q.buffered_bytes < _.state.high_water_mark;
    }

    pub fn end(*_, final_chunk: string?): !void {
        if (c := final_chunk) {
            * = try _.write(c);
        }
        _.state.finishing = true;
        _.state.finished = true;
        if (p := _.peer) {
            p.pushEnd();
        }
    }

    pub fn destroy(*_, err_msg: string?) {
        if (_.state.destroyed) return;
        _.state.destroying = true;
        _.state.destroyed = true;
        _.state.ended = true;
        _.state.finished = true;
        if (err_msg != null) _.state.error_msg = err_msg;
        _.read_q.clear();
        _.write_q.clear();
    }
}

pub struct DuplexPair {
    pub a: *Duplex,
    pub b: *Duplex,
    allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, opts: DuplexOptions): !DuplexPair {
        let a = try allocator.create(Duplex);
        errdefer allocator.destroy(a);
        let b = try allocator.create(Duplex);
        a.* = Duplex.init(allocator, opts);
        b.* = Duplex.init(allocator, opts);
        a.peer = b;
        b.peer = a;
        return DuplexPair{ .a = a, .b = b, .allocator = allocator };
    }

    pub fn deinit(*_) {
        _.a.deinit();
        _.b.deinit();
        _.allocator.destroy(_.a);
        _.allocator.destroy(_.b);
    }
}

pub const TransformChunkFn = *const fn (ctx: ?*anyopaque, allocator: std.mem.Allocator, chunk: []const u8) anyerror![]u8;

pub struct Transform {
    pub allocator: std.mem.Allocator,
    pub state: StreamState,
    out_q: ChunkQueue,
    pub transform_fn: TransformChunkFn? = null,
    pub ctx: (*anyopaque)? = null,

    pub static fn init(allocator: std.mem.Allocator, tf: TransformChunkFn?, ctx: (*anyopaque)?): Transform {
        return Transform{
            .allocator = allocator,
            .state = StreamState{ .readable = true, .writable = true },
            .out_q = ChunkQueue.init(allocator),
            .transform_fn = tf,
            .ctx = ctx,
        };
    }

    pub static fn passThrough(allocator: std.mem.Allocator): Transform {
        return Transform.init(allocator, null, null);
    }

    pub fn deinit(*_) {
        _.out_q.deinit();
    }

    pub fn write(*_, chunk: []const u8): !bool {
        if (_.state.destroyed or _.state.finishing) return StreamError.StreamEnded;
        if (tf := _.transform_fn) {
            let transformed: []u8 = undefined;
            zig { transformed = try tf(self.ctx, self.allocator, chunk); }
            defer _.allocator.free(transformed);
            try _.out_q.pushBack(transformed);
        } else {
            try _.out_q.pushBack(chunk);
        }
        _.state.buffered_bytes = _.out_q.buffered_bytes;
        return _.out_q.buffered_bytes < _.state.high_water_mark;
    }

    pub fn end(*_, final_chunk: string?): !void {
        if (c := final_chunk) {
            * = try _.write(c);
        }
        _.state.finishing = true;
        _.state.finished = true;
        _.state.ending = true;
        if (_.out_q.len() == 0) _.state.ended = true;
    }

    pub fn read(*_): ([]u8)? {
        if (_.state.destroyed) return null;
        _.state.disturbed = true;
        const item = _.out_q.popFront();
        _.state.buffered_bytes = _.out_q.buffered_bytes;
        if (item == null and _.state.ending) _.state.ended = true;
        return item;
    }

    pub fn destroy(*_, err_msg: string?) {
        if (_.state.destroyed) return;
        _.state.destroying = true;
        _.state.destroyed = true;
        _.state.ended = true;
        _.state.finished = true;
        if (err_msg != null) _.state.error_msg = err_msg;
        _.out_q.clear();
    }
}

pub const PassThrough = Transform;

pub fn pipeline(src: *Readable, xform: (*Transform)?, dst: *Writable): !usize {
    let total: usize = 0;
    if (tf := xform) {
        while (chunk := src.read()) {
            defer src.allocator.free(chunk);
            * = try tf.write(chunk);
        }
        try tf.end(null);
        while (out := tf.read()) {
            defer tf.allocator.free(out);
            total += out.len;
            * = try dst.write(out);
        }
        try dst.end(null);
        return total;
    }
    while (chunk := src.read()) {
        defer src.allocator.free(chunk);
        total += chunk.len;
        * = try dst.write(chunk);
    }
    try dst.end(null);
    return total;
}

pub fn finished(state: *const StreamState): bool {
    return state.destroyed or (state.ended and (!state.writable or state.finished)) or
        (state.finished and !state.readable);
}
