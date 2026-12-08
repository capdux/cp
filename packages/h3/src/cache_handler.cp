import { eqIgnoreCase, trim } from "cap:ascii";
import { H3Event, setResponseHeader, setResponseStatus, appendResponseHeader } from "./event.cp";
import { H3HandlerFn } from "./app.cp";
import { MemoryCacheStore, CacheEntry, computeEtag, handleCacheHeaders, CacheHeaderOptions, parseCacheControl } from "./cache.cp";
const std = @import("std");

pub struct CachedHandlerOptions {
    pub name: []const u8 = "default",
    pub group: []const u8 = "h3:handlers",
    pub max_age: i64 = 60,
    pub stale_max_age: i64 = 0,
    pub swr: bool = true,
    pub varies: []const []const u8 = [],
    pub should_bypass_cookies: bool = false,
}

pub enum CacheLookupStatus {
    Miss,
    HitFresh,
    HitStale,
    Bypass,
}

pub struct CacheExecutionResult {
    pub status: CacheLookupStatus = CacheLookupStatus.Miss,
    pub key: []u8 = "",
    pub etag: []u8 = "",

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.key.len > 0) allocator.free(_.key);
        if (_.etag.len > 0) allocator.free(_.etag);
        _.key = "";
        _.etag = "";
    }
}

/// Build a canonical cache key for an H3Event including method, path, query string, and Vary headers.
pub fn buildCacheKey(
    allocator: std.mem.Allocator,
    event: *const H3Event,
    opts: CachedHandlerOptions,
): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, opts.group);
    try out.append(allocator, ':');
    try out.appendSlice(allocator, opts.name);
    try out.append(allocator, ':');
    try out.appendSlice(allocator, event.req.method);
    try out.append(allocator, ':');
    try out.appendSlice(allocator, event.path());
    if (event.url.search.len > 0) {
        try out.appendSlice(allocator, event.url.search);
    }
    for (v of opts.varies) {
        try out.append(allocator, '|');
        try out.appendSlice(allocator, v);
        try out.append(allocator, '=');
        if (hv := event.req.headers.get(v)) {
            try out.appendSlice(allocator, trim(hv));
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Determine whether the request should bypass the cache (non-GET/HEAD, `no-cache`/`no-store`, or auth/cookies).
pub fn shouldBypassCache(event: *const H3Event, opts: CachedHandlerOptions): bool {
    if (!eqIgnoreCase(event.req.method, "GET") && !eqIgnoreCase(event.req.method, "HEAD")) {
        return true;
    }
    if (cc_hdr := event.req.headers.get("cache-control")) {
        const dir = parseCacheControl(cc_hdr);
        if (dir.no_store || dir.no_cache) return true;
    }
    if (opts.should_bypass_cookies && event.req.headers.get("cookie") != null) {
        return true;
    }
    return false;
}

/// Full SWR-capable cached event handler runner backed by `MemoryCacheStore`.
pub struct CachedEventHandler {
    pub store: *MemoryCacheStore,
    pub handler: H3HandlerFn,
    pub options: CachedHandlerOptions = CachedHandlerOptions{},

    pub static fn init(store: *MemoryCacheStore, handler: H3HandlerFn, options: CachedHandlerOptions): CachedEventHandler {
        return CachedEventHandler{
            store: store,
            handler: handler,
            options: options,
        };
    }

    pub fn execute(allocator: std.mem.Allocator, event: *H3Event, now_sec: i64): !CacheExecutionResult {
        const key = try buildCacheKey(allocator, event, _.options);
        errdefer allocator.free(key);

        if (shouldBypassCache(event, _.options)) {
            try _.handler(event, allocator);
            try setResponseHeader(event, allocator, "x-cache", "BYPASS");
            return CacheExecutionResult{
                status: CacheLookupStatus.Bypass,
                key: key,
                etag: "",
            };
        }

        // Check existing cache entry
        if (entry := _.store.get(key, now_sec)) {
            const fresh = _.store.isFresh(entry, now_sec);
            const etag_copy = try allocator.dupe(u8, entry.etag);
            errdefer allocator.free(etag_copy);

            for (v of _.options.varies) {
                try appendResponseHeader(event, allocator, "vary", v);
            }

            if (fresh) {
                try setResponseHeader(event, allocator, "x-cache", "HIT");
                const not_mod = try handleCacheHeaders(event, allocator, CacheHeaderOptions{
                    etag: entry.etag,
                    max_age: _.options.max_age,
                });
                if (!not_mod) {
                    try setResponseStatus(event, allocator, entry.status, null);
                    try setResponseHeader(event, allocator, "content-type", entry.content_type);
                    try event.setBody(allocator, entry.body);
                }
                return CacheExecutionResult{
                    status: CacheLookupStatus.HitFresh,
                    key: key,
                    etag: etag_copy,
                };
            }

            // Stale-while-revalidate hit: serve stale immediately if swr enabled
            if (_.options.swr) {
                try setResponseHeader(event, allocator, "x-cache", "STALE");
                try setResponseStatus(event, allocator, entry.status, null);
                try setResponseHeader(event, allocator, "content-type", entry.content_type);
                try setResponseHeader(event, allocator, "etag", entry.etag);
                try event.setBody(allocator, entry.body);
                return CacheExecutionResult{
                    status: CacheLookupStatus.HitStale,
                    key: key,
                    etag: etag_copy,
                };
            }
            allocator.free(etag_copy);
        }

        // Cache miss: invoke underlying handler and store result if 2xx
        try _.handler(event, allocator);
        try setResponseHeader(event, allocator, "x-cache", "MISS");
        for (v of _.options.varies) {
            try appendResponseHeader(event, allocator, "vary", v);
        }

        let etag_out: []u8 = "";
        if (event.res.status >= 200 && event.res.status < 300) {
            const ct = event.res.headers.get("content-type") orelse "text/plain; charset=utf-8";
            const swr_window = if (_.options.swr) (if (_.options.stale_max_age > 0) _.options.stale_max_age else _.options.max_age) else @as(i64, 0);
            try _.store.set(
                allocator,
                key,
                event.res.body,
                ct,
                event.res.status,
                now_sec,
                _.options.max_age,
                swr_window,
            );
            etag_out = try computeEtag(allocator, event.res.body, false);
            try setResponseHeader(event, allocator, "etag", etag_out);
            const cc = try std.fmt.allocPrint(allocator, "public, max-age={d}, s-maxage={d}", .{ _.options.max_age, _.options.max_age });
            defer allocator.free(cc);
            try setResponseHeader(event, allocator, "cache-control", cc);
        }

        return CacheExecutionResult{
            status: CacheLookupStatus.Miss,
            key: key,
            etag: etag_out,
        };
    }
}

/// Merge comma-separated `Vary` header values without duplicates (case-insensitive).
pub fn mergeVaryHeader(allocator: std.mem.Allocator, existing: []const u8, additions: []const []const u8): ![]u8 {
    let items = std.ArrayList([]const u8).empty;
    defer items.deinit(allocator);

    let it = std.mem.splitScalar(u8, existing, ',');
    while (part := it.next()) {
        const t = trim(part);
        if (t.len == 0) continue;
        if (std.mem.eql(u8, t, "*")) return try allocator.dupe(u8, "*");
        let seen = false;
        for (ex of items.items) {
            if (eqIgnoreCase(ex, t)) { seen = true; break; }
        }
        if (!seen) try items.append(allocator, t);
    }
    for (add of additions) {
        const t = trim(add);
        if (t.len == 0) continue;
        if (std.mem.eql(u8, t, "*")) return try allocator.dupe(u8, "*");
        let seen = false;
        for (ex of items.items) {
            if (eqIgnoreCase(ex, t)) { seen = true; break; }
        }
        if (!seen) try items.append(allocator, t);
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    for (i of 0..items.items.len) {
        const idx = @as(usize, @intCast(i));
        if (idx > 0) try out.appendSlice(allocator, ", ");
        try out.appendSlice(allocator, items.items[idx]);
    }
    return try out.toOwnedSlice(allocator);
}
