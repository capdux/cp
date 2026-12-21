// Core utilities, big-endian binary reader/writer, Base64 codec, DFA StateMachine,
// and UnicodeTrie decoder for fontkit.
// Reuses `font-types` big-endian helpers and `cap:zlib` for inflate.

const std = @import("std");
import {
    Tag,
    Fixed,
    F2Dot14,
    GlyphId,
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
    readBeI64,
} from "font-types";
import { decompressDeflate, decompressZlib } from "cap:deflate";

pub err FontkitError {
    InvalidFormat,
    UnexpectedEOF,
    UnsupportedVersion,
    UnsupportedTable,
    InvalidGlyphId,
    InvalidTable,
    DecompressionFailed,
    FontNotFound,
    OutOfMemory,
    InvalidBase64,
    InvalidTrie,
    InvalidCharString,
    InvalidVariation,
}

/// Convert a 4-byte ASCII tag string into a u32 big-endian integer.
pub fn tagToU32(tag: []const u8): u32 {
    if (tag.len < 4) return 0;
    return (@as(u32, tag[0]) << 24) |
        (@as(u32, tag[1]) << 16) |
        (@as(u32, tag[2]) << 8) |
        @as(u32, tag[3]);
}

/// Convert a u32 big-endian tag integer into a 4-byte array.
pub fn u32ToTag(val: u32): [4]u8 {
    return [
        @as(u8, @truncate(val >> 24)),
        @as(u8, @truncate(val >> 16)),
        @as(u8, @truncate(val >> 8)),
        @as(u8, @truncate(val)),
    ];
}

/// Check if a 4-byte tag equals a 4-char string slice.
pub fn tagEquals(tag: [4]u8, s: []const u8): bool {
    if (s.len != 4) return false;
    return tag[0] == s[0] and tag[1] == s[1] and tag[2] == s[2] and tag[3] == s[3];
}

/// Binary search on a sorted u32 slice. Returns index if found, or -1 if not found.
pub fn binarySearchU32(arr: []const u32, target: u32): i64 {
    let min: i64 = 0;
    let max: i64 = @as(i64, @intCast(arr.len)) - 1;
    while (min <= max) {
        const mid: usize = @as(usize, @intCast((min + max) >> 1));
        const val = arr[mid];
        if (val < target) {
            min = @as(i64, @intCast(mid)) + 1;
        } else if (val > target) {
            max = @as(i64, @intCast(mid)) - 1;
        } else {
            return @as(i64, @intCast(mid));
        }
    }
    return -1;
}

/// Binary search on a sorted u16 slice. Returns index if found, or -1 if not found.
pub fn binarySearchU16(arr: []const u16, target: u16): i64 {
    let min: i64 = 0;
    let max: i64 = @as(i64, @intCast(arr.len)) - 1;
    while (min <= max) {
        const mid: usize = @as(usize, @intCast((min + max) >> 1));
        const val = arr[mid];
        if (val < target) {
            min = @as(i64, @intCast(mid)) + 1;
        } else if (val > target) {
            max = @as(i64, @intCast(mid)) - 1;
        } else {
            return @as(i64, @intCast(mid));
        }
    }
    return -1;
}

/// Generate a range of u32 values [start, end).
pub fn rangeU32(allocator: std.mem.Allocator, start: u32, end: u32): ![]u32 {
    if (end <= start) return try unsafe { allocator.alloc(u32, 0) };
    const count = @as(usize, end - start);
    let out = try unsafe { allocator.alloc(u32, count) };
    let i: usize = 0;
    while (i < count) {
        out[i] = start + @as(u32, @intCast(i));
        i += 1;
    }
    return out;
}

/// Decode a Base64-encoded string into newly allocated bytes.
pub fn decodeBase64(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let lookup: [256]u8 = undefined;
    let idx: usize = 0;
    while (idx < 256) {
        lookup[idx] = 255;
        idx += 1;
    }
    const chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    idx = 0;
    while (idx < 64) {
        lookup[chars[idx]] = @as(u8, @intCast(idx));
        idx += 1;
    }

    let len = input.len;
    while (len > 0 and (input[len - 1] == '\n' or input[len - 1] == '\r' or input[len - 1] == ' ')) {
        len -= 1;
    }
    if (len == 0) return try unsafe { allocator.alloc(u8, 0) };

    let bufferLength = (len * 3) / 4;
    if (len >= 1 and input[len - 1] == '=') {
        bufferLength -= 1;
        if (len >= 2 and input[len - 2] == '=') {
            bufferLength -= 1;
        }
    }

    let bytes = try unsafe { allocator.alloc(u8, bufferLength) };
    let p: usize = 0;
    let i: usize = 0;
    while (i + 3 < len) {
        const e1 = lookup[input[i]];
        const e2 = lookup[input[i + 1]];
        const e3 = if (input[i + 2] == '=') @as(u8, 0) else lookup[input[i + 2]];
        const e4 = if (input[i + 3] == '=') @as(u8, 0) else lookup[input[i + 3]];

        if (p < bufferLength) {
            bytes[p] = (e1 << 2) | (e2 >> 4);
            p += 1;
        }
        if (p < bufferLength) {
            bytes[p] = ((e2 & 15) << 4) | (e3 >> 2);
            p += 1;
        }
        if (p < bufferLength) {
            bytes[p] = ((e3 & 3) << 6) | (e4 & 63);
            p += 1;
        }
        i += 4;
    }
    return bytes;
}

/// Encode bytes into a Base64 string.
pub fn encodeBase64(allocator: std.mem.Allocator, data: []const u8): ![]u8 {
    const chars = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    if (data.len == 0) return try unsafe { allocator.alloc(u8, 0) };
    const outLen = ((data.len + 2) / 3) * 4;
    let out = try unsafe { allocator.alloc(u8, outLen) };
    let i: usize = 0;
    let o: usize = 0;
    while (i < data.len) {
        const b0: u32 = data[i];
        const has1 = i + 1 < data.len;
        const has2 = i + 2 < data.len;
        const b1: u32 = if (has1) data[i + 1] else 0;
        const b2: u32 = if (has2) data[i + 2] else 0;
        const triple = (b0 << 16) | (b1 << 8) | b2;
        out[o] = chars[@as(usize, (triple >> 18) & 63)];
        out[o + 1] = chars[@as(usize, (triple >> 12) & 63)];
        out[o + 2] = if (has1) chars[@as(usize, (triple >> 6) & 63)] else '=';
        out[o + 3] = if (has2) chars[@as(usize, triple & 63)] else '=';
        i += 3;
        o += 4;
    }
    return out;
}

/// Big-endian binary reader matching fontkit's DecodeStream (restructure).
pub struct DecodeStream {
    pub buffer: []const u8,
    pub pos: usize,

    pub static fn init(buffer: []const u8): DecodeStream {
        return DecodeStream { buffer: buffer, pos: 0 };
    }

    pub static fn initAt(buffer: []const u8, offset: usize): DecodeStream {
        const clamped = if (offset > buffer.len) buffer.len else offset;
        return DecodeStream { buffer: buffer, pos: clamped };
    }

    pub fn remaining(): usize {
        if (_.pos >= _.buffer.len) return 0;
        return _.buffer.len - _.pos;
    }

    pub fn seek(*_, pos: usize) {
        _.pos = if (pos > _.buffer.len) _.buffer.len else pos;
    }

    pub fn skip(*_, n: usize) {
        if (_.pos + n > _.buffer.len) {
            _.pos = _.buffer.len;
        } else {
            _.pos += n;
        }
    }

    pub fn readU8(*_): !u8 {
        if (_.pos + 1 > _.buffer.len) return error.UnexpectedEOF;
        const v = _.buffer[_.pos];
        _.pos += 1;
        return v;
    }

    pub fn readI8(*_): !i8 {
        const u = try _.readU8();
        return @as(i8, @bitCast(u));
    }

    pub fn readU16(*_): !u16 {
        if (_.pos + 2 > _.buffer.len) return error.UnexpectedEOF;
        const v = readBeU16(_.buffer[_.pos..(_.pos + 2)][0..2].*);
        _.pos += 2;
        return v;
    }

    pub fn readI16(*_): !i16 {
        if (_.pos + 2 > _.buffer.len) return error.UnexpectedEOF;
        const v = readBeI16(_.buffer[_.pos..(_.pos + 2)][0..2].*);
        _.pos += 2;
        return v;
    }

    pub fn readU24(*_): !u32 {
        if (_.pos + 3 > _.buffer.len) return error.UnexpectedEOF;
        const v = (@as(u32, _.buffer[_.pos]) << 16) |
            (@as(u32, _.buffer[_.pos + 1]) << 8) |
            @as(u32, _.buffer[_.pos + 2]);
        _.pos += 3;
        return v;
    }

    pub fn readU32(*_): !u32 {
        if (_.pos + 4 > _.buffer.len) return error.UnexpectedEOF;
        const v = readBeU32(_.buffer[_.pos..(_.pos + 4)][0..4].*);
        _.pos += 4;
        return v;
    }

    pub fn readI32(*_): !i32 {
        if (_.pos + 4 > _.buffer.len) return error.UnexpectedEOF;
        const v = readBeI32(_.buffer[_.pos..(_.pos + 4)][0..4].*);
        _.pos += 4;
        return v;
    }

    pub fn readI64(*_): !i64 {
        if (_.pos + 8 > _.buffer.len) return error.UnexpectedEOF;
        const v = readBeI64(_.buffer[_.pos..(_.pos + 8)][0..8].*);
        _.pos += 8;
        return v;
    }

    pub fn readFixed1616(*_): !f64 {
        const raw = try _.readI32();
        return @as(f64, @floatFromInt(raw)) / 65536.0;
    }

    pub fn readF2Dot14(*_): !f64 {
        const raw = try _.readI16();
        return @as(f64, @floatFromInt(raw)) / 16384.0;
    }

    pub fn readTag(*_): ![4]u8 {
        if (_.pos + 4 > _.buffer.len) return error.UnexpectedEOF;
        const t: [4]u8 = [
            _.buffer[_.pos],
            _.buffer[_.pos + 1],
            _.buffer[_.pos + 2],
            _.buffer[_.pos + 3],
        ];
        _.pos += 4;
        return t;
    }

    pub fn readBytes(*_, len: usize): ![]const u8 {
        if (_.pos + len > _.buffer.len) return error.UnexpectedEOF;
        const slice = _.buffer[_.pos..(_.pos + len)];
        _.pos += len;
        return slice;
    }

    /// Read a variable-length UIntBase128 integer (used in WOFF2).
    pub fn readUIntBase128(*_): !u32 {
        let accum: u32 = 0;
        let i: usize = 0;
        while (i < 5) {
            const byte = try _.readU8();
            if (i == 0 and byte == 0x80) return error.InvalidFormat;
            if ((accum & 0xFE000000) != 0) return error.InvalidFormat;
            accum = (accum << 7) | @as(u32, byte & 0x7F);
            if ((byte & 0x80) == 0) return accum;
            i += 1;
        }
        return error.InvalidFormat;
    }

    /// Read a 255UInt16 compressed integer (used in WOFF2 glyf).
    pub fn read255UInt16(*_): !u16 {
        const code = try _.readU8();
        if (code == 253) {
            return try _.readU16();
        } else if (code == 254) {
            const v = try _.readU8();
            return @as(u16, v) + 253 * 2;
        } else if (code == 255) {
            const v = try _.readU8();
            return @as(u16, v) + 253;
        }
        return @as(u16, code);
    }
}

/// Big-endian binary writer for font subsetting and table serialization.
pub struct EncodeStream {
    pub buf: std.ArrayListUnmanaged(u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): EncodeStream {
        return EncodeStream {
            buf: std.ArrayListUnmanaged(u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.buf.items.len;
    }

    pub fn writeU8(*_, v: u8): !void {
        try _.buf.append(_.allocator, v);
    }

    pub fn writeI8(*_, v: i8): !void {
        try _.buf.append(_.allocator, @as(u8, @bitCast(v)));
    }

    pub fn writeU16(*_, v: u16): !void {
        try _.buf.append(_.allocator, @as(u8, @truncate(v >> 8)));
        try _.buf.append(_.allocator, @as(u8, @truncate(v)));
    }

    pub fn writeI16(*_, v: i16): !void {
        const u = @as(u16, @bitCast(v));
        try _.buf.append(_.allocator, @as(u8, @truncate(u >> 8)));
        try _.buf.append(_.allocator, @as(u8, @truncate(u)));
    }

    pub fn writeU24(*_, v: u32): !void {
        try _.buf.append(_.allocator, @as(u8, @truncate(v >> 16)));
        try _.buf.append(_.allocator, @as(u8, @truncate(v >> 8)));
        try _.buf.append(_.allocator, @as(u8, @truncate(v)));
    }

    pub fn writeU32(*_, v: u32): !void {
        try _.buf.append(_.allocator, @as(u8, @truncate(v >> 24)));
        try _.buf.append(_.allocator, @as(u8, @truncate(v >> 16)));
        try _.buf.append(_.allocator, @as(u8, @truncate(v >> 8)));
        try _.buf.append(_.allocator, @as(u8, @truncate(v)));
    }

    pub fn writeI32(*_, v: i32): !void {
        const u = @as(u32, @bitCast(v));
        try _.buf.append(_.allocator, @as(u8, @truncate(u >> 24)));
        try _.buf.append(_.allocator, @as(u8, @truncate(u >> 16)));
        try _.buf.append(_.allocator, @as(u8, @truncate(u >> 8)));
        try _.buf.append(_.allocator, @as(u8, @truncate(u)));
    }

    pub fn writeTag(*_, tag: [4]u8): !void {
        try _.buf.appendSlice(_.allocator, &tag);
    }

    pub fn writeBytes(*_, data: []const u8): !void {
        try _.buf.appendSlice(_.allocator, data);
    }

    pub fn padTo4(*_): !void {
        while ((_.buf.items.len % 4) != 0) {
            try _.buf.append(_.allocator, 0);
        }
    }

    pub fn toOwnedSlice(*_): ![]u8 {
        return try _.buf.toOwnedSlice(_.allocator);
    }
}

/// Compute OpenType table checksum (sum of big-endian u32 words, zero-padded).
pub fn computeTableChecksum(data: []const u8): u32 {
    let sum: u32 = 0;
    let i: usize = 0;
    while (i + 4 <= data.len) {
        const w = readBeU32(data[i..(i + 4)][0..4].*);
        sum = sum +% w;
        i += 4;
    }
    if (i < data.len) {
        let tail: [4]u8 = [0, 0, 0, 0];
        let j: usize = 0;
        while (i + j < data.len) {
            tail[j] = data[i + j];
            j += 1;
        }
        sum = sum +% readBeU32(tail);
    }
    return sum;
}

/// Decode a UTF-8 string into an allocated slice of Unicode code points.
pub fn utf8ToCodePoints(allocator: std.mem.Allocator, text: []const u8): ![]u32 {
    let list = std.ArrayListUnmanaged(u32).empty;
    errdefer list.deinit(allocator);
    let i: usize = 0;
    while (i < text.len) {
        const b0 = text[i];
        if (b0 < 0x80) {
            try list.append(allocator, @as(u32, b0));
            i += 1;
        } else if ((b0 & 0xE0) == 0xC0 and i + 1 < text.len) {
            const cp = (@as(u32, b0 & 0x1F) << 6) | @as(u32, text[i + 1] & 0x3F);
            try list.append(allocator, cp);
            i += 2;
        } else if ((b0 & 0xF0) == 0xE0 and i + 2 < text.len) {
            const cp = (@as(u32, b0 & 0x0F) << 12) |
                (@as(u32, text[i + 1] & 0x3F) << 6) |
                @as(u32, text[i + 2] & 0x3F);
            try list.append(allocator, cp);
            i += 3;
        } else if ((b0 & 0xF8) == 0xF0 and i + 3 < text.len) {
            const cp = (@as(u32, b0 & 0x07) << 18) |
                (@as(u32, text[i + 1] & 0x3F) << 12) |
                (@as(u32, text[i + 2] & 0x3F) << 6) |
                @as(u32, text[i + 3] & 0x3F);
            try list.append(allocator, cp);
            i += 4;
        } else {
            try list.append(allocator, 0xFFFD);
            i += 1;
        }
    }
    return try list.toOwnedSlice(allocator);
}

/// Decode UTF-16BE bytes into a newly allocated UTF-8 string.
pub fn utf16beToUtf8(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i + 1 < bytes.len) {
        const unit = (@as(u32, bytes[i]) << 8) | @as(u32, bytes[i + 1]);
        i += 2;
        let cp: u32 = unit;
        if (unit >= 0xD800 and unit <= 0xDBFF and i + 1 < bytes.len) {
            const low = (@as(u32, bytes[i]) << 8) | @as(u32, bytes[i + 1]);
            if (low >= 0xDC00 and low <= 0xDFFF) {
                cp = 0x10000 + ((unit - 0xD800) << 10) + (low - 0xDC00);
                i += 2;
            }
        }
        try appendCodePointUtf8(allocator, &out, cp);
    }
    return try out.toOwnedSlice(allocator);
}

/// Append a single Unicode code point as UTF-8 bytes.
pub fn appendCodePointUtf8(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), cp: u32): !void {
    if (cp < 0x80) {
        try out.append(allocator, @as(u8, @intCast(cp)));
    } else if (cp < 0x800) {
        try out.append(allocator, @as(u8, @intCast(0xC0 | (cp >> 6))));
        try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
    } else if (cp < 0x10000) {
        try out.append(allocator, @as(u8, @intCast(0xE0 | (cp >> 12))));
        try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
        try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
    } else {
        try out.append(allocator, @as(u8, @intCast(0xF0 | (cp >> 18))));
        try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 12) & 0x3F))));
        try out.append(allocator, @as(u8, @intCast(0x80 | ((cp >> 6) & 0x3F))));
        try out.append(allocator, @as(u8, @intCast(0x80 | (cp & 0x3F))));
    }
}

/// DFA match result produced by `StateMachine.match`.
pub struct DfaMatch {
    pub start: usize,
    pub end: usize,
    pub tag: []const u8,
}

/// Generic DFA state machine runner compatible with foliojs `dfa` tables
/// (used by IndicShaper, MyanmarShaper, and UniversalShaper).
pub struct StateMachine {
    pub numStates: usize,
    pub numCols: usize,
    pub transitionFn: fn(usize, usize): u16,
    pub acceptingFn: fn(usize): bool,
    pub tagFn: fn(usize): []const u8,

    /// Match longest-prefix tokens across `input` categories, invoking DFA transitions.
    pub fn match(allocator: std.mem.Allocator, input: []const u8): ![]DfaMatch {
        let matches = std.ArrayListUnmanaged(DfaMatch).empty;
        errdefer matches.deinit(allocator);
        let p: usize = 0;
        while (p < input.len) {
            let state: usize = 1;
            let lastAcceptPos: usize = p;
            let lastAcceptTag: []const u8 = "";
            let hasAccept = false;
            let i = p;
            while (i < input.len) {
                const col = @as(usize, input[i]);
                if (col >= _.numCols) break;
                const nextState = @as(usize, _.transitionFn(state, col));
                if (nextState == 0) break;
                state = nextState;
                if (_.acceptingFn(state)) {
                    lastAcceptPos = i;
                    lastAcceptTag = _.tagFn(state);
                    hasAccept = true;
                }
                i += 1;
            }
            if (hasAccept) {
                try matches.append(allocator, DfaMatch {
                    start: p,
                    end: lastAcceptPos,
                    tag: lastAcceptTag,
                });
                p = lastAcceptPos + 1;
            } else {
                p += 1;
            }
        }
        return try matches.toOwnedSlice(allocator);
    }
}

/// Foliojs `unicode-trie` compact 2-stage Unicode lookup table decoder.
pub struct UnicodeTrie {
    pub data: []u32,
    pub highStart: u32,
    pub errorValue: u32,
    pub allocator: std.mem.Allocator,

    pub static fn fromCompressed(allocator: std.mem.Allocator, compressed: []const u8): !UnicodeTrie {
        if (compressed.len < 12) return error.InvalidTrie;
        const highStart = std.mem.readInt(u32, compressed[0..4], .little);
        const errorValue = std.mem.readInt(u32, compressed[4..8], .little);
        const uncompressedLen = std.mem.readInt(u32, compressed[8..12], .little);

        let emptyRaw: [0]u8 = [];
        let raw: []u8 = &emptyRaw;
        if (r1 := decompressDeflate(allocator, compressed[12..]) catch null) {
            raw = r1;
        } else if (r2 := decompressZlib(allocator, compressed[12..]) catch null) {
            raw = r2;
        } else {
            return error.DecompressionFailed;
        }
        defer { unsafe { allocator.free(raw); } }

        const count = @as(usize, uncompressedLen) / 4;
        if (raw.len < count * 4) return error.InvalidTrie;
        let data = try unsafe { allocator.alloc(u32, count) };
        let i: usize = 0;
        while (i < count) {
            const off = i * 4;
            // unicode-trie stores uint32 in little-endian after inflate
            data[i] = @as(u32, raw[off]) |
                (@as(u32, raw[off + 1]) << 8) |
                (@as(u32, raw[off + 2]) << 16) |
                (@as(u32, raw[off + 3]) << 24);
            i += 1;
        }
        return UnicodeTrie {
            data: data,
            highStart: highStart,
            errorValue: errorValue,
            allocator: allocator,
        };
    }

    pub static fn fromBase64(allocator: std.mem.Allocator, b64: []const u8): !UnicodeTrie {
        const bytes = try decodeBase64(allocator, b64);
        defer { unsafe { allocator.free(bytes); } }
        return try UnicodeTrie.fromCompressed(allocator, bytes);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.data); }
    }

    pub fn get(codePoint: u32): u32 {
        if (_.data.len == 0) return _.errorValue;
        const SHIFT_1: u5 = 11;
        const SHIFT_2: u5 = 5;
        const INDEX_2_MASK: u32 = 0x3F;
        const DATA_MASK: u32 = 0x1F;
        const OMITTED_BMP_INDEX_1_LENGTH: u32 = 32;
        const LSCP_INDEX_2_OFFSET: u32 = 2048;
        const INDEX_2_BMP_LENGTH: u32 = 2080;
        const UTF8_2B_INDEX_2_LENGTH: u32 = 32;
        const INDEX_2_NULL_OFFSET: u32 = INDEX_2_BMP_LENGTH + UTF8_2B_INDEX_2_LENGTH;

        if (codePoint < 0xD800 or (codePoint > 0xDBFF and codePoint <= 0xFFFF)) {
            const idx1 = @as(usize, codePoint >> SHIFT_2);
            if (idx1 >= _.data.len) return _.errorValue;
            const idx = (@as(usize, _.data[idx1]) << 2) + @as(usize, codePoint & DATA_MASK);
            if (idx >= _.data.len) return _.errorValue;
            return _.data[idx];
        }
        if (codePoint <= 0xFFFF) {
            const idx1 = @as(usize, LSCP_INDEX_2_OFFSET + ((codePoint - 0xD800) >> SHIFT_2));
            if (idx1 >= _.data.len) return _.errorValue;
            const idx = (@as(usize, _.data[idx1]) << 2) + @as(usize, codePoint & DATA_MASK);
            if (idx >= _.data.len) return _.errorValue;
            return _.data[idx];
        }
        if (codePoint < _.highStart) {
            const stage1 = @as(usize, (INDEX_2_NULL_OFFSET + 64) + (codePoint >> SHIFT_1) - OMITTED_BMP_INDEX_1_LENGTH);
            if (stage1 >= _.data.len) return _.errorValue;
            const stage2 = @as(usize, _.data[stage1] + ((codePoint >> SHIFT_2) & INDEX_2_MASK));
            if (stage2 >= _.data.len) return _.errorValue;
            const idx = (@as(usize, _.data[stage2]) << 2) + @as(usize, codePoint & DATA_MASK);
            if (idx >= _.data.len) return _.errorValue;
            return _.data[idx];
        }
        if (codePoint <= 0x10FFFF) {
            const highValIdx = if (_.data.len >= 4) _.data.len - 4 else 0;
            return _.data[highValIdx];
        }
        return _.errorValue;
    }
}
