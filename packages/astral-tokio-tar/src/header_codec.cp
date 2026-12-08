// Low-level 512-byte TAR header field codecs: octal, GNU base-256 binary, checksums, and UStar path splitting.
const std = @import("std");

pub const HEADER_SIZE: usize = 512;

/// Returns `true` if all 512 bytes in `block` are zero (TAR EOF marker block).
pub fn isZeroBlock(block: *const [512]u8): bool {
    for (b in block.*) {
        if (b != 0) return false;
    }
    return true;
}

/// Truncates a fixed-size header byte slice at the first NUL byte (`0x00`).
pub fn truncateNull(slice: []const u8): []const u8 {
    if (nul := std.mem.indexOfScalar(u8, slice, 0)) {
        return slice[0..nul];
    }
    return slice;
}

/// Parses an ASCII octal integer from a TAR header field, trimming NULs and spaces.
/// An all-NUL / all-space field parses as `0`.
pub fn octalFrom(slice: []const u8): !u64 {
    const tr = truncateNull(slice);
    const trimmed = std.mem.trim(u8, tr, " \t\x00");
    if (trimmed.len == 0) return 0;

    let acc: u64 = 0;
    for (ch in trimmed) {
        if (ch < '0' or ch > '7') return error.InvalidOctal;
        const digit: u64 = @intCast(ch - '0');
        acc = std.math.mul(u64, acc, 8) catch return error.InvalidOctal;
        acc = std.math.add(u64, acc, digit) catch return error.InvalidOctal;
    }
    return acc;
}

/// Encodes `val` as a NUL-terminated, zero-padded ASCII octal string into `dst`.
pub fn octalInto(dst: []u8, val: u64): !void {
    if (dst.len < 2) return error.InvalidNumericField;
    @memset(dst, '0');
    dst[dst.len - 1] = 0;

    let v = val;
    let idx: usize = dst.len - 1;
    while (idx > 0) {
        idx -= 1;
        dst[idx] = @intCast('0' + (v & 7));
        v >>= 3;
    }
    if (v != 0) return error.InvalidNumericField;
}

/// Encodes `val` in GNU base-256 (big-endian binary with high bit `0x80` set on byte 0).
pub fn numericExtendedInto(dst: []u8, val: u64) {
    @memset(dst, 0);
    if (dst.len == 0) return;
    dst[0] = 0x80;
    let v = val;
    let i: usize = dst.len;
    while (i > 1 and v > 0) {
        i -= 1;
        dst[i] = @intCast(v & 0xFF);
        v >>= 8;
    }
}

/// Decodes a GNU base-256 big-endian binary numeric field (high bit `0x80` set).
pub fn numericExtendedFrom(src: []const u8): !u64 {
    if (src.len == 0) return 0;
    // Check for negative (two's complement, 0xFF prefix) which we reject for unsigned fields
    if ((src[0] & 0x40) != 0) return error.InvalidNumericField;

    let acc: u64 = @intCast(src[0] & 0x7F);
    let i: usize = 1;
    while (i < src.len) {
        if (acc > (std.math.maxInt(u64) >> 8)) return error.InvalidNumericField;
        acc = (acc << 8) | @as(u64, src[i]);
        i += 1;
    }
    return acc;
}

/// Decodes a numeric TAR field supporting both standard ASCII octal and GNU base-256 binary.
pub fn numFieldFrom(src: []const u8): !u64 {
    if (src.len > 0 and (src[0] & 0x80) != 0) {
        return numericExtendedFrom(src);
    }
    return octalFrom(src);
}

/// Encodes a numeric TAR field as ASCII octal if it fits, or GNU base-256 binary otherwise.
pub fn numFieldInto(dst: []u8, val: u64): !void {
    if (dst.len < 2) return error.InvalidNumericField;
    const octal_bits: usize = (dst.len - 1) * 3;
    if (octal_bits < 64) {
        const max_octal: u64 = (@as(u64, 1) << @as(u6, @intCast(octal_bits))) - 1;
        if (val <= max_octal) {
            return octalInto(dst, val);
        }
        numericExtendedInto(dst, val);
        return;
    }
    return octalInto(dst, val);
}

/// Copies `bytes` into a fixed-length header slot, zero-filling the remainder.
/// Fails if `bytes.len > slot.len` or `bytes` contains a NUL byte.
pub fn copyInto(slot: []u8, bytes: []const u8): !void {
    if (std.mem.indexOfScalar(u8, bytes, 0) != null) return error.PathContainsNul;
    if (bytes.len > slot.len) return error.PathTooLong;
    @memset(slot, 0);
    @memcpy(slot[0..bytes.len], bytes);
}

/// Result of splitting a path into UStar `(prefix[<=155], name[<=100])`.
pub const UstarPathSplit = struct {
    prefix: []const u8,
    name: []const u8,
};

/// Splits a relative path into POSIX UStar `prefix` (<= 155 bytes) and `name` (<= 100 bytes)
/// at a `/` boundary, matching upstream `UstarHeader::set_path` behavior.
pub fn splitUstarPath(path: []const u8): !UstarPathSplit {
    if (std.mem.indexOfScalar(u8, path, 0) != null) return error.PathContainsNul;
    if (path.len <= 100) {
        return UstarPathSplit { prefix: "", name: path };
    }
    if (path.len > 256) return error.PathTooLong;

    // Find a '/' at index `i` such that `i <= 155` and `path.len - i - 1 <= 100`
    let best: usize? = null;
    let i: usize = 0;
    while (i < path.len and i <= 155) {
        if (path[i] == '/') {
            const name_len = path.len - i - 1;
            if (name_len > 0 and name_len <= 100) {
                best = i;
            }
        }
        i += 1;
    }

    if (sep := best) {
        return UstarPathSplit {
            prefix: path[0..sep],
            name: path[sep + 1 ..],
        };
    }
    return error.PathTooLong;
}

/// Computes the standard unsigned byte checksum of a 512-byte TAR header,
/// treating the 8-byte checksum field at `[148..156]` as ASCII spaces (`0x20`).
pub fn computeUnsignedChecksum(raw: *const [512]u8): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i < 512) {
        if (i >= 148 and i < 156) {
            sum += ' ';
        } else {
            sum += @as(u32, raw[i]);
        }
        i += 1;
    }
    return sum;
}

/// Computes the legacy signed byte checksum of a 512-byte TAR header (for ancient TAR compat).
pub fn computeSignedChecksum(raw: *const [512]u8): i32 {
    let sum: i32 = 0;
    let i: usize = 0;
    while (i < 512) {
        if (i >= 148 and i < 156) {
            sum += ' ';
        } else {
            const sb: i8 = @bitCast(raw[i]);
            sum += @as(i32, sb);
        }
        i += 1;
    }
    return sum;
}

/// Verifies a 512-byte TAR header checksum against its stored octal checksum field `[148..156]`.
pub fn verifyHeaderChecksum(raw: *const [512]u8): !bool {
    const stored = octalFrom(raw[148..156])?;
    const unsigned_sum = computeUnsignedChecksum(raw);
    if (stored == @as(u64, unsigned_sum)) return true;
    const signed_sum = computeSignedChecksum(raw);
    if (signed_sum >= 0 and stored == @as(u64, @intCast(signed_sum))) return true;
    return false;
}

/// Rounds a byte size up to the next 512-byte TAR block boundary.
pub fn roundUpToBlock(size: u64): u64 {
    const rem = size & 511;
    if (rem == 0) return size;
    return size + (512 - rem);
}

/// Computes the number of padding zero bytes needed after `size` payload bytes to align to 512.
pub fn paddingForSize(size: u64): usize {
    const rem: usize = @intCast(size & 511);
    if (rem == 0) return 0;
    return 512 - rem;
}
