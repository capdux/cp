// packages/msw/src/types.cp
// Core types, HTTP Headers/Request/Response abstractions, CookieStore,
// Multipart parser, Status messages, LifeCycleEvents, and shared utilities
// for npm/msw@3.0.10 pure-CP port.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    eqIgnoreCase,
    isSpace,
    isDigit,
    isAlpha,
    isAlnum,
    isHexDigit,
    hexVal,
    trim,
    startsWith,
    endsWith,
    toLowerByte,
    toUpperByte,
    findByte,
} from "cap:ascii";
import { bytesEq } from "cap:bin";

/// Unified error set for the MSW package.
pub const MswError = error {
    OutOfMemory,
    InvalidUrl,
    InvalidMethod,
    InvalidHeader,
    InvalidStatusCode,
    InvalidRedirectStatus,
    InvalidCookie,
    InvalidMultipart,
    InvalidJson,
    InvalidGraphQL,
    InvalidRegex,
    InvalidPattern,
    InvalidWebSocketUrl,
    InvalidWebSocketUpgrade,
    InvalidSseFrame,
    UnhandledRequest,
    ServerAlreadyListening,
    ServerNotListening,
    WorkerAlreadyStarted,
    WorkerNotStarted,
    InvalidWorkerScope,
    HandlerMismatch,
    PassthroughResponse,
    BypassRequest,
    ConnectionClosed,
    ClientNotFound,
};

/// Standard HTTP methods supported by MSW handlers.
pub enum HttpMethods: u8 {
    HEAD,
    GET,
    POST,
    PUT,
    PATCH,
    OPTIONS,
    DELETE,
    CONNECT,
    TRACE,
    ALL,

    pub static fn fromStr(s: []const u8): HttpMethods! {
        if (eqIgnoreCase(s, "HEAD")) return HttpMethods.HEAD;
        if (eqIgnoreCase(s, "GET")) return HttpMethods.GET;
        if (eqIgnoreCase(s, "POST")) return HttpMethods.POST;
        if (eqIgnoreCase(s, "PUT")) return HttpMethods.PUT;
        if (eqIgnoreCase(s, "PATCH")) return HttpMethods.PATCH;
        if (eqIgnoreCase(s, "OPTIONS")) return HttpMethods.OPTIONS;
        if (eqIgnoreCase(s, "DELETE")) return HttpMethods.DELETE;
        if (eqIgnoreCase(s, "CONNECT")) return HttpMethods.CONNECT;
        if (eqIgnoreCase(s, "TRACE")) return HttpMethods.TRACE;
        if (eqIgnoreCase(s, "ALL") || eqIgnoreCase(s, "*")) return HttpMethods.ALL;
        return error.InvalidMethod;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            HttpMethods.HEAD => "HEAD",
            HttpMethods.GET => "GET",
            HttpMethods.POST => "POST",
            HttpMethods.PUT => "PUT",
            HttpMethods.PATCH => "PATCH",
            HttpMethods.OPTIONS => "OPTIONS",
            HttpMethods.DELETE => "DELETE",
            HttpMethods.CONNECT => "CONNECT",
            HttpMethods.TRACE => "TRACE",
            HttpMethods.ALL => "ALL",
        };
    }

    pub fn isSafe(): bool {
        return switch (_) {
            HttpMethods.GET, HttpMethods.HEAD, HttpMethods.OPTIONS, HttpMethods.TRACE => true,
            else => false,
        };
    }

    pub fn isIdempotent(): bool {
        return switch (_) {
            HttpMethods.GET, HttpMethods.HEAD, HttpMethods.PUT, HttpMethods.DELETE, HttpMethods.OPTIONS, HttpMethods.TRACE => true,
            else => false,
        };
    }

    pub fn allowsBody(): bool {
        return switch (_) {
            HttpMethods.POST, HttpMethods.PUT, HttpMethods.PATCH, HttpMethods.DELETE, HttpMethods.OPTIONS => true,
            else => false,
        };
    }

    pub fn matchesStr(actual: []const u8): bool {
        if (_ == HttpMethods.ALL) return true;
        return eqIgnoreCase(_.asStr(), actual);
    }

    pub fn eq(other: HttpMethods): bool {
        return _ == other;
    }
}

/// Fetch API ResponseType classification.
pub enum ResponseType: u8 {
    Default,
    Basic,
    Cors,
    Error,
    Opaque,
    OpaqueRedirect,

    pub fn asStr(): []const u8 {
        return switch (_) {
            ResponseType.Default => "default",
            ResponseType.Basic => "basic",
            ResponseType.Cors => "cors",
            ResponseType.Error => "error",
            ResponseType.Opaque => "opaque",
            ResponseType.OpaqueRedirect => "opaqueredirect",
        };
    }

    pub static fn fromStr(s: []const u8): ResponseType {
        if (eqIgnoreCase(s, "basic")) return ResponseType.Basic;
        if (eqIgnoreCase(s, "cors")) return ResponseType.Cors;
        if (eqIgnoreCase(s, "error")) return ResponseType.Error;
        if (eqIgnoreCase(s, "opaque")) return ResponseType.Opaque;
        if (eqIgnoreCase(s, "opaqueredirect")) return ResponseType.OpaqueRedirect;
        return ResponseType.Default;
    }
}

/// Response delay modes matching MSW's `DelayMode` (`number | 'real' | 'infinite'`).
pub enum DelayModeKind: u8 {
    Exact,
    Real,
    Infinite,
}

/// Structured delay specification.
pub struct DelayMode {
    kind: DelayModeKind = DelayModeKind.Exact,
    duration_ms: u64 = 0,

    pub static fn exact(ms: u64): DelayMode {
        return DelayMode { kind: DelayModeKind.Exact, duration_ms: ms };
    }

    pub static fn real(): DelayMode {
        return DelayMode { kind: DelayModeKind.Real, duration_ms: 0 };
    }

    pub static fn infinite(): DelayMode {
        return DelayMode { kind: DelayModeKind.Infinite, duration_ms: 0 };
    }

    pub static fn fromStr(s: []const u8): DelayMode {
        if (eqIgnoreCase(s, "real")) return DelayMode.real();
        if (eqIgnoreCase(s, "infinite")) return DelayMode.infinite();
        const parsed = parseUintDecimal(s) ?? 0;
        return DelayMode.exact(parsed);
    }

    pub fn isInfinite(): bool {
        return _.kind == DelayModeKind.Infinite;
    }

    pub fn isReal(): bool {
        return _.kind == DelayModeKind.Real;
    }
}

/// Strategy for handling requests that do not match any registered handler.
pub enum UnhandledRequestStrategy: u8 {
    Bypass,
    Warn,
    Error,
    Custom,

    pub fn asStr(): []const u8 {
        return switch (_) {
            UnhandledRequestStrategy.Bypass => "bypass",
            UnhandledRequestStrategy.Warn => "warn",
            UnhandledRequestStrategy.Error => "error",
            UnhandledRequestStrategy.Custom => "custom",
        };
    }

    pub static fn fromStr(s: []const u8): UnhandledRequestStrategy {
        if (eqIgnoreCase(s, "bypass")) return UnhandledRequestStrategy.Bypass;
        if (eqIgnoreCase(s, "error")) return UnhandledRequestStrategy.Error;
        if (eqIgnoreCase(s, "custom")) return UnhandledRequestStrategy.Custom;
        return UnhandledRequestStrategy.Warn;
    }
}

/// Network ready state mirroring MSW v3 `NetworkReadyState`.
pub enum NetworkReadyState: u8 {
    Disabled,
    Enabled,

    pub fn asStr(): []const u8 {
        return switch (_) {
            NetworkReadyState.Disabled => "DISABLED",
            NetworkReadyState.Enabled => "ENABLED",
        };
    }
}

/// Single HTTP header name/value entry (owned).
pub struct HeaderEntry {
    name: []u8 = "",
    value: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.name = "";
        _.value = "";
    }

    pub fn clone(alloc: std.mem.Allocator): HeaderEntry! {
        const n = try unsafe { alloc.dupe(u8, _.name) };
        errdefer { unsafe { alloc.free(n); } }
        const v = try unsafe { alloc.dupe(u8, _.value) };
        return HeaderEntry { name: n, value: v };
    }
}

/// Case-insensitive HTTP Headers container mirroring Web Fetch `Headers`.
/// Preserves multiple `set-cookie` entries and combines duplicate regular headers with `, `.
pub struct MswHeaders {
    entries: std.ArrayListUnmanaged(HeaderEntry) = .empty,

    pub static fn init(): MswHeaders {
        return MswHeaders { entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): MswHeaders! {
        let out = MswHeaders.init();
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            const c = try _.entries.items[i].clone(alloc);
            try out.entries.append(alloc, c);
        }
        return out;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Returns true if a header with `name` (case-insensitive) exists.
    pub fn has(name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                return true;
            }
        }
        return false;
    }

    /// Returns the first value matching `name` (case-insensitive), or `null`.
    pub fn get(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    /// Collects all values matching `name` joined by `, ` (caller owns returned slice).
    pub fn getCombined(alloc: std.mem.Allocator, name: []const u8): ([]u8)?! {
        let buf = OwnedBytes.init(alloc);
        let found: bool = false;
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                if (found) {
                    try buf.appendSlice(", ");
                }
                try buf.appendSlice(_.entries.items[i].value);
                found = true;
            }
        }
        if (!found) {
            buf.deinit();
            return null;
        }
        return try buf.toOwnedSlice();
    }

    /// Sets header `name` to `value`, replacing any existing entries with the same name.
    pub fn set(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        _.delete(alloc, name);
        try _.append(alloc, name, value);
    }

    /// Appends a header entry. For non-`set-cookie` headers, if an entry already exists
    /// and `combine_duplicates` is desired, use `appendCombined`; `append` preserves entries
    /// so `set-cookie` and multi-value inspection remain lossless.
    pub fn append(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        const lower_name = try dupeLowercase(alloc, trim(name));
        errdefer { unsafe { alloc.free(lower_name); } }
        const trimmed_val = try unsafe { alloc.dupe(u8, trim(value)) };
        errdefer { unsafe { alloc.free(trimmed_val); } }
        try _.entries.append(alloc, HeaderEntry {
            name: lower_name,
            value: trimmed_val,
        });
    }

    /// Appends `value` to an existing header joined by `, ` (except `set-cookie`, which always adds a new entry).
    pub fn appendCombined(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        if (eqIgnoreCase(trim(name), "set-cookie")) {
            try _.append(alloc, name, value);
            return;
        }
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                const old = _.entries.items[i].value;
                const trimmed = trim(value);
                let joined = try unsafe { alloc.alloc(u8, old.len + 2 + trimmed.len) };
                std.mem.copyForwards(u8, joined[0..old.len], old);
                joined[old.len] = ',';
                joined[old.len + 1] = ' ';
                std.mem.copyForwards(u8, joined[old.len + 2 ..], trimmed);
                unsafe { alloc.free(old); }
                _.entries.items[i].value = joined;
                return;
            }
        }
        try _.append(alloc, name, value);
    }

    /// Deletes all entries matching `name` (case-insensitive).
    pub fn delete(*_, alloc: std.mem.Allocator, name: []const u8) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                let removed = _.entries.orderedRemove(i);
                removed.deinit(alloc);
            } else {
                i += 1;
            }
        }
    }

    /// Returns all `set-cookie` header values (borrowed slices).
    pub fn getSetCookie(alloc: std.mem.Allocator): ([][]const u8)! {
        let out: std.ArrayListUnmanaged([]const u8) = .empty;
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (eqIgnoreCase(_.entries.items[i].name, "set-cookie")) {
                try out.append(alloc, _.entries.items[i].value);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Serializes all headers as `name: value\r\n` lines.
    pub fn formatWire(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            try buf.appendSlice(_.entries.items[i].name);
            try buf.appendSlice(": ");
            try buf.appendSlice(_.entries.items[i].value);
            try buf.appendSlice("\r\n");
        }
        return try buf.toOwnedSlice();
    }

    /// Parses raw HTTP header block (`Name: Value\r\n...`) into MswHeaders.
    pub static fn parseRaw(alloc: std.mem.Allocator, raw: []const u8): MswHeaders! {
        let headers = MswHeaders.init();
        errdefer headers.deinit(alloc);
        let pos: usize = 0;
        while (pos < raw.len) {
            let line_end = pos;
            while (line_end < raw.len && raw[line_end] != '\n') : (line_end += 1) {}
            let line = raw[pos..line_end];
            if (line.len > 0 && line[line.len - 1] == '\r') {
                line = line[0 .. line.len - 1];
            }
            pos = if (line_end < raw.len) line_end + 1 else raw.len;
            const trimmed = trim(line);
            if (trimmed.len == 0) continue;
            if (colon := findByte(trimmed, ':', 0)) {
                const name = trim(trimmed[0..colon]);
                const val = trim(trimmed[colon + 1 ..]);
                if (name.len > 0) {
                    try headers.append(alloc, name, val);
                }
            }
        }
        return headers;
    }
}

/// Key-value pair used for PathParams, RequestQuery, and CookieMap.
pub struct StringPair {
    key: []u8 = "",
    value: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.key = "";
        _.value = "";
    }

    pub fn clone(alloc: std.mem.Allocator): StringPair! {
        const k = try unsafe { alloc.dupe(u8, _.key) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, _.value) };
        return StringPair { key: k, value: v };
    }
}

/// Extracted URL path parameters (e.g. `:id` -> `"42"`).
pub struct PathParams {
    items: std.ArrayListUnmanaged(StringPair) = .empty,

    pub static fn init(): PathParams {
        return PathParams { items: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): PathParams! {
        let out = PathParams.init();
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            try out.items.append(alloc, try _.items.items[i].clone(alloc));
        }
        return out;
    }

    pub fn set(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (bytesEq(_.items.items[i].key, key)) {
                const dup_v = try unsafe { alloc.dupe(u8, value) };
                if (_.items.items[i].value.len > 0) unsafe { alloc.free(_.items.items[i].value); }
                _.items.items[i].value = dup_v;
                return;
            }
        }
        const k = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        try _.items.append(alloc, StringPair { key: k, value: v });
    }

    pub fn append(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): void! {
        const k = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        try _.items.append(alloc, StringPair { key: k, value: v });
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (bytesEq(_.items.items[i].key, key)) {
                return _.items.items[i].value;
            }
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }
}

/// Result of matching a request URL against a handler path pattern.
pub struct MatchResult {
    matches: bool = false,
    params: PathParams = PathParams.init(),

    pub static fn noMatch(): MatchResult {
        return MatchResult {
            matches: false,
            params: PathParams.init(),
        };
    }

    pub static fn matched(params: PathParams): MatchResult {
        return MatchResult {
            matches: true,
            params: params,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.params.deinit(alloc);
    }
}

/// SameSite attribute for HTTP cookies.
pub enum CookieSameSite: u8 {
    None,
    Lax,
    Strict,

    pub fn asStr(): []const u8 {
        return switch (_) {
            CookieSameSite.None => "None",
            CookieSameSite.Lax => "Lax",
            CookieSameSite.Strict => "Strict",
        };
    }

    pub static fn fromStr(s: []const u8): CookieSameSite {
        if (eqIgnoreCase(s, "strict")) return CookieSameSite.Strict;
        if (eqIgnoreCase(s, "none")) return CookieSameSite.None;
        return CookieSameSite.Lax;
    }
}

/// Parsed HTTP Cookie record (RFC 6265).
pub struct MswCookie {
    name: []u8 = "",
    value: []u8 = "",
    domain: []u8 = "",
    path: []u8 = "",
    max_age: i64? = null,
    expires: []u8 = "",
    secure: bool = false,
    http_only: bool = false,
    same_site: CookieSameSite = CookieSameSite.Lax,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        if (_.domain.len > 0) unsafe { alloc.free(_.domain); }
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
        if (_.expires.len > 0) unsafe { alloc.free(_.expires); }
        _.name = "";
        _.value = "";
        _.domain = "";
        _.path = "";
        _.expires = "";
    }

    pub fn clone(alloc: std.mem.Allocator): MswCookie! {
        let out = MswCookie {
            max_age: _.max_age,
            secure: _.secure,
            http_only: _.http_only,
            same_site: _.same_site,
        };
        errdefer out.deinit(alloc);
        if (_.name.len > 0) out.name = try unsafe { alloc.dupe(u8, _.name) };
        if (_.value.len > 0) out.value = try unsafe { alloc.dupe(u8, _.value) };
        if (_.domain.len > 0) out.domain = try unsafe { alloc.dupe(u8, _.domain) };
        if (_.path.len > 0) out.path = try unsafe { alloc.dupe(u8, _.path) };
        if (_.expires.len > 0) out.expires = try unsafe { alloc.dupe(u8, _.expires) };
        return out;
    }

    /// Serializes this cookie as a `Set-Cookie` header value.
    pub fn formatSetCookie(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(_.name);
        try buf.appendByte('=');
        try buf.appendSlice(_.value);
        if (_.path.len > 0) {
            try buf.appendSlice("; Path=");
            try buf.appendSlice(_.path);
        }
        if (_.domain.len > 0) {
            try buf.appendSlice("; Domain=");
            try buf.appendSlice(_.domain);
        }
        if (ma := _.max_age) {
            try buf.appendSlice("; Max-Age=");
            try appendSignedInt(alloc, *buf, ma);
        }
        if (_.expires.len > 0) {
            try buf.appendSlice("; Expires=");
            try buf.appendSlice(_.expires);
        }
        if (_.secure) {
            try buf.appendSlice("; Secure");
        }
        if (_.http_only) {
            try buf.appendSlice("; HttpOnly");
        }
        try buf.appendSlice("; SameSite=");
        try buf.appendSlice(_.same_site.asStr());
        return try buf.toOwnedSlice();
    }

    /// Parses a `Set-Cookie` header value into an `MswCookie`.
    pub static fn parseSetCookie(alloc: std.mem.Allocator, header_val: []const u8): MswCookie! {
        let cookie = MswCookie {};
        errdefer cookie.deinit(alloc);

        let pos: usize = 0;
        let first: bool = true;
        while (pos <= header_val.len) {
            let semi = findByte(header_val, ';', pos) ?? header_val.len;
            const part = trim(header_val[pos..semi]);
            pos = if (semi < header_val.len) semi + 1 else header_val.len + 1;
            if (part.len == 0) continue;

            if (first) {
                first = false;
                if (eq_idx := findByte(part, '=', 0)) {
                    const cname = trim(part[0..eq_idx]);
                    const cval = trim(part[eq_idx + 1 ..]);
                    if (cname.len == 0) return error.InvalidCookie;
                    cookie.name = try unsafe { alloc.dupe(u8, cname) };
                    cookie.value = try unsafe { alloc.dupe(u8, cval) };
                } else {
                    return error.InvalidCookie;
                }
            } else {
                if (eq_idx := findByte(part, '=', 0)) {
                    const attr_name = trim(part[0..eq_idx]);
                    const attr_val = trim(part[eq_idx + 1 ..]);
                    if (eqIgnoreCase(attr_name, "path")) {
                        if (cookie.path.len > 0) unsafe { alloc.free(cookie.path); }
                        cookie.path = try unsafe { alloc.dupe(u8, attr_val) };
                    } else if (eqIgnoreCase(attr_name, "domain")) {
                        if (cookie.domain.len > 0) unsafe { alloc.free(cookie.domain); }
                        cookie.domain = try unsafe { alloc.dupe(u8, attr_val) };
                    } else if (eqIgnoreCase(attr_name, "max-age")) {
                        cookie.max_age = parseIntDecimal(attr_val);
                    } else if (eqIgnoreCase(attr_name, "expires")) {
                        if (cookie.expires.len > 0) unsafe { alloc.free(cookie.expires); }
                        cookie.expires = try unsafe { alloc.dupe(u8, attr_val) };
                    } else if (eqIgnoreCase(attr_name, "samesite")) {
                        cookie.same_site = CookieSameSite.fromStr(attr_val);
                    }
                } else {
                    if (eqIgnoreCase(part, "secure")) {
                        cookie.secure = true;
                    } else if (eqIgnoreCase(part, "httponly")) {
                        cookie.http_only = true;
                    }
                }
            }
        }
        if (cookie.name.len == 0) return error.InvalidCookie;
        return cookie;
    }
}

/// Simple request cookie map (name -> value).
pub struct CookieMap {
    items: std.ArrayListUnmanaged(StringPair) = .empty,

    pub static fn init(): CookieMap {
        return CookieMap { items: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            _.items.items[i].deinit(alloc);
        }
        _.items.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): CookieMap! {
        let out = CookieMap.init();
        errdefer out.deinit(alloc);
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            try out.items.append(alloc, try _.items.items[i].clone(alloc));
        }
        return out;
    }

    pub fn set(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (bytesEq(_.items.items[i].key, name)) {
                const dup_v = try unsafe { alloc.dupe(u8, value) };
                if (_.items.items[i].value.len > 0) unsafe { alloc.free(_.items.items[i].value); }
                _.items.items[i].value = dup_v;
                return;
            }
        }
        const k = try unsafe { alloc.dupe(u8, name) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        try _.items.append(alloc, StringPair { key: k, value: v });
    }

    pub fn get(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.items.items.len) : (i += 1) {
            if (bytesEq(_.items.items[i].key, name)) {
                return _.items.items[i].value;
            }
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn count(): usize {
        return _.items.items.len;
    }

    /// Parses an HTTP `Cookie` request header (`a=1; b=2`) into a `CookieMap`.
    pub static fn parseCookieHeader(alloc: std.mem.Allocator, header_val: []const u8): CookieMap! {
        let map = CookieMap.init();
        errdefer map.deinit(alloc);
        let pos: usize = 0;
        while (pos < header_val.len) {
            const semi = findByte(header_val, ';', pos) ?? header_val.len;
            const part = trim(header_val[pos..semi]);
            pos = if (semi < header_val.len) semi + 1 else header_val.len;
            if (part.len == 0) continue;
            if (eq_idx := findByte(part, '=', 0)) {
                const k = trim(part[0..eq_idx]);
                const v = trim(part[eq_idx + 1 ..]);
                if (k.len > 0) {
                    try map.set(alloc, k, v);
                }
            }
        }
        return map;
    }
}

/// Virtual cookie jar mirroring `@mswjs/cookies` / `core/utils/cookie-store.ts`.
pub struct CookieStore {
    cookies: std.ArrayListUnmanaged(MswCookie) = .empty,

    pub static fn init(): CookieStore {
        return CookieStore { cookies: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.cookies.items.len) : (i += 1) {
            _.cookies.items[i].deinit(alloc);
        }
        _.cookies.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.cookies.items.len) : (i += 1) {
            _.cookies.items[i].deinit(alloc);
        }
        _.cookies.clearRetainingCapacity();
    }

    pub fn count(): usize {
        return _.cookies.items.len;
    }

    /// Adds or replaces a cookie in the store. If `max_age <= 0`, removes any matching cookie.
    pub fn set(*_, alloc: std.mem.Allocator, cookie: MswCookie): void! {
        let owned = try cookie.clone(alloc);
        errdefer owned.deinit(alloc);

        // Remove expired/deleted cookies when Max-Age <= 0
        if (ma := owned.max_age) {
            if (ma <= 0) {
                _.delete(alloc, owned.name, owned.domain, owned.path);
                owned.deinit(alloc);
                return;
            }
        }

        let i: usize = 0;
        while (i < _.cookies.items.len) : (i += 1) {
            const existing = _.cookies.items[i];
            if (bytesEq(existing.name, owned.name) &&
                eqIgnoreCase(existing.domain, owned.domain) &&
                bytesEq(existing.path, owned.path))
            {
                _.cookies.items[i].deinit(alloc);
                _.cookies.items[i] = owned;
                return;
            }
        }
        try _.cookies.append(alloc, owned);
    }

    /// Parses and stores a `Set-Cookie` header value with optional default domain/path.
    pub fn addFromSetCookieHeader(
        *_,
        alloc: std.mem.Allocator,
        set_cookie_header: []const u8,
        default_domain: []const u8,
        default_path: []const u8,
    ): void! {
        let cookie = try MswCookie.parseSetCookie(alloc, set_cookie_header);
        defer cookie.deinit(alloc);
        if (cookie.domain.len == 0 && default_domain.len > 0) {
            cookie.domain = try unsafe { alloc.dupe(u8, default_domain) };
        }
        if (cookie.path.len == 0) {
            cookie.path = try unsafe { alloc.dupe(u8, if (default_path.len > 0) default_path else "/") };
        }
        try _.set(alloc, cookie);
    }

    /// Removes matching cookies from the store.
    pub fn delete(*_, alloc: std.mem.Allocator, name: []const u8, domain: []const u8, path: []const u8) {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            const c = _.cookies.items[i];
            const domain_ok = domain.len == 0 || eqIgnoreCase(c.domain, domain);
            const path_ok = path.len == 0 || bytesEq(c.path, path);
            if (bytesEq(c.name, name) && domain_ok && path_ok) {
                let removed = _.cookies.orderedRemove(i);
                removed.deinit(alloc);
            } else {
                i += 1;
            }
        }
    }

    /// Collects all stored cookies matching `host`, `path`, and `is_secure`.
    pub fn getForRequest(
        alloc: std.mem.Allocator,
        host: []const u8,
        path: []const u8,
        is_secure: bool,
    ): CookieMap! {
        let map = CookieMap.init();
        errdefer map.deinit(alloc);
        let i: usize = 0;
        while (i < _.cookies.items.len) : (i += 1) {
            const c = _.cookies.items[i];
            if (c.secure && !is_secure) continue;
            if (!cookieDomainMatches(host, c.domain)) continue;
            if (!cookiePathMatches(path, c.path)) continue;
            try map.set(alloc, c.name, c.value);
        }
        return map;
    }

    /// Stores all `Set-Cookie` headers from `response` into this cookie store.
    pub fn storeResponseCookies(
        *_,
        alloc: std.mem.Allocator,
        request_host: []const u8,
        request_path: []const u8,
        response: *const MswResponse,
    ): void! {
        let i: usize = 0;
        while (i < response.headers.entries.items.len) : (i += 1) {
            const h = response.headers.entries.items[i];
            if (eqIgnoreCase(h.name, "set-cookie")) {
                _.addFromSetCookieHeader(alloc, h.value, request_host, request_path) catch {};
            }
        }
    }
}

/// Checks RFC 6265 domain matching between request `host` and `cookie_domain`.
pub fn cookieDomainMatches(host: []const u8, cookie_domain: []const u8): bool {
    if (cookie_domain.len == 0) return true;
    let cd = cookie_domain;
    if (cd.len > 0 && cd[0] == '.') {
        cd = cd[1..];
    }
    if (eqIgnoreCase(host, cd)) return true;
    if (host.len > cd.len) {
        const suffix_start = host.len - cd.len;
        if (host[suffix_start - 1] == '.' && eqIgnoreCase(host[suffix_start..], cd)) {
            return true;
        }
    }
    return false;
}

/// Checks RFC 6265 path matching between request `req_path` and `cookie_path`.
pub fn cookiePathMatches(req_path: []const u8, cookie_path: []const u8): bool {
    if (cookie_path.len == 0 || bytesEq(cookie_path, "/")) return true;
    if (bytesEq(req_path, cookie_path)) return true;
    if (startsWith(req_path, cookie_path)) {
        if (cookie_path[cookie_path.len - 1] == '/') return true;
        if (req_path.len > cookie_path.len && req_path[cookie_path.len] == '/') return true;
    }
    return false;
}

/// Request credentials mode mirroring Fetch API `RequestCredentials`.
pub enum RequestCredentials: u8 {
    Omit,
    SameOrigin,
    Include,

    pub fn asStr(): []const u8 {
        return switch (_) {
            RequestCredentials.Omit => "omit",
            RequestCredentials.SameOrigin => "same-origin",
            RequestCredentials.Include => "include",
        };
    }
}

/// Mocked HTTP Request representation mirroring Web Fetch `Request`.
pub struct MswRequest {
    method: []u8 = "",
    url: []u8 = "",
    headers: MswHeaders = MswHeaders.init(),
    body: []u8 = "",
    credentials: RequestCredentials = RequestCredentials.SameOrigin,
    destination: []u8 = "",
    referrer: []u8 = "",
    keepalive: bool = false,

    pub static fn init(alloc: std.mem.Allocator, method: []const u8, url: []const u8): MswRequest! {
        const m = try dupeUppercase(alloc, method);
        errdefer { unsafe { alloc.free(m); } }
        const u = try unsafe { alloc.dupe(u8, url) };
        return MswRequest {
            method: m,
            url: u,
            headers: MswHeaders.init(),
            body: "",
            credentials: RequestCredentials.SameOrigin,
            destination: "",
            referrer: "",
            keepalive: false,
        };
    }

    pub static fn initWithBody(
        alloc: std.mem.Allocator,
        method: []const u8,
        url: []const u8,
        body: []const u8,
    ): MswRequest! {
        let req = try MswRequest.init(alloc, method, url);
        errdefer req.deinit(alloc);
        if (body.len > 0) {
            req.body = try unsafe { alloc.dupe(u8, body) };
        }
        return req;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        if (_.destination.len > 0) unsafe { alloc.free(_.destination); }
        if (_.referrer.len > 0) unsafe { alloc.free(_.referrer); }
        _.headers.deinit(alloc);
        _.method = "";
        _.url = "";
        _.body = "";
        _.destination = "";
        _.referrer = "";
    }

    pub fn clone(alloc: std.mem.Allocator): MswRequest! {
        let out = MswRequest {
            credentials: _.credentials,
            keepalive: _.keepalive,
        };
        errdefer out.deinit(alloc);
        if (_.method.len > 0) out.method = try unsafe { alloc.dupe(u8, _.method) };
        if (_.url.len > 0) out.url = try unsafe { alloc.dupe(u8, _.url) };
        if (_.body.len > 0) out.body = try unsafe { alloc.dupe(u8, _.body) };
        if (_.destination.len > 0) out.destination = try unsafe { alloc.dupe(u8, _.destination) };
        if (_.referrer.len > 0) out.referrer = try unsafe { alloc.dupe(u8, _.referrer) };
        out.headers = try _.headers.clone(alloc);
        return out;
    }

    pub fn setHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        try _.headers.set(alloc, name, value);
    }

    pub fn appendHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        try _.headers.append(alloc, name, value);
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        return _.headers.get(name);
    }

    pub fn hasHeader(name: []const u8): bool {
        return _.headers.has(name);
    }

    pub fn setBody(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        const dup = try unsafe { alloc.dupe(u8, data) };
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        _.body = dup;
    }

    pub fn setDestination(*_, alloc: std.mem.Allocator, dest: []const u8): void! {
        const dup = try unsafe { alloc.dupe(u8, dest) };
        if (_.destination.len > 0) unsafe { alloc.free(_.destination); }
        _.destination = dup;
    }

    pub fn text(): []const u8 {
        return _.body;
    }

    pub fn bytes(): []const u8 {
        return _.body;
    }

    /// Extracts all cookies from the `Cookie` request header.
    pub fn getCookies(alloc: std.mem.Allocator): CookieMap! {
        if (cookie_hdr := _.headers.get("cookie")) {
            return CookieMap.parseCookieHeader(alloc, cookie_hdr);
        }
        return CookieMap.init();
    }

    /// Returns true if this request was created via `bypass(request)`.
    pub fn isBypassed(): bool {
        if (val := _.headers.get("x-msw-intention")) {
            return eqIgnoreCase(val, "bypass");
        }
        return false;
    }

    /// Serializes request summary for MSW logging.
    pub fn serializeForLog(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(_.method);
        try buf.appendByte(' ');
        try buf.appendSlice(_.url);
        return try buf.toOwnedSlice();
    }
}

/// Initialization options for constructing an `MswResponse` / `HttpResponse`.
pub struct HttpResponseInit {
    status: u16 = 200,
    status_text: []const u8 = "",
    response_type: ResponseType = ResponseType.Default,
    headers: MswHeaders? = null,
}

/// Mocked HTTP Response representation mirroring `HttpResponse` / Fetch `Response`.
pub struct MswResponse {
    status: u16 = 200,
    status_text: []u8 = "",
    headers: MswHeaders = MswHeaders.init(),
    body: []u8 = "",
    response_type: ResponseType = ResponseType.Default,
    is_passthrough: bool = false,
    is_network_error: bool = false,
    is_default_content_type: bool = false,
    delay_ms: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator, status: u16, body: []const u8): MswResponse! {
        const reason = getHttpStatusMessage(status);
        const st = try unsafe { alloc.dupe(u8, reason) };
        errdefer { unsafe { alloc.free(st); } }
        const b: []u8 = if (body.len > 0) try unsafe { alloc.dupe(u8, body) } else &.{};
        return MswResponse {
            status: status,
            status_text: st,
            headers: MswHeaders.init(),
            body: b,
            response_type: ResponseType.Default,
            is_passthrough: false,
            is_network_error: false,
            is_default_content_type: false,
            delay_ms: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.status_text.len > 0) unsafe { alloc.free(_.status_text); }
        if (_.body.len > 0) unsafe { alloc.free(_.body); }
        _.headers.deinit(alloc);
        _.status_text = "";
        _.body = "";
    }

    pub fn clone(alloc: std.mem.Allocator): MswResponse! {
        let out = MswResponse {
            status: _.status,
            response_type: _.response_type,
            is_passthrough: _.is_passthrough,
            is_network_error: _.is_network_error,
            is_default_content_type: _.is_default_content_type,
            delay_ms: _.delay_ms,
        };
        errdefer out.deinit(alloc);
        if (_.status_text.len > 0) out.status_text = try unsafe { alloc.dupe(u8, _.status_text) };
        if (_.body.len > 0) out.body = try unsafe { alloc.dupe(u8, _.body) };
        out.headers = try _.headers.clone(alloc);
        return out;
    }

    pub fn ok(): bool {
        return _.status >= 200 && _.status < 300;
    }

    pub fn redirected(): bool {
        return _.status == 301 || _.status == 302 || _.status == 303 || _.status == 307 || _.status == 308;
    }

    pub fn text(): []const u8 {
        return _.body;
    }

    pub fn bytes(): []const u8 {
        return _.body;
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        return _.headers.get(name);
    }

    pub fn hasHeader(name: []const u8): bool {
        return _.headers.has(name);
    }

    pub fn setHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        try _.headers.set(alloc, name, value);
    }

    pub fn appendHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        try _.headers.append(alloc, name, value);
    }

    pub fn setStatusText(*_, alloc: std.mem.Allocator, text_val: []const u8): void! {
        const dup = try unsafe { alloc.dupe(u8, text_val) };
        if (_.status_text.len > 0) unsafe { alloc.free(_.status_text); }
        _.status_text = dup;
    }

    pub fn serializeForLog(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        try appendUint(alloc, *buf, _.status);
        if (_.status_text.len > 0) {
            try buf.appendByte(' ');
            try buf.appendSlice(_.status_text);
        }
        return try buf.toOwnedSlice();
    }
}

/// Accepted MIME type parsed from an `Accept` header (ordered by quality factor).
pub struct AcceptedMimeType {
    mime_type: []u8 = "",
    quality: f64 = 1.0,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.mime_type.len > 0) unsafe { alloc.free(_.mime_type); }
        _.mime_type = "";
    }
}

/// Parses an HTTP `Accept` header into a list of MIME types sorted by descending quality.
/// Mirrors `core/utils/request/get-all-accepted-mime-types.ts`.
pub fn getAllAcceptedMimeTypes(alloc: std.mem.Allocator, accept_header: []const u8): ([]AcceptedMimeType)! {
    let list: std.ArrayListUnmanaged(AcceptedMimeType) = .empty;
    errdefer {
        let j: usize = 0;
        while (j < list.items.len) : (j += 1) {
            list.items[j].deinit(alloc);
        }
        list.deinit(alloc);
    }

    let pos: usize = 0;
    while (pos < accept_header.len) {
        const comma = findByte(accept_header, ',', pos) ?? accept_header.len;
        const part = trim(accept_header[pos..comma]);
        pos = if (comma < accept_header.len) comma + 1 else accept_header.len;
        if (part.len == 0) continue;

        let mime_part = part;
        let q: f64 = 1.0;
        if (semi := findByte(part, ';', 0)) {
            mime_part = trim(part[0..semi]);
            const params = part[semi + 1 ..];
            if (q_val := extractQFactor(params)) {
                q = q_val;
            }
        }
        if (mime_part.len > 0) {
            const dup = try unsafe { alloc.dupe(u8, mime_part) };
            try list.append(alloc, AcceptedMimeType { mime_type: dup, quality: q });
        }
    }

    // Insertion sort descending by quality
    let i: usize = 1;
    while (i < list.items.len) : (i += 1) {
        const key_item = list.items[i];
        let j: usize = i;
        while (j > 0 && list.items[j - 1].quality < key_item.quality) : (j -= 1) {
            list.items[j] = list.items[j - 1];
        }
        list.items[j] = key_item;
    }

    return try list.toOwnedSlice(alloc);
}

fn extractQFactor(params: []const u8): f64? {
    let pos: usize = 0;
    while (pos < params.len) {
        const semi = findByte(params, ';', pos) ?? params.len;
        const part = trim(params[pos..semi]);
        pos = if (semi < params.len) semi + 1 else params.len;
        if (eq_idx := findByte(part, '=', 0)) {
            const k = trim(part[0..eq_idx]);
            const v = trim(part[eq_idx + 1 ..]);
            if (eqIgnoreCase(k, "q")) {
                return std.fmt.parseFloat(f64, v) catch null;
            }
        }
    }
    return null;
}

/// Parsed multipart/form-data field.
pub struct MultipartField {
    name: []u8 = "",
    filename: []u8 = "",
    content_type: []u8 = "",
    data: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.name.len > 0) unsafe { alloc.free(_.name); }
        if (_.filename.len > 0) unsafe { alloc.free(_.filename); }
        if (_.content_type.len > 0) unsafe { alloc.free(_.content_type); }
        if (_.data.len > 0) unsafe { alloc.free(_.data); }
        _.name = "";
        _.filename = "";
        _.content_type = "";
        _.data = "";
    }

    pub fn isFile(): bool {
        return _.filename.len > 0;
    }
}

/// Extracts `boundary=...` parameter from a `Content-Type: multipart/form-data; boundary=...` header.
pub fn extractMultipartBoundary(content_type: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < content_type.len) {
        const semi = findByte(content_type, ';', pos) ?? content_type.len;
        const part = trim(content_type[pos..semi]);
        pos = if (semi < content_type.len) semi + 1 else content_type.len;
        if (eq_idx := findByte(part, '=', 0)) {
            const k = trim(part[0..eq_idx]);
            let v = trim(part[eq_idx + 1 ..]);
            if (eqIgnoreCase(k, "boundary")) {
                if (v.len >= 2 && v[0] == '"' && v[v.len - 1] == '"') {
                    v = v[1 .. v.len - 1];
                }
                if (v.len > 0) return v;
            }
        }
    }
    return null;
}

/// Parses a multipart/form-data body given its boundary string.
/// Mirrors `core/utils/internal/parse-multipart-data.ts`.
pub fn parseMultipartData(
    alloc: std.mem.Allocator,
    body: []const u8,
    boundary: []const u8,
): ([]MultipartField)! {
    if (boundary.len == 0) return error.InvalidMultipart;

    let delim_buf = OwnedBytes.init(alloc);
    try delim_buf.appendSlice("--");
    try delim_buf.appendSlice(boundary);
    const delim = delim_buf.items;

    let fields: std.ArrayListUnmanaged(MultipartField) = .empty;
    errdefer {
        let j: usize = 0;
        while (j < fields.items.len) : (j += 1) {
            fields.items[j].deinit(alloc);
        }
        fields.deinit(alloc);
    }

    let pos: usize = findSubslice(body, delim, 0) ?? return error.InvalidMultipart;
    pos += delim.len;

    while (pos < body.len) {
        // Check for closing `--`
        if (pos + 1 < body.len && body[pos] == '-' && body[pos + 1] == '-') {
            break;
        }
        // Skip CRLF or LF after boundary
        if (pos + 1 < body.len && body[pos] == '\r' && body[pos + 1] == '\n') {
            pos += 2;
        } else if (pos < body.len && body[pos] == '\n') {
            pos += 1;
        }

        // Find next boundary
        const next_delim = findSubslice(body, delim, pos) ?? break;
        let part = body[pos..next_delim];
        // Strip trailing CRLF or LF before delimiter
        if (part.len >= 2 && part[part.len - 2] == '\r' && part[part.len - 1] == '\n') {
            part = part[0 .. part.len - 2];
        } else if (part.len >= 1 && part[part.len - 1] == '\n') {
            part = part[0 .. part.len - 1];
        }

        // Split headers and content at `\r\n\r\n` or `\n\n`
        let hdr_end: usize = 0;
        let body_start: usize = 0;
        if (sep := findSubslice(part, "\r\n\r\n", 0)) {
            hdr_end = sep;
            body_start = sep + 4;
        } else if (sep2 := findSubslice(part, "\n\n", 0)) {
            hdr_end = sep2;
            body_start = sep2 + 2;
        } else {
            pos = next_delim + delim.len;
            continue;
        }

        let part_headers = try MswHeaders.parseRaw(alloc, part[0..hdr_end]);
        defer part_headers.deinit(alloc);

        let field = MultipartField {};
        errdefer field.deinit(alloc);

        if (disp := part_headers.get("content-disposition")) {
            if (n := extractQuotedOrTokenParam(disp, "name")) {
                field.name = try unsafe { alloc.dupe(u8, n) };
            }
            if (f := extractQuotedOrTokenParam(disp, "filename")) {
                field.filename = try unsafe { alloc.dupe(u8, f) };
            }
        }
        if (ct := part_headers.get("content-type")) {
            field.content_type = try unsafe { alloc.dupe(u8, ct) };
        }
        if (body_start <= part.len) {
            field.data = try unsafe { alloc.dupe(u8, part[body_start..]) };
        }

        if (field.name.len > 0) {
            try fields.append(alloc, field);
        } else {
            field.deinit(alloc);
        }

        pos = next_delim + delim.len;
    }

    return try fields.toOwnedSlice(alloc);
}

fn extractQuotedOrTokenParam(header: []const u8, param_name: []const u8): ([]const u8)? {
    let pos: usize = 0;
    while (pos < header.len) {
        const semi = findByte(header, ';', pos) ?? header.len;
        const part = trim(header[pos..semi]);
        pos = if (semi < header.len) semi + 1 else header.len;
        if (eq_idx := findByte(part, '=', 0)) {
            const k = trim(part[0..eq_idx]);
            let v = trim(part[eq_idx + 1 ..]);
            if (eqIgnoreCase(k, param_name)) {
                if (v.len >= 2 && v[0] == '"' && v[v.len - 1] == '"') {
                    v = v[1 .. v.len - 1];
                }
                return v;
            }
        }
    }
    return null;
}

/// Life-cycle event kinds emitted by `SetupServer` / `SetupWorker`.
pub enum LifeCycleEventKind: u8 {
    RequestStart,
    RequestMatch,
    RequestUnhandled,
    RequestEnd,
    ResponseMocked,
    ResponseBypass,
    UnhandledException,

    pub fn asStr(): []const u8 {
        return switch (_) {
            LifeCycleEventKind.RequestStart => "request:start",
            LifeCycleEventKind.RequestMatch => "request:match",
            LifeCycleEventKind.RequestUnhandled => "request:unhandled",
            LifeCycleEventKind.RequestEnd => "request:end",
            LifeCycleEventKind.ResponseMocked => "response:mocked",
            LifeCycleEventKind.ResponseBypass => "response:bypass",
            LifeCycleEventKind.UnhandledException => "unhandledException",
        };
    }

    pub static fn fromStr(s: []const u8): LifeCycleEventKind? {
        if (bytesEq(s, "request:start")) return LifeCycleEventKind.RequestStart;
        if (bytesEq(s, "request:match")) return LifeCycleEventKind.RequestMatch;
        if (bytesEq(s, "request:unhandled")) return LifeCycleEventKind.RequestUnhandled;
        if (bytesEq(s, "request:end")) return LifeCycleEventKind.RequestEnd;
        if (bytesEq(s, "response:mocked")) return LifeCycleEventKind.ResponseMocked;
        if (bytesEq(s, "response:bypass")) return LifeCycleEventKind.ResponseBypass;
        if (bytesEq(s, "unhandledException")) return LifeCycleEventKind.UnhandledException;
        return null;
    }
}

/// Payload delivered to a life-cycle event listener.
pub struct LifeCycleEventPayload {
    kind: LifeCycleEventKind = LifeCycleEventKind.RequestStart,
    request_id: []const u8 = "",
    method: []const u8 = "",
    url: []const u8 = "",
    status: u16 = 0,
    error_message: []const u8 = "",
}

/// Recorded life-cycle event entry (owned) for inspection and diagnostics.
pub struct LifeCycleEventRecord {
    kind: LifeCycleEventKind = LifeCycleEventKind.RequestStart,
    request_id: []u8 = "",
    method: []u8 = "",
    url: []u8 = "",
    status: u16 = 0,
    error_message: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.request_id.len > 0) unsafe { alloc.free(_.request_id); }
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        if (_.url.len > 0) unsafe { alloc.free(_.url); }
        if (_.error_message.len > 0) unsafe { alloc.free(_.error_message); }
        _.request_id = "";
        _.method = "";
        _.url = "";
        _.error_message = "";
    }
}

/// Callback signature for MSW life-cycle event listeners.
pub type LifeCycleListenerFn = fn (payload: *const LifeCycleEventPayload): void;

/// Registered listener entry.
pub struct LifeCycleListenerEntry {
    kind: LifeCycleEventKind,
    callback: LifeCycleListenerFn,
}

/// Event emitter for MSW life-cycle events (`server.events` / `worker.events`).
pub struct LifeCycleEvents {
    listeners: std.ArrayListUnmanaged(LifeCycleListenerEntry) = .empty,
    history: std.ArrayListUnmanaged(LifeCycleEventRecord) = .empty,
    record_history: bool = true,

    pub static fn init(): LifeCycleEvents {
        return LifeCycleEvents {
            listeners: .empty,
            history: .empty,
            record_history: true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.listeners.deinit(alloc);
        _.clearHistory(alloc);
        _.history.deinit(alloc);
    }

    pub fn on(*_, alloc: std.mem.Allocator, kind: LifeCycleEventKind, callback: LifeCycleListenerFn): void! {
        try _.listeners.append(alloc, LifeCycleListenerEntry {
            kind: kind,
            callback: callback,
        });
    }

    pub fn removeListener(*_, kind: LifeCycleEventKind, callback: LifeCycleListenerFn) {
        let i: usize = 0;
        while (i < _.listeners.items.len) {
            if (_.listeners.items[i].kind == kind && _.listeners.items[i].callback == callback) {
                * = _.listeners.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn removeAllListeners(*_, kind: LifeCycleEventKind?) {
        if (k := kind) {
            let i: usize = 0;
            while (i < _.listeners.items.len) {
                if (_.listeners.items[i].kind == k) {
                    * = _.listeners.orderedRemove(i);
                } else {
                    i += 1;
                }
            }
        } else {
            _.listeners.clearRetainingCapacity();
        }
    }

    pub fn listenerCount(kind: LifeCycleEventKind): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.listeners.items.len) : (i += 1) {
            if (_.listeners.items[i].kind == kind) n += 1;
        }
        return n;
    }

    pub fn emit(*_, alloc: std.mem.Allocator, payload: LifeCycleEventPayload): void! {
        if (_.record_history) {
            let rec = LifeCycleEventRecord {
                kind: payload.kind,
                status: payload.status,
            };
            errdefer rec.deinit(alloc);
            if (payload.request_id.len > 0) rec.request_id = try unsafe { alloc.dupe(u8, payload.request_id) };
            if (payload.method.len > 0) rec.method = try unsafe { alloc.dupe(u8, payload.method) };
            if (payload.url.len > 0) rec.url = try unsafe { alloc.dupe(u8, payload.url) };
            if (payload.error_message.len > 0) rec.error_message = try unsafe { alloc.dupe(u8, payload.error_message) };
            try _.history.append(alloc, rec);
        }
        let i: usize = 0;
        while (i < _.listeners.items.len) : (i += 1) {
            if (_.listeners.items[i].kind == payload.kind) {
                _.listeners.items[i].callback(&payload);
            }
        }
    }

    pub fn clearHistory(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.history.items.len) : (i += 1) {
            _.history.items[i].deinit(alloc);
        }
        _.history.clearRetainingCapacity();
    }

    pub fn countEvents(kind: LifeCycleEventKind): usize {
        let n: usize = 0;
        let i: usize = 0;
        while (i < _.history.items.len) : (i += 1) {
            if (_.history.items[i].kind == kind) n += 1;
        }
        return n;
    }
}

/// Complete RFC 9110 HTTP status code to standard reason phrase mapping.
/// Mirrors `core/utils/http-status-messages.ts`.
pub fn getHttpStatusMessage(status: u16): []const u8 {
    return switch (status) {
        100 => "Continue",
        101 => "Switching Protocols",
        102 => "Processing",
        103 => "Early Hints",
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        203 => "Non-Authoritative Information",
        204 => "No Content",
        205 => "Reset Content",
        206 => "Partial Content",
        207 => "Multi-Status",
        208 => "Already Reported",
        226 => "IM Used",
        300 => "Multiple Choices",
        301 => "Moved Permanently",
        302 => "Found",
        303 => "See Other",
        304 => "Not Modified",
        305 => "Use Proxy",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        402 => "Payment Required",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        406 => "Not Acceptable",
        407 => "Proxy Authentication Required",
        408 => "Request Timeout",
        409 => "Conflict",
        410 => "Gone",
        411 => "Length Required",
        412 => "Precondition Failed",
        413 => "Payload Too Large",
        414 => "URI Too Long",
        415 => "Unsupported Media Type",
        416 => "Range Not Satisfiable",
        417 => "Expectation Failed",
        418 => "I'm a Teapot",
        421 => "Misdirected Request",
        422 => "Unprocessable Content",
        423 => "Locked",
        424 => "Failed Dependency",
        425 => "Too Early",
        426 => "Upgrade Required",
        428 => "Precondition Required",
        429 => "Too Many Requests",
        431 => "Request Header Fields Too Large",
        451 => "Unavailable For Legal Reasons",
        500 => "Internal Server Error",
        501 => "Not Implemented",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        505 => "HTTP Version Not Supported",
        506 => "Variant Also Negotiates",
        507 => "Insufficient Storage",
        508 => "Loop Detected",
        510 => "Not Extended",
        511 => "Network Authentication Required",
        else => "",
    };
}

/// Returns MSW's console hex color for an HTTP status code.
/// Mirrors `core/utils/logging/get-status-code-color.ts`.
pub fn getStatusCodeColor(status: u16): []const u8 {
    if (status < 300) return "#69AB32";
    if (status < 400) return "#F0BB4B";
    return "#E95F5D";
}

/// Formats an `[MSW]` diagnostic message with the standard prefix.
/// Mirrors `core/utils/internal/dev-utils.ts`.
pub fn formatMswMessage(alloc: std.mem.Allocator, msg: []const u8): ([]u8)! {
    const prefix = "[MSW] ";
    let out = try unsafe { alloc.alloc(u8, prefix.len + msg.len) };
    std.mem.copyForwards(u8, out[0..prefix.len], prefix);
    std.mem.copyForwards(u8, out[prefix.len..], msg);
    return out;
}

/// Formats a `HH:MM:SS` or `HH:MM:SS.mmm` timestamp string from epoch milliseconds.
/// Mirrors `core/utils/logging/get-timestamp.ts`.
pub fn formatTimestamp(alloc: std.mem.Allocator, epoch_ms: u64, include_ms: bool): ([]u8)! {
    const total_secs = epoch_ms / 1000;
    const ms = epoch_ms % 1000;
    const secs = total_secs % 60;
    const mins = (total_secs / 60) % 60;
    const hrs = (total_secs / 3600) % 24;

    if (include_ms) {
        return try std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}", .{ hrs, mins, secs, ms });
    }
    return try std.fmt.allocPrint(alloc, "{d:0>2}:{d:0>2}:{d:0>2}", .{ hrs, mins, secs });
}

/// Generates a deterministic-format unique request/handler ID (`req-<hex>`).
pub fn createRequestId(alloc: std.mem.Allocator, counter: u64): ([]u8)! {
    const mixed = (counter *% 0x9E3779B97F4A7C15) ^ 0xA5A55A5A12345678;
    return try std.fmt.allocPrint(alloc, "msw-{x:0>16}", .{ mixed });
}

/// Case-insensitive string equality mirroring `core/utils/internal/is-string-equal.ts`.
pub fn isStringEqual(a: []const u8, b: []const u8): bool {
    return eqIgnoreCase(a, b);
}

/// Duplicates `s` converted to ASCII lowercase.
pub fn dupeLowercase(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = toLowerByte(s[i]);
    }
    return out;
}

/// Duplicates `s` converted to ASCII uppercase.
pub fn dupeUppercase(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = toUpperByte(s[i]);
    }
    return out;
}

/// Finds first occurrence of `needle` inside `haystack` starting at `start_pos`.
pub fn findSubslice(haystack: []const u8, needle: []const u8, start_pos: usize): usize? {
    if (needle.len == 0) {
        return if (start_pos <= haystack.len) start_pos else null;
    }
    if (start_pos + needle.len > haystack.len) return null;
    let i = start_pos;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (haystack[i] == needle[0] && bytesEq(haystack[i .. i + needle.len], needle)) {
            return i;
        }
    }
    return null;
}

/// Parses an unsigned decimal integer from ASCII bytes.
pub fn parseUintDecimal(s: []const u8): u64? {
    const trimmed = trim(s);
    if (trimmed.len == 0) return null;
    let val: u64 = 0;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        if (!isDigit(trimmed[i])) return null;
        const d: u64 = trimmed[i] - '0';
        if (val > (std.math.maxInt(u64) - d) / 10) return null;
        val = val * 10 + d;
    }
    return val;
}

/// Parses a signed decimal integer from ASCII bytes.
pub fn parseIntDecimal(s: []const u8): i64? {
    const trimmed = trim(s);
    if (trimmed.len == 0) return null;
    let neg: bool = false;
    let start: usize = 0;
    if (trimmed[0] == '-') {
        neg = true;
        start = 1;
    } else if (trimmed[0] == '+') {
        start = 1;
    }
    if (start >= trimmed.len) return null;
    const mag = parseUintDecimal(trimmed[start..]) ?? return null;
    if (neg) {
        if (mag > 9223372036854775808) return null;
        if (mag == 9223372036854775808) return std.math.minInt(i64);
        return -(mag as i64);
    }
    if (mag > 9223372036854775807) return null;
    return mag as i64;
}

/// Appends decimal representation of `v` into `buf`.
pub fn appendUint(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: u64): void! {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{ v }) catch return error.OutOfMemory;
    try buf.appendSlice(alloc, s);
}

/// Appends decimal representation of signed `v` into `buf`.
pub fn appendSignedInt(alloc: std.mem.Allocator, buf: *std.ArrayListUnmanaged(u8), v: i64): void! {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{ v }) catch return error.OutOfMemory;
    try buf.appendSlice(alloc, s);
}

/// Appends a JSON-escaped string (including surrounding quotes) to `buf`.
pub fn appendJsonEscapedString(
    alloc: std.mem.Allocator,
    buf: *std.ArrayListUnmanaged(u8),
    s: []const u8,
): void! {
    try buf.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        switch (c) {
            '"' => try buf.appendSlice(alloc, "\\\""),
            '\\' => try buf.appendSlice(alloc, "\\\\"),
            '\n' => try buf.appendSlice(alloc, "\\n"),
            '\r' => try buf.appendSlice(alloc, "\\r"),
            '\t' => try buf.appendSlice(alloc, "\\t"),
            0x08 => try buf.appendSlice(alloc, "\\b"),
            0x0C => try buf.appendSlice(alloc, "\\f"),
            else => {
                if (c < 0x20) {
                    let esc: [6]u8 = undefined;
                    const formatted = std.fmt.bufPrint(&esc, "\\u{x:0>4}", .{ c }) catch return error.OutOfMemory;
                    try buf.appendSlice(alloc, formatted);
                } else {
                    try buf.append(alloc, c);
                }
            },
        }
    }
    try buf.append(alloc, '"');
}

/// Safe JSON field extractor: finds top-level string value for `"key"` in a JSON object string.
/// Unescapes standard JSON string escapes (`\"`, `\\`, `\n`, `\r`, `\t`, `\/`).
pub fn extractJsonStringField(alloc: std.mem.Allocator, json_text: []const u8, key: []const u8): ([]u8)?! {
    const raw_val = findJsonFieldRawValue(json_text, key) ?? return null;
    const trimmed = trim(raw_val);
    if (trimmed.len < 2 || trimmed[0] != '"' || trimmed[trimmed.len - 1] != '"') {
        return null;
    }
    return try unescapeJsonString(alloc, trimmed[1 .. trimmed.len - 1]);
}

/// Safe JSON field extractor: returns raw JSON slice (object, array, number, bool, string, null)
/// for top-level `"key"` in a JSON object string.
pub fn findJsonFieldRawValue(json_text: []const u8, key: []const u8): ([]const u8)? {
    let i: usize = 0;
    while (i < json_text.len && isSpace(json_text[i])) : (i += 1) {}
    if (i >= json_text.len || json_text[i] != '{') return null;
    i += 1;

    while (i < json_text.len) {
        while (i < json_text.len && (isSpace(json_text[i]) || json_text[i] == ',')) : (i += 1) {}
        if (i >= json_text.len || json_text[i] == '}') return null;
        if (json_text[i] != '"') return null;

        const key_start = i + 1;
        const key_end = skipJsonString(json_text, i) ?? return null;
        const found_key = json_text[key_start .. key_end - 1];
        i = key_end;

        while (i < json_text.len && isSpace(json_text[i])) : (i += 1) {}
        if (i >= json_text.len || json_text[i] != ':') return null;
        i += 1;
        while (i < json_text.len && isSpace(json_text[i])) : (i += 1) {}

        const val_start = i;
        const val_end = skipJsonValue(json_text, i) ?? return null;
        if (bytesEq(found_key, key)) {
            return json_text[val_start..val_end];
        }
        i = val_end;
    }
    return null;
}

/// Skips a JSON string literal starting at `pos` (where `s[pos] == '"'`) and returns index after closing `"`.
pub fn skipJsonString(s: []const u8, pos: usize): usize? {
    if (pos >= s.len || s[pos] != '"') return null;
    let i = pos + 1;
    while (i < s.len) {
        if (s[i] == '\\') {
            i += 2;
            continue;
        }
        if (s[i] == '"') {
            return i + 1;
        }
        i += 1;
    }
    return null;
}

/// Skips any JSON value starting at `pos` and returns index immediately after it.
pub fn skipJsonValue(s: []const u8, pos: usize): usize? {
    if (pos >= s.len) return null;
    const ch = s[pos];
    if (ch == '"') {
        return skipJsonString(s, pos);
    }
    if (ch == '{' || ch == '[') {
        let depth: usize = 0;
        let i = pos;
        while (i < s.len) {
            if (s[i] == '"') {
                i = skipJsonString(s, i) ?? return null;
                continue;
            }
            if (s[i] == '{' || s[i] == '[') {
                depth += 1;
            } else if (s[i] == '}' || s[i] == ']') {
                if (depth == 0) return null;
                depth -= 1;
                if (depth == 0) return i + 1;
            }
            i += 1;
        }
        return null;
    }
    // Primitive: number, true, false, null
    let i = pos;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == ',' || c == '}' || c == ']' || isSpace(c)) break;
    }
    return if (i > pos) i else null;
}

/// Unescapes the inner content of a JSON string literal.
pub fn unescapeJsonString(alloc: std.mem.Allocator, inner: []const u8): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < inner.len) {
        if (inner[i] == '\\' && i + 1 < inner.len) {
            const next = inner[i + 1];
            switch (next) {
                '"' => { try buf.appendByte('"'); i += 2; },
                '\\' => { try buf.appendByte('\\'); i += 2; },
                '/' => { try buf.appendByte('/'); i += 2; },
                'n' => { try buf.appendByte('\n'); i += 2; },
                'r' => { try buf.appendByte('\r'); i += 2; },
                't' => { try buf.appendByte('\t'); i += 2; },
                'b' => { try buf.appendByte(0x08); i += 2; },
                'f' => { try buf.appendByte(0x0C); i += 2; },
                'u' => {
                    if (i + 5 < inner.len) {
                        const h0 = hexVal(inner[i + 2]) ?? 0;
                        const h1 = hexVal(inner[i + 3]) ?? 0;
                        const h2 = hexVal(inner[i + 4]) ?? 0;
                        const h3 = hexVal(inner[i + 5]) ?? 0;
                        const cp: u32 = ((h0 as u32) << 12) | ((h1 as u32) << 8) | ((h2 as u32) << 4) | (h3 as u32);
                        if (cp < 0x80) {
                            try buf.appendByte(cp as u8);
                        } else if (cp < 0x800) {
                            try buf.appendByte((0xC0 | (cp >> 6)) as u8);
                            try buf.appendByte((0x80 | (cp & 0x3F)) as u8);
                        } else {
                            try buf.appendByte((0xE0 | (cp >> 12)) as u8);
                            try buf.appendByte((0x80 | ((cp >> 6) & 0x3F)) as u8);
                            try buf.appendByte((0x80 | (cp & 0x3F)) as u8);
                        }
                        i += 6;
                    } else {
                        try buf.appendByte(inner[i]);
                        i += 1;
                    }
                },
                else => {
                    try buf.appendByte(next);
                    i += 2;
                },
            }
        } else {
            try buf.appendByte(inner[i]);
            i += 1;
        }
    }
    return try buf.toOwnedSlice(alloc);
}

/// Validates whether `input` looks like syntactically valid JSON (value with no trailing garbage).
pub fn isValidJson(input: []const u8): bool {
    const trimmed = trim(input);
    if (trimmed.len == 0) return false;
    const end = skipJsonValue(trimmed, 0) ?? return false;
    return end == trimmed.len;
}
