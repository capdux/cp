// Streaming SHA-256 hasher reusing cap:crypto (parity with npm sha.js/sha256.js)
const std = @import("std");
fn writeHex(raw: []const u8, out: []u8): usize { const h = bytesToHex(raw); @memcpy(out[0..h.len], h); return h.len; }

import { sha256Raw as capSha256Raw, hmacSha256Raw as capHmacSha256Raw, bytesToHex } from "cap:crypto";
import { Encoding, decodeInput, formatDigest, formatDigestHexInto, verifyDigestHex } from "./hash.cp";

pub struct Sha256 {
    inner: std.crypto.hash.sha2.Sha256,
    total_len: u64 = 0,

    pub const DIGEST_LENGTH: usize = 32;
    pub const BLOCK_SIZE: usize = 64;

    pub static fn init(): Sha256 {
        return Sha256 {
            inner: std.crypto.hash.sha2.Sha256.init(.{}),
            total_len: 0,
        };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha256.init(.{});
        _.total_len = 0;
    }

    pub fn clone(): Sha256 {
        return _.*;
    }

    pub fn bytesProcessed(): u64 {
        return _.total_len;
    }

    pub fn update(*_, data: []const u8): *Sha256 {
        _.inner.update(data);
        _.total_len += data.len;
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, data: []const u8, enc: Encoding): (*Sha256)! {
        const decoded = try decodeInput(alloc, data, enc);
        defer { unsafe { alloc.free(decoded); } }
        return _.update(decoded);
    }

    pub fn finalRaw(*_): [32]u8 {
        let out: [32]u8 = undefined;
        _.inner.final(&out);
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: Encoding): ([]u8)! {
        const raw = _.finalRaw();
        return formatDigest(alloc, raw[0..], enc);
    }

    pub fn digestHexInto(*_, out: *[64]u8): []u8 {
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

pub fn sha256Raw(data: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    capSha256Raw(&out, data);
    return out;
}

pub fn sha256Hex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const raw = sha256Raw(data);
    const out = try unsafe { alloc.alloc(u8, 64) };
    * = writeHex(raw[0..], out);
    return out;
}

pub fn hmacSha256Raw(key: []const u8, data: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    capHmacSha256Raw(&out, key, data);
    return out;
}

pub fn hmacSha256Hex(alloc: std.mem.Allocator, key: []const u8, data: []const u8): ([]u8)! {
    const raw = hmacSha256Raw(key, data);
    const out = try unsafe { alloc.alloc(u8, 64) };
    * = writeHex(raw[0..], out);
    return out;
}
