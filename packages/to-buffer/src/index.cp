// Source: npm/to-buffer@1.2.2 (https://github.com/browserify/to-buffer, MIT) | Upstream LOC: 109 -> CP LOC: 145 (133.0%)

const std = @import("std");

/// String encodings supported by `toBuffer(data, encoding)`.
pub enum Encoding {
    Utf8,
    Ascii,
    Latin1,
    Hex,
    Base64,
}

/// Errors returned by `toBuffer` mirroring `TypeError` and `RangeError` from `to-buffer@1.2.2`.
pub const ToBufferError = error{
    InvalidType,
    ByteOutOfRange,
    InvalidEncoding,
    OutOfMemory,
};

/// Input view descriptor mirroring `ArrayBufferView` (`buffer`, `byteOffset`, `byteLength`).
pub struct BufferView {
    pub buffer: []const u8,
    pub byte_offset: usize,
    pub byte_length: usize,
}

/// Tagged input union mirroring all accepted JS types in `to-buffer@1.2.2`.
pub const BufferInput = union(enum) {
    bytes: []const u8,
    string_val: []const u8,
    view: BufferView,
    number_array: []const f64,
    invalid: void,
};

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Decode a string using `encoding` into a newly allocated byte buffer.
pub fn fromString(allocator: std.mem.Allocator, data: []const u8, encoding: Encoding): ToBufferError![]u8 {
    switch (encoding) {
        .Utf8, .Latin1 => {
            return unsafe { allocator.dupe(u8, data) } catch return ToBufferError.OutOfMemory;
        },
        .Ascii => {
            let out = unsafe { allocator.alloc(u8, data.len) } catch return ToBufferError.OutOfMemory;
            let i: usize = 0;
            while (i < data.len) {
                out[i] = data[i] & 0x7f;
                i += 1;
            }
            return out;
        },
        .Hex => {
            const pair_count = data.len / 2;
            let out = unsafe { allocator.alloc(u8, pair_count) } catch return ToBufferError.OutOfMemory;
            errdefer { unsafe { allocator.free(out); } }
            let i: usize = 0;
            while (i < pair_count) {
                const hi = hexVal(data[i * 2]) orelse return ToBufferError.InvalidEncoding;
                const lo = hexVal(data[i * 2 + 1]) orelse return ToBufferError.InvalidEncoding;
                out[i] = (hi << 4) | lo;
                i += 1;
            }
            return out;
        },
        .Base64 => {
            const decoder = std.base64.standard.Decoder;
            const size = decoder.calcSizeForSlice(data) catch return ToBufferError.InvalidEncoding;
            let out = unsafe { allocator.alloc(u8, size) } catch return ToBufferError.OutOfMemory;
            errdefer { unsafe { allocator.free(out); } }
            decoder.decode(out, data) catch return ToBufferError.InvalidEncoding;
            return out;
        },
    }
}

/// Validate and convert a numeric array (`[]const f64`) into a byte buffer.
/// Mirrors `x < 0 || x > 255 || ~~x !== x` RangeError validation in `to-buffer@1.2.2`.
pub fn fromNumberArray(allocator: std.mem.Allocator, items: []const f64): ToBufferError![]u8 {
    let i: usize = 0;
    while (i < items.len) {
        const x = items[i];
        if (std.math.isNan(x) || std.math.isInf(x) || x < 0.0 || x > 255.0 || @trunc(x) != x) {
            return ToBufferError.ByteOutOfRange;
        }
        i += 1;
    }
    let out = unsafe { allocator.alloc(u8, items.len) } catch return ToBufferError.OutOfMemory;
    i = 0;
    while (i < items.len) {
        out[i] = @as(u8, @intFromFloat(items[i]));
        i += 1;
    }
    return out;
}

/// Convert `input` (`bytes`, `string_val`, `view`, `number_array`) into an owned `[]u8` buffer.
/// Mirrors `toBuffer(data, encoding)` from `to-buffer@1.2.2`.
pub fn toBuffer(allocator: std.mem.Allocator, input: BufferInput, encoding: Encoding): ToBufferError![]u8 {
    switch (input) {
        .bytes => |b| return unsafe { allocator.dupe(u8, b) } catch return ToBufferError.OutOfMemory,
        .string_val => |s| return fromString(allocator, s, encoding),
        .view => |v| {
            if (v.byte_length == 0) {
                return unsafe { allocator.alloc(u8, 0) } catch return ToBufferError.OutOfMemory;
            }
            if (v.byte_offset + v.byte_length > v.buffer.len) {
                return ToBufferError.ByteOutOfRange;
            }
            return unsafe { allocator.dupe(u8, v.buffer[v.byte_offset .. v.byte_offset + v.byte_length]) } catch return ToBufferError.OutOfMemory;
        },
        .number_array => |arr| return fromNumberArray(allocator, arr),
        .invalid => return ToBufferError.InvalidType,
    }
}
