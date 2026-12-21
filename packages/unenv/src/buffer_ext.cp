// packages/unenv/src/buffer_ext.cp
// Extended Node.js Buffer utilities: variable-width 1..6 byte integer codecs
// (readIntLE/BE, readUIntLE/BE, writeIntLE/BE, writeUIntLE/BE), IEEE-754
// float/double helpers, Base64 length/byte-array codecs, and Buffer transcode.

import { Base64 } from "cap:encoding";
import { Buffer, BufferEncoding } from "./buffer.cp";

const std = @import("std");

pub fn readUIntLE(buf: []const u8, offset: usize, byte_length: usize): !u64 {
    if (byte_length == 0 or byte_length > 6 or offset + byte_length > buf.len) {
        return error.OutOfBounds;
    }
    let val: u64 = 0;
    let mul: u64 = 1;
    let i: usize = 0;
    while (i < byte_length) {
        val += u64(buf[offset + i]) * mul;
        mul *= 256;
        i += 1;
    }
    return val;
}

pub fn readUIntBE(buf: []const u8, offset: usize, byte_length: usize): !u64 {
    if (byte_length == 0 or byte_length > 6 or offset + byte_length > buf.len) {
        return error.OutOfBounds;
    }
    let val: u64 = 0;
    let i: usize = 0;
    while (i < byte_length) {
        val = (val << 8) | u64(buf[offset + i]);
        i += 1;
    }
    return val;
}

pub fn readIntLE(buf: []const u8, offset: usize, byte_length: usize): !i64 {
    const raw = try readUIntLE(buf, offset, byte_length);
    const shift: u6 = @truncate(byte_length * 8 - 1);
    const sign_bit: u64 = @as(u64, 1) << shift;
    if ((raw & sign_bit) != 0) {
        const full: u64 = sign_bit << 1;
        return @as(i64, @intCast(raw)) - @as(i64, @intCast(full));
    }
    return @intCast(raw);
}

pub fn readIntBE(buf: []const u8, offset: usize, byte_length: usize): !i64 {
    const raw = try readUIntBE(buf, offset, byte_length);
    const shift: u6 = @truncate(byte_length * 8 - 1);
    const sign_bit: u64 = @as(u64, 1) << shift;
    if ((raw & sign_bit) != 0) {
        const full: u64 = sign_bit << 1;
        return @as(i64, @intCast(raw)) - @as(i64, @intCast(full));
    }
    return @intCast(raw);
}

pub fn writeUIntLE(buf: []u8, value: u64, offset: usize, byte_length: usize): !usize {
    if (byte_length == 0 or byte_length > 6 or offset + byte_length > buf.len) {
        return error.OutOfBounds;
    }
    let v = value;
    let i: usize = 0;
    while (i < byte_length) {
        buf[offset + i] = @truncate(v & 0xFF);
        v >>= 8;
        i += 1;
    }
    return offset + byte_length;
}

pub fn writeUIntBE(buf: []u8, value: u64, offset: usize, byte_length: usize): !usize {
    if (byte_length == 0 or byte_length > 6 or offset + byte_length > buf.len) {
        return error.OutOfBounds;
    }
    let v = value;
    let i: usize = byte_length;
    while (i > 0) {
        i -= 1;
        buf[offset + i] = @truncate(v & 0xFF);
        v >>= 8;
    }
    return offset + byte_length;
}

pub fn writeIntLE(buf: []u8, value: i64, offset: usize, byte_length: usize): !usize {
    const unsigned_val: u64 = @bitCast(value);
    return try writeUIntLE(buf, unsigned_val, offset, byte_length);
}

pub fn writeIntBE(buf: []u8, value: i64, offset: usize, byte_length: usize): !usize {
    const unsigned_val: u64 = @bitCast(value);
    return try writeUIntBE(buf, unsigned_val, offset, byte_length);
}

pub fn readIeee754Float(buf: []const u8, offset: usize, is_le: bool): !f32 {
    if (offset + 4 > buf.len) return error.OutOfBounds;
    const endian: std.builtin.Endian = if (is_le) .little else .big;
    const bits = std.mem.readInt(u32, buf[offset .. offset + 4][0..4], endian);
    return @bitCast(bits);
}

pub fn writeIeee754Float(buf: []u8, value: f32, offset: usize, is_le: bool): !void {
    if (offset + 4 > buf.len) return error.OutOfBounds;
    const endian: std.builtin.Endian = if (is_le) .little else .big;
    const bits: u32 = @bitCast(value);
    std.mem.writeInt(u32, buf[offset .. offset + 4][0..4], bits, endian);
}

pub fn readIeee754Double(buf: []const u8, offset: usize, is_le: bool): !f64 {
    if (offset + 8 > buf.len) return error.OutOfBounds;
    const endian: std.builtin.Endian = if (is_le) .little else .big;
    const bits = std.mem.readInt(u64, buf[offset .. offset + 8][0..8], endian);
    return @bitCast(bits);
}

pub fn writeIeee754Double(buf: []u8, value: f64, offset: usize, is_le: bool): !void {
    if (offset + 8 > buf.len) return error.OutOfBounds;
    const endian: std.builtin.Endian = if (is_le) .little else .big;
    const bits: u64 = @bitCast(value);
    std.mem.writeInt(u64, buf[offset .. offset + 8][0..8], bits, endian);
}

pub fn base64ByteLength(b64: []const u8): usize {
    if (b64.len == 0) return 0;
    let valid_len = b64.len;
    let place_holders: usize = 0;
    while (valid_len > 0 and b64[valid_len - 1] == '=') {
        valid_len -= 1;
        place_holders += 1;
    }
    if (place_holders > 2) return 0;
    return ((valid_len + place_holders) * 3) / 4 - place_holders;
}

pub fn base64ToByteArray(alloc: std.mem.Allocator, b64: []const u8): ![]u8 {
    let tmp = try unsafe { alloc.alloc(u8, (b64.len * 3) / 4 + 4) };
    errdefer { unsafe { alloc.free(tmp); } }
    const n = try Base64.decode(tmp, b64);
    const exact = try unsafe { alloc.dupe(u8, tmp[0..n]) };
    unsafe { alloc.free(tmp); }
    return exact;
}

pub fn base64FromByteArray(alloc: std.mem.Allocator, bytes: []const u8): ![]u8 {
    const cap_len = ((bytes.len + 2) / 3) * 4;
    let out = try unsafe { alloc.alloc(u8, cap_len) };
    errdefer { unsafe { alloc.free(out); } }
    const n = Base64.encode(out, bytes);
    if (n == cap_len) return out;
    const exact = try unsafe { alloc.dupe(u8, out[0..n]) };
    unsafe { alloc.free(out); }
    return exact;
}

pub fn transcodeBuffer(alloc: std.mem.Allocator, src: *const Buffer, from_enc: BufferEncoding, to_enc: BufferEncoding): !Buffer {
    const text = try src.toString(alloc, from_enc, 0, null);
    defer { unsafe { alloc.free(text); } }
    return try Buffer.fromString(alloc, text, to_enc);
}

pub fn isUtf8Bytes(bytes: []const u8): bool {
    return std.unicode.utf8ValidateSlice(bytes);
}

pub fn isAsciiBytes(bytes: []const u8): bool {
    for (b of bytes) {
        if (b > 0x7F) return false;
    }
    return true;
}

pub fn bufferSubarray(alloc: std.mem.Allocator, src: *const Buffer, start: usize, end_opt: usize?): !Buffer {
    const s = @min(start, src.data.len);
    const e = if (eo := end_opt) @min(eo, src.data.len) else src.data.len;
    if (s >= e) return try Buffer.allocZeroed(alloc, 0);
    return try Buffer.fromBytes(alloc, src.data[s..e]);
}

pub fn bufferWriteString(target: *Buffer, str: []const u8, offset: usize, max_len_opt: usize?): usize {
    if (offset >= target.data.len) return 0;
    const avail = target.data.len - offset;
    const limit = if (ml := max_len_opt) @min(ml, avail) else avail;
    const take = @min(str.len, limit);
    @memcpy(target.data[offset .. offset + take], str[0..take]);
    return take;
}
