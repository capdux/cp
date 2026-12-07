// packages/rtoolbox/src/safe_string_serde.cp — JSON serialization/deserialization for SafeString
const std = @import("std");
import { SafeString } from "./safe_string.cp";

pub const SerdeError = error{
    InvalidJson,
    UnterminatedString,
    InvalidEscape,
    OutOfMemory,
};

const HEX_DIGITS: []const u8 = "0123456789abcdef";

/// Serializes a `SafeString` as a quoted, properly escaped JSON string.
pub fn serializeSafeString(allocator: std.mem.Allocator, s: SafeString): SerdeError![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);

    out.append(allocator, '"') catch return SerdeError.OutOfMemory;
    for (b of s.asSlice()) {
        switch (b) {
            '"' => out.appendSlice(allocator, "\\\"") catch return SerdeError.OutOfMemory,
            '\\' => out.appendSlice(allocator, "\\\\") catch return SerdeError.OutOfMemory,
            '\n' => out.appendSlice(allocator, "\\n") catch return SerdeError.OutOfMemory,
            '\r' => out.appendSlice(allocator, "\\r") catch return SerdeError.OutOfMemory,
            '\t' => out.appendSlice(allocator, "\\t") catch return SerdeError.OutOfMemory,
            0x08 => out.appendSlice(allocator, "\\b") catch return SerdeError.OutOfMemory,
            0x0c => out.appendSlice(allocator, "\\f") catch return SerdeError.OutOfMemory,
            else => {
                if (b < 0x20) {
                    const esc: [6]u8 = [ '\\', 'u', '0', '0', HEX_DIGITS[(b >> 4) & 0xF], HEX_DIGITS[b & 0xF] ];
                    out.appendSlice(allocator, &esc) catch return SerdeError.OutOfMemory;
                } else {
                    out.append(allocator, b) catch return SerdeError.OutOfMemory;
                }
            },
        }
    }
    out.append(allocator, '"') catch return SerdeError.OutOfMemory;
    return out.toOwnedSlice(allocator) catch return SerdeError.OutOfMemory;
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Deserializes a JSON string literal into a `SafeString`.
pub fn deserializeSafeString(allocator: std.mem.Allocator, raw: []const u8): SerdeError!SafeString {
    const trimmed = std.mem.trim(u8, raw, " \t\r\n");
    if (trimmed.len < 2 || trimmed[0] != '"' || trimmed[trimmed.len - 1] != '"') {
        return SerdeError.InvalidJson;
    }

    let out = SafeString.init(allocator);
    errdefer out.deinit();

    let i: usize = 1;
    const end = trimmed.len - 1;
    while (i < end) {
        const ch = trimmed[i];
        if (ch == '\\') {
            i += 1;
            if (i >= end) return SerdeError.InvalidEscape;
            const esc = trimmed[i];
            switch (esc) {
                '"' => out.inner.append(allocator, '"') catch return SerdeError.OutOfMemory,
                '\\' => out.inner.append(allocator, '\\') catch return SerdeError.OutOfMemory,
                '/' => out.inner.append(allocator, '/') catch return SerdeError.OutOfMemory,
                'n' => out.inner.append(allocator, '\n') catch return SerdeError.OutOfMemory,
                'r' => out.inner.append(allocator, '\r') catch return SerdeError.OutOfMemory,
                't' => out.inner.append(allocator, '\t') catch return SerdeError.OutOfMemory,
                'b' => out.inner.append(allocator, 0x08) catch return SerdeError.OutOfMemory,
                'f' => out.inner.append(allocator, 0x0c) catch return SerdeError.OutOfMemory,
                'u' => {
                    if (i + 4 >= end) return SerdeError.InvalidEscape;
                    const h0 = hexVal(trimmed[i + 1]) orelse return SerdeError.InvalidEscape;
                    const h1 = hexVal(trimmed[i + 2]) orelse return SerdeError.InvalidEscape;
                    const h2 = hexVal(trimmed[i + 3]) orelse return SerdeError.InvalidEscape;
                    const h3 = hexVal(trimmed[i + 4]) orelse return SerdeError.InvalidEscape;
                    const cp: u21 = (@as(u21, h0) << 12) | (@as(u21, h1) << 8) | (@as(u21, h2) << 4) | @as(u21, h3);
                    let utf8_buf: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(cp, &utf8_buf) catch return SerdeError.InvalidEscape;
                    out.inner.appendSlice(allocator, utf8_buf[0..n]) catch return SerdeError.OutOfMemory;
                    i += 4;
                },
                else => return SerdeError.InvalidEscape,
            }
            i += 1;
        } else if (ch == '"') {
            return SerdeError.InvalidJson;
        } else {
            out.inner.append(allocator, ch) catch return SerdeError.OutOfMemory;
            i += 1;
        }
    }
    return out;
}
