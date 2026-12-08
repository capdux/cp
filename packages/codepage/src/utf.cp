import { decodeCodepoint, encodeCodepoint, isValidUtf8 } from "cap:utf8";
import { isAscii } from "cap:ascii";
const std = @import("std");

pub const CP_UTF16LE: u32 = 1200;
pub const CP_UTF16BE: u32 = 1201;
pub const CP_UTF32LE: u32 = 12000;
pub const CP_UTF32BE: u32 = 12001;
pub const CP_US_ASCII: u32 = 20127;
pub const CP_UTF7: u32 = 65000;
pub const CP_UTF8: u32 = 65001;

pub fn isUtfCodepage(cp: u32): bool {
    return cp == CP_UTF8 || cp == CP_UTF16LE || cp == CP_UTF16BE || cp == CP_UTF32LE || cp == CP_UTF32BE || cp == CP_US_ASCII || cp == CP_UTF7;
}

fn appendUtf8Cp(alloc: std.mem.Allocator, out: *std.ArrayList(u8), cp: u32): !void {
    let buf: [4]u8 = [0, 0, 0, 0];
    const n = encodeCodepoint(cp, &buf);
    if (n > 0) {
        try out.appendSlice(alloc, buf[0..n]);
    } else {
        try out.appendSlice(alloc, "\xEF\xBF\xBD");
    }
}

/// Decodes UTF-8 (CP 65001) replacing invalid sequences with U+FFFD (preserving valid UTF-8 fast-path).
pub fn decodeUtf8(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let start: usize = 0;
    if (data.len >= 3 && data[0] == 0xEF && data[1] == 0xBB && data[2] == 0xBF) {
        start = 3;
    }
    const body = data[start..];
    if (isValidUtf8(body)) {
        return alloc.dupe(u8, body);
    }
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < body.len) {
        const d = decodeCodepoint(body, i);
        try appendUtf8Cp(alloc, &out, d.codepoint);
        i += if (d.len > 0) d.len else 1;
    }
    return out.toOwnedSlice(alloc);
}

pub fn encodeUtf8(alloc: std.mem.Allocator, utf8_str: []const u8): ![]u8 {
    return alloc.dupe(u8, utf8_str);
}

/// Decodes UTF-16LE (CP 1200) or UTF-16BE (CP 1201) bytes into UTF-8.
pub fn decodeUtf16(alloc: std.mem.Allocator, data: []const u8, big_endian: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i + 1 < data.len) {
        const unit1: u16 = if (big_endian)
            (@as(u16, data[i]) << 8) | @as(u16, data[i + 1])
        else
            @as(u16, data[i]) | (@as(u16, data[i + 1]) << 8);
        i += 2;
        if (unit1 >= 0xD800 && unit1 <= 0xDBFF && i + 1 < data.len) {
            const unit2: u16 = if (big_endian)
                (@as(u16, data[i]) << 8) | @as(u16, data[i + 1])
            else
                @as(u16, data[i]) | (@as(u16, data[i + 1]) << 8);
            if (unit2 >= 0xDC00 && unit2 <= 0xDFFF) {
                i += 2;
                const cp: u32 = 0x10000 + ((@as(u32, unit1 - 0xD800) << 10) | @as(u32, unit2 - 0xDC00));
                try appendUtf8Cp(alloc, &out, cp);
                continue;
            }
        }
        try appendUtf8Cp(alloc, &out, u32(unit1));
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a UTF-8 string into UTF-16LE (CP 1200) or UTF-16BE (CP 1201) bytes.
pub fn encodeUtf16(alloc: std.mem.Allocator, utf8_str: []const u8, big_endian: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < utf8_str.len) {
        const d = decodeCodepoint(utf8_str, i);
        const cp = d.codepoint;
        i += if (d.len > 0) d.len else 1;
        if (cp <= 0xFFFF) {
            const u: u16 = @intCast(cp);
            if (big_endian) {
                try out.append(alloc, @intCast((u >> 8) & 0xFF));
                try out.append(alloc, @intCast(u & 0xFF));
            } else {
                try out.append(alloc, @intCast(u & 0xFF));
                try out.append(alloc, @intCast((u >> 8) & 0xFF));
            }
        } else {
            const adj = cp - 0x10000;
            const hi: u16 = @intCast(0xD800 + (adj >> 10));
            const lo: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            if (big_endian) {
                try out.append(alloc, @intCast((hi >> 8) & 0xFF));
                try out.append(alloc, @intCast(hi & 0xFF));
                try out.append(alloc, @intCast((lo >> 8) & 0xFF));
                try out.append(alloc, @intCast(lo & 0xFF));
            } else {
                try out.append(alloc, @intCast(hi & 0xFF));
                try out.append(alloc, @intCast((hi >> 8) & 0xFF));
                try out.append(alloc, @intCast(lo & 0xFF));
                try out.append(alloc, @intCast((lo >> 8) & 0xFF));
            }
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Decodes UTF-32LE (CP 12000) or UTF-32BE (CP 12001) bytes into UTF-8.
pub fn decodeUtf32(alloc: std.mem.Allocator, data: []const u8, big_endian: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i + 3 < data.len) : (i += 4) {
        const cp: u32 = if (big_endian)
            (@as(u32, data[i]) << 24) | (@as(u32, data[i + 1]) << 16) | (@as(u32, data[i + 2]) << 8) | @as(u32, data[i + 3])
        else
            @as(u32, data[i]) | (@as(u32, data[i + 1]) << 8) | (@as(u32, data[i + 2]) << 16) | (@as(u32, data[i + 3]) << 24);
        try appendUtf8Cp(alloc, &out, cp);
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes a UTF-8 string into UTF-32LE (CP 12000) or UTF-32BE (CP 12001) bytes.
pub fn encodeUtf32(alloc: std.mem.Allocator, utf8_str: []const u8, big_endian: bool): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < utf8_str.len) {
        const d = decodeCodepoint(utf8_str, i);
        const cp = d.codepoint;
        i += if (d.len > 0) d.len else 1;
        if (big_endian) {
            try out.append(alloc, @intCast((cp >> 24) & 0xFF));
            try out.append(alloc, @intCast((cp >> 16) & 0xFF));
            try out.append(alloc, @intCast((cp >> 8) & 0xFF));
            try out.append(alloc, @intCast(cp & 0xFF));
        } else {
            try out.append(alloc, @intCast(cp & 0xFF));
            try out.append(alloc, @intCast((cp >> 8) & 0xFF));
            try out.append(alloc, @intCast((cp >> 16) & 0xFF));
            try out.append(alloc, @intCast((cp >> 24) & 0xFF));
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Decodes US-ASCII (CP 20127) masking/replacing high bytes.
pub fn decodeUsAscii(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    if (isAscii(data)) return alloc.dupe(u8, data);
    let out: std.ArrayList(u8) = .empty;
    for (b of data) {
        if (b < 0x80) {
            try out.append(alloc, b);
        } else {
            try out.appendSlice(alloc, "\xEF\xBF\xBD");
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn encodeUsAscii(alloc: std.mem.Allocator, utf8_str: []const u8, replacement: u8): ![]u8 {
    if (isAscii(utf8_str)) return alloc.dupe(u8, utf8_str);
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < utf8_str.len) {
        const d = decodeCodepoint(utf8_str, i);
        i += if (d.len > 0) d.len else 1;
        if (d.codepoint < 0x80) {
            try out.append(alloc, @intCast(d.codepoint));
        } else {
            try out.append(alloc, replacement);
        }
    }
    return out.toOwnedSlice(alloc);
}

const UTF7_B64: []const u8 = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

fn utf7B64Val(b: u8): i32 {
    if (b >= 'A' && b <= 'Z') return i32(b - 'A');
    if (b >= 'a' && b <= 'z') return i32(b - 'a' + 26);
    if (b >= '0' && b <= '9') return i32(b - '0' + 52);
    if (b == '+') return 62;
    if (b == '/') return 63;
    return -1;
}

/// Decodes RFC 2152 UTF-7 (CP 65000) into UTF-8.
pub fn decodeUtf7(alloc: std.mem.Allocator, data: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < data.len) {
        if (data[i] != '+') {
            try out.append(alloc, data[i]);
            i += 1;
            continue;
        }
        i += 1;
        if (i < data.len && data[i] == '-') {
            try out.append(alloc, '+');
            i += 1;
            continue;
        }
        let bit_buf: u32 = 0;
        let bit_count: u5 = 0;
        while (i < data.len) {
            const v = utf7B64Val(data[i]);
            if (v < 0) {
                if (data[i] == '-') i += 1;
                break;
            }
            bit_buf = (bit_buf << 6) | @as(u32, @intCast(v));
            bit_count += 6;
            while (bit_count >= 16) {
                bit_count -= 16;
                const shift: u5 = bit_count;
                const u16_val: u16 = @intCast((bit_buf >> shift) & 0xFFFF);
                try appendUtf8Cp(alloc, &out, u32(u16_val));
            }
            i += 1;
        }
    }
    return out.toOwnedSlice(alloc);
}

/// Encodes UTF-8 into RFC 2152 UTF-7 (CP 65000).
pub fn encodeUtf7(alloc: std.mem.Allocator, utf8_str: []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    let i: usize = 0;
    while (i < utf8_str.len) {
        const d = decodeCodepoint(utf8_str, i);
        i += if (d.len > 0) d.len else 1;
        if (d.codepoint == '+') {
            try out.appendSlice(alloc, "+-");
        } else if (d.codepoint < 0x80) {
            try out.append(alloc, @intCast(d.codepoint));
        } else {
            try out.append(alloc, '+');
            const u: u32 = d.codepoint & 0xFFFF;
            try out.append(alloc, UTF7_B64[(u >> 10) & 0x3F]);
            try out.append(alloc, UTF7_B64[(u >> 4) & 0x3F]);
            try out.append(alloc, UTF7_B64[(u << 2) & 0x3F]);
            try out.append(alloc, '-');
        }
    }
    return out.toOwnedSlice(alloc);
}
