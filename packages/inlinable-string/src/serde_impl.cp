// JSON / serde-compatible string serialization and deserialization for `inlinable-string`.
// Ported 1:1 from Rust `inlinable_string` 0.1.15 (`src/serde_impl.rs`).

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Errors returned during JSON string deserialization.
pub error SerdeStringError {
    ExpectedOpeningQuote,
    UnterminatedString,
    InvalidEscape,
    InvalidUnicodeEscape,
    OutOfMemory,
}

/// Serializes any UTF-8 string slice as a JSON string literal (`"..."`).
pub fn serializeJsonStr(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    try out.appendByte('"');
    for (b of s) {
        switch (b) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            0x08 => try out.appendSlice("\\b"),
            0x0c => try out.appendSlice("\\f"),
            else => {
                if (b < 0x20) {
                    const esc = try std.fmt.allocPrint(alloc, "\\u00{x:0>2}", .{b});
                    defer { unsafe { alloc.free(esc); } }
                    try out.appendSlice(esc);
                } else {
                    try out.appendByte(b);
                }
            },
        }
    }
    try out.appendByte('"');
    return try out.toOwnedSlice();
}

fn hexVal(b: u8): u8? {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    if (b >= 'A' && b <= 'F') return b - 'A' + 10;
    return null;
}

fn parseHex4(slice: []const u8): u16? {
    if (slice.len < 4) return null;
    const h0: u16 = hexVal(slice[0]) ?? return null;
    const h1: u16 = hexVal(slice[1]) ?? return null;
    const h2: u16 = hexVal(slice[2]) ?? return null;
    const h3: u16 = hexVal(slice[3]) ?? return null;
    return (h0 << 12) | (h1 << 8) | (h2 << 4) | h3;
}

/// Deserializes a JSON string literal (`"..."`) into an owned UTF-8 byte slice.
pub fn deserializeJsonStr(alloc: std.mem.Allocator, json: []const u8): SerdeStringError![]u8 {
    const trimmed = std.mem.trim(u8, json, " \t\r\n");
    if (trimmed.len < 2 || trimmed[0] != '"') {
        return SerdeStringError.ExpectedOpeningQuote;
    }
    let out = OwnedBytes.init(alloc);

    let i: usize = 1;
    while (i < trimmed.len) {
        const b = trimmed[i];
        if (b == '"') {
            return out.toOwnedSlice() catch return SerdeStringError.OutOfMemory;
        }
        if (b == '\\') {
            i += 1;
            if (i >= trimmed.len) return SerdeStringError.UnterminatedString;
            const esc = trimmed[i];
            switch (esc) {
                '"' => out.appendByte('"') catch return SerdeStringError.OutOfMemory,
                '\\' => out.appendByte('\\') catch return SerdeStringError.OutOfMemory,
                '/' => out.appendByte('/') catch return SerdeStringError.OutOfMemory,
                'n' => out.appendByte('\n') catch return SerdeStringError.OutOfMemory,
                'r' => out.appendByte('\r') catch return SerdeStringError.OutOfMemory,
                't' => out.appendByte('\t') catch return SerdeStringError.OutOfMemory,
                'b' => out.appendByte(0x08) catch return SerdeStringError.OutOfMemory,
                'f' => out.appendByte(0x0c) catch return SerdeStringError.OutOfMemory,
                'u' => {
                    if (i + 4 >= trimmed.len) return SerdeStringError.InvalidUnicodeEscape;
                    const code = parseHex4(trimmed[i + 1 .. i + 5]) ?? return SerdeStringError.InvalidUnicodeEscape;
                    let enc: [4]u8 = undefined;
                    const enc_len = std.unicode.utf8Encode(@intCast(code), &enc) catch {
                        return SerdeStringError.InvalidUnicodeEscape;
                    };
                    out.appendSlice(enc[0..enc_len]) catch return SerdeStringError.OutOfMemory;
                    i += 4;
                },
                else => return SerdeStringError.InvalidEscape,
            }
            i += 1;
        } else {
            out.appendByte(b) catch return SerdeStringError.OutOfMemory;
            i += 1;
        }
    }
    return SerdeStringError.UnterminatedString;
}
