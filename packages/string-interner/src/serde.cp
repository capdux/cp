// JSON array serialization/deserialization for StringInterner (mirrors serde_impl.rs)
const std = @import("std");
import { InternerError } from "./symbol";

/// Serialize all interned strings of `interner` as a JSON string array `["a","b",...]`.
pub fn serializeJson(
    comptime InternerT: type,
    alloc: std.mem.Allocator,
    interner: *const InternerT,
) -> InternerError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    out.append(alloc, '[') catch return InternerError.OutOfMemory;

    let it = interner.iter();
    let first = true;
    while (entry := it.next()) {
        if (!first) {
            out.append(alloc, ',') catch return InternerError.OutOfMemory;
        }
        first = false;
        try appendJsonEscapedString(alloc, &out, entry.str);
    }
    out.append(alloc, ']') catch return InternerError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return InternerError.OutOfMemory;
}

/// Deserialize a JSON string array `["a","b",...]` into a fresh `InternerT`.
pub fn deserializeJson(
    comptime InternerT: type,
    alloc: std.mem.Allocator,
    json_bytes: []const u8,
) -> InternerError!InternerT {
    let interner = InternerT.init();
    errdefer interner.deinit(alloc);

    let pos: usize = skipWs(json_bytes, 0);
    if (pos >= json_bytes.len or json_bytes[pos] != '[') {
        return InternerError.InvalidFormat;
    }
    pos = skipWs(json_bytes, pos + 1);
    if (pos < json_bytes.len and json_bytes[pos] == ']') {
        return interner;
    }

    let tmp = std.ArrayList(u8).empty;
    defer tmp.deinit(alloc);

    while (true) {
        pos = skipWs(json_bytes, pos);
        if (pos >= json_bytes.len or json_bytes[pos] != '"') {
            return InternerError.InvalidFormat;
        }
        pos += 1;
        tmp.clearRetainingCapacity();

        let closed = false;
        while (pos < json_bytes.len) {
            const c = json_bytes[pos];
            pos += 1;
            if (c == '"') {
                closed = true;
                break;
            }
            if (c == '\\') {
                if (pos >= json_bytes.len) return InternerError.InvalidFormat;
                const esc = json_bytes[pos];
                pos += 1;
                if (esc == 'u') {
                    if (pos + 4 > json_bytes.len) return InternerError.InvalidFormat;
                    const cp = parseHex4(json_bytes[pos..pos + 4]) ?? return InternerError.InvalidFormat;
                    pos += 4;
                    let utf8_buf: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(@intCast(cp), &utf8_buf) catch return InternerError.InvalidFormat;
                    tmp.appendSlice(alloc, utf8_buf[0..n]) catch return InternerError.OutOfMemory;
                } else {
                    const decoded: u8 = match (esc) {
                        '"' => '"',
                        '\\' => '\\',
                        '/' => '/',
                        'b' => 0x08,
                        'f' => 0x0C,
                        'n' => '\n',
                        'r' => '\r',
                        't' => '\t',
                        _ => return InternerError.InvalidFormat,
                    };
                    tmp.append(alloc, decoded) catch return InternerError.OutOfMemory;
                }
            } else {
                tmp.append(alloc, c) catch return InternerError.OutOfMemory;
            }
        }
        if (!closed) return InternerError.InvalidFormat;

        * = try interner.getOrIntern(alloc, tmp.items);

        pos = skipWs(json_bytes, pos);
        if (pos >= json_bytes.len) return InternerError.InvalidFormat;
        if (json_bytes[pos] == ']') {
            return interner;
        }
        if (json_bytes[pos] != ',') {
            return InternerError.InvalidFormat;
        }
        pos += 1;
    }
}

fn appendJsonEscapedString(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    s: []const u8,
) -> InternerError!void {
    out.append(alloc, '"') catch return InternerError.OutOfMemory;
    for (i of 0..s.len) {
        const b = s[i];
        if (b == '"') {
            out.appendSlice(alloc, "\\\"") catch return InternerError.OutOfMemory;
        } else if (b == '\\') {
            out.appendSlice(alloc, "\\\\") catch return InternerError.OutOfMemory;
        } else if (b == '\n') {
            out.appendSlice(alloc, "\\n") catch return InternerError.OutOfMemory;
        } else if (b == '\r') {
            out.appendSlice(alloc, "\\r") catch return InternerError.OutOfMemory;
        } else if (b == '\t') {
            out.appendSlice(alloc, "\\t") catch return InternerError.OutOfMemory;
        } else {
            out.append(alloc, b) catch return InternerError.OutOfMemory;
        }
    }
    out.append(alloc, '"') catch return InternerError.OutOfMemory;
}

fn skipWs(s: []const u8, start: usize): usize {
    let i = start;
    while (i < s.len) {
        const c = s[i];
        if (c == ' ' or c == '\t' or c == '\r' or c == '\n') {
            i += 1;
        } else {
            break;
        }
    }
    return i;
}

fn parseHex4(hex: []const u8): u21? {
    if (hex.len != 4) return null;
    let val: u21 = 0;
    for (i of 0..4) {
        const c = hex[i];
        const digit: u21 = if (c >= '0' and c <= '9')
            @as(u21, c - '0')
        else if (c >= 'a' and c <= 'f')
            @as(u21, c - 'a' + 10)
        else if (c >= 'A' and c <= 'F')
            @as(u21, c - 'A' + 10)
        else
            return null;
        val = (val << 4) | digit;
    }
    return val;
}

/// Format a debug representation `StringInterner { len: N, strings: [...] }`
/// mirroring upstream `Debug` for `StringInterner`.
pub fn formatDebug(
    comptime InternerT: type,
    alloc: std.mem.Allocator,
    interner: *const InternerT,
) -> InternerError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    out.appendSlice(alloc, "StringInterner { len: ") catch return InternerError.OutOfMemory;
    let num_buf: [24]u8 = undefined;
    const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{interner.len()}) catch unreachable;
    out.appendSlice(alloc, num_str) catch return InternerError.OutOfMemory;
    out.appendSlice(alloc, ", strings: [") catch return InternerError.OutOfMemory;

    let it = interner.iter();
    let first = true;
    while (entry := it.next()) {
        if (!first) {
            out.appendSlice(alloc, ", ") catch return InternerError.OutOfMemory;
        }
        first = false;
        const sym_str = std.fmt.bufPrint(&num_buf, "{d}=>", .{entry.symbol.toUsize()}) catch unreachable;
        out.appendSlice(alloc, sym_str) catch return InternerError.OutOfMemory;
        try appendJsonEscapedString(alloc, &out, entry.str);
    }
    out.appendSlice(alloc, "] }") catch return InternerError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return InternerError.OutOfMemory;
}

/// Serialize interner into a compact length-prefixed binary stream:
/// `[count: u32 LE] ([len: u32 LE][bytes])...`
pub fn serializeBinary(
    comptime InternerT: type,
    alloc: std.mem.Allocator,
    interner: *const InternerT,
) -> InternerError![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);
    let hdr: [4]u8 = undefined;
    std.mem.writeInt(u32, &hdr, @intCast(interner.len()), .little);
    out.appendSlice(alloc, &hdr) catch return InternerError.OutOfMemory;

    let it = interner.iter();
    while (entry := it.next()) {
        std.mem.writeInt(u32, &hdr, @intCast(entry.str.len), .little);
        out.appendSlice(alloc, &hdr) catch return InternerError.OutOfMemory;
        out.appendSlice(alloc, entry.str) catch return InternerError.OutOfMemory;
    }
    return out.toOwnedSlice(alloc) catch return InternerError.OutOfMemory;
}

/// Deserialize a compact length-prefixed binary stream produced by `serializeBinary`.
pub fn deserializeBinary(
    comptime InternerT: type,
    alloc: std.mem.Allocator,
    data: []const u8,
) -> InternerError!InternerT {
    if (data.len < 4) return InternerError.InvalidFormat;
    const count = std.mem.readInt(u32, data[0..4], .little);
    let interner = try InternerT.withCapacity(alloc, @as(usize, count));
    errdefer interner.deinit(alloc);

    let pos: usize = 4;
    let i: u32 = 0;
    while (i < count) {
        i += 1;
        if (pos + 4 > data.len) return InternerError.InvalidFormat;
        const slen = @as(usize, std.mem.readInt(u32, data[pos..pos + 4][0..4], .little));
        pos += 4;
        if (pos + slen > data.len) return InternerError.InvalidFormat;
        * = try interner.getOrIntern(alloc, data[pos..pos + slen]);
        pos += slen;
    }
    return interner;
}
