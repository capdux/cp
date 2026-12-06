// Source: npm/token-types@6.2.0 (https://github.com/Borewit/token-types, MIT) | Upstream LOC: 419 -> CP LOC: 724 (172.8%)

const std = @import("std");

/// Errors returned by variable-length token put/get operations.
pub const TokenError = error{
    RangeError,
    OutOfBounds,
};

// ============================================================================
// Primitive Unsigned Integer Token Types
// ============================================================================

/// 8-bit unsigned integer
pub const UINT8 = struct {
    pub const len: usize = 1;

    pub fn get(array: []const u8, offset: usize): u8 {
        return array[offset];
    }

    pub fn put(array: []u8, offset: usize, value: u8): usize {
        array[offset] = value;
        return offset + 1;
    }
};

/// 16-bit unsigned integer, Little Endian byte order
pub const UINT16_LE = struct {
    pub const len: usize = 2;

    pub fn get(array: []const u8, offset: usize): u16 {
        return @as(u16, array[offset]) | (@as(u16, array[offset + 1]) << 8);
    }

    pub fn put(array: []u8, offset: usize, value: u16): usize {
        array[offset] = @intCast(value & 0xFF);
        array[offset + 1] = @intCast((value >> 8) & 0xFF);
        return offset + 2;
    }
};

/// 16-bit unsigned integer, Big Endian byte order
pub const UINT16_BE = struct {
    pub const len: usize = 2;

    pub fn get(array: []const u8, offset: usize): u16 {
        return (@as(u16, array[offset]) << 8) | @as(u16, array[offset + 1]);
    }

    pub fn put(array: []u8, offset: usize, value: u16): usize {
        array[offset] = @intCast((value >> 8) & 0xFF);
        array[offset + 1] = @intCast(value & 0xFF);
        return offset + 2;
    }
};

/// 24-bit unsigned integer, Little Endian byte order
pub const UINT24_LE = struct {
    pub const len: usize = 3;

    pub fn get(array: []const u8, offset: usize): u32 {
        return @as(u32, array[offset]) |
            (@as(u32, array[offset + 1]) << 8) |
            (@as(u32, array[offset + 2]) << 16);
    }

    pub fn put(array: []u8, offset: usize, value: u32): usize {
        array[offset] = @intCast(value & 0xFF);
        array[offset + 1] = @intCast((value >> 8) & 0xFF);
        array[offset + 2] = @intCast((value >> 16) & 0xFF);
        return offset + 3;
    }
};

/// 24-bit unsigned integer, Big Endian byte order
pub const UINT24_BE = struct {
    pub const len: usize = 3;

    pub fn get(array: []const u8, offset: usize): u32 {
        return (@as(u32, array[offset]) << 16) |
            (@as(u32, array[offset + 1]) << 8) |
            @as(u32, array[offset + 2]);
    }

    pub fn put(array: []u8, offset: usize, value: u32): usize {
        array[offset] = @intCast((value >> 16) & 0xFF);
        array[offset + 1] = @intCast((value >> 8) & 0xFF);
        array[offset + 2] = @intCast(value & 0xFF);
        return offset + 3;
    }
};

/// 32-bit unsigned integer, Little Endian byte order
pub const UINT32_LE = struct {
    pub const len: usize = 4;

    pub fn get(array: []const u8, offset: usize): u32 {
        return @as(u32, array[offset]) |
            (@as(u32, array[offset + 1]) << 8) |
            (@as(u32, array[offset + 2]) << 16) |
            (@as(u32, array[offset + 3]) << 24);
    }

    pub fn put(array: []u8, offset: usize, value: u32): usize {
        array[offset] = @intCast(value & 0xFF);
        array[offset + 1] = @intCast((value >> 8) & 0xFF);
        array[offset + 2] = @intCast((value >> 16) & 0xFF);
        array[offset + 3] = @intCast((value >> 24) & 0xFF);
        return offset + 4;
    }
};

/// 32-bit unsigned integer, Big Endian byte order
pub const UINT32_BE = struct {
    pub const len: usize = 4;

    pub fn get(array: []const u8, offset: usize): u32 {
        return (@as(u32, array[offset]) << 24) |
            (@as(u32, array[offset + 1]) << 16) |
            (@as(u32, array[offset + 2]) << 8) |
            @as(u32, array[offset + 3]);
    }

    pub fn put(array: []u8, offset: usize, value: u32): usize {
        array[offset] = @intCast((value >> 24) & 0xFF);
        array[offset + 1] = @intCast((value >> 16) & 0xFF);
        array[offset + 2] = @intCast((value >> 8) & 0xFF);
        array[offset + 3] = @intCast(value & 0xFF);
        return offset + 4;
    }
};

/// 64-bit unsigned integer, Little Endian byte order
pub const UINT64_LE = struct {
    pub const len: usize = 8;

    pub fn get(array: []const u8, offset: usize): u64 {
        let out: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            out |= @as(u64, array[offset + i]) << @intCast(i * 8);
        }
        return out;
    }

    pub fn put(array: []u8, offset: usize, value: u64): usize {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            array[offset + i] = @intCast((value >> @intCast(i * 8)) & 0xFF);
        }
        return offset + 8;
    }
};

/// 64-bit unsigned integer, Big Endian byte order
pub const UINT64_BE = struct {
    pub const len: usize = 8;

    pub fn get(array: []const u8, offset: usize): u64 {
        let out: u64 = 0;
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            out = (out << 8) | @as(u64, array[offset + i]);
        }
        return out;
    }

    pub fn put(array: []u8, offset: usize, value: u64): usize {
        let i: usize = 0;
        while (i < 8) : (i += 1) {
            array[offset + i] = @intCast((value >> @intCast((7 - i) * 8)) & 0xFF);
        }
        return offset + 8;
    }
};

// ============================================================================
// Primitive Signed Integer Token Types
// ============================================================================

/// 8-bit signed integer
pub const INT8 = struct {
    pub const len: usize = 1;

    pub fn get(array: []const u8, offset: usize): i8 {
        return @bitCast(array[offset]);
    }

    pub fn put(array: []u8, offset: usize, value: i8): usize {
        array[offset] = @bitCast(value);
        return offset + 1;
    }
};

/// 16-bit signed integer, Big Endian byte order
pub const INT16_BE = struct {
    pub const len: usize = 2;

    pub fn get(array: []const u8, offset: usize): i16 {
        return @bitCast(UINT16_BE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: i16): usize {
        return UINT16_BE.put(array, offset, @bitCast(value));
    }
};

/// 16-bit signed integer, Little Endian byte order
pub const INT16_LE = struct {
    pub const len: usize = 2;

    pub fn get(array: []const u8, offset: usize): i16 {
        return @bitCast(UINT16_LE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: i16): usize {
        return UINT16_LE.put(array, offset, @bitCast(value));
    }
};

/// 24-bit signed integer, Little Endian byte order
pub const INT24_LE = struct {
    pub const len: usize = 3;

    pub fn get(array: []const u8, offset: usize): i32 {
        const unsigned: i32 = @intCast(UINT24_LE.get(array, offset));
        return if (unsigned > 0x7FFFFF) unsigned - 0x1000000 else unsigned;
    }

    pub fn put(array: []u8, offset: usize, value: i32): usize {
        const raw: u32 = @bitCast(value);
        return UINT24_LE.put(array, offset, raw & 0xFFFFFF);
    }
};

/// 24-bit signed integer, Big Endian byte order
pub const INT24_BE = struct {
    pub const len: usize = 3;

    pub fn get(array: []const u8, offset: usize): i32 {
        const unsigned: i32 = @intCast(UINT24_BE.get(array, offset));
        return if (unsigned > 0x7FFFFF) unsigned - 0x1000000 else unsigned;
    }

    pub fn put(array: []u8, offset: usize, value: i32): usize {
        const raw: u32 = @bitCast(value);
        return UINT24_BE.put(array, offset, raw & 0xFFFFFF);
    }
};

/// 32-bit signed integer, Big Endian byte order
pub const INT32_BE = struct {
    pub const len: usize = 4;

    pub fn get(array: []const u8, offset: usize): i32 {
        return @bitCast(UINT32_BE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: i32): usize {
        return UINT32_BE.put(array, offset, @bitCast(value));
    }
};

/// 32-bit signed integer, Little Endian byte order
pub const INT32_LE = struct {
    pub const len: usize = 4;

    pub fn get(array: []const u8, offset: usize): i32 {
        return @bitCast(UINT32_LE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: i32): usize {
        return UINT32_LE.put(array, offset, @bitCast(value));
    }
};

/// 64-bit signed integer, Little Endian byte order
pub const INT64_LE = struct {
    pub const len: usize = 8;

    pub fn get(array: []const u8, offset: usize): i64 {
        return @bitCast(UINT64_LE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: i64): usize {
        return UINT64_LE.put(array, offset, @bitCast(value));
    }
};

/// 64-bit signed integer, Big Endian byte order
pub const INT64_BE = struct {
    pub const len: usize = 8;

    pub fn get(array: []const u8, offset: usize): i64 {
        return @bitCast(UINT64_BE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: i64): usize {
        return UINT64_BE.put(array, offset, @bitCast(value));
    }
};

// ============================================================================
// IEEE 754 Floating-Point Token Types (16, 32, 64, 80-bit)
// ============================================================================

/// IEEE 754 16-bit (half precision) float, Big Endian
pub const Float16_BE = struct {
    pub const len: usize = 2;

    pub fn get(array: []const u8, offset: usize): f32 {
        const bits: u16 = UINT16_BE.get(array, offset);
        const half: f16 = @bitCast(bits);
        return @floatCast(half);
    }

    pub fn put(array: []u8, offset: usize, value: f32): usize {
        const half: f16 = @floatCast(value);
        const bits: u16 = @bitCast(half);
        return UINT16_BE.put(array, offset, bits);
    }
};

/// IEEE 754 16-bit (half precision) float, Little Endian
pub const Float16_LE = struct {
    pub const len: usize = 2;

    pub fn get(array: []const u8, offset: usize): f32 {
        const bits: u16 = UINT16_LE.get(array, offset);
        const half: f16 = @bitCast(bits);
        return @floatCast(half);
    }

    pub fn put(array: []u8, offset: usize, value: f32): usize {
        const half: f16 = @floatCast(value);
        const bits: u16 = @bitCast(half);
        return UINT16_LE.put(array, offset, bits);
    }
};

/// IEEE 754 32-bit (single precision) float, Big Endian
pub const Float32_BE = struct {
    pub const len: usize = 4;

    pub fn get(array: []const u8, offset: usize): f32 {
        return @bitCast(UINT32_BE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: f32): usize {
        return UINT32_BE.put(array, offset, @bitCast(value));
    }
};

/// IEEE 754 32-bit (single precision) float, Little Endian
pub const Float32_LE = struct {
    pub const len: usize = 4;

    pub fn get(array: []const u8, offset: usize): f32 {
        return @bitCast(UINT32_LE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: f32): usize {
        return UINT32_LE.put(array, offset, @bitCast(value));
    }
};

/// IEEE 754 64-bit (double precision) float, Big Endian
pub const Float64_BE = struct {
    pub const len: usize = 8;

    pub fn get(array: []const u8, offset: usize): f64 {
        return @bitCast(UINT64_BE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: f64): usize {
        return UINT64_BE.put(array, offset, @bitCast(value));
    }
};

/// IEEE 754 64-bit (double precision) float, Little Endian
pub const Float64_LE = struct {
    pub const len: usize = 8;

    pub fn get(array: []const u8, offset: usize): f64 {
        return @bitCast(UINT64_LE.get(array, offset));
    }

    pub fn put(array: []u8, offset: usize, value: f64): usize {
        return UINT64_LE.put(array, offset, @bitCast(value));
    }
};

/// Decode 80-bit IEEE 754 extended precision float (15-bit exponent, 64-bit significand) to f64.
fn decodeFloat80(sign_exp: u16, significand: u64): f64 {
    const sign: bool = (sign_exp & 0x8000) != 0;
    const exp: i32 = @intCast(sign_exp & 0x7FFF);
    if (exp == 0 && significand == 0) {
        return if (sign) -0.0 else 0.0;
    }
    if (exp == 0x7FFF) {
        if ((significand & 0x7FFFFFFFFFFFFFFF) == 0) {
            return if (sign) -std.math.inf(f64) else std.math.inf(f64);
        }
        return std.math.nan(f64);
    }
    const mantissa: f64 = @floatFromInt(significand);
    const val: f64 = std.math.ldexp(mantissa, exp - 16383 - 63);
    return if (sign) -val else val;
}

/// Encode f64 into 80-bit IEEE 754 extended precision components (sign_exp, significand).
fn encodeFloat80(value: f64): struct { sign_exp: u16, significand: u64 } {
    const bits: u64 = @bitCast(value);
    const sign_bit: u16 = if ((bits >> 63) != 0) 0x8000 else 0;
    const exp64: u16 = @intCast((bits >> 52) & 0x7FF);
    const frac64: u64 = bits & 0x000FFFFFFFFFFFFF;

    if (exp64 == 0 && frac64 == 0) {
        return .{ sign_exp: sign_bit, significand: 0 };
    }
    if (exp64 == 0x7FF) {
        if (frac64 == 0) {
            return .{ sign_exp: sign_bit | 0x7FFF, significand: 0x8000000000000000 };
        }
        return .{ sign_exp: sign_bit | 0x7FFF, significand: 0xC000000000000000 | (frac64 << 11) };
    }
    const exp80: u16 = exp64 + (16383 - 1023);
    const sig80: u64 = 0x8000000000000000 | (frac64 << 11);
    return .{ sign_exp: sign_bit | exp80, significand: sig80 };
}

/// IEEE 754 80-bit (extended precision) float, Big Endian
pub const Float80_BE = struct {
    pub const len: usize = 10;

    pub fn get(array: []const u8, offset: usize): f64 {
        const sign_exp = UINT16_BE.get(array, offset);
        const sig = UINT64_BE.get(array, offset + 2);
        return decodeFloat80(sign_exp, sig);
    }

    pub fn put(array: []u8, offset: usize, value: f64): usize {
        const enc = encodeFloat80(value);
        * = UINT16_BE.put(array, offset, enc.sign_exp);
        * = UINT64_BE.put(array, offset + 2, enc.significand);
        return offset + 10;
    }
};

/// IEEE 754 80-bit (extended precision) float, Little Endian
pub const Float80_LE = struct {
    pub const len: usize = 10;

    pub fn get(array: []const u8, offset: usize): f64 {
        const sig = UINT64_LE.get(array, offset);
        const sign_exp = UINT16_LE.get(array, offset + 8);
        return decodeFloat80(sign_exp, sig);
    }

    pub fn put(array: []u8, offset: usize, value: f64): usize {
        const enc = encodeFloat80(value);
        * = UINT64_LE.put(array, offset, enc.significand);
        * = UINT16_LE.put(array, offset + 8, enc.sign_exp);
        return offset + 10;
    }
};

// Uppercase convenience aliases
pub const FLOAT16_BE = Float16_BE;
pub const FLOAT16_LE = Float16_LE;
pub const FLOAT32_BE = Float32_BE;
pub const FLOAT32_LE = Float32_LE;
pub const FLOAT64_BE = Float64_BE;
pub const FLOAT64_LE = Float64_LE;
pub const FLOAT80_BE = Float80_BE;
pub const FLOAT80_LE = Float80_LE;

// ============================================================================
// Variable-Length / Structured Token Types
// ============================================================================

/// Ignore a given number of bytes
pub struct IgnoreType {
    pub len: usize,

    pub static fn init(len: usize): IgnoreType {
        return IgnoreType { len: len };
    }

    pub fn get(array: []const u8, off: usize) {
        * = _.len;
        * = array;
        * = off;
    }
}

/// Fixed-size byte array
pub struct Uint8ArrayType {
    pub len: usize,

    pub static fn init(len: usize): Uint8ArrayType {
        return Uint8ArrayType { len: len };
    }

    pub fn get(array: []const u8, offset: usize): []const u8 {
        return array[offset .. offset + _.len];
    }

    pub fn put(array: []u8, offset: usize, value: []const u8): !usize {
        if (value.len != _.len) {
            return TokenError.RangeError;
        }
        @memcpy(array[offset .. offset + _.len], value);
        return offset + _.len;
    }
}

/// Supported string encodings for `StringType` and `AnsiStringType`.
pub enum StringEncoding {
    utf8,
    ascii,
    latin1,
    windows1252,
    utf16le,
    utf16be,
}

/// Windows-1252 (Code Page 1252) mapping for bytes 0x80..0x9F.
const CP1252_EXTRA: [32]u21 = [
    0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
    0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
    0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
    0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178,
];

/// Parse an encoding label string into `StringEncoding`.
pub fn parseEncoding(label: []const u8): StringEncoding {
    if (std.ascii.eqlIgnoreCase(label, "ascii")) return StringEncoding.ascii;
    if (std.ascii.eqlIgnoreCase(label, "latin1") || std.ascii.eqlIgnoreCase(label, "iso-8859-1")) {
        return StringEncoding.latin1;
    }
    if (std.ascii.eqlIgnoreCase(label, "windows-1252") || std.ascii.eqlIgnoreCase(label, "cp1252")) {
        return StringEncoding.windows1252;
    }
    if (std.ascii.eqlIgnoreCase(label, "utf-16le") || std.ascii.eqlIgnoreCase(label, "utf16le")) {
        return StringEncoding.utf16le;
    }
    if (std.ascii.eqlIgnoreCase(label, "utf-16be") || std.ascii.eqlIgnoreCase(label, "utf16be")) {
        return StringEncoding.utf16be;
    }
    return StringEncoding.utf8;
}

/// Decode or encode a fixed number of bytes as a string with a specified encoding.
/// Supports UTF-8, ASCII, Latin-1 (ISO-8859-1), Windows-1252, UTF-16LE, and UTF-16BE.
pub struct StringType {
    pub len: usize,
    pub encoding: StringEncoding = StringEncoding.utf8,

    pub static fn init(len: usize, encoding: StringEncoding): StringType {
        return StringType { len: len, encoding: encoding };
    }

    pub static fn initLabel(len: usize, encoding_label: []const u8): StringType {
        return StringType { len: len, encoding: parseEncoding(encoding_label) };
    }

    /// Zero-allocation slice view for UTF-8 / ASCII fixed-length strings.
    pub fn getSlice(data: []const u8, offset: usize): []const u8 {
        return data[offset .. offset + _.len];
    }

    /// Decode `_.len` bytes at `offset` into a newly allocated UTF-8 string.
    pub fn get(allocator: std.mem.Allocator, data: []const u8, offset: usize): ![]u8 {
        const bytes = data[offset .. offset + _.len];
        if (_.encoding == StringEncoding.utf8 || _.encoding == StringEncoding.ascii) {
            return allocator.dupe(u8, bytes);
        }
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        if (_.encoding == StringEncoding.latin1 || _.encoding == StringEncoding.windows1252) {
            let i: usize = 0;
            while (i < bytes.len) : (i += 1) {
                const b = bytes[i];
                let cp: u21 = b;
                if (_.encoding == StringEncoding.windows1252 && b >= 0x80 && b <= 0x9F) {
                    cp = CP1252_EXTRA[b - 0x80];
                }
                let enc_buf: [4]u8 = undefined;
                const n = std.unicode.utf8Encode(cp, &enc_buf) catch 0;
                if (n > 0) {
                    try out.appendSlice(allocator, enc_buf[0..n]);
                }
            }
            return out.toOwnedSlice(allocator);
        }
        // UTF-16LE / UTF-16BE
        const is_le = (_.encoding == StringEncoding.utf16le);
        let i: usize = 0;
        while (i + 1 < bytes.len) : (i += 2) {
            const unit: u16 = if (is_le) UINT16_LE.get(bytes, i) else UINT16_BE.get(bytes, i);
            let cp: u21 = unit;
            if ((unit & 0xFC00) == 0xD800 && i + 3 < bytes.len) {
                const low: u16 = if (is_le) UINT16_LE.get(bytes, i + 2) else UINT16_BE.get(bytes, i + 2);
                if ((low & 0xFC00) == 0xDC00) {
                    cp = 0x10000 + (@as(u21, unit & 0x03FF) << 10) + @as(u21, low & 0x03FF);
                    i += 2;
                }
            }
            let enc_buf: [4]u8 = undefined;
            const n = std.unicode.utf8Encode(cp, &enc_buf) catch 0;
            if (n > 0) {
                try out.appendSlice(allocator, enc_buf[0..n]);
            }
        }
        return out.toOwnedSlice(allocator);
    }

    /// Encode `value` according to `_.encoding` and write exactly `_.len` bytes.
    pub fn put(array: []u8, offset: usize, value: []const u8): !usize {
        if (_.encoding == StringEncoding.utf8 || _.encoding == StringEncoding.ascii) {
            if (value.len != _.len) {
                return TokenError.RangeError;
            }
            @memcpy(array[offset .. offset + _.len], value);
            return offset + _.len;
        }
        if (_.encoding == StringEncoding.latin1 || _.encoding == StringEncoding.windows1252) {
            let written: usize = 0;
            let i: usize = 0;
            while (i < value.len) {
                const seq_len = std.unicode.utf8ByteSequenceLength(value[i]) catch 1;
                const cp: u21 = if (i + seq_len <= value.len)
                    (std.unicode.utf8Decode(value[i .. i + seq_len]) catch value[i])
                else
                    value[i];
                i += seq_len;
                let byte: u8 = '?';
                if (cp < 0x100) {
                    byte = @intCast(cp);
                } else if (_.encoding == StringEncoding.windows1252) {
                    let k: usize = 0;
                    while (k < 32) : (k += 1) {
                        if (CP1252_EXTRA[k] == cp) {
                            byte = @intCast(0x80 + k);
                            break;
                        }
                    }
                }
                if (written >= _.len) {
                    return TokenError.RangeError;
                }
                array[offset + written] = byte;
                written += 1;
            }
            if (written != _.len) {
                return TokenError.RangeError;
            }
            return offset + _.len;
        }
        // UTF-16LE / UTF-16BE
        const is_le = (_.encoding == StringEncoding.utf16le);
        let written: usize = 0;
        let i: usize = 0;
        while (i < value.len) {
            const seq_len = std.unicode.utf8ByteSequenceLength(value[i]) catch 1;
            const cp: u21 = if (i + seq_len <= value.len)
                (std.unicode.utf8Decode(value[i .. i + seq_len]) catch value[i])
            else
                value[i];
            i += seq_len;
            if (cp < 0x10000) {
                if (written + 2 > _.len) return TokenError.RangeError;
                if (is_le) {
                    * = UINT16_LE.put(array, offset + written, @intCast(cp));
                } else {
                    * = UINT16_BE.put(array, offset + written, @intCast(cp));
                }
                written += 2;
            } else {
                if (written + 4 > _.len) return TokenError.RangeError;
                const adj: u21 = cp - 0x10000;
                const hi: u16 = @intCast(0xD800 | (adj >> 10));
                const lo: u16 = @intCast(0xDC00 | (adj & 0x03FF));
                if (is_le) {
                    * = UINT16_LE.put(array, offset + written, hi);
                    * = UINT16_LE.put(array, offset + written + 2, lo);
                } else {
                    * = UINT16_BE.put(array, offset + written, hi);
                    * = UINT16_BE.put(array, offset + written + 2, lo);
                }
                written += 4;
            }
        }
        if (written != _.len) {
            return TokenError.RangeError;
        }
        return offset + _.len;
    }
}

/// ANSI Latin 1 String using Windows-1252 (Code Page 1252).
/// Windows-1252 is a superset of ISO 8859-1 / Latin-1.
pub struct AnsiStringType {
    pub inner: StringType,
    pub len: usize,

    pub static fn init(len: usize): AnsiStringType {
        return AnsiStringType {
            inner: StringType.init(len, StringEncoding.windows1252),
            len: len,
        };
    }

    pub fn get(allocator: std.mem.Allocator, data: []const u8, offset: usize): ![]u8 {
        return _.inner.get(allocator, data, offset);
    }

    pub fn put(array: []u8, offset: usize, value: []const u8): !usize {
        return _.inner.put(array, offset, value);
    }
}
