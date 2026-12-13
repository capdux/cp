// Type definitions for CP

export error JwksRsaError { ArgumentError, JwksError, JwksRateLimitError, SigningKeyNotFoundError, InvalidJwksUri, UnsupportedJwk, UnsupportedAlgorithm, EndpointUnavailable, InvalidJson, OutOfMemory }

export enum ErrorKind {
    ArgumentError,
    JwksError,
    JwksRateLimitError,
    SigningKeyNotFoundError
}

export class ErrorDetail {
    kind: ErrorKind,
    message: &[]u8,
    is_endpoint_unavailable: bool,
    fn name(): &[]u8;
}

export fn makeArgumentError(msg: &[]u8): ErrorDetail;
export fn makeJwksError(msg: &[]u8, unavailable: bool): ErrorDetail;
export fn makeRateLimitError(msg: &[]u8): ErrorDetail;
export fn makeSigningKeyNotFoundError(msg: &[]u8): ErrorDetail;
export fn isSupportedAlg(alg: &[]u8): bool;
export class Jwk {
    kty: &[]u8,
    use_: &[]u8,
    kid: &[]u8,
    alg: &[]u8,
    crv: &[]u8,
    n: &[]u8,
    e: &[]u8,
    x: &[]u8,
    y: &[]u8,
    d: &[]u8,
    x5c_first: &[]u8,
    has_use: bool,
    has_private: bool,
}

export class SigningKey {
    kid: &[]u8,
    alg: &[]u8,
    kty: &[]u8,
    public_key_pem: &[]u8,
    fn getPublicKey(): &[]u8;
    fn publicKey(): &[]u8;
    fn rsaPublicKey(): &[]u8;
    fn clone(allocator: std.mem.Allocator): !SigningKey;
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn resolveAlg(jwk: Jwk): &[]u8 ! JwksRsaError;
export fn certToPem(allocator: std.mem.Allocator, x5c_b64: &[]u8): ![]u8;
export fn rsaJwkToSpkiPem(allocator: std.mem.Allocator, n_b64url: &[]u8, e_b64url: &[]u8): ![]u8;
export fn ecJwkToSpkiPem(allocator: std.mem.Allocator, crv: &[]u8, x_b64url: &[]u8, y_b64url: &[]u8): ![]u8;
export fn okpJwkToSpkiPem(allocator: std.mem.Allocator, crv: &[]u8, x_b64url: &[]u8): ![]u8;
export fn retrieveSigningKeys(allocator: std.mem.Allocator, jwks: &[]Jwk): ![]SigningKey;
export fn parseJwksJson(allocator: std.mem.Allocator, json_src: &[]u8): ![]Jwk;
export fn freeJwk(allocator: std.mem.Allocator, jwk: Jwk);
export class CacheEntry {
    kid: &[]u8,
    key: SigningKey,
    fetched_at_ms: i64,
    last_access_seq: u64,
}

export class SigningKeyCache {
    max_entries: usize,
    max_age_ms: i64,
    max_age_fallback_ms: i64,
    entries: std.ArrayList(CacheEntry),
    access_seq: u64,
    fn init(max_entries: usize, max_age_ms: i64, max_age_fallback_ms: i64): SigningKeyCache;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn getFresh(_: auto, allocator: std.mem.Allocator, kid: &[]u8, now_ms: i64): !SigningKey?;
    fn getStaleFallback(_: auto, allocator: std.mem.Allocator, kid: &[]u8, now_ms: i64): !SigningKey?;
    fn put(_: auto, allocator: std.mem.Allocator, kid: &[]u8, key: SigningKey, now_ms: i64): !void;
}

export class JwksRateLimiter {
    requests_per_minute: usize,
    window_start_ms: i64,
    used_tokens: usize,
    fn init(requests_per_minute: usize): JwksRateLimiter;
    fn tryConsume(_: auto, now_ms: i64): bool;
    fn remaining(now_ms: i64): usize;
}

export class RequestHeader {
    name: &[]u8,
    value: &[]u8,
}

export class JwksClientOptions {
    jwks_uri: &[]u8,
    rate_limit: bool,
    jwks_requests_per_minute: usize,
    cache: bool,
    cache_max_entries: usize,
    cache_max_age_ms: i64,
    cache_max_age_fallback_ms: i64,
    timeout_ms: u64,
    fetcher: FetcherFn?,
    get_keys_interceptor: KeysInterceptorFn?,
    on_stale_cache_fallback: StaleFallbackCallbackFn?,
    clock: ClockFn?,
}

export fn validateJwksUri(uri: &[]u8): void ! JwksRsaError;
export class JwksClient {
    options: JwksClientOptions,
    key_cache: SigningKeyCache,
    rate_limiter: JwksRateLimiter,
    fetch_count: usize,
    stale_fallback_count: usize,
    fn init(options: JwksClientOptions): JwksClient;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn nowMs(): i64;
    fn getKeys(_: auto, allocator: std.mem.Allocator): ![]Jwk;
    fn getSigningKeys(_: auto, allocator: std.mem.Allocator): ![]SigningKey;
    fn fetchSigningKeyUncached(_: auto, allocator: std.mem.Allocator, kid: (&[]u8)?): !SigningKey;
    fn getSigningKey(_: auto, allocator: std.mem.Allocator, kid: (&[]u8)?): !SigningKey;
}

export fn createJwksClient(options: JwksClientOptions): JwksClient;
export class JwtHeader {
    alg: &[]u8,
    kid: &[]u8,
    has_kid: bool,
    fn deinit(_: auto, allocator: std.mem.Allocator);
}

export fn decodeProtectedHeader(allocator: std.mem.Allocator, raw_jwt: &[]u8): !JwtHeader;
export class ExpressJwtSecret {
    client: JwksClient,
    fn init(options: JwksClientOptions): ExpressJwtSecret ! JwksRsaError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resolveSecret(_: auto, allocator: std.mem.Allocator, alg: &[]u8, kid: (&[]u8)?): !([]u8)?;
}

export class HapiJwt2Key {
    client: JwksClient,
    fn init(options: JwksClientOptions): HapiJwt2Key ! JwksRsaError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resolveKey(_: auto, allocator: std.mem.Allocator, alg: &[]u8, kid: (&[]u8)?): !SigningKey;
}

export class KoaJwtSecret {
    client: JwksClient,
    fn init(options: JwksClientOptions): KoaJwtSecret ! JwksRsaError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resolveSecret(_: auto, allocator: std.mem.Allocator, alg: &[]u8, kid: (&[]u8)?): ![]u8;
}

export class PassportJwtSecret {
    client: JwksClient,
    fn init(options: JwksClientOptions): PassportJwtSecret ! JwksRsaError;
    fn deinit(_: auto, allocator: std.mem.Allocator);
    fn resolveFromToken(_: auto, allocator: std.mem.Allocator, raw_jwt: &[]u8): !([]u8)?;
}

