// packages/unenv/src/buffer.cp
// Node.js Buffer polyfill (runtime/node/buffer): alloc, from (utf8/hex/base64/
// base64url/latin1/ascii/utf16le), concat, compare, equals, indexOf/lastIndexOf,
// fill, copy, swap16/32/64, integer & IEEE-754 float/double LE/BE read/write,
// and Web File/Blob shim.

import { Base64, Hex } from "cap:encoding";

const std = @import("std");

pub const BufferEncoding = enum(u8) {
    utf8 = 0,
    ascii = 1,
    latin1 = 2,
    hex = 3,
    base64 = 4,
    base64url = 5,
    utf16le = 6,

    pub fn fromName(name: []const u8): BufferEncoding? {
        if (std.ascii.eqlIgnoreCase(name, "utf8") or std.ascii.eqlIgnoreCase(name, "utf-8")) return .utf8;
        if (std.ascii.eqlIgnoreCase(name, "ascii")) return .ascii;
        if (std.ascii.eqlIgnoreCase(name, "latin1") or std.ascii.eqlIgnoreCase(name, "binary")) return .latin1;
        if (std.ascii.eqlIgnoreCase(name, "hex")) return .hex;
        if (std.ascii.eqlIgnoreCase(name, "base64")) return .base64;
        if (std.ascii.eqlIgnoreCase(name, "base64url")) return .base64url;
        if (std.ascii.eqlIgnoreCase(name, "utf16le") or std.ascii.eqlIgnoreCase(name, "ucs2") or std.ascii.eqlIgnoreCase(name, "ucs-2")) return .utf16le;
        return null;
    }
};

pub const K_MAX_LENGTH: usize = 0x7FFFFFFF;
pub const POOL_SIZE: usize = 8192;

pub struct Buffer {
    alloc: std.mem.Allocator,
    data: []u8,

    pub static fn allocZeroed(allocator: std.mem.Allocator, size: usize): !Buffer {
        let buf = try unsafe { allocator.alloc(u8, size) };
        @memset(buf, 0);
        return .{ alloc: allocator, data: buf };
    }

    pub static fn allocFill(allocator: std.mem.Allocator, size: usize, fill_byte: u8): !Buffer {
        let buf = try unsafe { allocator.alloc(u8, size) };
        @memset(buf, fill_byte);
        return .{ alloc: allocator, data: buf };
    }

    pub static fn allocUnsafe(allocator: std.mem.Allocator, size: usize): !Buffer {
        const buf = try unsafe { allocator.alloc(u8, size) };
        return .{ alloc: allocator, data: buf };
    }

    pub static fn fromBytes(allocator: std.mem.Allocator, src: []const u8): !Buffer {
        return .{ alloc: allocator, data: try unsafe { allocator.dupe(u8, src) } };
    }

    pub static fn fromString(allocator: std.mem.Allocator, str: []const u8, encoding: BufferEncoding): !Buffer {
        switch (encoding) {
            .utf8, .latin1 => {
                return .{ alloc: allocator, data: try unsafe { allocator.dupe(u8, str) } };
            },
            .ascii => {
                let buf = try unsafe { allocator.alloc(u8, str.len) };
                for (i of 0..str.len) {
                    buf[i] = str[i] & 0x7F;
                }
                return .{ alloc: allocator, data: buf };
            },
            .hex => {
                const pair_len = str.len / 2;
                let buf = try unsafe { allocator.alloc(u8, pair_len) };
                errdefer { unsafe { allocator.free(buf); } }
                let out_len: usize = 0;
                let i: usize = 0;
                while (i + 1 < str.len) {
                    const hi = hexDigit(str[i]) orelse break;
                    const lo = hexDigit(str[i + 1]) orelse break;
                    buf[out_len] = (hi << 4) | lo;
                    out_len += 1;
                    i += 2;
                }
                if (out_len == pair_len) return .{ alloc: allocator, data: buf };
                const exact = try unsafe { allocator.dupe(u8, buf[0..out_len]) };
                unsafe { allocator.free(buf); }
                return .{ alloc: allocator, data: exact };
            },
            .base64 => {
                let tmp = try unsafe { allocator.alloc(u8, (str.len * 3) / 4 + 4) };
                errdefer { unsafe { allocator.free(tmp); } }
                const n = try Base64.decode(tmp, str);
                const exact = try unsafe { allocator.dupe(u8, tmp[0..n]) };
                unsafe { allocator.free(tmp); }
                return .{ alloc: allocator, data: exact };
            },
            .base64url => {
                // Normalize '-' -> '+', '_' -> '/', and pad '='
                const pad = (4 - (str.len % 4)) % 4;
                let norm = try unsafe { allocator.alloc(u8, str.len + pad) };
                defer { unsafe { allocator.free(norm); } }
                for (i of 0..str.len) {
                    norm[i] = if (str[i] == '-') '+' else if (str[i] == '_') '/' else str[i];
                }
                let j: usize = 0;
                while (j < pad) {
                    norm[str.len + j] = '=';
                    j += 1;
                }
                let tmp = try unsafe { allocator.alloc(u8, (norm.len * 3) / 4 + 4) };
                errdefer { unsafe { allocator.free(tmp); } }
                const n = try Base64.decode(tmp, norm);
                const exact = try unsafe { allocator.dupe(u8, tmp[0..n]) };
                unsafe { allocator.free(tmp); }
                return .{ alloc: allocator, data: exact };
            },
            .utf16le => {
                let buf = try unsafe { allocator.alloc(u8, str.len * 2) };
                for (i of 0..str.len) {
                    buf[i * 2] = str[i];
                    buf[i * 2 + 1] = 0;
                }
                return .{ alloc: allocator, data: buf };
            },
        }
    }

    pub static fn concat(allocator: std.mem.Allocator, list: []const *const Buffer, total_length: usize?): !Buffer {
        let total: usize = 0;
        if (tl := total_length) {
            total = tl;
        } else {
            for (b of list) total += b.data.len;
        }
        let out = try unsafe { allocator.alloc(u8, total) };
        @memset(out, 0);
        let pos: usize = 0;
        for (b of list) {
            if (pos >= total) break;
            const take = @min(b.data.len, total - pos);
            @memcpy(out[pos .. pos + take], b.data[0..take]);
            pos += take;
        }
        return .{ alloc: allocator, data: out };
    }

    pub static fn compare(a: *const Buffer, b: *const Buffer): i8 {
        const min_len = @min(a.data.len, b.data.len);
        for (i of 0..min_len) {
            if (a.data[i] < b.data[i]) return -1;
            if (a.data[i] > b.data[i]) return 1;
        }
        if (a.data.len < b.data.len) return -1;
        if (a.data.len > b.data.len) return 1;
        return 0;
    }

    pub static fn byteLength(str: []const u8, encoding: BufferEncoding): usize {
        return switch (encoding) {
            .utf8, .ascii, .latin1 => str.len,
            .hex => str.len / 2,
            .utf16le => str.len * 2,
            .base64, .base64url => blk: {
                let slen = str.len;
                while (slen > 0 and str[slen - 1] == '=') slen -= 1;
                break :blk (slen * 3) / 4;
            },
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.data); }
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn equals(other: *const Buffer): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    pub fn toString(allocator: std.mem.Allocator, encoding: BufferEncoding, start: usize, end_opt: usize?): ![]u8 {
        const s = @min(start, _.data.len);
        const e = if (eo := end_opt) @min(eo, _.data.len) else _.data.len;
        if (s >= e) return try unsafe { allocator.dupe(u8, "") };
        const slice = _.data[s..e];

        switch (encoding) {
            .utf8, .latin1 => return try unsafe { allocator.dupe(u8, slice) },
            .ascii => {
                let out = try unsafe { allocator.alloc(u8, slice.len) };
                for (i of 0..slice.len) out[i] = slice[i] & 0x7F;
                return out;
            },
            .hex => {
                const hex_chars = "0123456789abcdef";
                let out = try unsafe { allocator.alloc(u8, slice.len * 2) };
                for (i of 0..slice.len) {
                    out[i * 2] = hex_chars[slice[i] >> 4];
                    out[i * 2 + 1] = hex_chars[slice[i] & 0x0F];
                }
                return out;
            },
            .base64 => {
                const cap_len = ((slice.len + 2) / 3) * 4;
                let out = try unsafe { allocator.alloc(u8, cap_len) };
                errdefer { unsafe { allocator.free(out); } }
                const n = Base64.encode(out, slice);
                if (n == cap_len) return out;
                const exact = try unsafe { allocator.dupe(u8, out[0..n]) };
                unsafe { allocator.free(out); }
                return exact;
            },
            .base64url => {
                const cap_len = ((slice.len + 2) / 3) * 4;
                let out = try unsafe { allocator.alloc(u8, cap_len) };
                errdefer { unsafe { allocator.free(out); } }
                const n = Base64.encode(out, slice);
                let unpadded = n;
                while (unpadded > 0 and out[unpadded - 1] == '=') unpadded -= 1;
                for (i of 0..unpadded) {
                    if (out[i] == '+') {
                        out[i] = '-';
                    } else if (out[i] == '/') {
                        out[i] = '_';
                    }
                }
                const exact = try unsafe { allocator.dupe(u8, out[0..unpadded]) };
                unsafe { allocator.free(out); }
                return exact;
            },
            .utf16le => {
                const chars = slice.len / 2;
                let out = try unsafe { allocator.alloc(u8, chars) };
                for (i of 0..chars) out[i] = slice[i * 2];
                return out;
            },
        }
    }

    pub fn indexOf(needle: []const u8, byte_offset: usize): usize? {
        if (byte_offset > _.data.len) return null;
        return std.mem.indexOfPos(u8, _.data, byte_offset, needle);
    }

    pub fn lastIndexOf(needle: []const u8): usize? {
        return std.mem.lastIndexOf(u8, _.data, needle);
    }

    pub fn includes(needle: []const u8, byte_offset: usize): bool {
        return _.indexOf(needle, byte_offset) != null;
    }

    pub fn copyTo(target: *Buffer, target_start: usize, source_start: usize, source_end_opt: usize?): usize {
        if (target_start >= target.data.len or source_start >= _.data.len) return 0;
        const src_end = if (se := source_end_opt) @min(se, _.data.len) else _.data.len;
        if (src_end <= source_start) return 0;
        const n = @min(src_end - source_start, target.data.len - target_start);
        @memcpy(target.data[target_start .. target_start + n], _.data[source_start .. source_start + n]);
        return n;
    }

    pub fn fillByte(*_, value: u8, start: usize, end_opt: usize?) {
        const s = @min(start, _.data.len);
        const e = if (eo := end_opt) @min(eo, _.data.len) else _.data.len;
        if (s < e) @memset(_.data[s..e], value);
    }

    pub fn swap16(*_): !void {
        if (_.data.len % 2 != 0) return error.InvalidBufferSize;
        let i: usize = 0;
        while (i < _.data.len) {
            const tmp = _.data[i];
            _.data[i] = _.data[i + 1];
            _.data[i + 1] = tmp;
            i += 2;
        }
    }

    pub fn swap32(*_): !void {
        if (_.data.len % 4 != 0) return error.InvalidBufferSize;
        let i: usize = 0;
        while (i < _.data.len) {
            const b0 = _.data[i];
            const b1 = _.data[i + 1];
            _.data[i] = _.data[i + 3];
            _.data[i + 1] = _.data[i + 2];
            _.data[i + 2] = b1;
            _.data[i + 3] = b0;
            i += 4;
        }
    }

    pub fn swap64(*_): !void {
        if (_.data.len % 8 != 0) return error.InvalidBufferSize;
        let i: usize = 0;
        while (i < _.data.len) {
            for (k of 0..4) {
                const tmp = _.data[i + k];
                _.data[i + k] = _.data[i + 7 - k];
                _.data[i + 7 - k] = tmp;
            }
            i += 8;
        }
    }

    pub fn readUInt8(offset: usize): !u8 {
        if (offset >= _.data.len) return error.OutOfBounds;
        return _.data[offset];
    }

    pub fn readInt8(offset: usize): !i8 {
        if (offset >= _.data.len) return error.OutOfBounds;
        return @bitCast(_.data[offset]);
    }

    pub fn readUInt16LE(offset: usize): !u16 {
        if (offset + 2 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(u16, _.data[offset .. offset + 2][0..2], .little);
    }

    pub fn readUInt16BE(offset: usize): !u16 {
        if (offset + 2 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(u16, _.data[offset .. offset + 2][0..2], .big);
    }

    pub fn readInt16LE(offset: usize): !i16 {
        if (offset + 2 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(i16, _.data[offset .. offset + 2][0..2], .little);
    }

    pub fn readInt16BE(offset: usize): !i16 {
        if (offset + 2 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(i16, _.data[offset .. offset + 2][0..2], .big);
    }

    pub fn readUInt32LE(offset: usize): !u32 {
        if (offset + 4 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(u32, _.data[offset .. offset + 4][0..4], .little);
    }

    pub fn readUInt32BE(offset: usize): !u32 {
        if (offset + 4 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(u32, _.data[offset .. offset + 4][0..4], .big);
    }

    pub fn readInt32LE(offset: usize): !i32 {
        if (offset + 4 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(i32, _.data[offset .. offset + 4][0..4], .little);
    }

    pub fn readInt32BE(offset: usize): !i32 {
        if (offset + 4 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(i32, _.data[offset .. offset + 4][0..4], .big);
    }

    pub fn readBigUInt64LE(offset: usize): !u64 {
        if (offset + 8 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(u64, _.data[offset .. offset + 8][0..8], .little);
    }

    pub fn readBigUInt64BE(offset: usize): !u64 {
        if (offset + 8 > _.data.len) return error.OutOfBounds;
        return std.mem.readInt(u64, _.data[offset .. offset + 8][0..8], .big);
    }

    pub fn readFloatLE(offset: usize): !f32 {
        const bits = try _.readUInt32LE(offset);
        return @bitCast(bits);
    }

    pub fn readFloatBE(offset: usize): !f32 {
        const bits = try _.readUInt32BE(offset);
        return @bitCast(bits);
    }

    pub fn readDoubleLE(offset: usize): !f64 {
        const bits = try _.readBigUInt64LE(offset);
        return @bitCast(bits);
    }

    pub fn readDoubleBE(offset: usize): !f64 {
        const bits = try _.readBigUInt64BE(offset);
        return @bitCast(bits);
    }

    pub fn writeUInt8(*_, val: u8, offset: usize): !usize {
        if (offset >= _.data.len) return error.OutOfBounds;
        _.data[offset] = val;
        return offset + 1;
    }

    pub fn writeInt8(*_, val: i8, offset: usize): !usize {
        if (offset >= _.data.len) return error.OutOfBounds;
        _.data[offset] = @bitCast(val);
        return offset + 1;
    }

    pub fn writeUInt16LE(*_, val: u16, offset: usize): !usize {
        if (offset + 2 > _.data.len) return error.OutOfBounds;
        std.mem.writeInt(u16, _.data[offset .. offset + 2][0..2], val, .little);
        return offset + 2;
    }

    pub fn writeUInt16BE(*_, val: u16, offset: usize): !usize {
        if (offset + 2 > _.data.len) return error.OutOfBounds;
        std.mem.writeInt(u16, _.data[offset .. offset + 2][0..2], val, .big);
        return offset + 2;
    }

    pub fn writeUInt32LE(*_, val: u32, offset: usize): !usize {
        if (offset + 4 > _.data.len) return error.OutOfBounds;
        std.mem.writeInt(u32, _.data[offset .. offset + 4][0..4], val, .little);
        return offset + 4;
    }

    pub fn writeUInt32BE(*_, val: u32, offset: usize): !usize {
        if (offset + 4 > _.data.len) return error.OutOfBounds;
        std.mem.writeInt(u32, _.data[offset .. offset + 4][0..4], val, .big);
        return offset + 4;
    }

    pub fn writeBigUInt64LE(*_, val: u64, offset: usize): !usize {
        if (offset + 8 > _.data.len) return error.OutOfBounds;
        std.mem.writeInt(u64, _.data[offset .. offset + 8][0..8], val, .little);
        return offset + 8;
    }

    pub fn writeBigUInt64BE(*_, val: u64, offset: usize): !usize {
        if (offset + 8 > _.data.len) return error.OutOfBounds;
        std.mem.writeInt(u64, _.data[offset .. offset + 8][0..8], val, .big);
        return offset + 8;
    }

    pub fn writeFloatLE(*_, val: f32, offset: usize): !usize {
        const bits: u32 = @bitCast(val);
        return try _.writeUInt32LE(bits, offset);
    }

    pub fn writeFloatBE(*_, val: f32, offset: usize): !usize {
        const bits: u32 = @bitCast(val);
        return try _.writeUInt32BE(bits, offset);
    }

    pub fn writeDoubleLE(*_, val: f64, offset: usize): !usize {
        const bits: u64 = @bitCast(val);
        return try _.writeBigUInt64LE(bits, offset);
    }

    pub fn writeDoubleBE(*_, val: f64, offset: usize): !usize {
        const bits: u64 = @bitCast(val);
        return try _.writeBigUInt64BE(bits, offset);
    }
}

pub struct FileShim {
    alloc: std.mem.Allocator,
    name: []u8,
    mime_type: []u8,
    last_modified: i64,
    bytes: []u8,

    pub static fn init(alloc: std.mem.Allocator, name: []const u8, mime_type: []const u8, bytes: []const u8, last_modified: i64): !FileShim {
        return .{
            alloc: alloc,
            name: try unsafe { alloc.dupe(u8, name) },
            mime_type: try unsafe { alloc.dupe(u8, mime_type) },
            last_modified: last_modified,
            bytes: try unsafe { alloc.dupe(u8, bytes) },
        };
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.name); }
        unsafe { _.alloc.free(_.mime_type); }
        unsafe { _.alloc.free(_.bytes); }
    }

    pub fn size(): usize {
        return _.bytes.len;
    }

    pub fn text(): []const u8 {
        return _.bytes;
    }
}

fn hexDigit(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}
