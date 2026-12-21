// Source: npm/truncate-utf8-bytes@1.0.2 (https://github.com/parshap/truncate-utf8-bytes, WTFPL) | Upstream LOC: 53 -> CP LOC: 55 (103.8%)
const std = @import("std");
import {
    decodeCodepoint,
    floorCharBoundary,
    isCharBoundary,
    isValidUtf8,
} from "cap:utf8";

/// Truncate a UTF-8 string to at most `byteLength` bytes without splitting
/// any multi-byte UTF-8 sequence. Returns a zero-allocation slice of `input`.
pub fn truncate(input: []const u8, byteLength: usize): []const u8 {
    if (byteLength == 0 || input.len == 0) {
        return input[0..0];
    }
    if (input.len <= byteLength) {
        return input;
    }

    let cur: usize = 0;
    while (cur < input.len) {
        const d = decodeCodepoint(input, cur);
        const step: usize = if (d.len > 0) d.len else 1;
        if (cur + step == byteLength) {
            return input[0 .. cur + step];
        } else if (cur + step > byteLength) {
            return input[0..cur];
        }
        cur += step;
    }
    return input;
}

/// Fast O(1) truncation for valid UTF-8 inputs using `cap:utf8.floorCharBoundary`.
pub fn truncateFast(input: []const u8, byteLength: usize): []const u8 {
    if (byteLength == 0 || input.len == 0) return input[0..0];
    if (input.len <= byteLength) return input;
    return input[0..floorCharBoundary(input, byteLength)];
}

/// Truncate `input` to at most `byteLength` UTF-8 bytes and return an owned copy.
pub fn truncateAlloc(alloc: std.mem.Allocator, input: []const u8, byteLength: usize): ![]u8 {
    return unsafe { alloc.dupe(u8, truncate(input, byteLength)) };
}

/// Return the byte length of `input` after truncating to at most `byteLength` bytes.
pub fn truncatedByteLen(input: []const u8, byteLength: usize): usize {
    return truncate(input, byteLength).len;
}

/// Return true if truncating `input` to `byteLength` bytes shortens the string.
pub fn isTruncated(input: []const u8, byteLength: usize): bool {
    const out = truncate(input, byteLength);
    return out.len < input.len && isCharBoundary(input, out.len) && isValidUtf8(out);
}
