// packages/google-gax/src/etag_cache.cp
// Conditional HTTP ETag (`If-None-Match` / `If-Match` / `304 Not Modified`) cache for REST fallback & IAM.

const std = @import("std");
import { trim } from "cap:ascii";

/// Compare two HTTP ETags (supporting weak `W/"..."` and strong `"..."` forms per RFC 9110).
pub fn etagsMatch(aIn: string, bIn: string, weakComparison: bool): bool {
    let a = trim(aIn);
    let b = trim(bIn);
    if (a.len == 0 || b.len == 0) return false;
    const aWeak = std.mem.startsWith(u8, a, "W/");
    const bWeak = std.mem.startsWith(u8, b, "W/");
    if (!weakComparison && (aWeak || bWeak)) return false;
    if (aWeak) a = a[2..];
    if (bWeak) b = b[2..];
    return std.mem.eql(u8, a, b);
}

/// Strip weak prefix and surrounding quotes from an ETag value.
pub fn normalizeEtagToken(raw: string): string {
    let s = trim(raw);
    if (std.mem.startsWith(u8, s, "W/")) s = s[2..];
    if (s.len >= 2 && s[0] == '"' && s[s.len - 1] == '"') {
        s = s[1 .. s.len - 1];
    }
    return s;
}

/// Cached REST response entry keyed by canonical URL.
pub struct CachedEtagEntry {
    pub url: string = "";
    pub etag: string = "";
    pub body: string = "";
    pub storedAtMs: u64 = 0;
    pub ttlMs: u64 = 60000;
    pub hits: u64 = 0;

    pub fn isFresh(nowMs: u64): bool {
        if (_.ttlMs == 0) return true;
        return nowMs < _.storedAtMs + _.ttlMs;
    }
}

/// Bounded LRU-evicting HTTP ETag response cache for Google REST fallback calls.
pub struct EtagResponseCache {
    pub entries: std.ArrayListUnmanaged(CachedEtagEntry);
    pub maxEntries: usize;
    pub totalHits: u64;
    pub totalMisses: u64;
    pub totalNotModified: u64;

    pub static fn init(maxEntries: usize): EtagResponseCache {
        return EtagResponseCache{
            entries: .empty,
            maxEntries: if (maxEntries > 0) maxEntries else 128,
            totalHits: 0,
            totalMisses: 0,
            totalNotModified: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.entries.deinit(alloc);
    }

    pub fn put(*_, alloc: std.mem.Allocator, url: string, etag: string, body: string, nowMs: u64, ttlMs: u64): void! {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].url, url)) {
                _.entries.items[i].etag = etag;
                _.entries.items[i].body = body;
                _.entries.items[i].storedAtMs = nowMs;
                _.entries.items[i].ttlMs = ttlMs;
                return;
            }
            i += 1;
        }
        if (_.entries.items.len >= _.maxEntries) {
            * = _.entries.orderedRemove(0);
        }
        try _.entries.append(alloc, CachedEtagEntry{
            url: url,
            etag: etag,
            body: body,
            storedAtMs: nowMs,
            ttlMs: ttlMs,
        });
    }

    /// Return cached body if present and still fresh at `nowMs`.
    pub fn getFresh(*_, url: string, nowMs: u64): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].url, url)) {
                if (_.entries.items[i].isFresh(nowMs)) {
                    _.entries.items[i].hits += 1;
                    _.totalHits += 1;
                    return _.entries.items[i].body;
                }
                break;
            }
            i += 1;
        }
        _.totalMisses += 1;
        return null;
    }

    /// Retrieve stored ETag for conditional `If-None-Match` revalidation.
    pub fn getEtagFor(url: string): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].url, url)) {
                return _.entries.items[i].etag;
            }
            i += 1;
        }
        return null;
    }

    /// Refresh timestamp on HTTP `304 Not Modified` and return cached body.
    pub fn onNotModified(*_, url: string, nowMs: u64): string? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].url, url)) {
                _.entries.items[i].storedAtMs = nowMs;
                _.entries.items[i].hits += 1;
                _.totalNotModified += 1;
                return _.entries.items[i].body;
            }
            i += 1;
        }
        return null;
    }

    pub fn invalidate(*_, url: string): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].url, url)) {
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn size(): usize {
        return _.entries.items.len;
    }
}
