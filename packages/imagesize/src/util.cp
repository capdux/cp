// Binary reading, bit extraction, and bounded text scanning utilities.
// Ported 1:1 from Rust `imagesize` 0.15.0 (`src/util.rs`).
const std = @import("std");
import {
    Cursor,
    ImageError,
    U8Result,
    U16Result,
    U32Result,
    I32Result,
    U64Result,
    UsizeResult,
} from "./types.cp";

/// Byte order used for multi-byte integer decoding (e.g. TIFF, EXR, PNG).
pub enum Endian {
    Little,
    Big,
}

/// Read an unsigned 64-bit integer with the specified `endianness`.
pub fn readU64(reader: *Cursor, endianness: Endian): U64Result {
    let buf: [8]u8 = [0, 0, 0, 0, 0, 0, 0, 0];
    const err_opt = reader.readExact(&buf);
    if (err_opt != null) {
        return U64Result { err: err_opt.? };
    }
    switch (endianness) {
        .Little => {
            let val: u64 = 0;
            let i: usize = 8;
            while (i > 0) {
                i -= 1;
                val = (val << 8) | @as(u64, buf[i]);
            }
            return U64Result { ok: val };
        },
        .Big => {
            let val: u64 = 0;
            let i: usize = 0;
            while (i < 8) {
                val = (val << 8) | @as(u64, buf[i]);
                i += 1;
            }
            return U64Result { ok: val };
        },
    }
}

/// Read a signed 32-bit integer with the specified `endianness`.
pub fn readI32(reader: *Cursor, endianness: Endian): I32Result {
    const u_res = readU32(reader, endianness);
    switch (u_res) {
        .ok => |v| return I32Result { ok: @as(i32, @bitCast(v)) },
        .err => |e| return I32Result { err: e },
    }
}

/// Read an unsigned 32-bit integer with the specified `endianness`.
pub fn readU32(reader: *Cursor, endianness: Endian): U32Result {
    let buf: [4]u8 = [0, 0, 0, 0];
    const err_opt = reader.readExact(&buf);
    if (err_opt != null) {
        return U32Result { err: err_opt.? };
    }
    switch (endianness) {
        .Little => {
            const val: u32 = @as(u32, buf[0])
                | (@as(u32, buf[1]) << 8)
                | (@as(u32, buf[2]) << 16)
                | (@as(u32, buf[3]) << 24);
            return U32Result { ok: val };
        },
        .Big => {
            const val: u32 = (@as(u32, buf[0]) << 24)
                | (@as(u32, buf[1]) << 16)
                | (@as(u32, buf[2]) << 8)
                | @as(u32, buf[3]);
            return U32Result { ok: val };
        },
    }
}

/// Read an unsigned 24-bit integer with the specified `endianness`, widened to `u32`.
pub fn readU24(reader: *Cursor, endianness: Endian): U32Result {
    let buf: [3]u8 = [0, 0, 0];
    const err_opt = reader.readExact(&buf);
    if (err_opt != null) {
        return U32Result { err: err_opt.? };
    }
    switch (endianness) {
        .Little => {
            const val: u32 = (@as(u32, buf[2]) << 16) | (@as(u32, buf[1]) << 8) | @as(u32, buf[0]);
            return U32Result { ok: val };
        },
        .Big => {
            const val: u32 = (@as(u32, buf[0]) << 16) | (@as(u32, buf[1]) << 8) | @as(u32, buf[2]);
            return U32Result { ok: val };
        },
    }
}

/// Read an unsigned 16-bit integer with the specified `endianness`.
pub fn readU16(reader: *Cursor, endianness: Endian): U16Result {
    let buf: [2]u8 = [0, 0];
    const err_opt = reader.readExact(&buf);
    if (err_opt != null) {
        return U16Result { err: err_opt.? };
    }
    switch (endianness) {
        .Little => {
            const val: u16 = @as(u16, buf[0]) | (@as(u16, buf[1]) << 8);
            return U16Result { ok: val };
        },
        .Big => {
            const val: u16 = (@as(u16, buf[0]) << 8) | @as(u16, buf[1]);
            return U16Result { ok: val };
        },
    }
}

/// Read a single unsigned byte from `reader`.
pub fn readU8(reader: *Cursor): U8Result {
    let buf: [1]u8 = [0];
    const err_opt = reader.readExact(&buf);
    if (err_opt != null) {
        return U8Result { err: err_opt.? };
    }
    return U8Result { ok: buf[0] };
}

/// Extract `num_bits` bits starting at `offset` from a 128-bit word `source`,
/// validating that `offset + num_bits < total_bits`.
pub fn readBits(source: u128, num_bits: usize, offset: usize, total_bits: usize): UsizeResult {
    if (offset + num_bits < total_bits) {
        const shifted: u128 = source >> @as(u7, @intCast(offset));
        const mask: usize = (@as(usize, 1) << @as(u6, @intCast(num_bits))) - 1;
        return UsizeResult { ok: @as(usize, @truncate(shifted)) & mask };
    }
    return UsizeResult { err: ImageError.CorruptedImage };
}

/// 4-byte ISO BMFF box header consisting of a 4-byte ASCII tag and big-endian size.
pub struct TagInfo {
    pub tag: [4]u8,
    pub size: usize,
}

/// Result of reading an ISO BMFF tag.
pub union(enum) TagResult {
    ok: TagInfo,
    err: ImageError,
}

/// Assumes tags are in format of big-endian 32-bit size followed by 4-char tag.
pub fn readTag(reader: *Cursor): TagResult {
    const size_res = readU32(reader, Endian.Big);
    let box_size: usize = 0;
    switch (size_res) {
        .ok => |v| box_size = @as(usize, @intCast(v)),
        .err => |e| return TagResult { err: e },
    }
    let tag_buf: [4]u8 = [0, 0, 0, 0];
    const err_opt = reader.readExact(&tag_buf);
    if (err_opt != null) {
        return TagResult { err: err_opt.? };
    }
    return TagResult {
        ok: TagInfo {
            tag: tag_buf,
            size: box_size,
        },
    };
}

/// Fixed-capacity buffer result for bounded string/byte reads without heap allocation.
pub struct CappedBuf {
    pub buf: [1024]u8,
    pub len: usize,

    pub fn slice(): []const u8 {
        return _.buf[0.._.len];
    }
}

/// Result of a capped read operation.
pub union(enum) CappedBufResult {
    ok: CappedBuf,
    err: ImageError,
}

/// Check if byte `b` is ASCII whitespace (`' '`, `'\t'`, `'\n'`, `'\r'`, `0x0C`).
pub fn isAsciiWhitespace(b: u8): bool {
    return b == ' ' or b == '\t' or b == '\n' or b == '\r' or b == 0x0C;
}

/// Read bytes until `delimiter` is encountered, failing if `max_size` bytes are read first.
pub fn readUntilCapped(reader: *Cursor, delimiter: u8, max_size: usize): CappedBufResult {
    const cap = if (max_size <= 1024) max_size else 1024;
    let out = CappedBuf {
        buf: [0; 1024],
        len: 0,
    };
    let amount_read: usize = 0;

    while (amount_read < cap) {
        const b_res = readU8(reader);
        let b: u8 = 0;
        switch (b_res) {
            .ok => |v| b = v,
            .err => |e| return CappedBufResult { err: e },
        }
        if (b == delimiter) {
            return CappedBufResult { ok: out };
        }
        out.buf[out.len] = b;
        out.len += 1;
        amount_read += 1;
    }

    return CappedBufResult { err: ImageError.InvalidData };
}

/// Skips all starting whitespace characters and then reads bytes until the next whitespace character.
/// Example: `"    test   string"` => `"test"`
pub fn readUntilWhitespace(reader: *Cursor, max_size: usize): CappedBufResult {
    const cap = if (max_size <= 1024) max_size else 1024;
    let out = CappedBuf {
        buf: [0; 1024],
        len: 0,
    };
    let amount_read: usize = 0;
    let seen_non_whitespace = false;

    while (amount_read < cap) {
        amount_read += 1;
        const b_res = readU8(reader);
        let b: u8 = 0;
        switch (b_res) {
            .ok => |v| b = v,
            .err => |e| return CappedBufResult { err: e },
        }
        if (isAsciiWhitespace(b)) {
            if (seen_non_whitespace) {
                return CappedBufResult { ok: out };
            }
            continue;
        }
        out.buf[out.len] = b;
        out.len += 1;
        seen_non_whitespace = true;
    }

    return CappedBufResult { err: ImageError.InvalidData };
}

/// Read a newline-terminated line up to `max_size` bytes.
pub fn readLineCapped(reader: *Cursor, max_size: usize): CappedBufResult {
    return readUntilCapped(reader, '\n', max_size);
}

/// Read a NUL-terminated string up to `max_size` bytes.
pub fn readNullTerminatedString(reader: *Cursor, max_size: usize): CappedBufResult {
    return readUntilCapped(reader, 0, max_size);
}

/// Compare two byte slices for equality.
pub fn bytesEqual(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) {
        return false;
    }
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Return `true` if `data` starts with `prefix`.
pub fn startsWith(data: []const u8, prefix: []const u8): bool {
    if (data.len < prefix.len) {
        return false;
    }
    return bytesEqual(data[0..prefix.len], prefix);
}

/// Trim leading and trailing ASCII whitespace from a byte slice.
pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len and isAsciiWhitespace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start and isAsciiWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

/// Parse an unsigned decimal integer from an ASCII slice, returning `null` on invalid input.
pub fn parseUsizeAscii(s: []const u8): usize? {
    if (s.len == 0) {
        return null;
    }
    let val: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' or c > '9') {
            return null;
        }
        const mul_res = @mulWithOverflow(val, 10);
        if (mul_res[1] != 0) {
            return null;
        }
        const add_res = @addWithOverflow(mul_res[0], @as(usize, @intCast(c - '0')));
        if (add_res[1] != 0) {
            return null;
        }
        val = add_res[0];
        i += 1;
    }
    return val;
}
