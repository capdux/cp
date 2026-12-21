// Bitwise, endianness, encoding, and 32/64-bit modular arithmetic utilities for hash.js.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isAlnum, hexVal, strEq } from "cap:ascii";
import { Hex } from "cap:encoding";
import { readU32BE, readU32LE, writeU32BE, writeU32LE } from "cap:bin";

pub const Endian = enum {
    big,
    little,
};

pub const HashUtilsError = error{
    InvalidLength,
    OutOfMemory,
};

/// Convert an input byte/UTF-8 or hex string into an owned byte slice.
pub fn toArray(alloc: std.mem.Allocator, msg: []const u8, enc: ([]const u8)?): ![]u8 {
    if (msg.len == 0) {
        return unsafe { alloc.alloc(u8, 0) };
    }
    if (enc != null && strEq(enc.?, "hex")) {
        let clean = OwnedBytes.init(alloc);
        for (ch of msg) {
            if (isAlnum(ch)) {
                try clean.appendByte(ch);
            }
        }
        if ((clean.items.len & 1) != 0) {
            try clean.insert(0, '0');
        }
        const out_len = clean.items.len / 2;
        let out = try unsafe { alloc.alloc(u8, out_len) };
        let i: usize = 0;
        while (i < out_len) : (i += 1) {
            const hi = hexVal(clean.items[i * 2]) ?? 0;
            const lo = hexVal(clean.items[i * 2 + 1]) ?? 0;
            out[i] = (hi << 4) | lo;
        }
        return out;
    }
    return unsafe { alloc.dupe(u8, msg) };
}

/// Encode bytes to lowercase hexadecimal string.
pub fn toHex(alloc: std.mem.Allocator, msg: []const u8): ![]u8 {
    return Hex.encodeAlloc(alloc, msg);
}

/// Swap byte order of a 32-bit unsigned word (host <-> network endian).
pub fn htonl(w: u32): u32 {
    return ((w >> 24) & 0xff)
        | ((w >> 8) & 0xff00)
        | ((w << 8) & 0xff0000)
        | ((w & 0xff) << 24);
}

/// Left-pad a 1-char hex nibble string to 2 characters.
pub fn zero2(alloc: std.mem.Allocator, word: []const u8): ![]u8 {
    if (word.len == 1) {
        let out = try unsafe { alloc.alloc(u8, 2) };
        out[0] = '0';
        out[1] = word[0];
        return out;
    }
    return unsafe { alloc.dupe(u8, word) };
}

/// Left-pad a hex string to 8 characters.
pub fn zero8(alloc: std.mem.Allocator, word: []const u8): ![]u8 {
    if (word.len >= 8) {
        return unsafe { alloc.dupe(u8, word) };
    }
    let out = try unsafe { alloc.alloc(u8, 8) };
    const pad = 8 - word.len;
    for (i of 0..pad) {
        out[i] = '0';
    }
    @memcpy(out[pad..8], word);
    return out;
}

/// Encode a slice of u32 words as lowercase hex according to endianness.
pub fn toHex32(alloc: std.mem.Allocator, words: []const u32, endian: Endian): ![]u8 {
    let bytes = try split32(alloc, words, endian);
    defer { unsafe { alloc.free(bytes); } }
    return Hex.encodeAlloc(alloc, bytes);
}

/// Pack a byte range (length divisible by 4) into u32 words.
pub fn join32(alloc: std.mem.Allocator, msg: []const u8, start: usize, end: usize, endian: Endian): ![]u32 {
    if (end < start || end > msg.len) {
        return HashUtilsError.InvalidLength;
    }
    const span = end - start;
    if ((span % 4) != 0) {
        return HashUtilsError.InvalidLength;
    }
    const count = span / 4;
    let out = try unsafe { alloc.alloc(u32, count) };
    for (i of 0..count) {
        const off = start + i * 4;
        out[i] = if (endian == Endian.big) {
            readU32BE(msg, off) ?? 0
        } else {
            readU32LE(msg, off) ?? 0
        };
    }
    return out;
}

/// Unpack a slice of u32 words into bytes according to endianness.
pub fn split32(alloc: std.mem.Allocator, words: []const u32, endian: Endian): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, words.len * 4) };
    for (i of 0..words.len) {
        const off = i * 4;
        if (endian == Endian.big) {
            writeU32BE(out, off, words[i]);
        } else {
            writeU32LE(out, off, words[i]);
        }
    }
    return out;
}

/// Encode raw digest bytes either as hex (if `enc == "hex"`) or raw byte copy.
pub fn encodeDigest(alloc: std.mem.Allocator, digest: []const u8, enc: ([]const u8)?): ![]u8 {
    if (enc != null && strEq(enc.?, "hex")) {
        return toHex(alloc, digest);
    }
    return unsafe { alloc.dupe(u8, digest) };
}

pub fn rotr32(w: u32, b: u5): u32 {
    if (b == 0) return w;
    const lsh: u5 = @intCast(32 - @as(u32, b));
    return (w >> b) | (w << lsh);
}

pub fn rotl32(w: u32, b: u5): u32 {
    if (b == 0) return w;
    const rsh: u5 = @intCast(32 - @as(u32, b));
    return (w << b) | (w >> rsh);
}

pub fn sum32(a: u32, b: u32): u32 {
    return a +% b;
}

pub fn sum32_3(a: u32, b: u32, c: u32): u32 {
    return a +% b +% c;
}

pub fn sum32_4(a: u32, b: u32, c: u32, d: u32): u32 {
    return a +% b +% c +% d;
}

pub fn sum32_5(a: u32, b: u32, c: u32, d: u32, e: u32): u32 {
    return a +% b +% c +% d +% e;
}

pub fn sum64(buf: []u32, pos: usize, ah: u32, al: u32) {
    const bh = buf[pos];
    const bl = buf[pos + 1];
    const lo = al +% bl;
    const carry: u32 = if (lo < al) { 1 } else { 0 };
    buf[pos] = ah +% bh +% carry;
    buf[pos + 1] = lo;
}

pub fn sum64_hi(ah: u32, al: u32, bh: u32, bl: u32): u32 {
    const lo = al +% bl;
    const carry: u32 = if (lo < al) { 1 } else { 0 };
    return ah +% bh +% carry;
}

pub fn sum64_lo(ah: u32, al: u32, bh: u32, bl: u32): u32 {
    * = ah;
    * = bh;
    return al +% bl;
}

pub fn sum64_4_hi(ah: u32, al: u32, bh: u32, bl: u32, ch: u32, cl: u32, dh: u32, dl: u32): u32 {
    let carry: u32 = 0;
    let lo = al +% bl;
    if (lo < al) carry += 1;
    lo = lo +% cl;
    if (lo < cl) carry += 1;
    lo = lo +% dl;
    if (lo < dl) carry += 1;
    return ah +% bh +% ch +% dh +% carry;
}

pub fn sum64_4_lo(ah: u32, al: u32, bh: u32, bl: u32, ch: u32, cl: u32, dh: u32, dl: u32): u32 {
    * = ah;
    * = bh;
    * = ch;
    * = dh;
    return al +% bl +% cl +% dl;
}

pub fn sum64_5_hi(
    ah: u32,
    al: u32,
    bh: u32,
    bl: u32,
    ch: u32,
    cl: u32,
    dh: u32,
    dl: u32,
    eh: u32,
    el: u32,
): u32 {
    let carry: u32 = 0;
    let lo = al +% bl;
    if (lo < al) carry += 1;
    lo = lo +% cl;
    if (lo < cl) carry += 1;
    lo = lo +% dl;
    if (lo < dl) carry += 1;
    lo = lo +% el;
    if (lo < el) carry += 1;
    return ah +% bh +% ch +% dh +% eh +% carry;
}

pub fn sum64_5_lo(
    ah: u32,
    al: u32,
    bh: u32,
    bl: u32,
    ch: u32,
    cl: u32,
    dh: u32,
    dl: u32,
    eh: u32,
    el: u32,
): u32 {
    * = ah;
    * = bh;
    * = ch;
    * = dh;
    * = eh;
    return al +% bl +% cl +% dl +% el;
}

pub fn rotr64_hi(ah: u32, al: u32, num: u5): u32 {
    if (num == 0) return ah;
    const lsh: u5 = @intCast(32 - @as(u32, num));
    return (al << lsh) | (ah >> num);
}

pub fn rotr64_lo(ah: u32, al: u32, num: u5): u32 {
    if (num == 0) return al;
    const lsh: u5 = @intCast(32 - @as(u32, num));
    return (ah << lsh) | (al >> num);
}

pub fn shr64_hi(ah: u32, al: u32, num: u5): u32 {
    * = al;
    return ah >> num;
}

pub fn shr64_lo(ah: u32, al: u32, num: u5): u32 {
    if (num == 0) return al;
    const lsh: u5 = @intCast(32 - @as(u32, num));
    return (ah << lsh) | (al >> num);
}
