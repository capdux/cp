// Source: Absorbed and extended from /data/dev/capsurf/_ref/moli/moli-http-cache | Synced: 2026-12-03
// packages/http-cache/src/types.cp — Core data structures, error types, and ASCII/header helpers.

const std = @import("std");

pub const HTTP_CACHE_FORMAT_VERSION: u32 = 4;
pub const META_FILE_NAME: string = "meta.json";
pub const INDEX_FILE_NAME: string = "index.meta";

pub err CacheError {
    InvalidKey,
    ExceedsMaxBytes,
    InvalidMetadata,
    IoError,
    OutOfMemory,
    NotFound,
    InvalidRange,
    WriterAlreadyFinished,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum StorageMode {
    Memory,
    Disk,
}

/// A single HTTP header name/value pair.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HeaderPair {
    pub name: string,
    pub value: string,
}

/// Request header value captured for a `Vary` response header.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpCacheVaryHeader {
    pub name: string,
    pub value: string?,
}

/// Serializable metadata for one completed HTTP cache entry.
pub struct HttpCacheEntryMetadata {
    pub version: u32,
    pub request_url: string,
    pub final_url: string,
    pub status: u16,
    pub status_text: string?,
    pub headers: []const HeaderPair,
    pub stored_at_unix_ms: u64,
    pub last_used_at_unix_ms: u64,
    pub expires_at_unix_ms: u64?,
    pub vary_headers: []const HttpCacheVaryHeader,
    pub body_file: string,

    pub static fn init(
        request_url: string,
        final_url: string,
        status: u16,
        headers: []const HeaderPair,
        stored_at_unix_ms: u64,
        expires_at_unix_ms: u64?,
        vary_headers: []const HttpCacheVaryHeader,
    ): HttpCacheEntryMetadata {
        return HttpCacheEntryMetadata{
            version: HTTP_CACHE_FORMAT_VERSION,
            request_url: request_url,
            final_url: final_url,
            status: status,
            status_text: null,
            headers: headers,
            stored_at_unix_ms: stored_at_unix_ms,
            last_used_at_unix_ms: stored_at_unix_ms,
            expires_at_unix_ms: expires_at_unix_ms,
            vary_headers: vary_headers,
            body_file: "",
        };
    }

    pub fn withBodyFile(body_file: string): HttpCacheEntryMetadata {
        return HttpCacheEntryMetadata{
            version: _.version,
            request_url: _.request_url,
            final_url: _.final_url,
            status: _.status,
            status_text: _.status_text,
            headers: _.headers,
            stored_at_unix_ms: _.stored_at_unix_ms,
            last_used_at_unix_ms: _.last_used_at_unix_ms,
            expires_at_unix_ms: _.expires_at_unix_ms,
            vary_headers: _.vary_headers,
            body_file: body_file,
        };
    }
}

/// A completed cache entry loaded from memory or disk.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpCachedEntry {
    pub metadata: HttpCacheEntryMetadata,
    pub body: []const u8,
}

/// Lightweight metadata for one readable cache entry.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpCacheEntryInfo {
    pub key: string,
    pub variant_id: string,
    pub metadata: HttpCacheEntryMetadata,
    pub body_len: u64,
    pub entry_size_bytes: u64,
}

/// Size and readability summary for a cache store.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct HttpCacheStats {
    pub entry_count: usize,
    pub unreadable_entry_count: usize,
    pub total_bytes: u64,
    pub readable_body_bytes: u64,

    pub static fn zero(): HttpCacheStats {
        return HttpCacheStats{
            entry_count: 0,
            unreadable_entry_count: 0,
            total_bytes: 0,
            readable_body_bytes: 0,
        };
    }
}

/// Outcome of a cache lookup against RFC 9111 freshness & revalidation rules.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CacheLookupStatus {
    Miss,
    FreshHit,
    StaleWhileRevalidate,
    NeedsRevalidation,
    StaleIfErrorEligible,
}

@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CacheLookupResult {
    pub status: CacheLookupStatus,
    pub key: string,
    pub variant_id: string,
    pub entry: HttpCachedEntry?,
}

// ---------------------------------------------------------------------------
// Pure-CP ASCII & string utilities (zero external dependency)
// ---------------------------------------------------------------------------

pub fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

pub fn eqIgnoreAsciiCase(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
        i += 1;
    }
    return true;
}

pub fn strEq(a: string, b: string): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (a[i] != b[i]) return false;
        i += 1;
    }
    return true;
}

pub fn startsWith(s: string, prefix: string): bool {
    if (s.len < prefix.len) return false;
    return strEq(s[0..prefix.len], prefix);
}

pub fn endsWith(s: string, suffix: string): bool {
    if (s.len < suffix.len) return false;
    return strEq(s[s.len - suffix.len .. s.len], suffix);
}

pub fn isHttpWhitespace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

pub fn trimAscii(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isHttpWhitespace(s[start])) {
        start += 1;
    }
    while (end > start && isHttpWhitespace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

pub fn allocLowerAscii(alloc: std.mem.Allocator, s: string): ([]u8) ! CacheError {
    let out = unsafe { alloc.alloc(u8, s.len) } catch return CacheError.OutOfMemory;
    let i: usize = 0;
    while (i < s.len) {
        out[i] = toLowerAscii(s[i]);
        i += 1;
    }
    return out;
}

pub fn dupeStr(alloc: std.mem.Allocator, s: string): ([]u8) ! CacheError {
    return unsafe { alloc.dupe(u8, s) } catch return CacheError.OutOfMemory;
}

pub fn parseU64Strict(s: string): u64? {
    const trimmed = trimAscii(s);
    if (trimmed.len == 0) return null;
    let acc: u64 = 0;
    let i: usize = 0;
    while (i < trimmed.len) {
        const c = trimmed[i];
        if (c < '0' || c > '9') return null;
        const digit: u64 = @as(u64, c - '0');
        if (acc > (18446744073709551615 - digit) / 10) return null;
        acc = acc * 10 + digit;
        i += 1;
    }
    return acc;
}

pub fn satAddU64(a: u64, b: u64): u64 {
    if (a > 18446744073709551615 - b) return 18446744073709551615;
    return a + b;
}

pub fn satSubU64(a: u64, b: u64): u64 {
    if (a <= b) return 0;
    return a - b;
}

pub fn satMulU64(a: u64, b: u64): u64 {
    if (a == 0 || b == 0) return 0;
    if (a > 18446744073709551615 / b) return 18446744073709551615;
    return a * b;
}

/// Extract origin (`scheme://host[:port]`) from a URL string for origin-level invalidation.
pub fn extractUrlOrigin(raw_url: string): string? {
    let scheme_end: usize = 0;
    let found_scheme = false;
    let i: usize = 0;
    while (i + 2 < raw_url.len) {
        if (raw_url[i] == ':' && raw_url[i + 1] == '/' && raw_url[i + 2] == '/') {
            scheme_end = i;
            found_scheme = true;
            break;
        }
        i += 1;
    }
    if (!found_scheme || scheme_end == 0) return null;
    let auth_start = scheme_end + 3;
    let auth_end = auth_start;
    while (auth_end < raw_url.len) {
        const c = raw_url[auth_end];
        if (c == '/' || c == '?' || c == '#') break;
        auth_end += 1;
    }
    if (auth_end == auth_start) return null;
    return raw_url[0..auth_end];
}

pub fn urlOriginMatches(raw_url: string, target_origin: string): bool {
    const origin_opt = extractUrlOrigin(raw_url);
    if (origin_opt == null) return false;
    return eqIgnoreAsciiCase(origin_opt.?, target_origin);
}

/// Resolve a relative or absolute Location / Content-Location URL against a base URL.
pub fn resolveRelativeUrl(alloc: std.mem.Allocator, base_url: string, ref_url: string): ([]u8) ! CacheError {
    const trimmed = trimAscii(ref_url);
    if (trimmed.len == 0) return dupeStr(alloc, base_url);
    // Absolute URL with scheme://
    if (extractUrlOrigin(trimmed) != null) {
        return dupeStr(alloc, trimmed);
    }
    const base_origin = extractUrlOrigin(base_url) ?? return dupeStr(alloc, trimmed);
    if (trimmed[0] == '/') {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ base_origin, trimmed }) catch return CacheError.OutOfMemory;
    }
    // Relative path: strip after last '/' in base_url
    let last_slash = base_origin.len;
    let i: usize = base_origin.len;
    while (i < base_url.len) {
        if (base_url[i] == '?' || base_url[i] == '#') break;
        if (base_url[i] == '/') last_slash = i;
        i += 1;
    }
    const prefix = if (last_slash >= base_origin.len && last_slash < base_url.len && base_url[last_slash] == '/')
        base_url[0 .. last_slash + 1]
    else
        base_origin;
    if (prefix.len == base_origin.len) {
        return std.fmt.allocPrint(alloc, "{s}/{s}", .{ base_origin, trimmed }) catch return CacheError.OutOfMemory;
    }
    return std.fmt.allocPrint(alloc, "{s}{s}", .{ prefix, trimmed }) catch return CacheError.OutOfMemory;
}
