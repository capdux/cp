const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { JsonParser, JsonValue } from "cap:json";
import { JwksRsaError } from "./errors.cp";

pub const SUPPORTED_ALGS: [10][]const u8 = [
    "RS256", "RS384", "RS512", "PS256", "PS384", "PS512",
    "ES256", "ES384", "ES512", "EdDSA",
];

pub fn isSupportedAlg(alg: []const u8): bool {
    for (item of SUPPORTED_ALGS) {
        if (std.mem.eql(u8, item, alg)) return true;
    }
    return false;
}

pub struct Jwk {
    pub kty: []const u8 = "",
    pub use_: []const u8 = "",
    pub kid: []const u8 = "",
    pub alg: []const u8 = "",
    pub crv: []const u8 = "",
    pub n: []const u8 = "",
    pub e: []const u8 = "",
    pub x: []const u8 = "",
    pub y: []const u8 = "",
    pub d: []const u8 = "",
    pub x5c_first: []const u8 = "",
    pub has_use: bool = false,
    pub has_private: bool = false,
}

pub struct SigningKey {
    pub kid: []const u8 = "",
    pub alg: []const u8 = "",
    pub kty: []const u8 = "",
    pub public_key_pem: []const u8 = "",

    pub fn getPublicKey(): []const u8 { return _.public_key_pem; }
    pub fn publicKey(): []const u8 { return _.public_key_pem; }
    pub fn rsaPublicKey(): []const u8 { return _.public_key_pem; }

    pub fn clone(allocator: std.mem.Allocator): !SigningKey {
        return SigningKey{
            kid: if (_.kid.len > 0) try unsafe { allocator.dupe(u8, _.kid) } else "",
            alg: if (_.alg.len > 0) try unsafe { allocator.dupe(u8, _.alg) } else "",
            kty: if (_.kty.len > 0) try unsafe { allocator.dupe(u8, _.kty) } else "",
            public_key_pem: if (_.public_key_pem.len > 0) try unsafe { allocator.dupe(u8, _.public_key_pem) } else "",
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.kid.len > 0) unsafe { allocator.free(_.kid); }
        if (_.alg.len > 0) unsafe { allocator.free(_.alg); }
        if (_.kty.len > 0) unsafe { allocator.free(_.kty); }
        if (_.public_key_pem.len > 0) unsafe { allocator.free(_.public_key_pem); }
        _.kid = "";
        _.alg = "";
        _.kty = "";
        _.public_key_pem = "";
    }
}

pub fn resolveAlg(jwk: Jwk): JwksRsaError![]const u8 {
    if (jwk.alg.len > 0) return jwk.alg;
    if (std.mem.eql(u8, jwk.kty, "RSA")) return "RS256";
    if (std.mem.eql(u8, jwk.kty, "EC")) {
        if (std.mem.eql(u8, jwk.crv, "P-256")) return "ES256";
        if (std.mem.eql(u8, jwk.crv, "P-384")) return "ES384";
        if (std.mem.eql(u8, jwk.crv, "P-521")) return "ES512";
    }
    if (std.mem.eql(u8, jwk.kty, "OKP")) {
        if (std.mem.eql(u8, jwk.crv, "Ed25519") || std.mem.eql(u8, jwk.crv, "Ed448")) return "EdDSA";
    }
    return JwksRsaError.UnsupportedJwk;
}

fn appendDerLen(out: *std.ArrayList(u8), allocator: std.mem.Allocator, len: usize): !void {
    if (len < 128) {
        try out.append(allocator, @intCast(len));
    } else if (len < 256) {
        try out.append(allocator, 0x81);
        try out.append(allocator, @intCast(len));
    } else {
        try out.append(allocator, 0x82);
        try out.append(allocator, @intCast((len >> 8) & 0xFF));
        try out.append(allocator, @intCast(len & 0xFF));
    }
}

fn appendDerInt(out: *std.ArrayList(u8), allocator: std.mem.Allocator, raw: []const u8): !void {
    let start: usize = 0;
    while (start + 1 < raw.len && raw[start] == 0) start += 1;
    const trimmed = raw[start..];
    const pad = trimmed.len > 0 && (trimmed[0] & 0x80) != 0;
    try out.append(allocator, 0x02);
    try appendDerLen(out, allocator, trimmed.len + (if (pad) @as(usize, 1) else @as(usize, 0)));
    if (pad) try out.append(allocator, 0x00);
    try out.appendSlice(allocator, trimmed);
}

fn wrapSpkiPem(allocator: std.mem.Allocator, alg_hdr: []const u8, bit_payload: []const u8): ![]u8 {
    let spki: std.ArrayList(u8) = .empty;
    defer spki.deinit(allocator);
    let bit_str: std.ArrayList(u8) = .empty;
    defer bit_str.deinit(allocator);
    try bit_str.append(allocator, 0x03);
    try appendDerLen(&bit_str, allocator, bit_payload.len + 1);
    try bit_str.append(allocator, 0x00);
    try bit_str.appendSlice(allocator, bit_payload);
    try spki.append(allocator, 0x30);
    try appendDerLen(&spki, allocator, alg_hdr.len + bit_str.items.len);
    try spki.appendSlice(allocator, alg_hdr);
    try spki.appendSlice(allocator, bit_str.items);
    const b64 = try encodeAlloc(allocator, spki.items, Base64Variant.Standard);
    defer { unsafe { allocator.free(b64); } }
    return formatPemLines(allocator, "PUBLIC KEY", b64);
}

pub fn formatPemLines(allocator: std.mem.Allocator, label: []const u8, b64: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    try out.appendSlice("-----BEGIN ");
    try out.appendSlice(label);
    try out.appendSlice("-----\n");
    let idx: usize = 0;
    while (idx < b64.len) {
        const end = @min(idx + 64, b64.len);
        try out.appendSlice(b64[idx..end]);
        try out.appendByte('\n');
        idx = end;
    }
    try out.appendSlice("-----END ");
    try out.appendSlice(label);
    try out.appendSlice("-----\n");
    return out.toOwnedSlice();
}

pub fn certToPem(allocator: std.mem.Allocator, x5c_b64: []const u8): ![]u8 {
    return formatPemLines(allocator, "CERTIFICATE", x5c_b64);
}

pub fn rsaJwkToSpkiPem(allocator: std.mem.Allocator, n_b64url: []const u8, e_b64url: []const u8): ![]u8 {
    const n_bytes = decodeAlloc(allocator, n_b64url, Base64Variant.UrlSafeNoPad) catch return JwksRsaError.UnsupportedJwk;
    defer { unsafe { allocator.free(n_bytes); } }
    const e_bytes = decodeAlloc(allocator, e_b64url, Base64Variant.UrlSafeNoPad) catch return JwksRsaError.UnsupportedJwk;
    defer { unsafe { allocator.free(e_bytes); } }
    let body: std.ArrayList(u8) = .empty;
    defer body.deinit(allocator);
    try appendDerInt(&body, allocator, n_bytes);
    try appendDerInt(&body, allocator, e_bytes);
    let pkcs1: std.ArrayList(u8) = .empty;
    defer pkcs1.deinit(allocator);
    try pkcs1.append(allocator, 0x30);
    try appendDerLen(&pkcs1, allocator, body.items.len);
    try pkcs1.appendSlice(allocator, body.items);
    const rsa_alg: [15]u8 = [ 0x30, 0x0d, 0x06, 0x09, 0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01, 0x05, 0x00 ];
    return wrapSpkiPem(allocator, &rsa_alg, pkcs1.items);
}

pub fn ecJwkToSpkiPem(allocator: std.mem.Allocator, crv: []const u8, x_b64url: []const u8, y_b64url: []const u8): ![]u8 {
    const x_b = decodeAlloc(allocator, x_b64url, Base64Variant.UrlSafeNoPad) catch return JwksRsaError.UnsupportedJwk;
    defer { unsafe { allocator.free(x_b); } }
    const y_b = decodeAlloc(allocator, y_b64url, Base64Variant.UrlSafeNoPad) catch return JwksRsaError.UnsupportedJwk;
    defer { unsafe { allocator.free(y_b); } }
    const p256: [21]u8 = [ 0x30, 0x13, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, 0x06, 0x08, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x03, 0x01, 0x07 ];
    const p384: [18]u8 = [ 0x30, 0x10, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, 0x06, 0x05, 0x2b, 0x81, 0x04, 0x00, 0x22 ];
    const p521: [18]u8 = [ 0x30, 0x10, 0x06, 0x07, 0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01, 0x06, 0x05, 0x2b, 0x81, 0x04, 0x00, 0x23 ];
    const hdr: []const u8 = if (std.mem.eql(u8, crv, "P-256")) &p256 else if (std.mem.eql(u8, crv, "P-384")) &p384 else if (std.mem.eql(u8, crv, "P-521")) &p521 else return JwksRsaError.UnsupportedJwk;
    let pt = OwnedBytes.init(allocator);
    try pt.appendByte(0x04);
    try pt.appendSlice(x_b);
    try pt.appendSlice(y_b);
    return wrapSpkiPem(allocator, hdr, pt.items);
}

pub fn okpJwkToSpkiPem(allocator: std.mem.Allocator, crv: []const u8, x_b64url: []const u8): ![]u8 {
    const x_b = decodeAlloc(allocator, x_b64url, Base64Variant.UrlSafeNoPad) catch return JwksRsaError.UnsupportedJwk;
    defer { unsafe { allocator.free(x_b); } }
    const ed25519: [7]u8 = [ 0x30, 0x05, 0x06, 0x03, 0x2b, 0x65, 0x70 ];
    const ed448: [7]u8 = [ 0x30, 0x05, 0x06, 0x03, 0x2b, 0x65, 0x71 ];
    const hdr: []const u8 = if (std.mem.eql(u8, crv, "Ed25519")) &ed25519 else if (std.mem.eql(u8, crv, "Ed448")) &ed448 else return JwksRsaError.UnsupportedJwk;
    return wrapSpkiPem(allocator, hdr, x_b);
}

pub fn retrieveSigningKeys(allocator: std.mem.Allocator, jwks: []const Jwk): ![]SigningKey {
    let results: std.ArrayList(SigningKey) = .empty;
    errdefer {
        for (*k of results.items) k.deinit(allocator);
        results.deinit(allocator);
    }
    for (jwk of jwks) {
        if (jwk.has_use && !std.mem.eql(u8, jwk.use_, "sig")) continue;
        if (jwk.has_private || jwk.d.len > 0) continue;
        const is_rsa = std.mem.eql(u8, jwk.kty, "RSA");
        const is_ec = std.mem.eql(u8, jwk.kty, "EC");
        const is_okp = std.mem.eql(u8, jwk.kty, "OKP");
        if (!is_rsa && !is_ec && !is_okp) continue;
        const resolved_alg = resolveAlg(jwk) catch continue;
        const pem: []u8 = if (jwk.x5c_first.len > 0)
            certToPem(allocator, jwk.x5c_first) catch continue
        else if (is_rsa && jwk.n.len > 0 && jwk.e.len > 0)
            rsaJwkToSpkiPem(allocator, jwk.n, jwk.e) catch continue
        else if (is_ec && jwk.x.len > 0 && jwk.y.len > 0)
            ecJwkToSpkiPem(allocator, jwk.crv, jwk.x, jwk.y) catch continue
        else if (is_okp && jwk.x.len > 0)
            okpJwkToSpkiPem(allocator, jwk.crv, jwk.x) catch continue
        else
            continue;
        try results.append(allocator, SigningKey{
            kid: if (jwk.kid.len > 0) try unsafe { allocator.dupe(u8, jwk.kid) } else "",
            alg: try unsafe { allocator.dupe(u8, if (jwk.alg.len > 0) jwk.alg else resolved_alg) },
            kty: try unsafe { allocator.dupe(u8, jwk.kty) },
            public_key_pem: pem,
        });
    }
    return results.toOwnedSlice(allocator);
}

fn jsonFieldString(obj: JsonValue, key: []const u8): ([]const u8)? {
    const val = obj.get(key) ?? return null;
    return val.asString();
}

pub fn parseJwksJson(allocator: std.mem.Allocator, json_src: []const u8): ![]Jwk {
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const root = JsonParser.parse(arena.allocator(), json_src) catch return JwksRsaError.InvalidJson;
    const keys_val = root.get("keys") ?? return JwksRsaError.JwksError;
    const arr = keys_val.asArray() ?? return JwksRsaError.JwksError;
    let out: std.ArrayList(Jwk) = .empty;
    errdefer {
        for (item of out.items) freeJwk(allocator, item);
        out.deinit(allocator);
    }
    for (item of arr) {
        let jwk = Jwk{};
        if (s := jsonFieldString(item, "kty")) jwk.kty = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "use")) { jwk.use_ = try unsafe { allocator.dupe(u8, s) }; jwk.has_use = true; }
        if (s := jsonFieldString(item, "kid")) jwk.kid = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "alg")) jwk.alg = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "crv")) jwk.crv = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "n")) jwk.n = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "e")) jwk.e = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "x")) jwk.x = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "y")) jwk.y = try unsafe { allocator.dupe(u8, s) };
        if (s := jsonFieldString(item, "d")) { jwk.d = try unsafe { allocator.dupe(u8, s) }; jwk.has_private = true; }
        if (x5c_val := item.get("x5c")) {
            if (x5c_arr := x5c_val.asArray()) {
                if (x5c_arr.len > 0) {
                    if (cert := x5c_arr[0].asString()) jwk.x5c_first = try unsafe { allocator.dupe(u8, cert) };
                }
            }
        }
        try out.append(allocator, jwk);
    }
    return out.toOwnedSlice(allocator);
}

pub fn freeJwk(allocator: std.mem.Allocator, jwk: Jwk) {
    if (jwk.kty.len > 0) unsafe { allocator.free(jwk.kty); }
    if (jwk.use_.len > 0) unsafe { allocator.free(jwk.use_); }
    if (jwk.kid.len > 0) unsafe { allocator.free(jwk.kid); }
    if (jwk.alg.len > 0) unsafe { allocator.free(jwk.alg); }
    if (jwk.crv.len > 0) unsafe { allocator.free(jwk.crv); }
    if (jwk.n.len > 0) unsafe { allocator.free(jwk.n); }
    if (jwk.e.len > 0) unsafe { allocator.free(jwk.e); }
    if (jwk.x.len > 0) unsafe { allocator.free(jwk.x); }
    if (jwk.y.len > 0) unsafe { allocator.free(jwk.y); }
    if (jwk.d.len > 0) unsafe { allocator.free(jwk.d); }
    if (jwk.x5c_first.len > 0) unsafe { allocator.free(jwk.x5c_first); }
}
