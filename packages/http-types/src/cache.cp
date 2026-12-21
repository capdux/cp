// HTTP Caching headers: Age, Expires, CacheControl, CacheDirective, ClearSiteData.
// Ported 1:1 from crates.io/http-types@2.12.0 src/cache/*.rs.

import { eqIgnoreCase } from "cap:ascii";
import { Headers, AGE, EXPIRES, CACHE_CONTROL, CLEAR_SITE_DATA } from "./headers.cp";
import { HttpDateTime, trimOws, parseU64, appendU64, parseQuotedString } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Age (from src/cache/age.rs)
// ============================================================================

/// The `Age` HTTP response header representing the time in seconds an object has been in a proxy cache.
pub struct Age {
    pub secs: u64,

    pub static fn init(secs_in: u64): Age {
        return Age { secs: secs_in };
    }

    pub static fn parse(raw: []const u8): Age? {
        const s = parseU64(raw) orelse return null;
        return Age { secs: s };
    }

    pub static fn fromHeaders(headers: *const Headers): Age? {
        const val = headers.getStr(AGE) orelse return null;
        return Age.parse(val);
    }

    pub fn seconds(): u64 {
        return _.secs;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try appendU64(allocator, &out, _.secs);
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(AGE, val);
    }
}

// ============================================================================
// Expires (from src/cache/expires.rs)
// ============================================================================

/// The `Expires` HTTP response header containing the date/time after which the response is stale.
pub struct Expires {
    pub date: HttpDateTime,

    pub static fn init(date: HttpDateTime): Expires {
        return Expires { date: date };
    }

    pub static fn parse(raw: []const u8): Expires? {
        const dt = HttpDateTime.parse(raw) orelse return null;
        return Expires { date: dt };
    }

    pub static fn fromHeaders(headers: *const Headers): Expires? {
        const val = headers.getStr(EXPIRES) orelse return null;
        return Expires.parse(val);
    }

    /// Returns `true` if `now` is after this `Expires` timestamp.
    pub fn isExpired(now: HttpDateTime): bool {
        return now.cmp(_.date) > 0;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let buf: [32]u8 = undefined;
        const s = _.date.formatImf(&buf);
        return unsafe { allocator.dupe(u8, s) };
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(EXPIRES, val);
    }
}

// ============================================================================
// CacheDirective & CacheControl (from src/cache/cache_control/*.rs)
// ============================================================================

/// Kind of HTTP `Cache-Control` directive per RFC 7234 & RFC 5861 / RFC 8246.
pub enum CacheDirectiveKind {
    MaxAge,
    MaxStale,
    MinFresh,
    NoCache,
    NoStore,
    NoTransform,
    OnlyIfCached,
    MustRevalidate,
    Public,
    Private,
    ProxyRevalidate,
    SMaxAge,
    Immutable,
    StaleWhileRevalidate,
    StaleIfError,
}

/// A single directive in a `Cache-Control` header (`http_types::cache::CacheDirective`).
pub struct CacheDirective {
    pub kind: CacheDirectiveKind,
    pub seconds: u64?,

    pub static fn maxAge(secs: u64): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.MaxAge, seconds: secs };
    }

    pub static fn maxStale(secs: u64?): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.MaxStale, seconds: secs };
    }

    pub static fn minFresh(secs: u64): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.MinFresh, seconds: secs };
    }

    pub static fn sMaxAge(secs: u64): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.SMaxAge, seconds: secs };
    }

    pub static fn staleWhileRevalidate(secs: u64): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.StaleWhileRevalidate, seconds: secs };
    }

    pub static fn staleIfError(secs: u64): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.StaleIfError, seconds: secs };
    }

    pub static fn noCache(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.NoCache, seconds: null };
    }

    pub static fn noStore(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.NoStore, seconds: null };
    }

    pub static fn noTransform(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.NoTransform, seconds: null };
    }

    pub static fn onlyIfCached(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.OnlyIfCached, seconds: null };
    }

    pub static fn mustRevalidate(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.MustRevalidate, seconds: null };
    }

    pub static fn publicDir(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.Public, seconds: null };
    }

    pub static fn privateDir(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.Private, seconds: null };
    }

    pub static fn proxyRevalidate(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.ProxyRevalidate, seconds: null };
    }

    pub static fn immutable(): CacheDirective {
        return CacheDirective { kind: CacheDirectiveKind.Immutable, seconds: null };
    }

    /// Parse a single directive token (e.g. `"max-age=3600"`, `"no-cache"`, `"immutable"`).
    pub static fn parse(raw: []const u8): CacheDirective? {
        const s = trimOws(raw);
        if (s.len == 0) return null;
        let eq: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == '=') {
                eq = i;
                break;
            }
            i += 1;
        }
        const key = if (eq != null) trimOws(s[0..eq.?]) else s;
        const val_raw: ([]const u8)? = if (eq != null) trimOws(s[eq.? + 1 .. s.len]) else null;

        if (eqIgnoreCase(key, "max-age")) {
            const v = parseU64(val_raw orelse return null) orelse return null;
            return CacheDirective.maxAge(v);
        }
        if (eqIgnoreCase(key, "max-stale")) {
            if (val_raw == null) return CacheDirective.maxStale(null);
            const v = parseU64(val_raw.?) orelse return null;
            return CacheDirective.maxStale(v);
        }
        if (eqIgnoreCase(key, "min-fresh")) {
            const v = parseU64(val_raw orelse return null) orelse return null;
            return CacheDirective.minFresh(v);
        }
        if (eqIgnoreCase(key, "s-maxage")) {
            const v = parseU64(val_raw orelse return null) orelse return null;
            return CacheDirective.sMaxAge(v);
        }
        if (eqIgnoreCase(key, "stale-while-revalidate")) {
            const v = parseU64(val_raw orelse return null) orelse return null;
            return CacheDirective.staleWhileRevalidate(v);
        }
        if (eqIgnoreCase(key, "stale-if-error")) {
            const v = parseU64(val_raw orelse return null) orelse return null;
            return CacheDirective.staleIfError(v);
        }
        if (eqIgnoreCase(key, "no-cache")) return CacheDirective.noCache();
        if (eqIgnoreCase(key, "no-store")) return CacheDirective.noStore();
        if (eqIgnoreCase(key, "no-transform")) return CacheDirective.noTransform();
        if (eqIgnoreCase(key, "only-if-cached")) return CacheDirective.onlyIfCached();
        if (eqIgnoreCase(key, "must-revalidate")) return CacheDirective.mustRevalidate();
        if (eqIgnoreCase(key, "public")) return CacheDirective.publicDir();
        if (eqIgnoreCase(key, "private")) return CacheDirective.privateDir();
        if (eqIgnoreCase(key, "proxy-revalidate")) return CacheDirective.proxyRevalidate();
        if (eqIgnoreCase(key, "immutable")) return CacheDirective.immutable();
        return null;
    }

    /// Append this directive's wire representation into `out`.
    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        switch (_.kind) {
            CacheDirectiveKind.MaxAge => {
                try out.appendSlice(allocator, "max-age=");
                try appendU64(allocator, out, _.seconds ?? 0);
            },
            CacheDirectiveKind.MaxStale => {
                try out.appendSlice(allocator, "max-stale");
                if (_.seconds != null) {
                    try out.append(allocator, '=');
                    try appendU64(allocator, out, _.seconds.?);
                }
            },
            CacheDirectiveKind.MinFresh => {
                try out.appendSlice(allocator, "min-fresh=");
                try appendU64(allocator, out, _.seconds ?? 0);
            },
            CacheDirectiveKind.SMaxAge => {
                try out.appendSlice(allocator, "s-maxage=");
                try appendU64(allocator, out, _.seconds ?? 0);
            },
            CacheDirectiveKind.StaleWhileRevalidate => {
                try out.appendSlice(allocator, "stale-while-revalidate=");
                try appendU64(allocator, out, _.seconds ?? 0);
            },
            CacheDirectiveKind.StaleIfError => {
                try out.appendSlice(allocator, "stale-if-error=");
                try appendU64(allocator, out, _.seconds ?? 0);
            },
            CacheDirectiveKind.NoCache => try out.appendSlice(allocator, "no-cache"),
            CacheDirectiveKind.NoStore => try out.appendSlice(allocator, "no-store"),
            CacheDirectiveKind.NoTransform => try out.appendSlice(allocator, "no-transform"),
            CacheDirectiveKind.OnlyIfCached => try out.appendSlice(allocator, "only-if-cached"),
            CacheDirectiveKind.MustRevalidate => try out.appendSlice(allocator, "must-revalidate"),
            CacheDirectiveKind.Public => try out.appendSlice(allocator, "public"),
            CacheDirectiveKind.Private => try out.appendSlice(allocator, "private"),
            CacheDirectiveKind.ProxyRevalidate => try out.appendSlice(allocator, "proxy-revalidate"),
            CacheDirectiveKind.Immutable => try out.appendSlice(allocator, "immutable"),
        }
    }
}

/// The `Cache-Control` HTTP header (`http_types::cache::CacheControl`).
pub struct CacheControl {
    pub directives: std.ArrayList(CacheDirective),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): CacheControl {
        return CacheControl {
            directives: std.ArrayList(CacheDirective).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.directives.deinit(_.allocator);
    }

    pub fn push(*_, dir: CacheDirective): !void {
        try _.directives.append(_.allocator, dir);
    }

    pub fn len(): usize {
        return _.directives.items.len;
    }

    pub fn isEmpty(): bool {
        return _.directives.items.len == 0;
    }

    /// Return the `max-age` value in seconds if present.
    pub fn maxAge(): u64? {
        let i: usize = 0;
        while (i < _.directives.items.len) {
            if (_.directives.items[i].kind == CacheDirectiveKind.MaxAge) {
                return _.directives.items[i].seconds;
            }
            i += 1;
        }
        return null;
    }

    /// Check whether a specific `CacheDirectiveKind` is present.
    pub fn containsKind(k: CacheDirectiveKind): bool {
        let i: usize = 0;
        while (i < _.directives.items.len) {
            if (_.directives.items[i].kind == k) return true;
            i += 1;
        }
        return false;
    }

    /// Parse a comma-separated `Cache-Control` header string.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): CacheControl? {
        let cc = CacheControl.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const d = CacheDirective.parse(part) orelse {
                    cc.deinit();
                    return null;
                };
                cc.push(d) catch {
                    cc.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return cc;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): CacheControl? {
        const val = headers.getStr(CACHE_CONTROL) orelse return null;
        return CacheControl.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.directives.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.directives.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(CACHE_CONTROL, val);
    }
}

// ============================================================================
// ClearSiteData (from src/cache/clear_site_data/*.rs)
// ============================================================================

/// Directives for the `Clear-Site-Data` response header.
pub enum ClearSiteDataDirective {
    Cache,
    Cookies,
    Storage,
    ExecutionContexts,
    All,

    pub fn asQuotedStr(): []const u8 {
        switch (_) {
            ClearSiteDataDirective.Cache => return "\"cache\"",
            ClearSiteDataDirective.Cookies => return "\"cookies\"",
            ClearSiteDataDirective.Storage => return "\"storage\"",
            ClearSiteDataDirective.ExecutionContexts => return "\"executionContexts\"",
            ClearSiteDataDirective.All => return "\"*\"",
        }
    }

    pub static fn fromUnquoted(s: []const u8): ClearSiteDataDirective? {
        if (std.mem.eql(u8, s, "cache")) return ClearSiteDataDirective.Cache;
        if (std.mem.eql(u8, s, "cookies")) return ClearSiteDataDirective.Cookies;
        if (std.mem.eql(u8, s, "storage")) return ClearSiteDataDirective.Storage;
        if (std.mem.eql(u8, s, "executionContexts")) return ClearSiteDataDirective.ExecutionContexts;
        if (std.mem.eql(u8, s, "*")) return ClearSiteDataDirective.All;
        return null;
    }
}

/// The `Clear-Site-Data` HTTP response header (`http_types::cache::ClearSiteData`).
pub struct ClearSiteData {
    pub directives: std.ArrayList(ClearSiteDataDirective),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ClearSiteData {
        return ClearSiteData {
            directives: std.ArrayList(ClearSiteDataDirective).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.directives.deinit(_.allocator);
    }

    pub fn push(*_, dir: ClearSiteDataDirective): !void {
        if (!_.contains(dir)) {
            try _.directives.append(_.allocator, dir);
        }
    }

    pub fn contains(dir: ClearSiteDataDirective): bool {
        let i: usize = 0;
        while (i < _.directives.items.len) {
            if (_.directives.items[i] == dir) return true;
            i += 1;
        }
        return false;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): ClearSiteData? {
        let csd = ClearSiteData.init(allocator);
        const src = trimOws(raw);
        let pos: usize = 0;
        while (pos < src.len) {
            while (pos < src.len && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == ',')) {
                pos += 1;
            }
            if (pos >= src.len) break;
            let tmp = std.ArrayList(u8).empty;
            defer tmp.deinit(allocator);
            const after = parseQuotedString(allocator, src[pos..src.len], &tmp) orelse {
                csd.deinit();
                return null;
            };
            const d = ClearSiteDataDirective.fromUnquoted(tmp.items) orelse {
                csd.deinit();
                return null;
            };
            csd.push(d) catch {
                csd.deinit();
                return null;
            };
            pos = src.len - after.len;
        }
        return csd;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): ClearSiteData? {
        const val = headers.getStr(CLEAR_SITE_DATA) orelse return null;
        return ClearSiteData.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.directives.items.len) {
            if (i > 0) try out.appendSlice(", ");
            try out.appendSlice(_.directives.items[i].asQuotedStr());
            i += 1;
        }
        return out.toOwnedSlice();
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(CLEAR_SITE_DATA, val);
    }
}
