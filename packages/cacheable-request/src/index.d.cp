// Type definitions for CP

import { toLowerByte, eqIgnoreCase } from "cap:ascii";
import { Response, ResponseOptions, HeaderInput } from "../../responselike/src/index.cp";
import { CacheControl } from "../../cache-control-parser/src/index.cp";
export class ParsedUrl {
    protocol: &[]u8,
    auth: (&[]u8)?,
    hostname: &[]u8,
    port: (&[]u8)?,
    pathname: &[]u8,
    search: &[]u8,
    hash: &[]u8,
}

export fn parseWithWhatwg(raw: &[]u8): !ParsedUrl;
export fn normalizeUrlObject(u: ParsedUrl): ParsedUrl;
export fn formatNormalizedUrl(alloc: std.mem.Allocator, u: ParsedUrl): ![]u8;
export class RequestOptions {
    url: (&[]u8)?,
    method: &[]u8,
    protocol: &[]u8,
    hostname: &[]u8,
    port: (&[]u8)?,
    path: &[]u8,
    headers: &[]HeaderInput,
    body: (&[]u8)?,
    body_is_stream: bool,
    cache: bool,
    strict_ttl: bool,
    max_ttl_ms: u64,
    force_refresh: bool,
    automatic_failover: bool,
}

export class UpstreamResponse {
    status_code: u16,
    headers: &[]HeaderInput,
    body: &[]u8,
    url: &[]u8,
}

export class CachePolicy {
    status_code: u16,
    created_at_ms: i64,
    max_age_sec: i64,
    no_store: bool,
    no_cache: bool,
    must_revalidate: bool,
    etag: []u8,
    last_modified: []u8,
    headers: std.ArrayListUnmanaged(HeaderInput),
    fn init(alloc: std.mem.Allocator, req_headers: &[]HeaderInput, res_status: u16, res_headers: &[]HeaderInput, now_ms: i64): !CachePolicy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn storable(_: auto): bool;
    fn timeToLive(_: auto, now_ms: i64): u64;
    fn satisfiesWithoutRevalidation(_: auto, now_ms: i64): bool;
    fn getHeader(_: auto, name: &[]u8): (&[]u8)?;
}

export class CacheEntry {
    key: []u8,
    url: []u8,
    status_code: u16,
    body: []u8,
    policy: CachePolicy,
    expires_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CacheableResponse {
    response: Response,
    from_cache: bool,
    revalidated: bool,
    cache_key: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HookEntry {
    name: &[]u8,
    func: HookFn,
}

export class CacheableRequest {
    alloc: std.mem.Allocator,
    namespace: &[]u8,
    entries: std.ArrayListUnmanaged(CacheEntry),
    hooks: std.ArrayListUnmanaged(HookEntry),
    simulate_cache_error: bool,
    fn init(alloc: std.mem.Allocator): CacheableRequest;
    fn deinit(_: auto);
    fn addHook(_: auto, name: &[]u8, func: HookFn): !void;
    fn removeHook(_: auto, name: &[]u8): bool;
    fn getHook(_: auto, name: &[]u8): HookFn?;
    fn buildCacheKey(_: auto, opts: RequestOptions): ![]u8;
    fn findEntryIndex(_: auto, key: &[]u8, now_ms: i64): usize?;
    fn deleteKey(_: auto, key: &[]u8): bool;
    fn execute(_: auto, opts: RequestOptions, now_ms: i64, upstream: UpstreamFn): !CacheableResponse;
}

