// Source: npm/uncrypto@0.1.3 (https://github.com/unjs/uncrypto, MIT) | Upstream LOC: 80 -> CP LOC: 93 (116.3%)
// Universal WebCrypto API (getRandomValues, randomUUID, subtle.digest / subtle.sign) reusing cap:crypto.

const std = @import("std");
import {
    randomBytes,
    randomUUID as capRandomUUID,
    sha1Raw,
    sha256Raw,
    sha512Raw,
    hmacSha256Raw,
    hmacSha384Raw,
    hmacSha512Raw,
} from "cap:crypto";
import { eqIgnoreCase } from "cap:ascii";

pub enum DigestAlgorithm {
    Sha1,
    Sha256,
    Sha512,
}

/// Parse a WebCrypto algorithm name ("SHA-1", "SHA-256", "SHA-512").
pub fn parseAlgorithm(name: []const u8): !DigestAlgorithm {
    if (eqIgnoreCase(name, "SHA-1") || eqIgnoreCase(name, "SHA1")) return DigestAlgorithm.Sha1;
    if (eqIgnoreCase(name, "SHA-256") || eqIgnoreCase(name, "SHA256")) return DigestAlgorithm.Sha256;
    if (eqIgnoreCase(name, "SHA-512") || eqIgnoreCase(name, "SHA512")) return DigestAlgorithm.Sha512;
    return error.UnsupportedAlgorithm;
}

/// Fill `out` with cryptographically secure random bytes (WebCrypto `crypto.getRandomValues`).
pub fn getRandomValues(out: []u8): []u8 {
    const generated = randomBytes(out.len);
    for (i of 0..out.len) out[i] = generated[i];
    return out;
}

/// Generate a RFC 4122 v4 UUID string (WebCrypto `crypto.randomUUID`).
pub fn randomUUID(): []const u8 {
    return capRandomUUID();
}

/// WebCrypto `subtle.digest(algorithm, data)` returning allocated digest bytes.
pub fn subtleDigest(allocator: std.mem.Allocator, algo_name: []const u8, data: []const u8): ![]u8 {
    const algo = try parseAlgorithm(algo_name);
    switch (algo) {
        .Sha1 => {
            let d: [20]u8 = undefined;
            sha1Raw(&d, data);
            return unsafe { allocator.dupe(u8, &d) };
        },
        .Sha256 => {
            let d: [32]u8 = undefined;
            sha256Raw(&d, data);
            return unsafe { allocator.dupe(u8, &d) };
        },
        .Sha512 => {
            let d: [64]u8 = undefined;
            sha512Raw(&d, data);
            return unsafe { allocator.dupe(u8, &d) };
        },
    }
}

/// WebCrypto `subtle.sign("HMAC", key, data)` using SHA-256 / SHA-384 / SHA-512.
pub fn subtleSignHmac(allocator: std.mem.Allocator, hash_name: []const u8, key: []const u8, data: []const u8): ![]u8 {
    if (eqIgnoreCase(hash_name, "SHA-256")) {
        let mac: [32]u8 = undefined;
        hmacSha256Raw(&mac, key, data);
        return unsafe { allocator.dupe(u8, &mac) };
    }
    if (eqIgnoreCase(hash_name, "SHA-384")) {
        let mac: [48]u8 = undefined;
        hmacSha384Raw(&mac, key, data);
        return unsafe { allocator.dupe(u8, &mac) };
    }
    if (eqIgnoreCase(hash_name, "SHA-512")) {
        let mac: [64]u8 = undefined;
        hmacSha512Raw(&mac, key, data);
        return unsafe { allocator.dupe(u8, &mac) };
    }
    return error.UnsupportedAlgorithm;
}

/// WebCrypto `subtle.verify("HMAC", key, signature, data)` in constant time.
pub fn subtleVerifyHmac(allocator: std.mem.Allocator, hash_name: []const u8, key: []const u8, signature: []const u8, data: []const u8): !bool {
    const expected = try subtleSignHmac(allocator, hash_name, key, data);
    defer { unsafe { allocator.free(expected); } }
    if (expected.len != signature.len) return false;
    let diff: u8 = 0;
    for (i of 0..expected.len) diff |= expected[i] ^ signature[i];
    return diff == 0;
}
