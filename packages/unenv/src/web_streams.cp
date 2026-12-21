// packages/unenv/src/web_streams.cp
// WHATWG Web Streams API shim (runtime/node/stream/web):
// ReadableStream, WritableStream, TransformStream, QueuingStrategies,
// TextEncoderStream, and TextDecoderStream.

const std = @import("std");

pub const ByteLengthQueuingStrategy = struct {
    highWaterMark: usize = 16384,

    pub fn size(chunk: []const u8): usize {
        return chunk.len;
    }
};

pub const CountQueuingStrategy = struct {
    highWaterMark: usize = 1,

    pub fn size(chunk: []const u8): usize {
        * = chunk;
        return 1;
    }
};

pub const WebStreamState = enum(u8) {
    readable = 0,
    closed = 1,
    errored = 2,
};

pub const ReadResult = struct {
    value: ([]const u8)? = null,
    done: bool = false,
};

pub struct WebReadableStream {
    alloc: std.mem.Allocator,
    queue: std.ArrayList([]u8),
    read_pos: usize = 0,
    state: WebStreamState = .readable,
    locked: bool = false,
    high_water_mark: usize = 16384,
    cancel_reason: ([]u8)? = null,

    pub static fn init(alloc: std.mem.Allocator, high_water_mark: usize): WebReadableStream {
        return .{
            alloc: alloc,
            queue: .empty,
            read_pos: 0,
            state: .readable,
            locked: false,
            high_water_mark: high_water_mark,
            cancel_reason: null,
        };
    }

    pub fn deinit(*_) {
        for (c of _.queue.items) unsafe { _.alloc.free(c); }
        _.queue.deinit(_.alloc);
        if (cr := _.cancel_reason) unsafe { _.alloc.free(cr); }
    }

    pub fn enqueue(*_, chunk: []const u8): !void {
        if (_.state != .readable) return error.StreamNotReadable;
        try _.queue.append(_.alloc, try unsafe { _.alloc.dupe(u8, chunk) });
    }

    pub fn close(*_) {
        if (_.state == .readable) _.state = .closed;
    }

    pub fn setError(*_, reason: []const u8): !void {
        _.state = .errored;
        if (old := _.cancel_reason) unsafe { _.alloc.free(old); }
        _.cancel_reason = try unsafe { _.alloc.dupe(u8, reason) };
    }

    pub fn desiredSize(): isize {
        if (_.state == .closed) return 0;
        let queued: usize = 0;
        let i = _.read_pos;
        while (i < _.queue.items.len) {
            queued += _.queue.items[i].len;
            i += 1;
        }
        return @as(isize, @intCast(_.high_water_mark)) - @as(isize, @intCast(queued));
    }

    pub fn lockReader(*_): !void {
        if (_.locked) return error.StreamLocked;
        _.locked = true;
    }

    pub fn releaseReaderLock(*_) {
        _.locked = false;
    }

    pub fn readNext(*_): ReadResult {
        if (_.read_pos < _.queue.items.len) {
            const val = _.queue.items[_.read_pos];
            _.read_pos += 1;
            return .{ value: val, done: false };
        }
        return .{ value: null, done: _.state != .readable };
    }

    pub fn cancel(*_, reason: []const u8): !void {
        _.state = .closed;
        _.locked = false;
        if (old := _.cancel_reason) unsafe { _.alloc.free(old); }
        _.cancel_reason = try unsafe { _.alloc.dupe(u8, reason) };
    }

    pub fn tee(*_, alloc: std.mem.Allocator): ![2]WebReadableStream {
        let b1 = WebReadableStream.init(alloc, _.high_water_mark);
        errdefer b1.deinit();
        let b2 = WebReadableStream.init(alloc, _.high_water_mark);
        errdefer b2.deinit();
        let i = _.read_pos;
        while (i < _.queue.items.len) {
            try b1.enqueue(_.queue.items[i]);
            try b2.enqueue(_.queue.items[i]);
            i += 1;
        }
        if (_.state == .closed) {
            b1.close();
            b2.close();
        }
        return [b1, b2];
    }

    pub fn pipeTo(*_, dest: *WebWritableStream): !usize {
        try _.lockReader();
        defer _.releaseReaderLock();
        try dest.lockWriter();
        defer dest.releaseWriterLock();

        let total: usize = 0;
        while (true) {
            const r = _.readNext();
            if (v := r.value) {
                try dest.write(v);
                total += v.len;
            } else {
                break;
            }
        }
        if (_.state == .closed) dest.close();
        return total;
    }
}

pub struct WebWritableStream {
    alloc: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    closed: bool = false,
    aborted: bool = false,
    locked: bool = false,
    high_water_mark: usize = 16384,

    pub static fn init(alloc: std.mem.Allocator, high_water_mark: usize): WebWritableStream {
        return .{
            alloc: alloc,
            buffer: .empty,
            closed: false,
            aborted: false,
            locked: false,
            high_water_mark: high_water_mark,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.alloc);
    }

    pub fn lockWriter(*_): !void {
        if (_.locked) return error.StreamLocked;
        _.locked = true;
    }

    pub fn releaseWriterLock(*_) {
        _.locked = false;
    }

    pub fn write(*_, chunk: []const u8): !void {
        if (_.closed or _.aborted) return error.StreamClosed;
        try _.buffer.appendSlice(_.alloc, chunk);
    }

    pub fn close(*_) {
        _.closed = true;
    }

    pub fn abort(*_) {
        _.aborted = true;
        _.closed = true;
    }

    pub fn data(): []const u8 {
        return _.buffer.items;
    }
}

pub struct WebTransformStream {
    readable: WebReadableStream,
    writable: WebWritableStream,
    strip_bom: bool = false,
    bom_checked: bool = false,

    pub static fn init(alloc: std.mem.Allocator, strip_bom: bool): WebTransformStream {
        return .{
            readable: WebReadableStream.init(alloc, 16384),
            writable: WebWritableStream.init(alloc, 16384),
            strip_bom: strip_bom,
            bom_checked: false,
        };
    }

    pub fn deinit(*_) {
        _.readable.deinit();
        _.writable.deinit();
    }

    pub fn pushChunk(*_, chunk: []const u8): !void {
        let slice = chunk;
        if (_.strip_bom and !_.bom_checked) {
            _.bom_checked = true;
            if (slice.len >= 3 and slice[0] == 0xEF and slice[1] == 0xBB and slice[2] == 0xBF) {
                slice = slice[3..];
            }
        }
        try _.writable.write(slice);
        try _.readable.enqueue(slice);
    }

    pub fn finish(*_) {
        _.writable.close();
        _.readable.close();
    }
}
