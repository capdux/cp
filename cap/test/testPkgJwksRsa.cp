const std = @import("std");
import {
    JwksRsaError,
    SUPPORTED_ALGS,
    isSupportedAlg,
    Jwk,
    SigningKey,
    resolveAlg,
    retrieveSigningKeys,
    parseJwksJson,
    freeJwk,
    JwksClientOptions,
    JwksClient,
    validateJwksUri,
    ExpressJwtSecret,
    HapiJwt2Key,
    KoaJwtSecret,
    PassportJwtSecret,
    decodeProtectedHeader,
} from "../../packages/jwks-rsa/src/index.cp";

let g_now_ms: i64 = 1000;
let g_fail_fetch: bool = false;

fn mockClock(): i64 {
    return g_now_ms;
}

fn mockFetcher(allocator: std.mem.Allocator, uri: []const u8): JwksRsaError![]u8 {
    * = uri;
    if (g_fail_fetch) return JwksRsaError.EndpointUnavailable;
    const body =
        "{\"keys\":[" ++
        "{\"kty\":\"RSA\",\"use\":\"sig\",\"kid\":\"rsa-1\",\"alg\":\"RS256\",\"n\":\"sXchDaQebSXKcvLx\",\"e\":\"AQAB\"}," ++
        "{\"kty\":\"EC\",\"use\":\"sig\",\"kid\":\"ec-1\",\"crv\":\"P-256\",\"x\":\"f83OJ3D2xF1Bg8vub9tLe1gHMzV76e8Tus9uPHvRVEU\",\"y\":\"x_FEzRu9m36HLN_tue659LNpXW6pCyStikYjKIWI5a0\"}," ++
        "{\"kty\":\"OKP\",\"use\":\"sig\",\"kid\":\"okp-1\",\"crv\":\"Ed25519\",\"x\":\"11qYAYKxCrfVS_7TyWQHOg7hcvPapiMlrwIaaPcHURo\"}," ++
        "{\"kty\":\"RSA\",\"use\":\"enc\",\"kid\":\"enc-skip\",\"n\":\"AQAB\",\"e\":\"AQAB\"}" ++
        "]}";
    return allocator.dupe(u8, body) catch return JwksRsaError.OutOfMemory;
}

fn mockInterceptor(allocator: std.mem.Allocator): JwksRsaError![]Jwk {
    let arr = allocator.alloc(Jwk, 1) catch return JwksRsaError.OutOfMemory;
    arr[0] = Jwk{
        kty: allocator.dupe(u8, "OKP") catch return JwksRsaError.OutOfMemory,
        kid: allocator.dupe(u8, "local-1") catch return JwksRsaError.OutOfMemory,
        crv: allocator.dupe(u8, "Ed25519") catch return JwksRsaError.OutOfMemory,
        x: allocator.dupe(u8, "11qYAYKxCrfVS_7TyWQHOg7hcvPapiMlrwIaaPcHURo") catch return JwksRsaError.OutOfMemory,
    };
    return arr;
}

fn testJwkParsingAndPem(alloc: std.mem.Allocator): !void {
    try std.testing.expectEqual(@as(usize, 10), SUPPORTED_ALGS.len);
    try std.testing.expect(isSupportedAlg("RS256"));
    try std.testing.expect(isSupportedAlg("EdDSA"));
    try std.testing.expect(!isSupportedAlg("HS256"));

    try validateJwksUri("https://example.auth0.com/.well-known/jwks.json");
    try std.testing.expectError(JwksRsaError.InvalidJwksUri, validateJwksUri("ftp://bad"));

    const ec_jwk = Jwk{ kty: "EC", crv: "P-384" };
    try std.testing.expectEqualStrings("ES384", try resolveAlg(ec_jwk));

    g_fail_fetch = false;
    const raw = try mockFetcher(alloc, "https://example.com/jwks.json");
    defer alloc.free(raw);
    const jwks = try parseJwksJson(alloc, raw);
    defer {
        for (k of jwks) freeJwk(alloc, k);
        alloc.free(jwks);
    }
    try std.testing.expectEqual(@as(usize, 4), jwks.len);

    const sks = try retrieveSigningKeys(alloc, jwks);
    defer {
        for (*k of sks) k.deinit(alloc);
        alloc.free(sks);
    }
    try std.testing.expectEqual(@as(usize, 3), sks.len);
    try std.testing.expect(std.mem.startsWith(u8, sks[0].getPublicKey(), "-----BEGIN PUBLIC KEY-----\n"));
    try std.testing.expect(std.mem.startsWith(u8, sks[1].getPublicKey(), "-----BEGIN PUBLIC KEY-----\n"));
    try std.testing.expect(std.mem.startsWith(u8, sks[2].getPublicKey(), "-----BEGIN PUBLIC KEY-----\n"));
}

fn testClientCacheRateLimitAndFallback(alloc: std.mem.Allocator): !void {
    g_now_ms = 1000;
    g_fail_fetch = false;

    let client = JwksClient.init(JwksClientOptions{
        jwks_uri: "https://tenant.auth0.com/.well-known/jwks.json",
        cache: true,
        cache_max_entries: 5,
        cache_max_age_ms: 5000,
        cache_max_age_fallback_ms: 10000,
        rate_limit: true,
        jwks_requests_per_minute: 2,
        fetcher: mockFetcher,
        get_keys_interceptor: mockInterceptor,
        clock: mockClock,
    });
    defer client.deinit(alloc);

    // Intercepted key should bypass remote fetch
    let local_key = try client.getSigningKey(alloc, "local-1");
    defer local_key.deinit(alloc);
    try std.testing.expectEqualStrings("local-1", local_key.kid);
    try std.testing.expectEqual(@as(usize, 0), client.fetch_count);

    // Remote key fetch + cache hit
    let k1 = try client.getSigningKey(alloc, "rsa-1");
    defer k1.deinit(alloc);
    try std.testing.expectEqualStrings("rsa-1", k1.kid);
    try std.testing.expectEqual(@as(usize, 1), client.fetch_count);

    let k1_cached = try client.getSigningKey(alloc, "rsa-1");
    defer k1_cached.deinit(alloc);
    try std.testing.expectEqual(@as(usize, 1), client.fetch_count);

    // Expire fresh cache, fail remote -> stale fallback succeeds
    g_now_ms = 8000;
    g_fail_fetch = true;
    let k1_stale = try client.getSigningKey(alloc, "rsa-1");
    defer k1_stale.deinit(alloc);
    try std.testing.expectEqualStrings("rsa-1", k1_stale.kid);
    try std.testing.expectEqual(@as(usize, 1), client.stale_fallback_count);

    // Rate limit exhaustion (3rd request in same minute fails)
    g_fail_fetch = false;
    try std.testing.expectError(JwksRsaError.JwksRateLimitError, client.getSigningKey(alloc, "ec-1"));
}

fn testIntegrations(alloc: std.mem.Allocator): !void {
    g_now_ms = 1000;
    g_fail_fetch = false;
    const opts = JwksClientOptions{
        jwks_uri: "https://tenant.auth0.com/.well-known/jwks.json",
        fetcher: mockFetcher,
        clock: mockClock,
    };

    let express = try ExpressJwtSecret.init(opts);
    defer express.deinit(alloc);
    const pem1 = (try express.resolveSecret(alloc, "RS256", "rsa-1")).?;
    defer alloc.free(pem1);
    try std.testing.expect(std.mem.startsWith(u8, pem1, "-----BEGIN PUBLIC KEY-----"));
    try std.testing.expect((try express.resolveSecret(alloc, "HS256", "rsa-1")) == null);

    let hapi = try HapiJwt2Key.init(opts);
    defer hapi.deinit(alloc);
    let hk = try hapi.resolveKey(alloc, "ES256", "ec-1");
    defer hk.deinit(alloc);
    try std.testing.expectEqualStrings("ec-1", hk.kid);

    let koa = try KoaJwtSecret.init(opts);
    defer koa.deinit(alloc);
    const kpem = try koa.resolveSecret(alloc, "EdDSA", "okp-1");
    defer alloc.free(kpem);
    try std.testing.expect(kpem.len > 20);

    // Base64url of {"alg":"RS256","kid":"rsa-1"} = eyJhbGciOiJSUzI1NiIsImtpZCI6InJzYS0xIn0
    const fake_jwt = "eyJhbGciOiJSUzI1NiIsImtpZCI6InJzYS0xIn0.e30.sig";
    let hdr = try decodeProtectedHeader(alloc, fake_jwt);
    defer hdr.deinit(alloc);
    try std.testing.expectEqualStrings("RS256", hdr.alg);
    try std.testing.expectEqualStrings("rsa-1", hdr.kid);

    let passport = try PassportJwtSecret.init(opts);
    defer passport.deinit(alloc);
    const ppem = (try passport.resolveFromToken(alloc, fake_jwt)).?;
    defer alloc.free(ppem);
    try std.testing.expect(std.mem.startsWith(u8, ppem, "-----BEGIN PUBLIC KEY-----"));
}

fn main(): !void {
    const alloc: std.mem.Allocator = std.heap.page_allocator;
    try testJwkParsingAndPem(alloc);
    try testClientCacheRateLimitAndFallback(alloc);
    try testIntegrations(alloc);
}
