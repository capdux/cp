// 1:1 port of stream-buffers/lib/constants.js plus encoding helpers.
const std = @import("std");

/// Default initial buffer capacity in bytes (8 KiB).
pub const DEFAULT_INITIAL_SIZE: usize = 8 * 1024;

/// Default buffer growth increment in bytes (8 KiB).
pub const DEFAULT_INCREMENT_AMOUNT: usize = 8 * 1024;

/// Default chunk emission interval in milliseconds.
pub const DEFAULT_FREQUENCY: u64 = 1;

/// Default readable chunk size in bytes (1 KiB).
pub const DEFAULT_CHUNK_SIZE: usize = 1024;

/// Supported string encodings for `putEncoded` / `getContentsAsString`.
pub enum Encoding {
    Utf8,
    Ascii,
    Latin1,
    Hex,
    Base64,
}

/// Errors returned by `ReadableStreamBuffer` / `WritableStreamBuffer`.
pub const StreamBufferError = error{
    AlreadyStopped,
    StreamStopped,
    InvalidHex,
    InvalidBase64,
    OutOfMemory,
};

fn hexVal(ch: u8): u8? {
    if (ch >= '0' and ch <= '9') return ch - '0';
    if (ch >= 'a' and ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' and ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Decode a string according to `encoding` into a newly allocated byte slice.
pub fn decodeString(allocator: std.mem.Allocator, data: []const u8, encoding: Encoding): ![]u8 {
    switch (encoding) {
        .Utf8, .Ascii, .Latin1 => return allocator.dupe(u8, data),
        .Hex => {
            if (data.len % 2 != 0) {
                return StreamBufferError.InvalidHex;
            }
            const out_len = data.len / 2;
            let out = try allocator.alloc(u8, out_len);
            errdefer allocator.free(out);
            let i: usize = 0;
            while (i < out_len) {
                const hi = hexVal(data[i * 2]) orelse return StreamBufferError.InvalidHex;
                const lo = hexVal(data[i * 2 + 1]) orelse return StreamBufferError.InvalidHex;
                out[i] = (hi << 4) | lo;
                i += 1;
            }
            return out;
        },
        .Base64 => {
            const decoded_len = std.base64.standard.Decoder.calcSizeForSlice(data) catch {
                return StreamBufferError.InvalidBase64;
            };
            let out = try allocator.alloc(u8, decoded_len);
            errdefer allocator.free(out);
            std.base64.standard.Decoder.decode(out, data) catch {
                return StreamBufferError.InvalidBase64;
            };
            return out;
        },
    }
}

/// Encode raw bytes according to `encoding` into a newly allocated string slice.
pub fn encodeBytes(allocator: std.mem.Allocator, raw: []const u8, encoding: Encoding): ![]u8 {
    switch (encoding) {
        .Utf8, .Ascii, .Latin1 => return allocator.dupe(u8, raw),
        .Hex => {
            const alphabet = "0123456789abcdef";
            let out = try allocator.alloc(u8, raw.len * 2);
            let i: usize = 0;
            while (i < raw.len) {
                out[i * 2] = alphabet[@as(usize, raw[i] >> 4)];
                out[i * 2 + 1] = alphabet[@as(usize, raw[i] & 0x0f)];
                i += 1;
            }
            return out;
        },
        .Base64 => {
            const enc_len = std.base64.standard.Encoder.calcSize(raw.len);
            let out = try allocator.alloc(u8, enc_len);
            * = std.base64.standard.Encoder.encode(out, raw);
            return out;
        },
    }
}

/// Compute the new buffer capacity when appending `incoming_size` bytes,
/// growing by exact multiples of `increment_amount` (mirrors `Math.ceil((incoming - free) / inc)`).
pub fn calcNewCapacity(current_cap: usize, current_len: usize, incoming_size: usize, increment_amount: usize): usize {
    const free_space = current_cap - current_len;
    if (free_space >= incoming_size) {
        return current_cap;
    }
    const deficit = incoming_size - free_space;
    const inc = if (increment_amount > 0) increment_amount else DEFAULT_INCREMENT_AMOUNT;
    const factor = (deficit + inc - 1) / inc;
    return current_cap + inc * factor;
}
