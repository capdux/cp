// KaTeX utility functions
// Ported from src/utils.ts
const std = @import("std");

pub fn contains(list: []const []const u8, elem: []const u8): bool {
    for (item of list) {
        if (std.mem.eql(u8, item, elem)) return true;
    }
    return false;
}

pub fn indexOf(list: []const []const u8, elem: []const u8): usize? {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], elem)) return i;
        i += 1;
    }
    return null;
}

pub fn escapeHtml(allocator: std.mem.Allocator, text: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (ch of text) {
        if (ch == '&') {
            try out.appendSlice(allocator, "&amp;");
        } else if (ch == '>') {
            try out.appendSlice(allocator, "&gt;");
        } else if (ch == '<') {
            try out.appendSlice(allocator, "&lt;");
        } else if (ch == '"') {
            try out.appendSlice(allocator, "&quot;");
        } else if (ch == '\'') {
            try out.appendSlice(allocator, "&#x27;");
        } else {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn appendEscapedHtml(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), text: []const u8): !void {
    for (ch of text) {
        if (ch == '&') {
            try out.appendSlice(allocator, "&amp;");
        } else if (ch == '>') {
            try out.appendSlice(allocator, "&gt;");
        } else if (ch == '<') {
            try out.appendSlice(allocator, "&lt;");
        } else if (ch == '"') {
            try out.appendSlice(allocator, "&quot;");
        } else if (ch == '\'') {
            try out.appendSlice(allocator, "&#x27;");
        } else {
            try out.append(allocator, ch);
        }
    }
}

pub fn hyphenate(allocator: std.mem.Allocator, str: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    for (ch of str) {
        if (ch >= 'A' && ch <= 'Z') {
            try out.append(allocator, '-');
            try out.append(allocator, ch + 32);
        } else {
            try out.append(allocator, ch);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn protocolFromUrl(allocator: std.mem.Allocator, url: []const u8): !([]u8)? {
    // Strip leading ASCII whitespace & control characters
    let start: usize = 0;
    while (start < url.len && url[start] <= 0x20) {
        start += 1;
    }
    const trimmed = url[start..];
    // Scan for protocol: [a-zA-Z][a-zA-Z0-9+.-]*:
    if (trimmed.len == 0) return try allocator.dupe(u8, "_relative");
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c == ':') {
            if (i == 0) return null;
            let proto = try allocator.alloc(u8, i);
            let k: usize = 0;
            while (k < i) {
                const pc = trimmed[k];
                proto[k] = if (pc >= 'A' && pc <= 'Z') pc + 32 else pc;
                k += 1;
            }
            return proto;
        }
        if (c == '/' || c == '?' || c == '#') {
            return try allocator.dupe(u8, "_relative");
        }
        if (i == 0) {
            if (!isAsciiAlpha(c)) return try allocator.dupe(u8, "_relative");
        } else {
            if (!isAsciiAlpha(c) && !isAsciiDigit(c) && c != '+' && c != '.' && c != '-') {
                return null;
            }
        }
        i += 1;
    }
    return try allocator.dupe(u8, "_relative");
}

pub fn isAsciiAlpha(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
}

pub fn isAsciiDigit(c: u8): bool {
    return c >= '0' && c <= '9';
}

pub fn isHexDigit(c: u8): bool {
    return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
}

pub fn isWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

pub fn hexValue(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub struct DecodedCodepoint {
    codepoint: u32,
    byteLen: usize,
}

pub fn decodeUtf8At(s: []const u8, idx: usize): DecodedCodepoint {
    if (idx >= s.len) {
        return DecodedCodepoint{ codepoint: 0, byteLen: 0 };
    }
    const b0 = s[idx];
    if (b0 < 0x80) {
        return DecodedCodepoint{ codepoint: b0, byteLen: 1 };
    }
    if ((b0 & 0xE0) == 0xC0 && idx + 1 < s.len) {
        const b1 = s[idx + 1];
        const cp: u32 = ((@as(u32, b0 & 0x1F)) << 6) | @as(u32, b1 & 0x3F);
        return DecodedCodepoint{ codepoint: cp, byteLen: 2 };
    }
    if ((b0 & 0xF0) == 0xE0 && idx + 2 < s.len) {
        const b1 = s[idx + 1];
        const b2 = s[idx + 2];
        const cp: u32 = ((@as(u32, b0 & 0x0F)) << 12) |
            ((@as(u32, b1 & 0x3F)) << 6) |
            @as(u32, b2 & 0x3F);
        return DecodedCodepoint{ codepoint: cp, byteLen: 3 };
    }
    if ((b0 & 0xF8) == 0xF0 && idx + 3 < s.len) {
        const b1 = s[idx + 1];
        const b2 = s[idx + 2];
        const b3 = s[idx + 3];
        const cp: u32 = ((@as(u32, b0 & 0x07)) << 18) |
            ((@as(u32, b1 & 0x3F)) << 12) |
            ((@as(u32, b2 & 0x3F)) << 6) |
            @as(u32, b3 & 0x3F);
        return DecodedCodepoint{ codepoint: cp, byteLen: 4 };
    }
    return DecodedCodepoint{ codepoint: b0, byteLen: 1 };
}

pub fn encodeUtf8(cp: u32, buf: *[4]u8): usize {
    if (cp < 0x80) {
        buf[0] = @intCast(cp);
        return 1;
    } else if (cp < 0x800) {
        buf[0] = @intCast(0xC0 | (cp >> 6));
        buf[1] = @intCast(0x80 | (cp & 0x3F));
        return 2;
    } else if (cp < 0x10000) {
        buf[0] = @intCast(0xE0 | (cp >> 12));
        buf[1] = @intCast(0x80 | ((cp >> 6) & 0x3F));
        buf[2] = @intCast(0x80 | (cp & 0x3F));
        return 3;
    } else if (cp <= 0x10FFFF) {
        buf[0] = @intCast(0xF0 | (cp >> 18));
        buf[1] = @intCast(0x80 | ((cp >> 12) & 0x3F));
        buf[2] = @intCast(0x80 | ((cp >> 6) & 0x3F));
        buf[3] = @intCast(0x80 | (cp & 0x3F));
        return 4;
    }
    buf[0] = '?';
    return 1;
}

pub fn formatFixed4(allocator: std.mem.Allocator, value: f64): ![]u8 {
    // Round to 4 decimal places like KaTeX makeEm (toFixed(4) with trailing zeros stripped)
    const rounded = @round(value * 10000.0) / 10000.0;
    const clean = if (rounded == 0.0) 0.0 else rounded;
    let buf: [64]u8 = undefined;
    const raw = try std.fmt.bufPrint(&buf, "{d:.4}", .{clean});
    // Strip trailing zeros after decimal point
    let end = raw.len;
    if (std.mem.indexOfScalar(u8, raw, '.') != null) {
        while (end > 0 && raw[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0 && raw[end - 1] == '.') {
            end -= 1;
        }
    }
    if (end == 2 && raw[0] == '-' && raw[1] == '0') {
        return try allocator.dupe(u8, "0");
    }
    return try allocator.dupe(u8, raw[0..end]);
}

pub fn parseFloatLoose(s: []const u8): f64? {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len == 0) return null;
    return std.fmt.parseFloat(f64, trimmed) catch null;
}

pub fn parseIntRadix(s: []const u8, radix: u8): i64? {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len == 0) return null;
    return std.fmt.parseInt(i64, trimmed, radix) catch null;
}

pub fn joinStrings(allocator: std.mem.Allocator, parts: []const []const u8, sep: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < parts.len) {
        if (i > 0 && sep.len > 0) {
            try out.appendSlice(allocator, sep);
        }
        try out.appendSlice(allocator, parts[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn maxF64(a: f64, b: f64): f64 {
    return if (a > b) a else b;
}

pub fn minF64(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

pub fn absF64(a: f64): f64 {
    return if (a < 0.0) -a else a;
}
