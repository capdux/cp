import { eqIgnoreCase, trim } from "cap:ascii";
import { sha256 } from "cap:crypto";
import { H3Event, setResponseHeader } from "./event.cp";
import { sendNoContent } from "./response.cp";
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub struct CacheControlDirectives {
    pub public_cache: bool = false,
    pub private_cache: bool = false,
    pub no_cache: bool = false,
    pub no_store: bool = false,
    pub must_revalidate: bool = false,
    pub immutable: bool = false,
    pub max_age: i64? = null,
    pub s_maxage: i64? = null,
    pub stale_while_revalidate: i64? = null,
    pub stale_if_error: i64? = null,
}

pub fn parseCacheControl(header: []const u8): CacheControlDirectives {
    let dir = CacheControlDirectives{};
    let it = std.mem.splitScalar(u8, header, ',');
    while (part := it.next()) {
        const t = trim(part);
        if (t.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, t, '=')) {
            const k = trim(t[0..eq]);
            const v = trim(t[eq + 1 ..]);
            const iv: i64? = std.fmt.parseInt(i64, v, 10) catch null;
            if (eqIgnoreCase(k, "max-age")) dir.max_age = iv
            else if (eqIgnoreCase(k, "s-maxage")) dir.s_maxage = iv
            else if (eqIgnoreCase(k, "stale-while-revalidate")) dir.stale_while_revalidate = iv
            else if (eqIgnoreCase(k, "stale-if-error")) dir.stale_if_error = iv;
        } else {
            if (eqIgnoreCase(t, "public")) dir.public_cache = true
            else if (eqIgnoreCase(t, "private")) dir.private_cache = true
            else if (eqIgnoreCase(t, "no-cache")) dir.no_cache = true
            else if (eqIgnoreCase(t, "no-store")) dir.no_store = true
            else if (eqIgnoreCase(t, "must-revalidate")) dir.must_revalidate = true
            else if (eqIgnoreCase(t, "immutable")) dir.immutable = true;
        }
    }
    return dir;
}

pub fn formatCacheControl(allocator: std.mem.Allocator, dir: CacheControlDirectives): ![]u8 {
    let out = OwnedBytes.init(allocator);
    if (dir.public_cache) try appendDirective(&out, "public");
    if (dir.private_cache) try appendDirective(&out, "private");
    if (dir.no_cache) try appendDirective(&out, "no-cache");
    if (dir.no_store) try appendDirective(&out, "no-store");
    if (dir.must_revalidate) try appendDirective(&out, "must-revalidate");
    if (dir.immutable) try appendDirective(&out, "immutable");
    if (ma := dir.max_age) {
        let s = OwnedBytes.init(allocator);
        try s.appendFmt("max-age={d}", .{ma});
        try appendDirective(&out, s.items);
    }
    if (sma := dir.s_maxage) {
        let s = OwnedBytes.init(allocator);
        try s.appendFmt("s-maxage={d}", .{sma});
        try appendDirective(&out, s.items);
    }
    if (swr := dir.stale_while_revalidate) {
        let s = OwnedBytes.init(allocator);
        try s.appendFmt("stale-while-revalidate={d}", .{swr});
        try appendDirective(&out, s.items);
    }
    if (sie := dir.stale_if_error) {
        let s = OwnedBytes.init(allocator);
        try s.appendFmt("stale-if-error={d}", .{sie});
        try appendDirective(&out, s.items);
    }
    return try out.toOwnedSlice();
}

fn appendDirective(out: *OwnedBytes, part: []const u8): !void {
    if (out.items.len > 0) try out.appendSlice(", ");
    try out.appendSlice(part);
}

pub fn computeEtag(allocator: std.mem.Allocator, body: []const u8, weak: bool): ![]u8 {
    const digest_hex = sha256(body);
    const short_hex = if (digest_hex.len >= 16) digest_hex[0..16] else digest_hex;
    if (weak) {
        return try std.fmt.allocPrint(allocator, "W/\"{s}\"", .{short_hex});
    }
    return try std.fmt.allocPrint(allocator, "\"{s}\"", .{short_hex});
}

pub struct CacheHeaderOptions {
    pub etag: []const u8 = "",
    pub modified_time: []const u8 = "",
    pub max_age: i64? = null,
    pub cache_controls: []const u8 = "",
}

/// Apply HTTP cache headers (`Cache-Control`, `ETag`, `Last-Modified`) and check conditional
/// `If-None-Match` / `If-Modified-Since` headers. Returns `true` if 304 Not Modified was sent.
pub fn handleCacheHeaders(event: *H3Event, allocator: std.mem.Allocator, opts: CacheHeaderOptions): !bool {
    if (opts.cache_controls.len > 0) {
        try setResponseHeader(event, allocator, "cache-control", opts.cache_controls);
    } else if (ma := opts.max_age) {
        const cc = try std.fmt.allocPrint(allocator, "public, max-age={d}, s-maxage={d}", .{ ma, ma });
        defer { unsafe { allocator.free(cc); } }
        try setResponseHeader(event, allocator, "cache-control", cc);
    }
    if (opts.modified_time.len > 0) {
        try setResponseHeader(event, allocator, "last-modified", opts.modified_time);
    }
    if (opts.etag.len > 0) {
        try setResponseHeader(event, allocator, "etag", opts.etag);
        if (inm := event.req.headers.get("if-none-match")) {
            if (etagMatches(inm, opts.etag)) {
                try sendNoContent(event, allocator, 304);
                return true;
            }
        }
    }
    if (opts.modified_time.len > 0) {
        if (ims := event.req.headers.get("if-modified-since")) {
            if (std.mem.eql(u8, trim(ims), trim(opts.modified_time))) {
                try sendNoContent(event, allocator, 304);
                return true;
            }
        }
    }
    return false;
}

fn etagMatches(if_none_match: []const u8, etag: []const u8): bool {
    const trimmed = trim(if_none_match);
    if (std.mem.eql(u8, trimmed, "*")) return true;
    let it = std.mem.splitScalar(u8, trimmed, ',');
    while (cand := it.next()) {
        const c = stripWeakPrefix(trim(cand));
        const t = stripWeakPrefix(trim(etag));
        if (std.mem.eql(u8, c, t)) return true;
    }
    return false;
}

fn stripWeakPrefix(s: []const u8): []const u8 {
    if (s.len >= 2 && (s[0] == 'W' || s[0] == 'w') && s[1] == '/') return s[2..];
    return s;
}

pub struct CacheEntry {
    pub key: []u8 = "",
    pub body: []u8 = "",
    pub etag: []u8 = "",
    pub content_type: []u8 = "",
    pub status: u16 = 200,
    pub expires_at: i64 = 0,
    pub stale_until: i64 = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { allocator.free(_.key); }
        if (_.body.len > 0) unsafe { allocator.free(_.body); }
        if (_.etag.len > 0) unsafe { allocator.free(_.etag); }
        if (_.content_type.len > 0) unsafe { allocator.free(_.content_type); }
    }
}

pub struct MemoryCacheStore {
    pub entries: ManagedVec<CacheEntry>? = null,
    pub max_entries: usize = 512,

    pub static fn init(max_entries: usize): MemoryCacheStore {
        return MemoryCacheStore{
            entries: null,
            max_entries: if (max_entries == 0) 512 else max_entries,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.entries != null) {
            const entries = &_.entries.?;
            for (i of 0..entries.items.len) {
                entries.items[@as(usize, @intCast(i))].deinit(allocator);
            }
            entries.deinit();
            _.entries = null;
        }
    }

    pub fn set(
        *_,
        allocator: std.mem.Allocator,
        key: []const u8,
        body: []const u8,
        content_type: []const u8,
        status: u16,
        now_sec: i64,
        max_age_sec: i64,
        swr_sec: i64,
    ): !void {
        const etag = try computeEtag(allocator, body, false);
        errdefer { unsafe { allocator.free(etag); } }
        if (_.entries == null) _.entries = ManagedVec<CacheEntry>.init(allocator);
        const entries = &_.entries.?;
        for (i of 0..entries.items.len) {
            const idx = @as(usize, @intCast(i));
            if (std.mem.eql(u8, entries.items[idx].key, key)) {
                entries.items[idx].deinit(allocator);
                entries.items[idx] = CacheEntry{
                    key: try unsafe { allocator.dupe(u8, key) },
                    body: try unsafe { allocator.dupe(u8, body) },
                    etag: etag,
                    content_type: try unsafe { allocator.dupe(u8, content_type) },
                    status: status,
                    expires_at: now_sec + max_age_sec,
                    stale_until: now_sec + max_age_sec + swr_sec,
                };
                return;
            }
        }
        if (entries.items.len >= _.max_entries) {
            entries.items[0].deinit(allocator);
            * = entries.orderedRemove(0);
        }
        try entries.push(CacheEntry{
            key: try unsafe { allocator.dupe(u8, key) },
            body: try unsafe { allocator.dupe(u8, body) },
            etag: etag,
            content_type: try unsafe { allocator.dupe(u8, content_type) },
            status: status,
            expires_at: now_sec + max_age_sec,
            stale_until: now_sec + max_age_sec + swr_sec,
        });
    }

    pub fn get(key: []const u8, now_sec: i64): (*const CacheEntry)? {
        if (_.entries != null) {
            const entries = &_.entries.?;
            const items = entries.items;
            for (i of 0..items.len) {
                const idx = @as(usize, @intCast(i));
                if (std.mem.eql(u8, items[idx].key, key)) {
                    if (now_sec <= items[idx].stale_until) return &items[idx];
                    return null;
                }
            }
        }
        return null;
    }

    pub fn isFresh(entry: *const CacheEntry, now_sec: i64): bool {
        return now_sec <= entry.expires_at;
    }

    pub fn invalidate(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        if (_.entries != null) {
            const entries = &_.entries.?;
            for (i of 0..entries.items.len) {
                const idx = @as(usize, @intCast(i));
                if (std.mem.eql(u8, entries.items[idx].key, key)) {
                    entries.items[idx].deinit(allocator);
                    * = entries.orderedRemove(idx);
                    return true;
                }
            }
        }
        return false;
    }
}
