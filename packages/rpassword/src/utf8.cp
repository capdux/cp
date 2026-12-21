// packages/rpassword/src/utf8.cp — UTF-8 character decoding, line normalization, and secure zeroizing buffer

const std = @import("std");
import { isValidUtf8 } from "cap:utf8";

pub const REPLACEMENT_CHAR: u21 = 0xFFFD;

/// Error set for password reading and terminal I/O operations.
pub const RpasswordError = error {
    UnexpectedEof,
    Interrupted,
    NotFound,
    PermissionDenied,
    NotATty,
    InvalidUtf8,
    IoError,
    OutOfMemory,
};

/// Securely zero a mutable byte slice so the compiler cannot elide the wipe.
pub fn zeroizeBytes(buf: []u8) {
    std.crypto.secureZero(u8, buf);
}

/// Return true if a Unicode scalar value is a C0/C1 control character (matching Rust `char::is_control`).
pub fn isControlChar(cp: u21): bool {
    return (cp <= 0x1F) or (cp >= 0x7F and cp <= 0x9F);
}

/// Return the UTF-8 byte length of a Unicode scalar value (1..=4).
pub fn utf8ByteLen(cp: u21): usize {
    if (cp <= 0x7F) return 1;
    if (cp <= 0x7FF) return 2;
    if (cp <= 0xFFFF) return 3;
    return 4;
}

/// Encode a Unicode scalar value into `out` (must have at least 4 bytes) and return byte count.
pub fn encodeUtf8(cp: u21, out: *[4]u8): usize {
    if (cp <= 0x7F) {
        out[0] = @intCast(cp);
        return 1;
    }
    if (cp <= 0x7FF) {
        out[0] = @intCast(0xC0 | (cp >> 6));
        out[1] = @intCast(0x80 | (cp & 0x3F));
        return 2;
    }
    if (cp <= 0xFFFF) {
        out[0] = @intCast(0xE0 | (cp >> 12));
        out[1] = @intCast(0x80 | ((cp >> 6) & 0x3F));
        out[2] = @intCast(0x80 | (cp & 0x3F));
        return 3;
    }
    out[0] = @intCast(0xF0 | (cp >> 18));
    out[1] = @intCast(0x80 | ((cp >> 12) & 0x3F));
    out[2] = @intCast(0x80 | ((cp >> 6) & 0x3F));
    out[3] = @intCast(0x80 | (cp & 0x3F));
    return 4;
}

/// Decode a single UTF-8 scalar value from a byte slice (2..=4 bytes), returning `REPLACEMENT_CHAR` if invalid.
pub fn decodeUtf8Exact(bytes: []const u8): u21 {
    if (bytes.len == 0 or !isValidUtf8(bytes)) return REPLACEMENT_CHAR;
    const cp = std.unicode.utf8Decode(bytes) catch return REPLACEMENT_CHAR;
    return cp;
}

/// Determine the expected UTF-8 sequence width from a lead byte, or 0 if invalid.
pub fn utf8LeadWidth(lead: u8): usize {
    if (lead <= 0x7F) return 1;
    if (lead >= 0xC2 and lead <= 0xDF) return 2;
    if (lead >= 0xE0 and lead <= 0xEF) return 3;
    if (lead >= 0xF0 and lead <= 0xF4) return 4;
    return 0;
}

/// Read one UTF-8 character from an in-memory byte slice cursor, advancing `pos.*`.
pub fn readCharFromSlice(data: []const u8, pos: *usize): !u21 {
    if (pos.* >= data.len) return RpasswordError.UnexpectedEof;
    const first = data[pos.*];
    pos.* += 1;
    if (first <= 0x7F) return @as(u21, first);
    const width = utf8LeadWidth(first);
    if (width == 0) return REPLACEMENT_CHAR;

    let buf: [4]u8 = [first, 0, 0, 0];
    for (i of 1..width) {
        if (pos.* >= data.len) return REPLACEMENT_CHAR;
        buf[i] = data[pos.*];
        pos.* += 1;
    }
    return decodeUtf8Exact(buf[0..width]);
}

/// Read one UTF-8 character from a POSIX file descriptor.
pub fn readCharFromFd(fd: c_int): !u21 {
    let b: [1]u8 = [0];
    const n = std.c.read(fd, &b, 1);
    if (n < 0) return RpasswordError.IoError;
    if (n == 0) return RpasswordError.UnexpectedEof;
    const first = b[0];
    if (first <= 0x7F) return @as(u21, first);
    const width = utf8LeadWidth(first);
    if (width == 0) return REPLACEMENT_CHAR;

    let buf: [4]u8 = [first, 0, 0, 0];
    for (i of 1..width) {
        const nr = std.c.read(fd, &b, 1);
        if (nr < 0) return RpasswordError.IoError;
        if (nr == 0) return REPLACEMENT_CHAR;
        buf[i] = b[0];
    }
    return decodeUtf8Exact(buf[0..width]);
}

/// Strip trailing `\n`, `\r`, and Windows/Unix line-ending artifacts (mirrors `rtoolbox::fix_line_issues`).
pub fn fixLineIssues(line: []const u8): []const u8 {
    let end = line.len;
    if (end > 0 and line[end - 1] == '\n') end -= 1;
    if (end > 0 and line[end - 1] == '\r') end -= 1;
    // Also handle `\x00` terminator if present
    while (end > 0 and line[end - 1] == 0) end -= 1;
    return line[0..end];
}

/// Dynamic byte buffer that securely zeroes its backing memory on `clear()` and `deinit()`.
pub struct SafeBuffer {
    pub alloc: std.mem.Allocator;
    pub data: []u8;
    pub len: usize = 0;

    pub static fn init(alloc: std.mem.Allocator): SafeBuffer {
        let empty: [0]u8 = [];
        return SafeBuffer { alloc: alloc, data: empty[0..0], len: 0 };
    }

    pub fn asSlice(): []const u8 {
        return _.data[0.._.len];
    }

    pub fn isEmpty(): bool {
        return _.len == 0;
    }

    pub fn ensureCapacity(*_, needed: usize): !void {
        if (needed <= _.data.len) return;
        let new_cap: usize = if (_.data.len == 0) 32 else _.data.len * 2;
        while (new_cap < needed) new_cap *= 2;
        let new_buf = unsafe { _.alloc.alloc(u8, new_cap) } catch return RpasswordError.OutOfMemory;
        if (_.len > 0) @memcpy(new_buf[0.._.len], _.data[0.._.len]);
        if (_.data.len > 0) {
            zeroizeBytes(_.data);
            unsafe { _.alloc.free(_.data); }
        }
        _.data = new_buf;
    }

    pub fn appendSlice(*_, bytes: []const u8): !void {
        if (bytes.len == 0) return;
        try _.ensureCapacity(_.len + bytes.len);
        @memcpy(_.data[_.len..(_.len + bytes.len)], bytes);
        _.len += bytes.len;
    }

    pub fn appendChar(*_, cp: u21): !void {
        let enc: [4]u8 = undefined;
        const n = encodeUtf8(cp, &enc);
        try _.appendSlice(enc[0..n]);
    }

    pub fn truncate(*_, new_len: usize) {
        if (new_len >= _.len) return;
        zeroizeBytes(_.data[new_len.._.len]);
        _.len = new_len;
    }

    pub fn clear(*_) {
        if (_.len > 0) zeroizeBytes(_.data[0.._.len]);
        _.len = 0;
    }

    /// Return a newly allocated copy of the contents and securely clear this buffer.
    pub fn intoOwnedSlice(*_): ![]u8 {
        const out = unsafe { _.alloc.alloc(u8, _.len) } catch return RpasswordError.OutOfMemory;
        if (_.len > 0) @memcpy(out, _.data[0.._.len]);
        _.deinit();
        return out;
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) {
            zeroizeBytes(_.data);
            unsafe { _.alloc.free(_.data); }
            let empty: [0]u8 = [];
            _.data = empty[0..0];
        }
        _.len = 0;
    }
}
