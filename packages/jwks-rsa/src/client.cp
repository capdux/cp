const std = @import("std");
import { JwksRsaError, ErrorDetail, makeJwksError } from "./errors.cp";
import { Jwk, SigningKey, parseJwksJson, retrieveSigningKeys, freeJwk } from "./jwk.cp";
import { SigningKeyCache, JwksRateLimiter } from "./cache.cp";

pub type FetcherFn = *const fn (allocator: std.mem.Allocator, uri: []const u8): JwksRsaError![]u8;
pub type KeysInterceptorFn = *const fn (allocator: std.mem.Allocator): JwksRsaError![]Jwk;
pub type StaleFallbackCallbackFn = *const fn (err: ErrorDetail, kid: []const u8, key: SigningKey): void;
pub type ClockFn = *const fn (): i64;

pub struct RequestHeader {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct JwksClientOptions {
    pub jwks_uri: []const u8 = "",
    pub rate_limit: bool = false,
    pub jwks_requests_per_minute: usize = 10,
    pub cache: bool = true,
    pub cache_max_entries: usize = 5,
    pub cache_max_age_ms: i64 = 600000,
    pub cache_max_age_fallback_ms: i64 = 0,
    pub timeout_ms: u64 = 30000,
    pub fetcher: FetcherFn? = null,
    pub get_keys_interceptor: KeysInterceptorFn? = null,
    pub on_stale_cache_fallback: StaleFallbackCallbackFn? = null,
    pub clock: ClockFn? = null,
}

pub fn validateJwksUri(uri: []const u8): JwksRsaError!void {
    if (uri.len == 0) return JwksRsaError.InvalidJwksUri;
    const is_http = std.mem.startsWith(u8, uri, "http://");
    const is_https = std.mem.startsWith(u8, uri, "https://");
    if (!is_http && !is_https) return JwksRsaError.InvalidJwksUri;
    const host_start: usize = if (is_https) 8 else 7;
    if (uri.len <= host_start) return JwksRsaError.InvalidJwksUri;
    const rest = uri[host_start..];
    if (rest[0] == '/' || rest[0] == ':') return JwksRsaError.InvalidJwksUri;
}

pub struct JwksClient {
    pub options: JwksClientOptions,
    pub key_cache: SigningKeyCache,
    pub rate_limiter: JwksRateLimiter,
    pub fetch_count: usize,
    pub stale_fallback_count: usize,

    pub static fn init(options: JwksClientOptions): JwksClient {
        return JwksClient{
            options: options,
            key_cache: SigningKeyCache.init(options.cache_max_entries, options.cache_max_age_ms, options.cache_max_age_fallback_ms),
            rate_limiter: JwksRateLimiter.init(options.jwks_requests_per_minute),
            fetch_count: 0,
            stale_fallback_count: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.key_cache.deinit(allocator);
    }

    fn nowMs(): i64 {
        if (clk := _.options.clock) return clk();
        return 0;
    }

    pub fn getKeys(*_, allocator: std.mem.Allocator): ![]Jwk {
        try validateJwksUri(_.options.jwks_uri);
        const fetcher = _.options.fetcher ?? return JwksRsaError.EndpointUnavailable;
        _.fetch_count += 1;
        const raw = fetcher(allocator, _.options.jwks_uri) catch return JwksRsaError.EndpointUnavailable;
        defer { unsafe { allocator.free(raw); } }
        return parseJwksJson(allocator, raw);
    }

    pub fn getSigningKeys(*_, allocator: std.mem.Allocator): ![]SigningKey {
        const keys = try _.getKeys(allocator);
        defer {
            for (k of keys) freeJwk(allocator, k);
            unsafe { allocator.free(keys); }
        }
        if (keys.len == 0) return JwksRsaError.JwksError;
        const signing_keys = try retrieveSigningKeys(allocator, keys);
        if (signing_keys.len == 0) {
            unsafe { allocator.free(signing_keys); }
            return JwksRsaError.JwksError;
        }
        return signing_keys;
    }

    fn fetchSigningKeyUncached(*_, allocator: std.mem.Allocator, kid: ([]const u8)?): !SigningKey {
        if (interceptor := _.options.get_keys_interceptor) {
            const opt_intercepted: ([]Jwk)? = interceptor(allocator) catch null;
            if (intercepted := opt_intercepted) {
                defer {
                    for (k of intercepted) freeJwk(allocator, k);
                    unsafe { allocator.free(intercepted); }
                }
                if (intercepted.len > 0) {
                    const sks = try retrieveSigningKeys(allocator, intercepted);
                    defer {
                        for (*sk of sks) sk.deinit(allocator);
                        unsafe { allocator.free(sks); }
                    }
                    for (sk of sks) {
                        if (kid == null || std.mem.eql(u8, sk.kid, kid.?)) return try sk.clone(allocator);
                    }
                }
            }
        }
        if (_.options.rate_limit && !_.rate_limiter.tryConsume(_.nowMs())) {
            return JwksRsaError.JwksRateLimitError;
        }
        const keys = try _.getSigningKeys(allocator);
        defer {
            for (*k of keys) k.deinit(allocator);
            unsafe { allocator.free(keys); }
        }
        if (kid == null && keys.len > 1) return JwksRsaError.SigningKeyNotFoundError;
        for (k of keys) {
            if (kid == null || std.mem.eql(u8, k.kid, kid.?)) return try k.clone(allocator);
        }
        return JwksRsaError.SigningKeyNotFoundError;
    }

    pub fn getSigningKey(*_, allocator: std.mem.Allocator, kid: ([]const u8)?): !SigningKey {
        const cache_key = kid ?? "";
        const now_ms = _.nowMs();
        if (_.options.cache) {
            if (cached := try _.key_cache.getFresh(allocator, cache_key, now_ms)) return cached;
        }
        const fetched = _.fetchSigningKeyUncached(allocator, kid) catch |e| {
            const is_unavail = switch (e) {
                error.EndpointUnavailable => true,
                else => false,
            };
            if (_.options.cache && is_unavail) {
                if (stale := try _.key_cache.getStaleFallback(allocator, cache_key, now_ms)) {
                    _.stale_fallback_count += 1;
                    if (cb := _.options.on_stale_cache_fallback) cb(makeJwksError("JWKS endpoint unavailable", true), cache_key, stale);
                    return stale;
                }
            }
            return e;
        };
        if (_.options.cache) try _.key_cache.put(allocator, cache_key, fetched, now_ms);
        return fetched;
    }
}

pub fn createJwksClient(options: JwksClientOptions): JwksClient {
    return JwksClient.init(options);
}
