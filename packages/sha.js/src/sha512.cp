// Streaming SHA-512 hasher reusing cap:crypto (parity with npm sha.js/sha512.js)
const std = @import("std");
fn writeHex(raw: []const u8, out: []u8): usize { const h = bytesToHex(raw); @memcpy(out[0..h.len], h); return h.len; }

import { sha512Raw as capSha512Raw, hmacSha512Raw as capHmacSha512Raw, bytesToHex } from "cap:crypto";
import { Encoding, decodeInput, formatDigest, formatDigestHexInto, verifyDigestHex } from "./hash.cp";

pub struct Sha512 {
    inner: std.crypto.hash.sha2.Sha512,
    total_len: u64 = 0,

    pub const DIGEST_LENGTH: usize = 64;
    pub const BLOCK_SIZE: usize = 128;

    pub static fn init(): Sha512 {
        return Sha512 {
            inner: std.crypto.hash.sha2.Sha512.init(.{}),
            total_len: 0,
        };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha512.init(.{});
        _.total_len = 0;
    }

    pub fn clone(): Sha512 {
        return _.*;
    }

    pub fn bytesProcessed(): u64 {
        return _.total_len;
    }

    pub fn update(*_, data: []const u8): *Sha512 {
        _.inner.update(data);
        _.total_len += data.len;
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, data: []const u8, enc: Encoding): (*Sha512)! {
        const decoded = try decodeInput(alloc, data, enc);
        defer { unsafe { alloc.free(decoded); } }
        return _.update(decoded);
    }

    pub fn finalRaw(*_): [64]u8 {
        let out: [64]u8 = undefined;
        _.inner.final(&out);
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: Encoding): ([]u8)! {
        const raw = _.finalRaw();
        return formatDigest(alloc, raw[0..], enc);
    }

    pub fn digestHexInto(*_, out: *[128]u8): []u8 {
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

pub fn sha512Raw(data: []const u8): [64]u8 {
    let out: [64]u8 = undefined;
    capSha512Raw(&out, data);
    return out;
}

pub fn sha512Hex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const raw = sha512Raw(data);
    const out = try unsafe { alloc.alloc(u8, 128) };
    * = writeHex(raw[0..], out);
    return out;
}

pub fn hmacSha512Raw(key: []const u8, data: []const u8): [64]u8 {
    let out: [64]u8 = undefined;
    capHmacSha512Raw(&out, key, data);
    return out;
}

pub fn hmacSha512Hex(alloc: std.mem.Allocator, key: []const u8, data: []const u8): ([]u8)! {
    const raw = hmacSha512Raw(key, data);
    const out = try unsafe { alloc.alloc(u8, 128) };
    * = writeHex(raw[0..], out);
    return out;
}
