// Framing byte buffer (BytesMut), CodecError, and in-memory bidirectional transport.
const std = @import("std");

pub error CodecError {
    InvalidUtf8,
    InvalidData,
    MaxLengthExceeded,
    UnexpectedEof,
    InvalidJson,
    InvalidCbor,
    WriteZero,
    Closed,
    OutOfMemory,
}

/// Default initial read buffer capacity (8 KiB, matching upstream `asynchronous-codec`).
pub const INITIAL_CAPACITY: usize = 8 * 1024;
/// Default write backpressure boundary (8 KiB, matching upstream `asynchronous-codec`).
pub const BACKPRESSURE_BOUNDARY: usize = 8 * 1024;

/// Mutable byte buffer with O(1) prefix consumption (`advance` / `splitTo`) and lazy compaction.
pub struct BytesMut {
    pub data: std.ArrayList(u8),
    pub head: usize,

    pub static fn init(): BytesMut {
        return BytesMut {
            data: std.ArrayList(u8).empty,
            head: 0,
        };
    }

    pub static fn withCapacity(allocator: std.mem.Allocator, cap: usize): BytesMut! {
        let data = try std.ArrayList(u8).initCapacity(allocator, cap);
        return BytesMut {
            data: data,
            head: 0,
        };
    }

    pub static fn fromSlice(allocator: std.mem.Allocator, src: []const u8): BytesMut! {
        let bm = try BytesMut.withCapacity(allocator, src.len);
        errdefer bm.deinit(allocator);
        try bm.extendFromSlice(allocator, src);
        return bm;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.data.deinit(allocator);
        _.head = 0;
    }

    pub fn readable(): []const u8 {
        return _.data.items[_.head..];
    }

    pub fn readableMut(*_): []u8 {
        return _.data.items[_.head..];
    }

    pub fn len(): usize {
        return _.data.items.len - _.head;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    pub fn capacity(): usize {
        return _.data.capacity;
    }

    pub fn clear(*_) {
        _.data.clearRetainingCapacity();
        _.head = 0;
    }

    pub fn compact(*_) {
        if (_.head == 0) return;
        const remaining = _.len();
        if (remaining > 0) {
            std.mem.copyForwards(u8, _.data.items[0..remaining], _.data.items[_.head..]);
        }
        _.data.items.len = remaining;
        _.head = 0;
    }

    pub fn reserve(*_, allocator: std.mem.Allocator, additional: usize)! {
        if (_.head > 0 and _.head >= _.data.capacity / 2) {
            _.compact();
        }
        try _.data.ensureUnusedCapacity(allocator, additional);
    }

    pub fn extendFromSlice(*_, allocator: std.mem.Allocator, src: []const u8)! {
        if (src.len == 0) return;
        try _.reserve(allocator, src.len);
        try _.data.appendSlice(allocator, src);
    }

    pub fn putU8(*_, allocator: std.mem.Allocator, val: u8)! {
        try _.reserve(allocator, 1);
        try _.data.append(allocator, val);
    }

    pub fn putU16Be(*_, allocator: std.mem.Allocator, val: u16)! {
        let bytes: [2]u8 = undefined;
        std.mem.writeInt(u16, &bytes, val, .big);
        try _.extendFromSlice(allocator, &bytes);
    }

    pub fn putU32Be(*_, allocator: std.mem.Allocator, val: u32)! {
        let bytes: [4]u8 = undefined;
        std.mem.writeInt(u32, &bytes, val, .big);
        try _.extendFromSlice(allocator, &bytes);
    }

    pub fn putU64Be(*_, allocator: std.mem.Allocator, val: u64)! {
        let bytes: [8]u8 = undefined;
        std.mem.writeInt(u64, &bytes, val, .big);
        try _.extendFromSlice(allocator, &bytes);
    }

    pub fn advance(*_, count: usize) {
        const avail = _.len();
        if (count >= avail) {
            _.clear();
        } else {
            _.head += count;
            if (_.head >= INITIAL_CAPACITY and _.head >= _.data.items.len / 2) {
                _.compact();
            }
        }
    }

    /// Splits off the first `at` bytes into an owned slice and advances the buffer.
    pub fn splitTo(*_, allocator: std.mem.Allocator, at: usize): ([]u8)! {
        const take = if (at > _.len()) _.len() else at;
        const out = try unsafe { allocator.dupe(u8, _.data.items[_.head.._.head + take]) };
        _.advance(take);
        return out;
    }

    /// Splits off the bytes from `at` to the end into a new `BytesMut`.
    pub fn splitOff(*_, allocator: std.mem.Allocator, at: usize): BytesMut! {
        const avail = _.len();
        const split_idx = if (at > avail) avail else at;
        const tail = try BytesMut.fromSlice(allocator, _.data.items[_.head + split_idx..]);
        _.data.items.len = _.head + split_idx;
        return tail;
    }

    pub fn toOwnedSlice(*_, allocator: std.mem.Allocator): ([]u8)! {
        const out = try unsafe { allocator.dupe(u8, _.readable()) };
        _.clear();
        return out;
    }
}

/// In-memory cursor transport implementing read/write/flush/close for `Framed*` types.
pub struct MemoryTransport {
    pub read_buf: std.ArrayList(u8),
    pub read_pos: usize,
    pub write_buf: std.ArrayList(u8),
    pub closed: bool,
    pub max_read_chunk: usize,
    pub max_write_chunk: usize,
    pub flushes: usize,

    pub static fn init(): MemoryTransport {
        return MemoryTransport {
            read_buf: std.ArrayList(u8).empty,
            read_pos: 0,
            write_buf: std.ArrayList(u8).empty,
            closed: false,
            max_read_chunk: 0,
            max_write_chunk: 0,
            flushes: 0,
        };
    }

    pub static fn fromInput(allocator: std.mem.Allocator, input: []const u8): MemoryTransport! {
        let t = MemoryTransport.init();
        errdefer t.deinit(allocator);
        try t.read_buf.appendSlice(allocator, input);
        return t;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.read_buf.deinit(allocator);
        _.write_buf.deinit(allocator);
    }

    pub fn pushInput(*_, allocator: std.mem.Allocator, bytes: []const u8)! {
        try _.read_buf.appendSlice(allocator, bytes);
    }

    /// Copies all written bytes back into the readable queue (loopback mode for roundtrip tests).
    pub fn loopbackWritten(*_, allocator: std.mem.Allocator)! {
        try _.read_buf.appendSlice(allocator, _.write_buf.items);
        _.write_buf.clearRetainingCapacity();
    }

    pub fn written(): []const u8 {
        return _.write_buf.items;
    }

    pub fn unread(): []const u8 {
        return _.read_buf.items[_.read_pos..];
    }

    pub fn read(*_, dst: []u8): usize! {
        const avail = _.read_buf.items.len - _.read_pos;
        if (avail == 0 or dst.len == 0) return 0;
        let n = @min(avail, dst.len);
        if (_.max_read_chunk > 0) {
            n = @min(n, _.max_read_chunk);
        }
        @memcpy(dst[0..n], _.read_buf.items[_.read_pos.._.read_pos + n]);
        _.read_pos += n;
        return n;
    }

    pub fn write(*_, allocator: std.mem.Allocator, src: []const u8): usize! {
        if (_.closed) return error.Closed;
        if (src.len == 0) return 0;
        let n = src.len;
        if (_.max_write_chunk > 0) {
            n = @min(n, _.max_write_chunk);
        }
        try _.write_buf.appendSlice(allocator, src[0..n]);
        return n;
    }

    pub fn flush(*_)! {
        _.flushes += 1;
    }

    pub fn close(*_)! {
        _.closed = true;
    }
}
