// Source: npm/stream-buffers@3.0.3 (https://github.com/samcday/node-stream-buffer, Unlicense) | Upstream LOC: 199 -> CP LOC: 228 (114.6%)
const std = @import("std");

pub const DEFAULT_INITIAL_SIZE: usize = 8 * 1024;
pub const DEFAULT_INCREMENT_AMOUNT: usize = 8 * 1024;
pub const DEFAULT_FREQUENCY: u64 = 1;
pub const DEFAULT_CHUNK_SIZE: usize = 1024;

pub enum Encoding { Utf8, Ascii, Latin1, Hex, Base64 }

pub const StreamBufferError = error{
    AlreadyStopped,
    StreamStopped,
    InvalidHex,
    InvalidBase64,
    OutOfMemory,
};

pub fn decodeString(allocator: std.mem.Allocator, data: []const u8, encoding: Encoding): ![]u8 {
    return switch (encoding) {
        .Utf8, .Ascii, .Latin1 => unsafe { allocator.dupe(u8, data) },
        .Hex => {
            if (data.len % 2 != 0) return StreamBufferError.InvalidHex;
            const out = try unsafe { allocator.alloc(u8, data.len / 2) };
            errdefer { unsafe { allocator.free(out); } }
            * = std.fmt.hexToBytes(out, data) catch return StreamBufferError.InvalidHex;
            return out;
        },
        .Base64 => {
            const decoded_len = std.base64.standard.Decoder.calcSizeForSlice(data) catch return StreamBufferError.InvalidBase64;
            const out = try unsafe { allocator.alloc(u8, decoded_len) };
            errdefer { unsafe { allocator.free(out); } }
            std.base64.standard.Decoder.decode(out, data) catch return StreamBufferError.InvalidBase64;
            return out;
        },
    };
}

pub fn encodeBytes(allocator: std.mem.Allocator, raw: []const u8, encoding: Encoding): ![]u8 {
    return switch (encoding) {
        .Utf8, .Ascii, .Latin1 => unsafe { allocator.dupe(u8, raw) },
        .Hex => {
            const hex = "0123456789abcdef";
            let out = try unsafe { allocator.alloc(u8, raw.len * 2) };
            let i: usize = 0;
            while (i < raw.len) {
                out[i * 2] = hex[raw[i] >> 4];
                out[i * 2 + 1] = hex[raw[i] & 0x0f];
                i += 1;
            }
            return out;
        },
        .Base64 => {
            const out = try unsafe { allocator.alloc(u8, std.base64.standard.Encoder.calcSize(raw.len)) };
            * = std.base64.standard.Encoder.encode(out, raw);
            return out;
        },
    };
}

pub fn calcNewCapacity(current_cap: usize, current_len: usize, incoming_size: usize, increment_amount: usize): usize {
    const free_space = current_cap - current_len;
    if (free_space >= incoming_size) return current_cap;
    const inc = if (increment_amount > 0) increment_amount else DEFAULT_INCREMENT_AMOUNT;
    return current_cap + inc * ((incoming_size - free_space + inc - 1) / inc);
}

fn growBuffer(allocator: std.mem.Allocator, buf: []u8, len: usize, incoming: usize, inc: usize): ![]u8 {
    const new_cap = calcNewCapacity(buf.len, len, incoming, inc);
    if (new_cap > buf.len) {
        const new_buf = try unsafe { allocator.alloc(u8, new_cap) };
        if (len > 0) @memcpy(new_buf[0..len], buf[0..len]);
        unsafe { allocator.free(buf); }
        return new_buf;
    }
    return buf;
}

pub struct ReadableStreamBufferOptions {
    pub frequency: u64 = DEFAULT_FREQUENCY,
    pub chunkSize: usize = DEFAULT_CHUNK_SIZE,
    pub initialSize: usize = DEFAULT_INITIAL_SIZE,
    pub incrementAmount: usize = DEFAULT_INCREMENT_AMOUNT,
}

pub struct ReadableStreamBuffer {
    allocator: std.mem.Allocator,
    buffer: []u8,
    len: usize,
    pub stopped: bool,
    pub frequency: u64,
    pub chunkSize: usize,
    pub incrementAmount: usize,
    allow_push: bool,
    eof_pushed: bool,

    pub static fn init(allocator: std.mem.Allocator, opts: ReadableStreamBufferOptions): !ReadableStreamBuffer {
        const init_size = if (opts.initialSize > 0) opts.initialSize else DEFAULT_INITIAL_SIZE;
        return ReadableStreamBuffer{
            .allocator = allocator,
            .buffer = try unsafe { allocator.alloc(u8, init_size) },
            .len = 0,
            .stopped = false,
            .frequency = opts.frequency,
            .chunkSize = if (opts.chunkSize > 0) opts.chunkSize else DEFAULT_CHUNK_SIZE,
            .incrementAmount = if (opts.incrementAmount > 0) opts.incrementAmount else DEFAULT_INCREMENT_AMOUNT,
            .allow_push = false,
            .eof_pushed = false,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buffer); }
        _.buffer = &.{};
        _.len = 0;
    }

    pub fn size(): usize { return _.len; }
    pub fn maxSize(): usize { return _.buffer.len; }
    pub fn isStopped(): bool { return _.stopped; }
    pub fn isEnded(): bool { return _.stopped and _.len == 0; }

    pub fn put(*_, data: []const u8): !void {
        if (_.stopped) return StreamBufferError.StreamStopped;
        if (data.len == 0) return;
        _.buffer = try growBuffer(_.allocator, _.buffer, _.len, data.len, _.incrementAmount);
        @memcpy(_.buffer[_.len .. _.len + data.len], data);
        _.len += data.len;
    }

    pub fn putEncoded(*_, data: []const u8, encoding: Encoding): !void {
        if (_.stopped) return StreamBufferError.StreamStopped;
        const decoded = try decodeString(_.allocator, data, encoding);
        defer { unsafe { _.allocator.free(decoded); } }
        try _.put(decoded);
    }

    pub fn stop(*_): !void {
        if (_.stopped) return StreamBufferError.AlreadyStopped;
        _.stopped = true;
        if (_.len == 0) _.eof_pushed = true;
    }

    pub fn readChunk(*_): !([]u8)? {
        _.allow_push = true;
        const amount = @min(_.chunkSize, _.len);
        if (amount == 0) {
            if (_.stopped) _.eof_pushed = true;
            return null;
        }
        const chunk = try unsafe { _.allocator.alloc(u8, amount) };
        @memcpy(chunk, _.buffer[0..amount]);
        const remaining = _.len - amount;
        if (remaining > 0) std.mem.copyForwards(u8, _.buffer[0..remaining], _.buffer[amount.._.len]);
        _.len = remaining;
        if (_.len == 0 and _.stopped) _.eof_pushed = true;
        return chunk;
    }

    pub fn readAll(*_): !([]u8)? {
        if (_.len == 0) return null;
        const out = try unsafe { _.allocator.alloc(u8, _.len) };
        @memcpy(out, _.buffer[0.._.len]);
        _.len = 0;
        if (_.stopped) _.eof_pushed = true;
        return out;
    }
}

pub struct WritableStreamBufferOptions {
    pub initialSize: usize = DEFAULT_INITIAL_SIZE,
    pub incrementAmount: usize = DEFAULT_INCREMENT_AMOUNT,
}

pub struct WritableStreamBuffer {
    allocator: std.mem.Allocator,
    buffer: []u8,
    len: usize,
    pub incrementAmount: usize,

    pub static fn init(allocator: std.mem.Allocator, opts: WritableStreamBufferOptions): !WritableStreamBuffer {
        const init_size = if (opts.initialSize > 0) opts.initialSize else DEFAULT_INITIAL_SIZE;
        return WritableStreamBuffer{
            .allocator = allocator,
            .buffer = try unsafe { allocator.alloc(u8, init_size) },
            .len = 0,
            .incrementAmount = if (opts.incrementAmount > 0) opts.incrementAmount else DEFAULT_INCREMENT_AMOUNT,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.buffer); }
        _.buffer = &.{};
        _.len = 0;
    }

    pub fn size(): usize { return _.len; }
    pub fn maxSize(): usize { return _.buffer.len; }

    pub fn write(*_, chunk: []const u8): !void {
        if (chunk.len == 0) return;
        _.buffer = try growBuffer(_.allocator, _.buffer, _.len, chunk.len, _.incrementAmount);
        @memcpy(_.buffer[_.len .. _.len + chunk.len], chunk);
        _.len += chunk.len;
    }

    pub fn writeEncoded(*_, data: []const u8, encoding: Encoding): !void {
        const decoded = try decodeString(_.allocator, data, encoding);
        defer { unsafe { _.allocator.free(decoded); } }
        try _.write(decoded);
    }

    pub fn getContents(*_, length: usize?): !([]u8)? {
        if (_.len == 0) return null;
        const req = if (length != null and length.? > 0) length.? else _.len;
        const take = @min(req, _.len);
        const data = try unsafe { _.allocator.alloc(u8, take) };
        @memcpy(data, _.buffer[0..take]);
        if (take < _.len) std.mem.copyForwards(u8, _.buffer[0 .. _.len - take], _.buffer[take.._.len]);
        _.len -= take;
        return data;
    }

    pub fn getContentsAsString(*_, encoding: Encoding, length: usize?): !([]u8)? {
        const raw = (try _.getContents(length)) ?? return null;
        defer { unsafe { _.allocator.free(raw); } }
        return try encodeBytes(_.allocator, raw, encoding);
    }
}
