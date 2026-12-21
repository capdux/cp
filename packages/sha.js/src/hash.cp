// Shared encoding, decoding, and block-padding utilities for sha.js
const std = @import("std");
fn writeHex(raw: []const u8, out: []u8): usize { const h = bytesToHex(raw); @memcpy(out[0..h.len], h); return h.len; }

import { bytesToHex, constantTimeEql } from "cap:crypto";

pub enum Encoding {
    utf8,
    ascii,
    latin1,
    binary,
    hex,
    base64,
    raw,

    pub static fn parse(s: []const u8): Encoding? {
        if (std.ascii.eqlIgnoreCase(s, "utf8") || std.ascii.eqlIgnoreCase(s, "utf-8")) return .utf8;
        if (std.ascii.eqlIgnoreCase(s, "ascii")) return .ascii;
        if (std.ascii.eqlIgnoreCase(s, "latin1")) return .latin1;
        if (std.ascii.eqlIgnoreCase(s, "binary")) return .binary;
        if (std.ascii.eqlIgnoreCase(s, "hex")) return .hex;
        if (std.ascii.eqlIgnoreCase(s, "base64")) return .base64;
        if (std.ascii.eqlIgnoreCase(s, "raw")) return .raw;
        return null;
    }
}

pub fn decodeInput(alloc: std.mem.Allocator, data: []const u8, enc: Encoding): ([]u8)! {
    switch (enc) {
        .utf8, .ascii, .latin1, .binary, .raw => return try unsafe { alloc.dupe(u8, data) },
        .hex => {
            if (data.len % 2 != 0) return error.InvalidHexLength;
            const out = try unsafe { alloc.alloc(u8, data.len / 2) };
            errdefer { unsafe { alloc.free(out); } }
            * = try std.fmt.hexToBytes(out, data);
            return out;
        },
        .base64 => {
            const dec_len = try std.base64.standard.Decoder.calcSizeForSlice(data);
            const out = try unsafe { alloc.alloc(u8, dec_len) };
            errdefer { unsafe { alloc.free(out); } }
            try std.base64.standard.Decoder.decode(out, data);
            return out;
        },
    }
}

pub fn formatDigest(alloc: std.mem.Allocator, raw: []const u8, enc: Encoding): ([]u8)! {
    switch (enc) {
        .hex => {
            const out = try unsafe { alloc.alloc(u8, raw.len * 2) };
            * = writeHex(raw, out);
            return out;
        },
        .base64 => {
            const enc_len = std.base64.standard.Encoder.calcSize(raw.len);
            const out = try unsafe { alloc.alloc(u8, enc_len) };
            * = std.base64.standard.Encoder.encode(out, raw);
            return out;
        },
        .utf8, .ascii, .latin1, .binary, .raw => return try unsafe { alloc.dupe(u8, raw) },
    }
}

pub fn formatDigestHexInto(raw: []const u8, out: []u8): []u8 {
    const n = writeHex(raw, out);
    return out[0..n];
}

pub fn verifyDigestHex(raw: []const u8, expected_hex: []const u8): bool {
    if (expected_hex.len != raw.len * 2) return false;
    let buf: [128]u8 = undefined;
    if (raw.len * 2 > buf.len) return false;
    const n = writeHex(raw, buf[0 .. raw.len * 2]);
    let lower: [128]u8 = undefined;
    for (i of 0..n) {
        lower[i] = std.ascii.toLower(expected_hex[i]);
    }
    return constantTimeEql(buf[0..n], lower[0..n]);
}

pub fn writeBeU32(dst: []u8, offset: usize, val: u32) {
    dst[offset] = @truncate(val >> 24);
    dst[offset + 1] = @truncate(val >> 16);
    dst[offset + 2] = @truncate(val >> 8);
    dst[offset + 3] = @truncate(val);
}

pub fn readBeU32(src: []const u8, offset: usize): u32 {
    return (@as(u32, src[offset]) << 24) |
        (@as(u32, src[offset + 1]) << 16) |
        (@as(u32, src[offset + 2]) << 8) |
        @as(u32, src[offset + 3]);
}

pub fn writeBeU64(dst: []u8, offset: usize, val: u64) {
    writeBeU32(dst, offset, @truncate(val >> 32));
    writeBeU32(dst, offset + 4, @truncate(val));
}

pub fn padBlock64(
    block: *[64]u8,
    total_bytes: u64,
    compress_ctx: *anyopaque,
    compress_fn: *const fn (*anyopaque, *const [64]u8) void,
) {
    const rem: usize = @intCast(total_bytes % 64);
    block[rem] = 0x80;
    for (i of rem + 1 .. 64) {
        block[i] = 0;
    }
    if (rem >= 56) {
        compress_fn(compress_ctx, block);
        for (i of 0..64) {
            block[i] = 0;
        }
    }
    const bits: u64 = total_bytes * 8;
    writeBeU64(block[0..], 56, bits);
    compress_fn(compress_ctx, block);
}
