// Streaming SHA-384 hasher reusing cap:crypto (parity with npm sha.js/sha384.js)
const std = @import("std");
fn writeHex(raw: []const u8, out: []u8): usize { const h = bytesToHex(raw); @memcpy(out[0..h.len], h); return h.len; }

import { sha384Raw as capSha384Raw, hmacSha384Raw as capHmacSha384Raw, bytesToHex } from "cap:crypto";
import { Encoding, decodeInput, formatDigest, formatDigestHexInto, verifyDigestHex } from "./hash.cp";

pub struct Sha384 {
    inner: std.crypto.hash.sha2.Sha384,
    total_len: u64 = 0,

    pub const DIGEST_LENGTH: usize = 48;
    pub const BLOCK_SIZE: usize = 128;

    pub static fn init(): Sha384 {
        return Sha384 {
            inner: std.crypto.hash.sha2.Sha384.init(.{}),
            total_len: 0,
        };
    }

    pub fn reset(*_) {
        _.inner = std.crypto.hash.sha2.Sha384.init(.{});
        _.total_len = 0;
    }

    pub fn clone(): Sha384 {
        return _.*;
    }

    pub fn bytesProcessed(): u64 {
        return _.total_len;
    }

    pub fn update(*_, data: []const u8): *Sha384 {
        _.inner.update(data);
        _.total_len += data.len;
        return _;
    }

    pub fn updateEncoded(*_, alloc: std.mem.Allocator, data: []const u8, enc: Encoding): (*Sha384)! {
        const decoded = try decodeInput(alloc, data, enc);
        defer { unsafe { alloc.free(decoded); } }
        return _.update(decoded);
    }

    pub fn finalRaw(*_): [48]u8 {
        let out: [48]u8 = undefined;
        _.inner.final(&out);
        return out;
    }

    pub fn digest(*_, alloc: std.mem.Allocator, enc: Encoding): ([]u8)! {
        const raw = _.finalRaw();
        return formatDigest(alloc, raw[0..], enc);
    }

    pub fn digestHexInto(*_, out: *[96]u8): []u8 {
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

pub fn sha384Raw(data: []const u8): [48]u8 {
    let out: [48]u8 = undefined;
    capSha384Raw(&out, data);
    return out;
}

pub fn sha384Hex(alloc: std.mem.Allocator, data: []const u8): ([]u8)! {
    const raw = sha384Raw(data);
    const out = try unsafe { alloc.alloc(u8, 96) };
    * = writeHex(raw[0..], out);
    return out;
}

pub fn hmacSha384Raw(key: []const u8, data: []const u8): [48]u8 {
    let out: [48]u8 = undefined;
    capHmacSha384Raw(&out, key, data);
    return out;
}

pub fn hmacSha384Hex(alloc: std.mem.Allocator, key: []const u8, data: []const u8): ([]u8)! {
    const raw = hmacSha384Raw(key, data);
    const out = try unsafe { alloc.alloc(u8, 96) };
    * = writeHex(raw[0..], out);
    return out;
}
