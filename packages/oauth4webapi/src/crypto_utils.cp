const std = @import("std");
import { ctEqual } from "cap:bin";
import { strEq } from "cap:ascii";
import { OAuthError } from "./errors.cp";

pub enum JwsAlg {
    HS256,
    HS384,
    HS512,
    RS256,
    RS384,
    RS512,
    PS256,
    PS384,
    PS512,
    ES256,
    ES384,
    ES512,
    EdDSA,
    Ed25519,
}

pub fn parseJwsAlg(alg: []const u8): JwsAlg? {
    if (strEq(alg, "HS256")) return .HS256;
    if (strEq(alg, "HS384")) return .HS384;
    if (strEq(alg, "HS512")) return .HS512;
    if (strEq(alg, "RS256")) return .RS256;
    if (strEq(alg, "RS384")) return .RS384;
    if (strEq(alg, "RS512")) return .RS512;
    if (strEq(alg, "PS256")) return .PS256;
    if (strEq(alg, "PS384")) return .PS384;
    if (strEq(alg, "PS512")) return .PS512;
    if (strEq(alg, "ES256")) return .ES256;
    if (strEq(alg, "ES384")) return .ES384;
    if (strEq(alg, "ES512")) return .ES512;
    if (strEq(alg, "EdDSA")) return .EdDSA;
    if (strEq(alg, "Ed25519")) return .Ed25519;
    return null;
}

pub fn jwsAlgName(alg: JwsAlg): []const u8 {
    return switch (alg) {
        .HS256 => "HS256",
        .HS384 => "HS384",
        .HS512 => "HS512",
        .RS256 => "RS256",
        .RS384 => "RS384",
        .RS512 => "RS512",
        .PS256 => "PS256",
        .PS384 => "PS384",
        .PS512 => "PS512",
        .ES256 => "ES256",
        .ES384 => "ES384",
        .ES512 => "ES512",
        .EdDSA => "EdDSA",
        .Ed25519 => "Ed25519",
    };
}

pub fn isSupportedJwsAlg(alg: []const u8): bool {
    return parseJwsAlg(alg) != null;
}

pub fn jwsAlgHashBits(alg: JwsAlg): u16 {
    return switch (alg) {
        .HS256, .RS256, .PS256, .ES256 => 256,
        .HS384, .RS384, .PS384, .ES384 => 384,
        .HS512, .RS512, .PS512, .ES512, .EdDSA, .Ed25519 => 512,
    };
}

pub fn b64uEncode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const enc = std.base64.url_safe_no_pad.Encoder;
    const len = enc.calcSize(input.len);
    const buf = try unsafe { allocator.alloc(u8, len) };
    * = enc.encode(buf, input);
    return buf;
}

pub fn b64uDecode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const decoder = std.base64.url_safe_no_pad.Decoder;
    const len = decoder.calcSizeForSlice(input) catch return error.ParseError;
    const buf = try unsafe { allocator.alloc(u8, len) };
    errdefer { unsafe { allocator.free(buf); } }
    decoder.decode(buf, input) catch return error.ParseError;
    return buf;
}

let g_prng_state: u64 = 0x9E3779B97F4A7C15;

pub fn fillRandomBytes(out: []u8) {
    let i: usize = 0;
    while (i < out.len) {
        // SplitMix64 mixing step
        g_prng_state = g_prng_state +% 0x9E3779B97F4A7C15;
        let z = g_prng_state;
        z = (z ^ (z >> 30)) *% 0xBF58476D1CE4E5B9;
        z = (z ^ (z >> 27)) *% 0x94D049BB133111EB;
        z = z ^ (z >> 31);
        let b: usize = 0;
        while (b < 8 && i < out.len) {
            const shift: u6 = @intCast(b * 8);
            out[i] = @truncate(z >> shift);
            i += 1;
            b += 1;
        }
    }
}

pub fn generateRandomToken(allocator: std.mem.Allocator, num_bytes: usize): ![]u8 {
    const raw = try unsafe { allocator.alloc(u8, num_bytes) };
    defer { unsafe { allocator.free(raw); } }
    fillRandomBytes(raw);
    return try b64uEncode(allocator, raw);
}

pub fn generateRandomCodeVerifier(allocator: std.mem.Allocator): ![]u8 {
    return try generateRandomToken(allocator, 32);
}

pub fn generateRandomState(allocator: std.mem.Allocator): ![]u8 {
    return try generateRandomToken(allocator, 32);
}

pub fn generateRandomNonce(allocator: std.mem.Allocator): ![]u8 {
    return try generateRandomToken(allocator, 32);
}

pub fn sha256Digest(data: []const u8): [32]u8 {
    let out: [32]u8 = undefined;
    std.crypto.hash.sha2.Sha256.hash(data, &out, .{});
    return out;
}

pub fn sha384Digest(data: []const u8): [48]u8 {
    let out: [48]u8 = undefined;
    std.crypto.hash.sha2.Sha384.hash(data, &out, .{});
    return out;
}

pub fn sha512Digest(data: []const u8): [64]u8 {
    let out: [64]u8 = undefined;
    std.crypto.hash.sha2.Sha512.hash(data, &out, .{});
    return out;
}

// RFC 7636 PKCE S256 code_challenge = BASE64URL(SHA256(ASCII(code_verifier)))
pub fn calculatePKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: []const u8): ![]u8 {
    const digest = sha256Digest(code_verifier);
    return try b64uEncode(allocator, &digest);
}

pub fn verifyPKCECodeChallenge(allocator: std.mem.Allocator, code_verifier: []const u8, expected_challenge: []const u8): !bool {
    const calc = try calculatePKCECodeChallenge(allocator, code_verifier);
    defer { unsafe { allocator.free(calc); } }
    return ctEqual(calc, expected_challenge);
}

pub struct Jwk {
    pub kty: []const u8,
    pub kid: ([]const u8)? = null,
    pub alg: ([]const u8)? = null,
    pub use: ([]const u8)? = null,
    pub crv: ([]const u8)? = null,
    pub x: ([]const u8)? = null,
    pub y: ([]const u8)? = null,
    pub n: ([]const u8)? = null,
    pub e: ([]const u8)? = null,
    pub k: ([]const u8)? = null,
}

// RFC 7638 JWK Thumbprint (SHA-256 of lexicographically ordered required members)
pub fn calculateJwkThumbprint(allocator: std.mem.Allocator, jwk: Jwk): ![]u8 {
    let canonical: []u8 = undefined;
    if (strEq(jwk.kty, "RSA")) {
        const e_val = jwk.e orelse return error.InvalidRequest;
        const n_val = jwk.n orelse return error.InvalidRequest;
        canonical = try std.fmt.allocPrint(allocator, "{{\"e\":\"{s}\",\"kty\":\"RSA\",\"n\":\"{s}\"}}", .{ e_val, n_val });
    } else if (strEq(jwk.kty, "EC")) {
        const crv = jwk.crv orelse return error.InvalidRequest;
        const x = jwk.x orelse return error.InvalidRequest;
        const y = jwk.y orelse return error.InvalidRequest;
        canonical = try std.fmt.allocPrint(allocator, "{{\"crv\":\"{s}\",\"kty\":\"EC\",\"x\":\"{s}\",\"y\":\"{s}\"}}", .{ crv, x, y });
    } else if (strEq(jwk.kty, "OKP")) {
        const crv = jwk.crv orelse return error.InvalidRequest;
        const x = jwk.x orelse return error.InvalidRequest;
        canonical = try std.fmt.allocPrint(allocator, "{{\"crv\":\"{s}\",\"kty\":\"OKP\",\"x\":\"{s}\"}}", .{ crv, x });
    } else if (strEq(jwk.kty, "oct")) {
        const k = jwk.k orelse return error.InvalidRequest;
        canonical = try std.fmt.allocPrint(allocator, "{{\"k\":\"{s}\",\"kty\":\"oct\"}}", .{k});
    } else {
        return error.UnsupportedOperation;
    }
    defer { unsafe { allocator.free(canonical); } }
    const digest = sha256Digest(canonical);
    return try b64uEncode(allocator, &digest);
}

pub fn hmacSign(allocator: std.mem.Allocator, alg: JwsAlg, secret: []const u8, signing_input: []const u8): ![]u8 {
    return switch (alg) {
        .HS256 => blk: {
            let mac: [32]u8 = undefined;
            std.crypto.auth.hmac.sha2.HmacSha256.create(&mac, signing_input, secret);
            break :blk try unsafe { allocator.dupe(u8, &mac) };
        },
        .HS384 => blk: {
            let mac: [48]u8 = undefined;
            std.crypto.auth.hmac.sha2.HmacSha384.create(&mac, signing_input, secret);
            break :blk try unsafe { allocator.dupe(u8, &mac) };
        },
        .HS512 => blk: {
            let mac: [64]u8 = undefined;
            std.crypto.auth.hmac.sha2.HmacSha512.create(&mac, signing_input, secret);
            break :blk try unsafe { allocator.dupe(u8, &mac) };
        },
        else => error.UnsupportedOperation,
    };
}

pub fn signJwtHmac(allocator: std.mem.Allocator, alg: JwsAlg, header_json: []const u8, payload_json: []const u8, secret: []const u8): ![]u8 {
    const h64 = try b64uEncode(allocator, header_json);
    defer { unsafe { allocator.free(h64); } }
    const p64 = try b64uEncode(allocator, payload_json);
    defer { unsafe { allocator.free(p64); } }
    const signing_input = try std.fmt.allocPrint(allocator, "{s}.{s}", .{ h64, p64 });
    defer { unsafe { allocator.free(signing_input); } }
    const sig_raw = try hmacSign(allocator, alg, secret, signing_input);
    defer { unsafe { allocator.free(sig_raw); } }
    const s64 = try b64uEncode(allocator, sig_raw);
    defer { unsafe { allocator.free(s64); } }
    return try std.fmt.allocPrint(allocator, "{s}.{s}", .{ signing_input, s64 });
}

pub fn verifyJwtHmac(allocator: std.mem.Allocator, alg: JwsAlg, signing_input: []const u8, sig_b64u: []const u8, secret: []const u8): !bool {
    const expected = try hmacSign(allocator, alg, secret, signing_input);
    defer { unsafe { allocator.free(expected); } }
    const actual = b64uDecode(allocator, sig_b64u) catch return false;
    defer { unsafe { allocator.free(actual); } }
    return ctEqual(expected, actual);
}

// OIDC Core at_hash / c_hash / s_hash: left-most half of SHA-256/384/512 base64url encoded
pub fn calculateIdTokenHash(allocator: std.mem.Allocator, value: []const u8, alg: JwsAlg): ![]u8 {
    const bits = jwsAlgHashBits(alg);
    if (bits == 256) {
        const d = sha256Digest(value);
        return try b64uEncode(allocator, d[0..16]);
    }
    if (bits == 384) {
        const d = sha384Digest(value);
        return try b64uEncode(allocator, d[0..24]);
    }
    const d = sha512Digest(value);
    return try b64uEncode(allocator, d[0..32]);
}

pub fn idTokenHashMatches(allocator: std.mem.Allocator, value: []const u8, actual_hash: []const u8, alg: JwsAlg): !bool {
    const expected = try calculateIdTokenHash(allocator, value, alg);
    defer { unsafe { allocator.free(expected); } }
    return ctEqual(expected, actual_hash);
}
