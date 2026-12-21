const std = @import("std");
import { Base64Variant, decodeAlloc } from "cap:base64";
import { JsonParser } from "cap:json";
import { JwksRsaError } from "./errors.cp";
import { SigningKey, isSupportedAlg } from "./jwk.cp";
import { JwksClient, JwksClientOptions } from "./client.cp";

pub struct JwtHeader {
    pub alg: []const u8 = "",
    pub kid: []const u8 = "",
    pub has_kid: bool = false,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.alg.len > 0) unsafe { allocator.free(_.alg); }
        if (_.kid.len > 0) unsafe { allocator.free(_.kid); }
        _.alg = "";
        _.kid = "";
    }
}

pub fn decodeProtectedHeader(allocator: std.mem.Allocator, raw_jwt: []const u8): !JwtHeader {
    const dot = std.mem.indexOfScalar(u8, raw_jwt, '.') ?? return JwksRsaError.InvalidJson;
    if (dot == 0) return JwksRsaError.InvalidJson;
    const hdr_json = decodeAlloc(allocator, raw_jwt[0..dot], Base64Variant.UrlSafeNoPad) catch return JwksRsaError.InvalidJson;
    defer { unsafe { allocator.free(hdr_json); } }
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const root = JsonParser.parse(arena.allocator(), hdr_json) catch return JwksRsaError.InvalidJson;
    let out = JwtHeader{};
    errdefer out.deinit(allocator);
    if (v := root.get("alg")) {
        if (s := v.asString()) out.alg = try unsafe { allocator.dupe(u8, s) };
    }
    if (v := root.get("kid")) {
        if (s := v.asString()) { out.kid = try unsafe { allocator.dupe(u8, s) }; out.has_kid = true; }
    }
    return out;
}

pub struct ExpressJwtSecret {
    pub client: JwksClient,
    pub static fn init(options: JwksClientOptions): JwksRsaError!ExpressJwtSecret {
        if (options.jwks_uri.len == 0) return JwksRsaError.ArgumentError;
        return ExpressJwtSecret{ client: JwksClient.init(options) };
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.client.deinit(allocator); }
    pub fn resolveSecret(*_, allocator: std.mem.Allocator, alg: []const u8, kid: ([]const u8)?): !([]u8)? {
        if (alg.len == 0 || !isSupportedAlg(alg)) return null;
        let key = try _.client.getSigningKey(allocator, kid);
        defer key.deinit(allocator);
        return try unsafe { allocator.dupe(u8, key.getPublicKey()) };
    }
}

pub struct HapiJwt2Key {
    pub client: JwksClient,
    pub static fn init(options: JwksClientOptions): JwksRsaError!HapiJwt2Key {
        if (options.jwks_uri.len == 0) return JwksRsaError.ArgumentError;
        return HapiJwt2Key{ client: JwksClient.init(options) };
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.client.deinit(allocator); }
    pub fn resolveKey(*_, allocator: std.mem.Allocator, alg: []const u8, kid: ([]const u8)?): !SigningKey {
        if (alg.len == 0) return JwksRsaError.ArgumentError;
        if (!isSupportedAlg(alg)) return JwksRsaError.UnsupportedAlgorithm;
        return _.client.getSigningKey(allocator, kid);
    }
}

pub struct KoaJwtSecret {
    pub client: JwksClient,
    pub static fn init(options: JwksClientOptions): JwksRsaError!KoaJwtSecret {
        if (options.jwks_uri.len == 0) return JwksRsaError.ArgumentError;
        return KoaJwtSecret{ client: JwksClient.init(options) };
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.client.deinit(allocator); }
    pub fn resolveSecret(*_, allocator: std.mem.Allocator, alg: []const u8, kid: ([]const u8)?): ![]u8 {
        if (!isSupportedAlg(alg)) return JwksRsaError.UnsupportedAlgorithm;
        let key = try _.client.getSigningKey(allocator, kid);
        defer key.deinit(allocator);
        return try unsafe { allocator.dupe(u8, key.getPublicKey()) };
    }
}

pub struct PassportJwtSecret {
    pub client: JwksClient,
    pub static fn init(options: JwksClientOptions): JwksRsaError!PassportJwtSecret {
        if (options.jwks_uri.len == 0) return JwksRsaError.ArgumentError;
        return PassportJwtSecret{ client: JwksClient.init(options) };
    }
    pub fn deinit(*_, allocator: std.mem.Allocator) { _.client.deinit(allocator); }
    pub fn resolveFromToken(*_, allocator: std.mem.Allocator, raw_jwt: []const u8): !([]u8)? {
        let hdr = decodeProtectedHeader(allocator, raw_jwt) catch return null;
        defer hdr.deinit(allocator);
        if (!isSupportedAlg(hdr.alg)) return null;
        const kid: ([]const u8)? = if (hdr.has_kid) hdr.kid else null;
        let key = _.client.getSigningKey(allocator, kid) catch |e| {
            const not_found = switch (e) {
                error.SigningKeyNotFoundError => true,
                else => false,
            };
            if (not_found) return null;
            return e;
        };
        defer key.deinit(allocator);
        return try unsafe { allocator.dupe(u8, key.getPublicKey()) };
    }
}
