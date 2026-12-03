// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache/src/policy.rs | Synced: 2026-12-03
// packages/http-cache/src/policy.cp — RFC 9111 Cache-Control full directive parser, freshness calculation,
// heuristic expiration, stale-while-revalidate / stale-if-error, and unsafe method invalidation checks.

const std = @import("std");
import {
    CacheError,
    HeaderPair,
    eqIgnoreAsciiCase,
    strEq,
    trimAscii,
    parseU64Strict,
    satAddU64,
    satSubU64,
    satMulU64,
} from "./types.cp";
import { unixNowMs, parseHttpDateUnixMs } from "./time.cp";

/// Parsed RFC 9111 Cache-Control directive set (both request and response directives).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CacheControlDirectives {
    pub max_age: u64?,
    pub s_maxage: u64?,
    pub no_cache: bool,
    pub no_store: bool,
    pub must_revalidate: bool,
    pub proxy_revalidate: bool,
    pub immutable: bool,
    pub stale_while_revalidate: u64?,
    pub stale_if_error: u64?,
    pub is_public: bool,
    pub is_private: bool,
    pub max_stale: u64?,
    pub has_max_stale: bool,
    pub min_fresh: u64?,
    pub only_if_cached: bool,
    pub no_transform: bool,

    pub static fn empty(): CacheControlDirectives {
        return CacheControlDirectives{
            max_age: null,
            s_maxage: null,
            no_cache: false,
            no_store: false,
            must_revalidate: false,
            proxy_revalidate: false,
            immutable: false,
            stale_while_revalidate: null,
            stale_if_error: null,
            is_public: false,
            is_private: false,
            max_stale: null,
            has_max_stale: false,
            min_fresh: null,
            only_if_cached: false,
            no_transform: false,
        };
    }
}

/// Cache storage and freshness policy derived from response headers.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpCacheResponsePolicy {
    pub store: bool,
    pub requires_validation: bool,
    pub expires_at_unix_ms: u64?,
    pub stale_while_revalidate_until_ms: u64?,
    pub stale_if_error_until_ms: u64?,
    pub must_revalidate: bool,
    pub immutable: bool,
    pub directives: CacheControlDirectives,
}

/// Splits `input` by `delim`, ignoring delimiters that appear inside double-quoted strings
/// (respecting `\"` and `\\` escapes). Prevents quoted directive arguments like
/// `private="Set-Cookie, no-store"` from leaking fake directives.
pub fn splitOutsideQuotedStrings(
    alloc: std.mem.Allocator,
    input: string,
    delim: u8,
): ([]string) ! CacheError {
    let out: std.ArrayListUnmanaged(string) = .empty;
    errdefer out.deinit(alloc);

    let in_quotes = false;
    let escaped = false;
    let start: usize = 0;
    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (in_quotes) {
            if (escaped) {
                escaped = false;
            } else if (c == '\\') {
                escaped = true;
            } else if (c == '"') {
                in_quotes = false;
            }
        } else {
            if (c == '"') {
                in_quotes = true;
            } else if (c == delim) {
                out.append(alloc, input[start..i]) catch return CacheError.OutOfMemory;
                start = i + 1;
            }
        }
        i += 1;
    }
    out.append(alloc, input[start..input.len]) catch return CacheError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
}

/// Unquotes an HTTP parameter value.
/// Returns `null` if a quoted string is malformed (unterminated quote or trailing backslash),
/// matching Moli's security check that `max-age="31536000\` must not manufacture a lifetime.
pub fn unquoteParameterValue(alloc: std.mem.Allocator, raw: string): ([]u8)? ! CacheError {
    const s = trimAscii(raw);
    if (s.len == 0) {
        const empty_buf = alloc.alloc(u8, 0) catch return CacheError.OutOfMemory;
        return empty_buf;
    }
    if (s[0] != '"') {
        // Unquoted token must not contain unescaped quotes or trailing backslash.
        if (s[s.len - 1] == '\\') return null;
        const copy = alloc.dupe(u8, s) catch return CacheError.OutOfMemory;
        return copy;
    }
    if (s.len < 2 || s[s.len - 1] != '"') {
        return null;
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);

    let i: usize = 1;
    const end = s.len - 1;
    let escaped = false;
    while (i < end) {
        const c = s[i];
        if (escaped) {
            out.append(alloc, c) catch return CacheError.OutOfMemory;
            escaped = false;
        } else if (c == '\\') {
            escaped = true;
        } else if (c == '"') {
            out.deinit(alloc);
            return null;
        } else {
            out.append(alloc, c) catch return CacheError.OutOfMemory;
        }
        i += 1;
    }
    // Trailing backslash right before the closing quote means the closing quote was escaped.
    if (escaped) {
        out.deinit(alloc);
        return null;
    }
    const owned = out.toOwnedSlice(alloc) catch return CacheError.OutOfMemory;
    return owned;
}

/// Merges directives from one `Cache-Control` header value into `dirs`.
pub fn parseCacheControlInto(
    alloc: std.mem.Allocator,
    value: string,
    dirs: *CacheControlDirectives,
): void ! CacheError {
    const parts = try splitOutsideQuotedStrings(alloc, value, ',');
    defer alloc.free(parts);

    let i: usize = 0;
    while (i < parts.len) {
        const directive = trimAscii(parts[i]);
        if (directive.len == 0) {
            i += 1;
            continue;
        }

        let eq_idx: usize? = null;
        let k: usize = 0;
        while (k < directive.len) {
            if (directive[k] == '=') {
                eq_idx = k;
                break;
            }
            k += 1;
        }

        const dir_name = if (eq_idx != null) trimAscii(directive[0..eq_idx.?]) else directive;
        let unquoted_val: ([]u8)? = null;
        let val_valid = true;
        if (eq_idx != null) {
            const raw_val = trimAscii(directive[eq_idx.? + 1 .. directive.len]);
            unquoted_val = try unquoteParameterValue(alloc, raw_val);
            if (unquoted_val == null) {
                val_valid = false;
            }
        }
        defer {
            if (unquoted_val != null) alloc.free(unquoted_val.?);
        }

        if (eqIgnoreAsciiCase(dir_name, "no-store")) {
            dirs.no_store = true;
        } else if (eqIgnoreAsciiCase(dir_name, "no-cache")) {
            dirs.no_cache = true;
        } else if (eqIgnoreAsciiCase(dir_name, "private")) {
            dirs.is_private = true;
        } else if (eqIgnoreAsciiCase(dir_name, "public")) {
            dirs.is_public = true;
        } else if (eqIgnoreAsciiCase(dir_name, "must-revalidate")) {
            dirs.must_revalidate = true;
        } else if (eqIgnoreAsciiCase(dir_name, "proxy-revalidate")) {
            dirs.proxy_revalidate = true;
        } else if (eqIgnoreAsciiCase(dir_name, "immutable")) {
            dirs.immutable = true;
        } else if (eqIgnoreAsciiCase(dir_name, "only-if-cached")) {
            dirs.only_if_cached = true;
        } else if (eqIgnoreAsciiCase(dir_name, "no-transform")) {
            dirs.no_transform = true;
        } else if (eqIgnoreAsciiCase(dir_name, "max-age")) {
            if (val_valid && unquoted_val != null) {
                const secs = parseU64Strict(unquoted_val.?);
                if (secs != null) dirs.max_age = secs.?;
            }
        } else if (eqIgnoreAsciiCase(dir_name, "s-maxage")) {
            if (val_valid && unquoted_val != null) {
                const secs = parseU64Strict(unquoted_val.?);
                if (secs != null) dirs.s_maxage = secs.?;
            }
        } else if (eqIgnoreAsciiCase(dir_name, "stale-while-revalidate")) {
            if (val_valid && unquoted_val != null) {
                const secs = parseU64Strict(unquoted_val.?);
                if (secs != null) dirs.stale_while_revalidate = secs.?;
            }
        } else if (eqIgnoreAsciiCase(dir_name, "stale-if-error")) {
            if (val_valid && unquoted_val != null) {
                const secs = parseU64Strict(unquoted_val.?);
                if (secs != null) dirs.stale_if_error = secs.?;
            }
        } else if (eqIgnoreAsciiCase(dir_name, "max-stale")) {
            dirs.has_max_stale = true;
            if (val_valid && unquoted_val != null) {
                const secs = parseU64Strict(unquoted_val.?);
                if (secs != null) dirs.max_stale = secs.?;
            }
        } else if (eqIgnoreAsciiCase(dir_name, "min-fresh")) {
            if (val_valid && unquoted_val != null) {
                const secs = parseU64Strict(unquoted_val.?);
                if (secs != null) dirs.min_fresh = secs.?;
            }
        }

        i += 1;
    }
}

/// Parses a single `Cache-Control` header value into a `CacheControlDirectives` struct.
pub fn parseCacheControl(
    alloc: std.mem.Allocator,
    value: string,
): CacheControlDirectives ! CacheError {
    let dirs = CacheControlDirectives.empty();
    try parseCacheControlInto(alloc, value, &dirs);
    return dirs;
}

/// Parses all `Cache-Control` headers from a header list.
pub fn parseCacheControlFromHeaders(
    alloc: std.mem.Allocator,
    headers: []const HeaderPair,
): CacheControlDirectives ! CacheError {
    let dirs = CacheControlDirectives.empty();
    let i: usize = 0;
    while (i < headers.len) {
        if (eqIgnoreAsciiCase(headers[i].name, "cache-control")) {
            try parseCacheControlInto(alloc, headers[i].value, &dirs);
        }
        i += 1;
    }
    return dirs;
}

/// Computes expiration timestamp (Unix ms) from explicit freshness (`max-age` / `Expires`),
/// accounting for `Date` apparent age and `Age` header (RFC 9111 §4.2.1 & §4.2.3).
pub fn cacheExpiresAtUnixMs(
    now_ms: u64,
    max_age_seconds: u64?,
    expires_header_unix_ms: u64?,
    date_unix_ms: u64?,
    age_seconds: u64,
): u64? {
    if (max_age_seconds != null) {
        const apparent_age_ms: u64 = if (date_unix_ms != null)
            satSubU64(now_ms, date_unix_ms.?)
        else
            0;
        const response_age_ms = if (apparent_age_ms >= satMulU64(age_seconds, 1000))
            apparent_age_ms
        else
            satMulU64(age_seconds, 1000);
        const lifetime_ms = satMulU64(max_age_seconds.?, 1000);
        const freshness_ms = satSubU64(lifetime_ms, response_age_ms);
        return satAddU64(now_ms, freshness_ms);
    }
    if (expires_header_unix_ms != null) {
        if (date_unix_ms != null) {
            const lifetime_ms = satSubU64(expires_header_unix_ms.?, date_unix_ms.?);
            const apparent_age_ms = satSubU64(now_ms, date_unix_ms.?);
            const response_age_ms = if (apparent_age_ms >= satMulU64(age_seconds, 1000))
                apparent_age_ms
            else
                satMulU64(age_seconds, 1000);
            const remaining_ms = satSubU64(lifetime_ms, response_age_ms);
            return satAddU64(now_ms, remaining_ms);
        }
        return expires_header_unix_ms.?;
    }
    return null;
}

/// Computes RFC 9111 §4.2.2 heuristic freshness lifetime when no explicit `max-age` or `Expires`
/// is present: 10% of the time between `Date` (or `now_ms`) and `Last-Modified`.
pub fn cacheExpiresAtUnixMsHeuristic(
    now_ms: u64,
    date_unix_ms: u64?,
    last_modified_unix_ms: u64?,
    age_seconds: u64,
): u64? {
    if (last_modified_unix_ms == null) return null;
    const ref_ms = date_unix_ms ?? now_ms;
    if (ref_ms <= last_modified_unix_ms.?) return null;
    const diff_ms = ref_ms - last_modified_unix_ms.?;
    const heuristic_lifetime_ms = diff_ms / 10;
    if (heuristic_lifetime_ms == 0) return null;

    const apparent_age_ms = if (date_unix_ms != null) satSubU64(now_ms, date_unix_ms.?) else 0;
    const response_age_ms = if (apparent_age_ms >= satMulU64(age_seconds, 1000))
        apparent_age_ms
    else
        satMulU64(age_seconds, 1000);
    const remaining_ms = satSubU64(heuristic_lifetime_ms, response_age_ms);
    return satAddU64(now_ms, remaining_ms);
}

/// Parses response headers into an `HttpCacheResponsePolicy` at an explicit `now_ms`.
/// When `is_shared_cache` is true (default):
///   - `private` forbids storage
///   - `s-maxage` overrides `max-age`
/// When `is_shared_cache` is false (private browser cache):
///   - `private` is storable
///   - `s-maxage` is ignored in favor of `max-age`
/// When `allow_heuristic` is true, falls back to 10% `Last-Modified` heuristic if no explicit lifetime exists.
pub fn responseCachePolicyAt(
    alloc: std.mem.Allocator,
    headers: []const HeaderPair,
    now_ms: u64,
    is_shared_cache: bool,
    allow_heuristic: bool,
): HttpCacheResponsePolicy ! CacheError {
    let dirs = CacheControlDirectives.empty();
    let pragma_no_cache = false;
    let expires_header_unix_ms: u64? = null;
    let date_unix_ms: u64? = null;
    let last_modified_unix_ms: u64? = null;
    let age_seconds: u64 = 0;

    let i: usize = 0;
    while (i < headers.len) {
        const name = headers[i].name;
        const val = headers[i].value;
        if (eqIgnoreAsciiCase(name, "cache-control")) {
            try parseCacheControlInto(alloc, val, &dirs);
        } else if (eqIgnoreAsciiCase(name, "pragma")) {
            if (try requestPragmaRequiresValidation(alloc, val)) {
                pragma_no_cache = true;
            }
        } else if (eqIgnoreAsciiCase(name, "expires")) {
            const parsed = parseHttpDateUnixMs(val);
            if (parsed != null) {
                expires_header_unix_ms = parsed.?;
            } else {
                // RFC 9111 §5.3: invalid Expires date (e.g. "0" or "-1") represents already expired.
                expires_header_unix_ms = 0;
            }
        } else if (eqIgnoreAsciiCase(name, "date")) {
            const parsed = parseHttpDateUnixMs(val);
            if (parsed != null) date_unix_ms = parsed.?;
        } else if (eqIgnoreAsciiCase(name, "last-modified")) {
            const parsed = parseHttpDateUnixMs(val);
            if (parsed != null) last_modified_unix_ms = parsed.?;
        } else if (eqIgnoreAsciiCase(name, "age")) {
            const parsed = parseU64Strict(val);
            if (parsed != null) age_seconds = parsed.?;
        }
        i += 1;
    }

    let store = true;
    if (dirs.no_store) store = false;
    if (is_shared_cache && dirs.is_private) store = false;
    if (pragma_no_cache && dirs.max_age == null && dirs.s_maxage == null && !dirs.is_public) {
        store = false;
    }

    const effective_max_age: u64? = if (is_shared_cache && dirs.s_maxage != null)
        dirs.s_maxage
    else
        dirs.max_age;

    let expires_at: u64? = null;
    if (!dirs.no_cache) {
        expires_at = cacheExpiresAtUnixMs(
            now_ms,
            effective_max_age,
            expires_header_unix_ms,
            date_unix_ms,
            age_seconds,
        );
        if (expires_at == null && allow_heuristic) {
            expires_at = cacheExpiresAtUnixMsHeuristic(
                now_ms,
                date_unix_ms,
                last_modified_unix_ms,
                age_seconds,
            );
        }
    }

    let swr_until: u64? = null;
    if (expires_at != null && dirs.stale_while_revalidate != null && !dirs.must_revalidate) {
        swr_until = satAddU64(expires_at.?, satMulU64(dirs.stale_while_revalidate.?, 1000));
    }
    let sie_until: u64? = null;
    if (expires_at != null && dirs.stale_if_error != null) {
        sie_until = satAddU64(expires_at.?, satMulU64(dirs.stale_if_error.?, 1000));
    }

    return HttpCacheResponsePolicy{
        store: store,
        requires_validation: dirs.no_cache,
        expires_at_unix_ms: expires_at,
        stale_while_revalidate_until_ms: swr_until,
        stale_if_error_until_ms: sie_until,
        must_revalidate: dirs.must_revalidate || (is_shared_cache && dirs.proxy_revalidate),
        immutable: dirs.immutable,
        directives: dirs,
    };
}

/// Default conservative response cache policy (shared-cache semantics, wall-clock now).
pub fn responseCachePolicy(
    alloc: std.mem.Allocator,
    headers: []const HeaderPair,
): HttpCacheResponsePolicy ! CacheError {
    return responseCachePolicyAt(alloc, headers, unixNowMs(), true, false);
}

/// Returns true if HTTP status code is cacheable by default or explicit freshness (RFC 9111 §3).
pub fn cacheableResponseStatus(status: u16): bool {
    if (status >= 200 && status < 300) return true;
    return status == 301 || status == 302 || status == 303 || status == 307 || status == 308 ||
        status == 404 || status == 410;
}

/// Returns the response cache policy only when response parts are safe to store
/// before request-specific `Vary` matching is considered.
pub fn cacheableResponsePartsPolicy(
    alloc: std.mem.Allocator,
    request_url: string,
    final_url: string,
    status: u16,
    headers: []const HeaderPair,
    redirected: bool,
): HttpCacheResponsePolicy? ! CacheError {
    if (!cacheableResponseStatus(status) || redirected || !strEq(final_url, request_url)) {
        return null;
    }
    let i: usize = 0;
    while (i < headers.len) {
        if (eqIgnoreAsciiCase(headers[i].name, "set-cookie")) {
            return null;
        }
        i += 1;
    }
    const policy = try responseCachePolicy(alloc, headers);
    if (!policy.store) return null;
    return policy;
}

pub fn cachedResponseIsStaleAt(now_ms: u64, expires_at_unix_ms: u64?, force_validate: bool): bool {
    if (force_validate) return true;
    if (expires_at_unix_ms == null) return true;
    return now_ms >= expires_at_unix_ms.?;
}

pub fn cachedResponseIsStale(expires_at_unix_ms: u64?, force_validate: bool): bool {
    return cachedResponseIsStaleAt(unixNowMs(), expires_at_unix_ms, force_validate);
}

pub fn cachedResponseIsFreshImmutableAt(
    alloc: std.mem.Allocator,
    now_ms: u64,
    headers: []const HeaderPair,
    expires_at_unix_ms: u64?,
): bool ! CacheError {
    if (expires_at_unix_ms == null || now_ms >= expires_at_unix_ms.?) return false;
    const dirs = try parseCacheControlFromHeaders(alloc, headers);
    return dirs.immutable;
}

pub fn cachedResponseIsFreshImmutable(
    alloc: std.mem.Allocator,
    headers: []const HeaderPair,
    expires_at_unix_ms: u64?,
): bool ! CacheError {
    return cachedResponseIsFreshImmutableAt(alloc, unixNowMs(), headers, expires_at_unix_ms);
}

/// Checks if a stale cached response is still within its `stale-while-revalidate` window.
pub fn cachedResponseCanServeStaleWhileRevalidateAt(
    alloc: std.mem.Allocator,
    now_ms: u64,
    headers: []const HeaderPair,
    expires_at_unix_ms: u64?,
): bool ! CacheError {
    if (expires_at_unix_ms == null) return false;
    if (now_ms < expires_at_unix_ms.?) return false;
    const dirs = try parseCacheControlFromHeaders(alloc, headers);
    if (dirs.must_revalidate || dirs.no_cache || dirs.stale_while_revalidate == null) return false;
    const limit = satAddU64(expires_at_unix_ms.?, satMulU64(dirs.stale_while_revalidate.?, 1000));
    return now_ms < limit;
}

/// Checks if a stale cached response is eligible for `stale-if-error` fallback.
pub fn cachedResponseCanServeStaleIfErrorAt(
    alloc: std.mem.Allocator,
    now_ms: u64,
    headers: []const HeaderPair,
    expires_at_unix_ms: u64?,
): bool ! CacheError {
    if (expires_at_unix_ms == null) return false;
    if (now_ms < expires_at_unix_ms.?) return true;
    const dirs = try parseCacheControlFromHeaders(alloc, headers);
    if (dirs.stale_if_error == null) return false;
    const limit = satAddU64(expires_at_unix_ms.?, satMulU64(dirs.stale_if_error.?, 1000));
    return now_ms < limit;
}

/// Request `no-store` cannot be overridden by a revalidation directive in the same field.
pub fn requestCacheControlForbidsStorage(alloc: std.mem.Allocator, value: string): bool ! CacheError {
    const dirs = try parseCacheControl(alloc, value);
    return dirs.no_store;
}

/// Returns true if a request `Cache-Control` requires origin revalidation (`no-cache` or `max-age=0`).
pub fn requestCacheControlRequiresValidation(alloc: std.mem.Allocator, value: string): bool ! CacheError {
    const dirs = try parseCacheControl(alloc, value);
    if (dirs.no_cache) return true;
    if (dirs.max_age != null && dirs.max_age.? == 0) return true;
    return false;
}

/// Returns true if a request `Pragma` header contains `no-cache` outside quoted strings.
pub fn requestPragmaRequiresValidation(alloc: std.mem.Allocator, value: string): bool ! CacheError {
    const parts = try splitOutsideQuotedStrings(alloc, value, ',');
    defer alloc.free(parts);
    let i: usize = 0;
    while (i < parts.len) {
        if (eqIgnoreAsciiCase(trimAscii(parts[i]), "no-cache")) return true;
        i += 1;
    }
    return false;
}

pub fn requestHeaderRequiresValidation(
    alloc: std.mem.Allocator,
    name: string,
    value: string,
): bool ! CacheError {
    if (eqIgnoreAsciiCase(name, "cache-control")) {
        return requestCacheControlRequiresValidation(alloc, value);
    }
    if (eqIgnoreAsciiCase(name, "pragma")) {
        return requestPragmaRequiresValidation(alloc, value);
    }
    return false;
}

/// RFC 9111 §4.4: Non-safe HTTP methods (POST, PUT, DELETE, PATCH, etc.) trigger cache invalidation.
/// Safe methods (GET, HEAD, OPTIONS, TRACE) do not invalidate cached entries.
pub fn isUnsafeHttpMethod(method: string): bool {
    const m = trimAscii(method);
    if (m.len == 0) return false;
    if (eqIgnoreAsciiCase(m, "GET")) return false;
    if (eqIgnoreAsciiCase(m, "HEAD")) return false;
    if (eqIgnoreAsciiCase(m, "OPTIONS")) return false;
    if (eqIgnoreAsciiCase(m, "TRACE")) return false;
    return true;
}
