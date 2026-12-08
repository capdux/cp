// packages/no-std-io2/src/util.cp — Core I/O utility functions (copy, memchr, formatting, UTF-8 validation)
const std = @import("std");
import {
    IoError,
    ErrorKind,
    SizeResult,
    U64Result,
    UnitResult,
} from "./error.cp";
import {
    ReadCursor,
    MutCursor,
    VecCursor,
} from "./cursor.cp";

/// Default stack buffer size for `copy` and buffered readers/writers (matches upstream 8 KiB).
pub const DEFAULT_BUF_SIZE: usize = 8192;

/// Fast byte search in `haystack` (mirrors `core::slice` / `memchr` used by `BufRead::read_until`).
pub fn memchr(needle: u8, haystack: []const u8): usize? {
    let i: usize = 0;
    while (i < haystack.len) {
        if (haystack[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Reverse byte search in `haystack` (mirrors `memrchr` used by `LineWriter`).
pub fn memrchr(needle: u8, haystack: []const u8): usize? {
    let i = haystack.len;
    while (i > 0) {
        i -= 1;
        if (haystack[i] == needle) return i;
    }
    return null;
}

/// Validate whether a byte slice is valid UTF-8 (used by `readToString`).
pub fn isValidUtf8(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

/// Copy the entire contents of a `ReadCursor` into a `VecCursor` using a fixed stack buffer
/// of size `bufSize` (mirrors `no_std_io2::io::copy`).
pub fn copyCursorToVec(reader: *ReadCursor, writer: *VecCursor): U64Result {
    let buf: [1024]u8 = std.mem.zeroes([1024]u8);
    let written: u64 = 0;
    while (true) {
        const r = reader.read(buf[0..]);
        if (err := r.err) {
            if (err.isKind(.Interrupted)) continue;
            return U64Result.fail(err);
        }
        if (r.value == 0) return U64Result.ok(written);
        const w = writer.writeAll(buf[0..r.value]);
        if (err := w.err) return U64Result.fail(err);
        written += @as(u64, @intCast(r.value));
    }
}

/// Copy from a `ReadCursor` into a fixed `MutCursor` until EOF or destination full.
pub fn copyCursorToMut(reader: *ReadCursor, writer: *MutCursor): U64Result {
    let buf: [512]u8 = std.mem.zeroes([512]u8);
    let written: u64 = 0;
    while (true) {
        const r = reader.read(buf[0..]);
        if (err := r.err) {
            if (err.isKind(.Interrupted)) continue;
            return U64Result.fail(err);
        }
        if (r.value == 0) return U64Result.ok(written);
        const w = writer.writeAll(buf[0..r.value]);
        if (err := w.err) return U64Result.fail(err);
        written += @as(u64, @intCast(r.value));
    }
}

/// Generic copy between any reader `*R` (with `read([]u8): SizeResult`) and writer `*W`
/// (with `writeAll([]const u8): UnitResult`) using a compile-time buffer size `S`.
/// Directly mirrors `pub fn copy<R, W, const S: usize>(reader: &mut R, writer: &mut W) -> Result<u64>`.
pub fn copyWithBuf(
    comptime R: type,
    comptime W: type,
    comptime S: usize,
    reader: *R,
    writer: *W,
): U64Result {
    let buf: [S]u8 = std.mem.zeroes([S]u8);
    let written: u64 = 0;
    while (true) {
        const r = reader.read(buf[0..]);
        if (err := r.err) {
            if (err.isKind(.Interrupted)) continue;
            return U64Result.fail(err);
        }
        if (r.value == 0) return U64Result.ok(written);
        const w = writer.writeAll(buf[0..r.value]);
        if (err := w.err) return U64Result.fail(err);
        written += @as(u64, @intCast(r.value));
    }
}

/// Generic `copy` using 1024-byte stack buffer.
pub fn copy(comptime R: type, comptime W: type, reader: *R, writer: *W): U64Result {
    return copyWithBuf(R, W, 1024, reader, writer);
}

/// Generic `defaultReadExact` for any reader `*R` implementing `read([]u8): SizeResult`.
pub fn defaultReadExact(comptime R: type, reader: *R, buf: []u8): UnitResult {
    let offset: usize = 0;
    while (offset < buf.len) {
        const r = reader.read(buf[offset..]);
        if (err := r.err) {
            if (err.isKind(.Interrupted)) continue;
            return UnitResult.fail(err);
        }
        if (r.value == 0) {
            return UnitResult.fail(IoError.new(.UnexpectedEof, "failed to fill whole buffer"));
        }
        offset += r.value;
    }
    return UnitResult.ok();
}

/// Generic `defaultReadToEnd` for any reader `*R` implementing `read([]u8): SizeResult`.
pub fn defaultReadToEnd(
    comptime R: type,
    reader: *R,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): SizeResult {
    let total: usize = 0;
    let chunk: [512]u8 = std.mem.zeroes([512]u8);
    while (true) {
        const r = reader.read(chunk[0..]);
        if (err := r.err) {
            if (err.isKind(.Interrupted)) continue;
            return SizeResult.fail(err);
        }
        if (r.value == 0) return SizeResult.ok(total);
        out.appendSlice(allocator, chunk[0..r.value]) catch {
            return SizeResult.failKind(.OutOfMemory);
        };
        total += r.value;
    }
}

/// Generic `defaultReadToString` validating UTF-8 and rolling back `out` on invalid UTF-8.
pub fn defaultReadToString(
    comptime R: type,
    reader: *R,
    out: *std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
): SizeResult {
    const startLen = out.items.len;
    const res = defaultReadToEnd(R, reader, out, allocator);
    if (res.isErr()) return res;
    if (!isValidUtf8(out.items[startLen..])) {
        out.items.len = startLen;
        return SizeResult.fail(IoError.new(.InvalidData, "stream did not contain valid UTF-8"));
    }
    return res;
}

/// Generic `defaultWriteAll` for any writer `*W` implementing `write([]const u8): SizeResult`.
pub fn defaultWriteAll(comptime W: type, writer: *W, data: []const u8): UnitResult {
    let offset: usize = 0;
    while (offset < data.len) {
        const w = writer.write(data[offset..]);
        if (err := w.err) {
            if (err.isKind(.Interrupted)) continue;
            return UnitResult.fail(err);
        }
        if (w.value == 0) {
            return UnitResult.fail(IoError.new(.WriteZero, "failed to write whole buffer"));
        }
        offset += w.value;
    }
    return UnitResult.ok();
}

/// Write an unsigned decimal integer into any writer `*W`.
pub fn writeDecimalU64(comptime W: type, writer: *W, val: u64): UnitResult {
    let digits: [24]u8 = std.mem.zeroes([24]u8);
    let idx: usize = digits.len;
    let v = val;
    if (v == 0) {
        idx -= 1;
        digits[idx] = '0';
    } else {
        while (v > 0) {
            idx -= 1;
            digits[idx] = @intCast('0' + (v % 10));
            v /= 10;
        }
    }
    return defaultWriteAll(W, writer, digits[idx..]);
}

/// Write a signed decimal integer into any writer `*W`.
pub fn writeDecimalI64(comptime W: type, writer: *W, val: i64): UnitResult {
    if (val < 0) {
        const dash = defaultWriteAll(W, writer, "-");
        if (dash.isErr()) return dash;
        const mag: u64 = @intCast(-@as(i128, val));
        return writeDecimalU64(W, writer, mag);
    }
    return writeDecimalU64(W, writer, @intCast(val));
}

/// Write a lowercase hexadecimal `u64` into any writer `*W`.
pub fn writeHexU64(comptime W: type, writer: *W, val: u64): UnitResult {
    const HEX = "0123456789abcdef";
    let digits: [16]u8 = std.mem.zeroes([16]u8);
    let idx: usize = digits.len;
    let v = val;
    if (v == 0) {
        idx -= 1;
        digits[idx] = '0';
    } else {
        while (v > 0) {
            idx -= 1;
            digits[idx] = HEX[@as(usize, @intCast(v & 0xF))];
            v >>= 4;
        }
    }
    return defaultWriteAll(W, writer, digits[idx..]);
}
