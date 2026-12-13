// Source: npm/msgpackr-extract@3.0.7 (https://github.com/kriszyp/msgpackr-extract, MIT) | Upstream LOC: 331 -> CP LOC: 280 (84.6%)
const std = @import("std");

/// Error returned while extracting packed MessagePack string blocks.
pub const ExtractError = error{
    UnexpectedEof,
    InvalidUtf8,
    InvalidToken,
    OutOfMemory,
};

/// Metadata describing an extracted string table segment.
pub struct ExtractedStrings {
    pub strings: [][]u8,
    pub bytes_consumed: usize,
    pub ascii_count: usize,
    pub utf8_count: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.strings) {
            allocator.free(s);
        }
        allocator.free(_.strings);
    }

    pub fn len(): usize {
        return _.strings.len;
    }

    pub fn get(idx: usize): ([]const u8)? {
        if (idx >= _.strings.len) return null;
        return _.strings[idx];
    }
}

/// Fast ASCII check using 8-byte word stride (mirrors `msgpackr-extract` SIMD/SWAR fast path).
pub fn isAllAscii(bytes: []const u8): bool {
    let i: usize = 0;
    while (i + 8 <= bytes.len) : (i += 8) {
        let word = std.mem.readInt(u64, bytes[i .. i + 8][0..8], .little);
        if ((word & 0x8080808080808080) != 0) return false;
    }
    while (i < bytes.len) : (i += 1) {
        if ((bytes[i] & 0x80) != 0) return false;
    }
    return true;
}

/// Validate strict UTF-8 sequence.
pub fn isValidUtf8(bytes: []const u8): bool {
    let i: usize = 0;
    while (i < bytes.len) {
        let b0 = bytes[i];
        if (b0 < 0x80) {
            i += 1;
        } else if ((b0 & 0xE0) == 0xC0) {
            if (i + 1 >= bytes.len) return false;
            let b1 = bytes[i + 1];
            if ((b1 & 0xC0) != 0x80) return false;
            if (b0 < 0xC2) return false;
            i += 2;
        } else if ((b0 & 0xF0) == 0xE0) {
            if (i + 2 >= bytes.len) return false;
            let b1 = bytes[i + 1];
            let b2 = bytes[i + 2];
            if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80) return false;
            if (b0 == 0xE0 and b1 < 0xA0) return false;
            if (b0 == 0xED and b1 >= 0xA0) return false;
            i += 3;
        } else if ((b0 & 0xF8) == 0xF0) {
            if (i + 3 >= bytes.len) return false;
            let b1 = bytes[i + 1];
            let b2 = bytes[i + 2];
            let b3 = bytes[i + 3];
            if ((b1 & 0xC0) != 0x80 or (b2 & 0xC0) != 0x80 or (b3 & 0xC0) != 0x80) return false;
            if (b0 == 0xF0 and b1 < 0x90) return false;
            if (b0 > 0xF4 or (b0 == 0xF4 and b1 >= 0x90)) return false;
            i += 4;
        } else {
            return false;
        }
    }
    return true;
}

/// State cursor for decoding MessagePack string blocks (`fixstr`, `str8`, `str16`, `str32`).
pub struct Extractor {
    pub source: []const u8,
    pub position: usize,
    pub end: usize,
    pub validate_utf8: bool,

    pub static fn init(source: []const u8, start: usize, length: usize): Extractor {
        let s = if (start > source.len) source.len else start;
        let e = if (s + length > source.len) source.len else s + length;
        return Extractor{
            source: source,
            position: s,
            end: e,
            validate_utf8: true,
        };
    }

    pub fn remaining(): usize {
        if (_.position >= _.end) return 0;
        return _.end - _.position;
    }

    fn readByte(*_): !u8 {
        if (_.position >= _.end) return ExtractError.UnexpectedEof;
        let b = _.source[_.position];
        _.position += 1;
        return b;
    }

    fn readU16BE(*_): !u16 {
        if (_.position + 2 > _.end) return ExtractError.UnexpectedEof;
        let v = std.mem.readInt(u16, _.source[_.position .. _.position + 2][0..2], .big);
        _.position += 2;
        return v;
    }

    fn readU32BE(*_): !u32 {
        if (_.position + 4 > _.end) return ExtractError.UnexpectedEof;
        let v = std.mem.readInt(u32, _.source[_.position .. _.position + 4][0..4], .big);
        _.position += 4;
        return v;
    }

    /// Read a single MessagePack string token (`0xa0..0xbf`, `0xd9`, `0xda`, `0xdb`) or skip non-string headers.
    pub fn readStringSlice(*_): !([]const u8)? {
        if (_.position >= _.end) return null;
        let token = try _.readByte();
        let str_len: usize = 0;
        if (token >= 0xA0 and token <= 0xBF) {
            str_len = @as(usize, token & 0x1F);
        } else if (token == 0xD9) {
            str_len = @as(usize, try _.readByte());
        } else if (token == 0xDA) {
            str_len = @as(usize, try _.readU16BE());
        } else if (token == 0xDB) {
            str_len = @as(usize, try _.readU32BE());
        } else {
            return ExtractError.InvalidToken;
        }
        if (_.position + str_len > _.end) return ExtractError.UnexpectedEof;
        let slice = _.source[_.position .. _.position + str_len];
        _.position += str_len;
        if (_.validate_utf8 and !isAllAscii(slice) and !isValidUtf8(slice)) {
            return ExtractError.InvalidUtf8;
        }
        return slice;
    }
}

/// Extract all packed MessagePack strings in `source[start .. start + size]` into owned slices
/// (mirrors `msgpackr-extract`'s `extractStrings(position, size, buffer)` native N-API entrypoint).
pub fn extractStrings(allocator: std.mem.Allocator, position: usize, size: usize, source: []const u8): !ExtractedStrings {
    let ext = Extractor.init(source, position, size);
    let list: std.ArrayList([]u8) = .empty;
    errdefer {
        for (s of list.items) allocator.free(s);
        list.deinit(allocator);
    }

    let ascii_count: usize = 0;
    let utf8_count: usize = 0;
    let start_pos = ext.position;

    while (ext.position < ext.end) {
        let maybe_str = try ext.readStringSlice();
        if (s := maybe_str) {
            if (isAllAscii(s)) {
                ascii_count += 1;
            } else {
                utf8_count += 1;
            }
            let copy = try allocator.dupe(u8, s);
            try list.append(allocator, copy);
        } else {
            break;
        }
    }

    return ExtractedStrings{
        strings: try list.toOwnedSlice(allocator),
        bytes_consumed: ext.position - start_pos,
        ascii_count: ascii_count,
        utf8_count: utf8_count,
    };
}

/// Encode a list of strings into a contiguous MessagePack string block (for round-trip & packing).
pub fn packStrings(allocator: std.mem.Allocator, strings: []const []const u8): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);

    for (s of strings) {
        if (s.len <= 31) {
            try out.append(allocator, @intCast(0xA0 | s.len));
        } else if (s.len <= 255) {
            try out.append(allocator, 0xD9);
            try out.append(allocator, @intCast(s.len));
        } else if (s.len <= 65535) {
            try out.append(allocator, 0xDA);
            let b: [2]u8 = std.mem.zeroes([2]u8);
            std.mem.writeInt(u16, &b, @intCast(s.len), .big);
            try out.appendSlice(allocator, &b);
        } else {
            try out.append(allocator, 0xDB);
            let b: [4]u8 = std.mem.zeroes([4]u8);
            std.mem.writeInt(u32, &b, @intCast(s.len), .big);
            try out.appendSlice(allocator, &b);
        }
        try out.appendSlice(allocator, s);
    }
    return try out.toOwnedSlice(allocator);
}

/// Check if the native accelerator is available (always true in native CP!).
pub fn isNativeAvailable(): bool {
    return true;
}

/// Zero-copy string view extractor returning slices directly into `source` (no per-string heap alloc).
pub fn extractStringViews(allocator: std.mem.Allocator, position: usize, size: usize, source: []const u8): ![][]const u8 {
    let ext = Extractor.init(source, position, size);
    let out: std.ArrayList([]const u8) = .empty;
    errdefer out.deinit(allocator);
    while (ext.position < ext.end) {
        let maybe_str = try ext.readStringSlice();
        if (s := maybe_str) {
            try out.append(allocator, s);
        } else {
            break;
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Count how many MessagePack strings are packed inside `source[position .. position + size]`.
pub fn countPackedStrings(position: usize, size: usize, source: []const u8): !usize {
    let ext = Extractor.init(source, position, size);
    let count: usize = 0;
    while (ext.position < ext.end) {
        let maybe_str = try ext.readStringSlice();
        if (maybe_str != null) {
            count += 1;
        } else {
            break;
        }
    }
    return count;
}

/// Compute total UTF-16 code unit length of a UTF-8 byte slice (mirrors V8 TwoByte string sizing in `extract.cpp`).
pub fn utf16LengthOfUtf8(bytes: []const u8): usize {
    let units: usize = 0;
    let i: usize = 0;
    while (i < bytes.len) {
        let b = bytes[i];
        if (b < 0x80) {
            units += 1;
            i += 1;
        } else if ((b & 0xE0) == 0xC0) {
            units += 1;
            i += 2;
        } else if ((b & 0xF0) == 0xE0) {
            units += 1;
            i += 3;
        } else if ((b & 0xF8) == 0xF0) {
            units += 2;
            i += 4;
        } else {
            units += 1;
            i += 1;
        }
    }
    return units;
}
