// verify.cp — Constant-time double-HMAC and Ed25519 HTTP Signature verification
const std = @import("std");
import { ctEqual } from "cap:bin";
import { hmacSha256Raw, hmacSha512Raw } from "cap:crypto";
import { decodeAlloc, Base64Variant } from "cap:base64";
import { HashAlgo, validateAlgorithm } from "./utils.cp";
import { ParsedSignature } from "./parser.cp";

fn computeHmac(hash_algo: HashAlgo, secret: []const u8, data: []const u8, out: *[64]u8): []u8 {
    switch (hash_algo) {
        .sha256 => {
            let mac: [32]u8 = undefined;
            hmacSha256Raw(&mac, secret, data);
            @memcpy(out.*[0..32], &mac);
            return out.*[0..32];
        },
        .sha512 => {
            hmacSha512Raw(out, secret, data);
            return out.*[0..64];
        },
        .sha1 => {
            let mac: [20]u8 = undefined;
            std.crypto.auth.hmac.HmacSha1.create(&mac, data, secret);
            @memcpy(out.*[0..20], &mac);
            return out.*[0..20];
        },
    }
}

/// Verify HMAC signature against a shared secret using double-HMAC + constant-time comparison.
pub fn verifyHMAC(alloc: std.mem.Allocator, parsed: *const ParsedSignature, secret: []const u8): !bool {
    const spec = try validateAlgorithm(parsed.algorithm);
    if (spec.key_algo != .hmac) return false;

    let raw_mac_buf: [64]u8 = undefined;
    const raw_mac = computeHmac(spec.hash_algo, secret, parsed.signing_string, &raw_mac_buf);

    const sig_bytes = decodeAlloc(alloc, parsed.params.signature, Base64Variant.Standard) catch return false;
    defer { unsafe { alloc.free(sig_bytes); } }

    let h1_buf: [64]u8 = undefined;
    const h1 = computeHmac(spec.hash_algo, secret, raw_mac, &h1_buf);
    let h2_buf: [64]u8 = undefined;
    const h2 = computeHmac(spec.hash_algo, secret, sig_bytes, &h2_buf);

    return ctEqual(h1, h2);
}

/// Verify asymmetric Ed25519 signature (32-byte raw public key) or delegate HMAC when appropriate.
pub fn verifySignature(alloc: std.mem.Allocator, parsed: *const ParsedSignature, pubkey_bytes: []const u8): !bool {
    const spec = try validateAlgorithm(parsed.algorithm);
    if (spec.key_algo == .hmac) return false;
    if (spec.key_algo != .ed25519) return error.UnsupportedAlgorithm;
    if (pubkey_bytes.len != 32) return false;

    const sig_bytes = decodeAlloc(alloc, parsed.params.signature, Base64Variant.Standard) catch return false;
    defer { unsafe { alloc.free(sig_bytes); } }
    if (sig_bytes.len != 64) return false;

    const pk = std.crypto.sign.Ed25519.PublicKey.fromBytes(pubkey_bytes[0..32].*) catch return false;
    const sig = std.crypto.sign.Ed25519.Signature.fromBytes(sig_bytes[0..64].*);
    sig.verify(parsed.signing_string, pk) catch return false;
    return true;
}
