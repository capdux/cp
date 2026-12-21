// Port of `beef/src/serde.rs` — Zero-copy JSON string & slice serialization /
// deserialization for `beef::Cow` and `beef::lean::Cow`.
//
// When deserializing a JSON string literal:
//   - If the literal contains no backslash escape sequences, `deserializeJsonStr`
//     returns a **borrowed** `Cow` pointing directly into the input buffer (zero-copy!).
//   - If the literal contains escape sequences (`\"`, `\\`, `\n`, `\t`, `\r`, `\uXXXX`),
//     `deserializeJsonStr` unescapes into an **owned** `Cow` using `alloc`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { GenericCow } from "./generic.cp";

export const SerdeError = error {
    InvalidJsonString,
    InvalidEscape,
    UnexpectedEof,
    InvalidUnicodeEscape,
    OutOfMemory,
    CapacityOutOfBounds,
    LengthOutOfBounds,
};

/// Serializes a string `Cow` as a quoted, properly escaped JSON string literal.
export fn serializeJsonStr(alloc: std.mem.Allocator, cow: anytype) -> ![]u8 {
    const s = cow.asStr();
    let out = OwnedBytes.init(alloc);

    try out.appendByte('"');
    for (i of 0..s.len) {
        const c = s[i];
        switch (c) {
            '"' => try out.appendSlice("\\\""),
            '\\' => try out.appendSlice("\\\\"),
            '\n' => try out.appendSlice("\\n"),
            '\r' => try out.appendSlice("\\r"),
            '\t' => try out.appendSlice("\\t"),
            0x08 => try out.appendSlice("\\b"),
            0x0c => try out.appendSlice("\\f"),
            else => {
                if (c < 0x20) {
                    const hex = "0123456789abcdef";
                    let esc: [6]u8 = [ '\\', 'u', '0', '0', hex[(c >> 4) & 0x0f], hex[c & 0x0f] ];
                    try out.appendSlice(&esc);
                } else {
                    try out.appendByte(c);
                }
            },
        }
    }
    try out.appendByte('"');
    return try out.toOwnedSlice();
}

/// Deserializes a JSON string literal `"..."` into a `GenericCow(u8, Cap)`.
/// Returns a **borrowed** `Cow` when no escape sequences are present, or an
/// **owned** `Cow` when unescaping is required.
export fn deserializeJsonStr(
    comptime Cap: type,
    alloc: std.mem.Allocator,
    json_input: []const u8,
) -> !GenericCow(u8, Cap) {
    const CowT = GenericCow(u8, Cap);
    if (json_input.len < 2 or json_input[0] != '"' or json_input[json_input.len - 1] != '"') {
        return SerdeError.InvalidJsonString;
    }
    const inner = json_input[1 .. json_input.len - 1];

    // Fast path: check if any backslash or unescaped quote exists
    let has_escape = false;
    for (i of 0..inner.len) {
        if (inner[i] == '\\') {
            has_escape = true;
            break;
        }
        if (inner[i] == '"' or inner[i] < 0x20) {
            return SerdeError.InvalidJsonString;
        }
    }
    if (!has_escape) {
        return CowT.borrowed(inner);
    }

    // Slow path: unescape into owned buffer
    let buf = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < inner.len) {
        const c = inner[i];
        if (c != '\\') {
            if (c == '"' or c < 0x20) {
                return SerdeError.InvalidJsonString;
            }
            try buf.appendByte(c);
            i += 1;
            continue;
        }
        i += 1;
        if (i >= inner.len) {
            return SerdeError.UnexpectedEof;
        }
        const esc = inner[i];
        i += 1;
        switch (esc) {
            '"' => try buf.appendByte('"'),
            '\\' => try buf.appendByte('\\'),
            '/' => try buf.appendByte('/'),
            'b' => try buf.appendByte(0x08),
            'f' => try buf.appendByte(0x0c),
            'n' => try buf.appendByte('\n'),
            'r' => try buf.appendByte('\r'),
            't' => try buf.appendByte('\t'),
            'u' => {
                if (i + 4 > inner.len) {
                    return SerdeError.UnexpectedEof;
                }
                const cp = parseHex4(inner[i .. i + 4]) catch {
                    return SerdeError.InvalidUnicodeEscape;
                };
                i += 4;
                let utf8_buf: [4]u8 = undefined;
                const n = std.unicode.utf8Encode(@as(u21, cp), &utf8_buf) catch {
                    return SerdeError.InvalidUnicodeEscape;
                };
                try buf.appendSlice(utf8_buf[0..n]);
            },
            else => return SerdeError.InvalidEscape,
        }
    }
    return try CowT.owned(buf);
}

fn parseHex4(hex: []const u8) -> !u16 {
    let acc: u16 = 0;
    for (i of 0..4) {
        const c = hex[i];
        const digit: u16 = if (c >= '0' and c <= '9')
            @as(u16, c - '0')
        else if (c >= 'a' and c <= 'f')
            @as(u16, c - 'a' + 10)
        else if (c >= 'A' and c <= 'F')
            @as(u16, c - 'A' + 10)
        else
            return SerdeError.InvalidUnicodeEscape;
        acc = (acc << 4) | digit;
    }
    return acc;
}

/// Serializes a byte-slice `Cow` (`GenericCow(u8, Cap)`) as a JSON integer array `[b0,b1,...]`.
export fn serializeJsonBytes(alloc: std.mem.Allocator, cow: anytype) -> ![]u8 {
    const s = cow.asSlice();
    let out = OwnedBytes.init(alloc);
    try out.appendByte('[');
    for (i of 0..s.len) {
        if (i > 0) try out.appendByte(',');
        let num_buf: [8]u8 = undefined;
        const txt = std.fmt.bufPrint(&num_buf, "{d}", .{s[i]}) catch unreachable;
        try out.appendSlice(txt);
    }
    try out.appendByte(']');
    return try out.toOwnedSlice();
}

/// Deserializes a JSON byte array `[b0, b1, ...]` into an owned `GenericCow(u8, Cap)`
/// (mirrors `impl Deserialize for Cow<'de, [T], U>` in `beef/src/serde.rs`).
export fn deserializeJsonBytes(
    comptime Cap: type,
    alloc: std.mem.Allocator,
    json_input: []const u8,
) -> !GenericCow(u8, Cap) {
    const CowT = GenericCow(u8, Cap);
    const trimmed = std.mem.trim(u8, json_input, " \t\r\n");
    if (trimmed.len < 2 or trimmed[0] != '[' or trimmed[trimmed.len - 1] != ']') {
        return SerdeError.InvalidJsonString;
    }
    const inner = std.mem.trim(u8, trimmed[1 .. trimmed.len - 1], " \t\r\n");
    if (inner.len == 0) {
        return CowT.default();
    }
    let buf = OwnedBytes.init(alloc);
    let it = std.mem.splitScalar(u8, inner, ',');
    while (tok := it.next()) {
        const piece = std.mem.trim(u8, tok, " \t\r\n");
        const val = std.fmt.parseInt(u8, piece, 10) catch {
            return SerdeError.InvalidJsonString;
        };
        try buf.appendByte(val);
    }
    return try CowT.owned(buf);
}
