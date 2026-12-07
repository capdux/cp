// Line scanning and UTF-8 validation helpers (crates.io/sse-stream@0.3.0)
const std = @import("std");
import { SseError } from "./error";

/// Minimum slice length before using fast-path scanning.
const SCALAR_HEAD: usize = 16;

/// Validate UTF-8 strictly. Returns `SseError.Utf8Parse` on any invalid sequence.
pub fn validateUtf8(value: []const u8) -> SseError![]const u8 {
    if (!std.unicode.utf8ValidateSlice(value)) {
        return SseError.Utf8Parse;
    }
    return value;
}

/// Find the index of the first `\n` or `\r` in a data field value.
/// Short slices are scanned scalar; longer slices delegate to `std.mem.indexOfAny`.
pub fn findDataLineEnd(bytes: []const u8): usize? {
    if (bytes.len > SCALAR_HEAD) {
        return std.mem.indexOfAny(u8, bytes, "\n\r");
    }
    for (i of 0..bytes.len) {
        const b = bytes[i];
        if (b == '\n' or b == '\r') {
            return i;
        }
    }
    return null;
}

/// Find the index of the first `\n` or `\r` in `bytes`.
/// Scans the first `SCALAR_HEAD` bytes scalar, then delegates the tail.
pub fn findLineEnd(bytes: []const u8): usize? {
    const head_len = if (bytes.len < SCALAR_HEAD) bytes.len else SCALAR_HEAD;
    for (i of 0..head_len) {
        const b = bytes[i];
        if (b == '\n' or b == '\r') {
            return i;
        }
    }
    if (head_len == bytes.len) {
        return null;
    }
    const tail_hit = std.mem.indexOfAny(u8, bytes[head_len..bytes.len], "\n\r");
    if (tail_hit != null) {
        return tail_hit.? + head_len;
    }
    return null;
}

/// Strip a leading prefix from `bytes` if present, otherwise return `null`.
pub fn stripPrefix(bytes: []const u8, prefix: []const u8): ([]const u8)? {
    if (bytes.len < prefix.len) return null;
    if (std.mem.eql(u8, bytes[0..prefix.len], prefix)) {
        return bytes[prefix.len..bytes.len];
    }
    return null;
}

/// Strip a single leading ASCII space (`0x20`) if present.
pub fn stripLeadingSpace(bytes: []const u8): []const u8 {
    if (bytes.len > 0 and bytes[0] == ' ') {
        return bytes[1..bytes.len];
    }
    return bytes;
}
