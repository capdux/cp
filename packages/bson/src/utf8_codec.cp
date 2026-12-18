// UTF-8 validation, lossy replacement decoding, Latin-1 fast-path, UTF-16LE transcoding,
// and Base64URL encoding/decoding for BSON.
// Mirrors upstream `src/parse_utf8.ts`, `src/utils/latin.ts`, `src/utils/web_byte_utils.ts`,
// and `src/utils/node_byte_utils.ts`.
const std = @import("std");
import { BSONError } from "./error.cp";
import { toBase64, fromBase64 } from "./byte_utils.cp";

/// Detailed UTF-8 validation result reporting the exact offending byte offset on failure.
pub struct Utf8ValidationResult {
    pub valid: bool,
    pub invalid_offset: usize = 0,
    pub codepoint_count: usize = 0,
}

/// Validate a UTF-8 byte slice according to RFC 3629 (rejects overlong sequences,
/// UTF-16 surrogates U+D800..U+DFFF, and codepoints > U+10FFFF).
pub fn validateUtf8Detailed(bytes: []const u8): Utf8ValidationResult {
    let i: usize = 0;
    let cp_count: usize = 0;
    while (i < bytes.len) {
        const b0 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
            cp_count += 1;
        } else if ((b0 & 0xE0) == 0xC0) {
            if (i + 1 >= bytes.len) return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            const b1 = bytes[i + 1];
            if ((b1 & 0xC0) != 0x80) return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            const cp: u32 = (@as(u32, b0 & 0x1F) << 6) | @as(u32, b1 & 0x3F);
            if (cp < 0x80) return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            i += 2;
            cp_count += 1;
        } else if ((b0 & 0xF0) == 0xE0) {
            if (i + 2 >= bytes.len) return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80) {
                return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            }
            const cp: u32 = (@as(u32, b0 & 0x0F) << 12) | (@as(u32, b1 & 0x3F) << 6) | @as(u32, b2 & 0x3F);
            if (cp < 0x800 or (cp >= 0xD800 and cp <= 0xDFFF)) {
                return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            }
            i += 3;
            cp_count += 1;
        } else if ((b0 & 0xF8) == 0xF0) {
            if (i + 3 >= bytes.len) return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            const b1 = bytes[i + 1];
            const b2 = bytes[i + 2];
            const b3 = bytes[i + 3];
            if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80 or (b3 & 0xC0) != 0x80) {
                return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            }
            const cp: u32 = (@as(u32, b0 & 0x07) << 18) | (@as(u32, b1 & 0x3F) << 12) | (@as(u32, b2 & 0x3F) << 6) | @as(u32, b3 & 0x3F);
            if (cp < 0x10000 or cp > 0x10FFFF) {
                return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
            }
            i += 4;
            cp_count += 1;
        } else {
            return Utf8ValidationResult { valid: false, invalid_offset: i, codepoint_count: cp_count };
        }
    }
    return Utf8ValidationResult { valid: true, invalid_offset: 0, codepoint_count: cp_count };
}

/// Lossy UTF-8 decoder: replaces invalid byte sequences with U+FFFD (`\xEF\xBF\xBD`).
/// Mirrors `TextDecoder('utf-8', { fatal: false })` in `src/parse_utf8.ts`.
pub fn decodeUtf8Lossy(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    if (std.unicode.utf8ValidateSlice(bytes)) {
        return try alloc.dupe(u8, bytes);
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i < bytes.len) {
        const b0 = bytes[i];
        if (b0 < 0x80) {
            try out.append(alloc, b0);
            i += 1;
            continue;
        }
        const seq_len = std.unicode.utf8ByteSequenceLength(b0) catch {
            try out.appendSlice(alloc, "\xEF\xBF\xBD");
            i += 1;
            continue;
        };
        if (i + seq_len <= bytes.len) {
            const slice = bytes[i..(i + seq_len)];
            if (std.unicode.utf8ValidateSlice(slice)) {
                try out.appendSlice(alloc, slice);
                i += seq_len;
                continue;
            }
        }
        try out.appendSlice(alloc, "\xEF\xBF\xBD");
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

/// Fast-path Latin-1 / ASCII reader mirroring `src/utils/latin.ts:tryReadBasicLatin`.
/// Returns the slice directly if all bytes in `buf[start..end]` are ASCII (< 0x80), else `null`.
pub fn tryReadBasicLatin(buf: []const u8, start: usize, end: usize): ([]const u8)? {
    if (start > end or end > buf.len) return null;
    for (i of start..end) {
        if (buf[i] >= 0x80) return null;
    }
    return buf[start..end];
}

/// Fast-path Latin-1 / ASCII writer mirroring `src/utils/latin.ts:tryWriteBasicLatin`.
/// Copies ASCII string into `dest[offset..]` and returns bytes written, or `null` if non-ASCII.
pub fn tryWriteBasicLatin(dest: []u8, offset: usize, str: []const u8): usize? {
    if (offset + str.len > dest.len) return null;
    for (i of 0..str.len) {
        if (str[i] >= 0x80) return null;
        dest[offset + i] = str[i];
    }
    return str.len;
}

/// Decode ISO-8859-1 (Latin-1) bytes into UTF-8.
pub fn latin1ToUtf8(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (b of bytes) {
        if (b < 0x80) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, 0xC0 | (b >> 6));
            try out.append(alloc, 0x80 | (b & 0x3F));
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Encode a UTF-8 string into UTF-16LE bytes (used by `src/utils/web_byte_utils.ts`).
pub fn utf8ToUtf16LE(alloc: std.mem.Allocator, utf8: []const u8): ![]u8 {
    if (!std.unicode.utf8ValidateSlice(utf8)) return BSONError.InvalidUtf8;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let view = std.unicode.Utf8View.initUnchecked(utf8);
    let it = view.iterator();
    while (cp := it.nextCodepoint()) {
        if (cp <= 0xFFFF) {
            const unit: u16 = @intCast(cp);
            try out.append(alloc, @truncate(unit));
            try out.append(alloc, @truncate(unit >> 8));
        } else {
            const adj = cp - 0x10000;
            const hi: u16 = @intCast(0xD800 + (adj >> 10));
            const lo: u16 = @intCast(0xDC00 + (adj & 0x3FF));
            try out.append(alloc, @truncate(hi));
            try out.append(alloc, @truncate(hi >> 8));
            try out.append(alloc, @truncate(lo));
            try out.append(alloc, @truncate(lo >> 8));
        }
    }
    return try out.toOwnedSlice(alloc);
}

/// Decode UTF-16LE bytes into a UTF-8 string.
pub fn utf16LEToUtf8(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    if (bytes.len % 2 != 0) return BSONError.InvalidUtf8;
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    while (i + 1 < bytes.len) {
        const unit1: u16 = @as(u16, bytes[i]) | (@as(u16, bytes[i + 1]) << 8);
        i += 2;
        let cp: u21 = 0xFFFD;
        if (unit1 >= 0xD800 and unit1 <= 0xDBFF and i + 1 < bytes.len) {
            const unit2: u16 = @as(u16, bytes[i]) | (@as(u16, bytes[i + 1]) << 8);
            if (unit2 >= 0xDC00 and unit2 <= 0xDFFF) {
                i += 2;
                cp = @intCast(0x10000 + ((@as(u32, unit1 - 0xD800) << 10) | @as(u32, unit2 - 0xDC00)));
            }
        } else if (unit1 < 0xD800 or unit1 > 0xDFFF) {
            cp = @intCast(unit1);
        }
        let enc: [4]u8 = undefined;
        const n = std.unicode.utf8Encode(cp, &enc) catch 0;
        try out.appendSlice(alloc, enc[0..n]);
    }
    return try out.toOwnedSlice(alloc);
}

/// Encode bytes to URL-safe Base64 (RFC 4648 Section 5, without `=` padding).
pub fn toBase64Url(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let std_b64 = try toBase64(alloc, bytes);
    let len = std_b64.len;
    while (len > 0 and std_b64[len - 1] == '=') len -= 1;
    let out = try alloc.alloc(u8, len);
    for (i of 0..len) {
        out[i] = switch (std_b64[i]) {
            '+' => '-',
            '/' => '_',
            else => std_b64[i],
        };
    }
    alloc.free(std_b64);
    return out;
}

/// Decode URL-safe Base64 (with or without `=` padding) into raw bytes.
pub fn fromBase64Url(alloc: std.mem.Allocator, b64url: []const u8): ![]u8 {
    const pad = (4 - (b64url.len % 4)) % 4;
    let tmp = try alloc.alloc(u8, b64url.len + pad);
    defer alloc.free(tmp);
    for (i of 0..b64url.len) {
        tmp[i] = switch (b64url[i]) {
            '-' => '+',
            '_' => '/',
            else => b64url[i],
        };
    }
    for (k of 0..pad) tmp[b64url.len + k] = '=';
    return try fromBase64(alloc, tmp);
}

/// Format a byte buffer as a multi-line hex+ASCII dump for BSON wire debugging.
pub fn formatHexDump(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    const hex_chars = "0123456789abcdef";
    let offset: usize = 0;
    while (offset < bytes.len) {
        const line_end = @min(offset + 16, bytes.len);
        const hdr = try std.fmt.allocPrint(alloc, "{x:0>8}  ", .{ offset });
        defer alloc.free(hdr);
        try out.appendSlice(alloc, hdr);
        for (i of offset..(offset + 16)) {
            if (i < line_end) {
                try out.append(alloc, hex_chars[bytes[i] >> 4]);
                try out.append(alloc, hex_chars[bytes[i] & 0x0F]);
                try out.append(alloc, ' ');
            } else {
                try out.appendSlice(alloc, "   ");
            }
        }
        try out.append(alloc, '|');
        for (i of offset..line_end) {
            const c = bytes[i];
            try out.append(alloc, if (c >= 0x20 and c <= 0x7E) c else '.');
        }
        try out.appendSlice(alloc, "|\n");
        offset += 16;
    }
    return try out.toOwnedSlice(alloc);
}
