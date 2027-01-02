// packages/google-gax/src/etag_cache.cp
// Conditional HTTP ETag (`If-None-Match` / `If-Match` / `304 Not Modified`) cache for REST fallback & IAM.

const std = @import("std");
import { ManagedVec } from "cap:col";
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
    pub entries: ManagedVec<CachedEtagEntry>? = null;
    pub maxEntries: usize;
    pub totalHits: u64;
    pub totalMisses: u64;
    pub totalNotModified: u64;

    pub static fn init(maxEntries: usize): EtagResponseCache {
        return EtagResponseCache{
            entries: null,
            maxEntries: if (maxEntries > 0) maxEntries else 128,
            totalHits: 0,
            totalMisses: 0,
            totalNotModified: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.entries != null) {
            const v = &_.entries.?;
            v.deinit();
            _.entries = null;
        }
    }

    pub fn put(*_, alloc: std.mem.Allocator, url: string, etag: string, body: string, nowMs: u64, ttlMs: u64): void! {
        if (_.entries == null) {
            _.entries = ManagedVec<CachedEtagEntry>.init(alloc);
        }
        const v = &_.entries.?;
        const slice = v.asMutSlice();
        let i: usize = 0;
        while (i < slice.len) {
            if (std.mem.eql(u8, slice[i].url, url)) {
                slice[i].etag = etag;
                slice[i].body = body;
                slice[i].storedAtMs = nowMs;
                slice[i].ttlMs = ttlMs;
                return;
            }
            i += 1;
        }
        if (v.length() >= _.maxEntries) {
            * = v.orderedRemove(0);
        }
        try v.push(CachedEtagEntry{
            url: url,
            etag: etag,
            body: body,
            storedAtMs: nowMs,
            ttlMs: ttlMs,
        });
    }

    /// Return cached body if present and still fresh at `nowMs`.
    pub fn getFresh(*_, url: string, nowMs: u64): string? {
        if (_.entries != null) {
            const v = &_.entries.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].url, url)) {
                    if (slice[i].isFresh(nowMs)) {
                        slice[i].hits += 1;
                        _.totalHits += 1;
                        return slice[i].body;
                    }
                    break;
                }
                i += 1;
            }
        }
        _.totalMisses += 1;
        return null;
    }

    /// Retrieve stored ETag for conditional `If-None-Match` revalidation.
    pub fn getEtagFor(url: string): string? {
        if (_.entries != null) {
            const slice = _.entries.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].url, url)) {
                    return slice[i].etag;
                }
                i += 1;
            }
        }
        return null;
    }

    /// Refresh timestamp on HTTP `304 Not Modified` and return cached body.
    pub fn onNotModified(*_, url: string, nowMs: u64): string? {
        if (_.entries != null) {
            const v = &_.entries.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].url, url)) {
                    slice[i].storedAtMs = nowMs;
                    slice[i].hits += 1;
                    _.totalNotModified += 1;
                    return slice[i].body;
                }
                i += 1;
            }
        }
        return null;
    }

    pub fn invalidate(*_, url: string): bool {
        if (_.entries != null) {
            const v = &_.entries.?;
            const slice = v.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].url, url)) {
                    * = v.orderedRemove(i);
                    return true;
                }
                i += 1;
            }
        }
        return false;
    }

    pub fn size(): usize {
        if (_.entries != null) return _.entries.?.length();
        return 0;
    }
}
