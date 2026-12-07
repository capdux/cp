// Source: npm/buffer-indexof-polyfill@1.0.2 (https://github.com/sarosia/buffer-indexof-polyfill, MIT) | Upstream LOC: 81 -> CP LOC: 87 (107.4%)
import { indexOfBytes, findByteInBytes, bytesEq } from "cap:bin";

/// Normalizes a signed byte offset against `len`, matching Node.js Buffer.indexOf semantics.
fn normalizeForwardOffset(len: usize, offset: isize): usize {
    if (offset >= 0) {
        return @intCast(offset);
    }
    const back: usize = @intCast(-offset);
    if (back >= len) return 0;
    return len - back;
}

/// Normalizes a signed byte offset for reverse search against `len` and `needle_len`.
fn normalizeBackwardOffset(len: usize, needle_len: usize, offset: isize?): isize {
    if (len < needle_len) return -1;
    const max_start: isize = @intCast(len - needle_len);
    if (raw := offset) {
        if (raw >= 0) {
            return if (raw > max_start) max_start else raw;
        }
        const resolved: isize = @as(isize, @intCast(len)) + raw;
        if (resolved < 0) return -1;
        return if (resolved > max_start) max_start else resolved;
    }
    return max_start;
}

/// Wraps a single byte into a 1-byte array (mirrors `initBuffer([value])`).
pub fn initBufferByte(value: u8): [1]u8 {
    return .{ value };
}

/// Returns the input byte slice directly (mirrors `initBuffer(strOrBuf)`).
pub fn initBuffer(value: []const u8): []const u8 {
    return value;
}

/// Finds the first index of `value` inside `haystack` starting at `offset` (supports negative offsets).
/// Returns `-1` if not found.
pub fn indexOf(haystack: []const u8, value: []const u8, offset: isize): isize {
    const start: usize = normalizeForwardOffset(haystack.len, offset);
    if (value.len == 0) {
        const clamped: usize = if (start > haystack.len) haystack.len else start;
        return @intCast(clamped);
    }
    if (start + value.len > haystack.len) return -1;
    if (value.len == 1) {
        if (pos := findByteInBytes(haystack, value[0], start)) return @intCast(pos);
        return -1;
    }
    if (pos := indexOfBytes(haystack, value, start)) return @intCast(pos);
    return -1;
}

/// Finds the first index of a single byte `value` inside `haystack` starting at `offset`.
pub fn indexOfByte(haystack: []const u8, value: u8, offset: isize): isize {
    const buf = initBufferByte(value);
    return indexOf(haystack, &buf, offset);
}

/// Finds the last index of `value` inside `haystack` searching backwards from `offset` (or end when null).
/// Returns `-1` if not found.
pub fn lastIndexOf(haystack: []const u8, value: []const u8, offset: isize?): isize {
    let start: isize = normalizeBackwardOffset(haystack.len, value.len, offset);
    if (start < 0) return -1;
    if (value.len == 0) return start;
    while (start >= 0) {
        const idx: usize = @intCast(start);
        if (bytesEq(haystack[idx .. idx + value.len], value)) {
            return start;
        }
        start -= 1;
    }
    return -1;
}

/// Finds the last index of a single byte `value` inside `haystack` searching backwards from `offset`.
pub fn lastIndexOfByte(haystack: []const u8, value: u8, offset: isize?): isize {
    const buf = initBufferByte(value);
    return lastIndexOf(haystack, &buf, offset);
}

/// Returns true if `haystack` contains `value` at or after `offset`.
pub fn includes(haystack: []const u8, value: []const u8, offset: isize): bool {
    return indexOf(haystack, value, offset) != -1;
}
