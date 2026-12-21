// Streaming SHA-224 hasher (parity with npm sha.js/sha224.js)
const std = @import("std");
fn writeHex(raw: []const u8, out: []u8): usize { const h = bytesToHex(raw); @memcpy(out[0..h.len], h); return h.len; }

import { bytesToHex } from "cap:crypto";
import { Encoding, decodeInput, formatDigest, formatDigestHexInto, verifyDigestHex } from "./hash.cp";

pub struct Sha224 {
    inner: std.crypto.hash.sha2.Sha224,
    total_len: u64 = 0,

    pub const DIGEST_LENGTH: usize = 28;
    pub const BLOCK_SIZE: usize = 64;

    pub static fn init(): Sha224 {
        return Sha224 {
            inner: std.crypto.hash.sha2.Sha224.init(.{}),
            total_len: 0,
        };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha224.init(.{});
        _.total_len = 0;
    }

    pub fn clone(): Sha224 {
        return _.*;
    }

    pub fn bytesProcessed(): u64 {
        return _.total_len;
    }

    pub fn update(*_, data: []const u8): *Sha224 {
        _.inner.update(data);
        _.total_len += data.len;
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, data: []const u8, enc: Encoding): (*Sha224)! {
        const decoded = try decodeInput(alloc, data, enc);
        defer { unsafe { alloc.free(decoded); } }
        return _.update(decoded);
    }

    pub fn finalRaw(*_): [28]u8 {
        let out: [28]u8 = undefined;
        _.inner.final(&out);
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: Encoding): ([]u8)! {
        const raw = _.finalRaw();
        return formatDigest(alloc, raw[0..], enc);
    }

    pub fn digestHexInto(*_, out: *[56]u8): []u8 {
        const raw = _.finalRaw();
        return formatDigestHexInto(raw[0..], out[0..]);
    }

    pub fn digestBase64(*_, alloc: std.mem.Allocator): ([]u8)! {
        return _.digest(alloc, .base64);
    }

    pub fn verifyHex(*_, expected_hex: []const u8): bool {
        const raw = _.finalRaw();
        return verifyDigestHex(raw[0..], expected_hex);
    }
}

pub fn sha224Raw(data: []const u8): [28]u8 {
    let out: [28]u8 = undefined;
    std.crypto.hash.sha2.Sha224.hash(data, &out, .{});
    return out;
}

pub fn sha224Hex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const raw = sha224Raw(data);
    const out = try unsafe { alloc.alloc(u8, 56) };
    * = writeHex(raw[0..], out);
    return out;
}

pub fn hmacSha224Raw(key: []const u8, data: []const u8): [28]u8 {
    let ipad: [64]u8 = std.mem.zeroes([64]u8);
    let opad: [64]u8 = std.mem.zeroes([64]u8);
    let key_buf: [28]u8 = undefined;
    const eff_key: []const u8 = if (key.len > 64) blk: {
        key_buf = sha224Raw(key);
        break :blk key_buf[0..];
    } else key;
    for (i of 0..64) {
        const kb: u8 = if (i < eff_key.len) eff_key[i] else 0;
        ipad[i] = kb ^ 0x36;
        opad[i] = kb ^ 0x5c;
    }
    let inner = Sha224.init();
    * = inner.update(ipad[0..]);
    * = inner.update(data);
    const inner_dig = inner.finalRaw();
    let outer = Sha224.init();
    * = outer.update(opad[0..]);
    * = outer.update(inner_dig[0..]);
    return outer.finalRaw();
}
