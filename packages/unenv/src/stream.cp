// packages/unenv/src/stream.cp
// Node.js stream polyfills: Readable, Writable, Duplex, Transform,
// stream/consumers (text/buffer/bytes), and StringDecoder (UTF-8 stateful decoder).

const std = @import("std");

pub struct Readable {
    alloc: std.mem.Allocator,
    chunks: std.ArrayList([]u8),
    read_idx: usize = 0,
    ended: bool = false,
    destroyed: bool = false,
    paused: bool = false,
    highWaterMark: usize = 16384,

    pub static fn init(alloc: std.mem.Allocator): Readable {
        return .{
            alloc: alloc,
            chunks: .empty,
            read_idx: 0,
            ended: false,
            destroyed: false,
            paused: false,
            highWaterMark: 16384,
        };
    }

    pub fn deinit(*_) {
        for (c of _.chunks.items) _.alloc.free(c);
        _.chunks.deinit(_.alloc);
    }

    pub fn push(*_, chunk: ([]const u8)?): !bool {
        if (_.destroyed) return false;
        if (c := chunk) {
            try _.chunks.append(_.alloc, try _.alloc.dupe(u8, c));
            return _.bufferedBytes() < _.highWaterMark;
        } else {
            _.ended = true;
            return false;
        }
    }

    pub fn read(*_): ([]const u8)? {
        if (_.destroyed or _.read_idx >= _.chunks.items.len) return null;
        const out = _.chunks.items[_.read_idx];
        _.read_idx += 1;
        return out;
    }

    pub fn pause(*_) {
        _.paused = true;
    }

    pub fn resumeStream(*_) {
        _.paused = false;
    }

    pub fn isPaused(): bool {
        return _.paused;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
        _.ended = true;
    }

    pub fn bufferedBytes(): usize {
        let total: usize = 0;
        let i = _.read_idx;
        while (i < _.chunks.items.len) {
            total += _.chunks.items[i].len;
            i += 1;
        }
        return total;
    }

    pub fn pipeTo(*_, dest: *Writable): !usize {
        let written: usize = 0;
        while (chunk := _.read()) {
            * = try dest.write(chunk);
            written += chunk.len;
        }
        if (_.ended) try dest.end(null);
        return written;
    }
}

pub struct Writable {
    alloc: std.mem.Allocator,
    buffer: std.ArrayList(u8),
    writableEnded: bool = false,
    writableFinished: bool = false,
    destroyed: bool = false,
    corked: usize = 0,
    highWaterMark: usize = 16384,

    pub static fn init(alloc: std.mem.Allocator): Writable {
        return .{
            alloc: alloc,
            buffer: .empty,
            writableEnded: false,
            writableFinished: false,
            destroyed: false,
            corked: 0,
            highWaterMark: 16384,
        };
    }

    pub fn deinit(*_) {
        _.buffer.deinit(_.alloc);
    }

    pub fn cork(*_) {
        _.corked += 1;
    }

    pub fn uncork(*_) {
        if (_.corked > 0) _.corked -= 1;
    }

    pub fn write(*_, chunk: []const u8): !bool {
        if (_.writableEnded or _.destroyed) return error.WriteAfterEnd;
        try _.buffer.appendSlice(_.alloc, chunk);
        return _.buffer.items.len < _.highWaterMark;
    }

    pub fn end(*_, chunk: ([]const u8)?): !void {
        if (_.writableEnded) return;
        if (c := chunk) {
            if (c.len > 0) try _.buffer.appendSlice(_.alloc, c);
        }
        _.writableEnded = true;
        _.writableFinished = true;
    }

    pub fn destroy(*_) {
        _.destroyed = true;
    }

    pub fn writtenBytes(): []const u8 {
        return _.buffer.items;
    }
}

pub struct Duplex {
    readable: Readable,
    writable: Writable,
    allowHalfOpen: bool = true,

    pub static fn init(alloc: std.mem.Allocator): Duplex {
        return .{
            readable: Readable.init(alloc),
            writable: Writable.init(alloc),
            allowHalfOpen: true,
        };
    }

    pub fn deinit(*_) {
        _.readable.deinit();
        _.writable.deinit();
    }

    pub fn write(*_, chunk: []const u8): !bool {
        return try _.writable.write(chunk);
    }

    pub fn read(*_): ([]const u8)? {
        return _.readable.read();
    }

    pub fn end(*_, chunk: ([]const u8)?): !void {
        try _.writable.end(chunk);
        if (!_.allowHalfOpen) {
            * = try _.readable.push(null);
        }
    }
}

pub struct Transform {
    duplex: Duplex,
    uppercase: bool = false,

    pub static fn init(alloc: std.mem.Allocator, uppercase: bool): Transform {
        return .{
            duplex: Duplex.init(alloc),
            uppercase: uppercase,
        };
    }

    pub fn deinit(*_) {
        _.duplex.deinit();
    }

    pub fn write(*_, chunk: []const u8): !bool {
        * = try _.duplex.writable.write(chunk);
        if (_.uppercase) {
            let up = try _.duplex.readable.alloc.alloc(u8, chunk.len);
            defer _.duplex.readable.alloc.free(up);
            for (i of 0..chunk.len) {
                const c = chunk[i];
                up[i] = if (c >= 'a' and c <= 'z') c - 32 else c;
            }
            return try _.duplex.readable.push(up);
        }
        return try _.duplex.readable.push(chunk);
    }

    pub fn end(*_): !void {
        try _.duplex.writable.end(null);
        * = try _.duplex.readable.push(null);
    }

    pub fn read(*_): ([]const u8)? {
        return _.duplex.readable.read();
    }
}

/// stream/consumers: consume entire Readable into owned UTF-8 text slice.
pub fn consumeText(alloc: std.mem.Allocator, stream: *Readable): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    while (chunk := stream.read()) {
        try out.appendSlice(alloc, chunk);
    }
    return try out.toOwnedSlice(alloc);
}

/// Stateful UTF-8 StringDecoder (runtime/node/string_decoder).
pub struct StringDecoder {
    alloc: std.mem.Allocator,
    pending: [4]u8 = [0, 0, 0, 0],
    pending_len: usize = 0,
    encoding: []const u8 = "utf8",

    pub static fn init(alloc: std.mem.Allocator, encoding: []const u8): StringDecoder {
        return .{
            alloc: alloc,
            pending_len: 0,
            encoding: encoding,
        };
    }

    pub fn write(*_, input: []const u8): ![]u8 {
        let combined: std.ArrayList(u8) = .empty;
        defer combined.deinit(_.alloc);
        if (_.pending_len > 0) {
            try combined.appendSlice(_.alloc, _.pending[0.._.pending_len]);
            _.pending_len = 0;
        }
        try combined.appendSlice(_.alloc, input);

        // Check trailing incomplete UTF-8 multibyte sequence
        const bytes = combined.items;
        let valid_end = bytes.len;
        if (bytes.len > 0) {
            let back: usize = 0;
            while (back < 3 and back < bytes.len) {
                const idx = bytes.len - 1 - back;
                const b = bytes[idx];
                if ((b & 0x80) == 0) {
                    break;
                } else if ((b & 0xC0) == 0xC0) {
                    const expected: usize = if ((b & 0xE0) == 0xC0) 2 else if ((b & 0xF0) == 0xE0) 3 else 4;
                    const have = bytes.len - idx;
                    if (have < expected) {
                        valid_end = idx;
                        _.pending_len = have;
                        let k: usize = 0;
                        while (k < have) {
                            _.pending[k] = bytes[idx + k];
                            k += 1;
                        }
                    }
                    break;
                }
                back += 1;
            }
        }
        return try _.alloc.dupe(u8, bytes[0..valid_end]);
    }

    pub fn end(*_, input: ([]const u8)?): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.alloc);
        if (inp := input) {
            const w = try _.write(inp);
            defer _.alloc.free(w);
            try out.appendSlice(_.alloc, w);
        }
        if (_.pending_len > 0) {
            // Emit UTF-8 replacement character U+FFFD for dangling bytes
            try out.appendSlice(_.alloc, "\xEF\xBF\xBD");
            _.pending_len = 0;
        }
        return try out.toOwnedSlice(_.alloc);
    }
}
