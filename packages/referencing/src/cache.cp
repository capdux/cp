// packages/referencing/src/cache.cp
// Resolved URI cache (`UriCache` and `SharedUriCache`) for fast repeated `$ref` resolution.

const std = @import("std");
import { RefError } from "./error.cp";
import { resolveAgainst as uriResolveAgainst, UriStringResult } from "./uri.cp";

/// Build a canonical composite cache key `"base\x00reference"`.
fn makeCacheKey(
    allocator: std.mem.Allocator,
    base: []const u8,
    reference: []const u8,
): ([]u8)! {
    let key = try unsafe { allocator.alloc(u8, base.len + 1 + reference.len) };
    std.mem.copyForwards(u8, key[0..base.len], base);
    key[base.len] = 0;
    std.mem.copyForwards(u8, key[base.len + 1..], reference);
    return key;
}

/// Result of a cached URI resolution (borrows the cached URI string on success).
pub struct CachedUriResult {
    ok: bool = true,
    uri: []const u8 = "",
    err: RefError = .{},

    pub static fn success(u: []const u8): CachedUriResult {
        return CachedUriResult{ ok: true, uri: u, err: RefError.none() };
    }

    pub static fn failure(e: RefError): CachedUriResult {
        return CachedUriResult{ ok: false, uri: "", err: e };
    }

    pub fn isOk(): bool {
        return _.ok;
    }

    pub fn isErr(): bool {
        return !_.ok;
    }
}

/// Single-threaded URI resolution cache mapping `(base_uri, reference)` -> resolved URI string.
pub struct UriCache {
    allocator: std.mem.Allocator,
    entries: std.StringHashMap([]const u8),
    hits: usize = 0,
    misses: usize = 0,

    pub static fn init(allocator: std.mem.Allocator): UriCache {
        return UriCache{
            allocator: allocator,
            entries: std.StringHashMap([]const u8).init(allocator),
            hits: 0,
            misses: 0,
        };
    }

    pub static fn withCapacity(allocator: std.mem.Allocator, capacity: usize): UriCache! {
        let map = std.StringHashMap([]const u8).init(allocator);
        try map.ensureTotalCapacity(capacity as u32);
        return UriCache{
            allocator: allocator,
            entries: map,
            hits: 0,
            misses: 0,
        };
    }

    pub fn deinit(*_) {
        let it = _.entries.iterator();
        while (kv := it.next()) {
            unsafe { _.allocator.free(kv.key_ptr.*); }
            unsafe { _.allocator.free(kv.value_ptr.*); }
        }
        _.entries.deinit();
    }

    pub fn len(): usize {
        return _.entries.count();
    }

    pub fn isEmpty(): bool {
        return _.entries.count() == 0;
    }

    pub fn clear(*_) {
        let it = _.entries.iterator();
        while (kv := it.next()) {
            unsafe { _.allocator.free(kv.key_ptr.*); }
            unsafe { _.allocator.free(kv.value_ptr.*); }
        }
        _.entries.clearRetainingCapacity();
        _.hits = 0;
        _.misses = 0;
    }

    /// Resolve `reference` against `base_uri`, returning a cached URI slice owned by this cache.
    pub fn resolveAgainst(*_, base_uri: []const u8, reference: []const u8): CachedUriResult {
        const key = makeCacheKey(_.allocator, base_uri, reference) catch {
            return CachedUriResult.failure(RefError.outOfMemory());
        };
        if (cached := _.entries.get(key)) {
            unsafe { _.allocator.free(key); }
            _.hits += 1;
            return CachedUriResult.success(cached);
        }

        _.misses += 1;
        const resolved = uriResolveAgainst(_.allocator, base_uri, reference);
        if (resolved.isErr()) {
            unsafe { _.allocator.free(key); }
            return CachedUriResult.failure(resolved.err);
        }

        _.entries.put(key, resolved.value) catch {
            unsafe { _.allocator.free(key); }
            unsafe { _.allocator.free(resolved.value); }
            return CachedUriResult.failure(RefError.outOfMemory());
        };
        return CachedUriResult.success(resolved.value);
    }

    /// Look up a pre-cached resolution without mutating the cache.
    pub fn get(base_uri: []const u8, reference: []const u8): ([]const u8)? {
        const key = makeCacheKey(_.allocator, base_uri, reference) catch return null;
        defer { unsafe { _.allocator.free(key); } }
        return _.entries.get(key);
    }

    pub fn clone(allocator: std.mem.Allocator): UriCache! {
        let out = try UriCache.withCapacity(allocator, _.entries.count());
        errdefer out.deinit();
        let it = _.entries.iterator();
        while (kv := it.next()) {
            const k = try unsafe { allocator.dupe(u8, kv.key_ptr.*) };
            errdefer { unsafe { allocator.free(k); } }
            const v = try unsafe { allocator.dupe(u8, kv.value_ptr.*) };
            errdefer { unsafe { allocator.free(v); } }
            try out.entries.put(k, v);
        }
        out.hits = _.hits;
        out.misses = _.misses;
        return out;
    }

    pub fn intoShared(self_val: UriCache): SharedUriCache {
        return SharedUriCache{
            inner: self_val,
        };
    }
}

/// Shared URI cache used by a prepared `Registry` for repeated lookups.
pub struct SharedUriCache {
    inner: UriCache,

    pub static fn init(allocator: std.mem.Allocator): SharedUriCache {
        return SharedUriCache{
            inner: UriCache.init(allocator),
        };
    }

    pub static fn fromCache(cache: UriCache): SharedUriCache {
        return SharedUriCache{
            inner: cache,
        };
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn hits(): usize {
        return _.inner.hits;
    }

    pub fn misses(): usize {
        return _.inner.misses;
    }

    /// Resolve `reference` against `base_uri` using the cache, allocating a fresh copy on miss
    /// when called through a read-only reference, or caching in-place via `resolveAgainstMut`.
    pub fn resolveAgainstMut(*_, base_uri: []const u8, reference: []const u8): CachedUriResult {
        return _.inner.resolveAgainst(base_uri, reference);
    }

    /// Read-only resolution: returns a newly allocated URI string (fast-path checks cache first).
    pub fn resolveAgainstAlloc(
        allocator: std.mem.Allocator,
        base_uri: []const u8,
        reference: []const u8,
    ): UriStringResult {
        if (cached := _.inner.get(base_uri, reference)) {
            const dup = unsafe { allocator.dupe(u8, cached) } catch return UriStringResult.failure(RefError.outOfMemory());
            return UriStringResult.success(dup);
        }
        return uriResolveAgainst(allocator, base_uri, reference);
    }

    pub fn clone(allocator: std.mem.Allocator): SharedUriCache! {
        const cloned = try _.inner.clone(allocator);
        return SharedUriCache{ inner: cloned };
    }
}
