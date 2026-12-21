// packages/msw/src/url_matching.cp
// URL parsing, normalization, query string codec, path-to-regexp/wildcard/param
// matching, regex matching, `matchRequestUrl`, `normalizePath`, `getAbsoluteUrl`,
// `isAbsoluteUrl`, `getCleanUrl`, and `isCommonAssetRequest`.
// Mirrors npm/msw@3.0.10 src/core/utils/matching/*, src/core/utils/url/*, src/utils/*.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import {
    eqIgnoreCase,
    isSpace,
    isDigit,
    isAlpha,
    isAlnum,
    isHexDigit,
    hexVal,
    hexCharUpper,
    trim,
    startsWith,
    endsWith,
    toLowerByte,
    findByte,
    rfindByte,
} from "cap:ascii";
import { bytesEq } from "cap:bin";
import {
    MswError,
    MswRequest,
    PathParams,
    MatchResult,
    StringPair,
    dupeLowercase,
    findSubslice,
    appendUint,
    parseUintDecimal,
} from "./types.cp";

/// Parsed WHATWG-style URL components (owned).
pub struct ParsedUrl {
    scheme: []u8 = "",
    username: []u8 = "",
    password: []u8 = "",
    hostname: []u8 = "",
    port: []u8 = "",
    pathname: []u8 = "",
    search: []u8 = "",
    hash: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.scheme.len > 0) unsafe { alloc.free(_.scheme); }
        if (_.username.len > 0) unsafe { alloc.free(_.username); }
        if (_.password.len > 0) unsafe { alloc.free(_.password); }
        if (_.hostname.len > 0) unsafe { alloc.free(_.hostname); }
        if (_.port.len > 0) unsafe { alloc.free(_.port); }
        if (_.pathname.len > 0) unsafe { alloc.free(_.pathname); }
        if (_.search.len > 0) unsafe { alloc.free(_.search); }
        if (_.hash.len > 0) unsafe { alloc.free(_.hash); }
        _.scheme = "";
        _.username = "";
        _.password = "";
        _.hostname = "";
        _.port = "";
        _.pathname = "";
        _.search = "";
        _.hash = "";
    }

    pub fn clone(alloc: std.mem.Allocator): ParsedUrl! {
        let out = ParsedUrl {};
        errdefer out.deinit(alloc);
        if (_.scheme.len > 0) out.scheme = try unsafe { alloc.dupe(u8, _.scheme) };
        if (_.username.len > 0) out.username = try unsafe { alloc.dupe(u8, _.username) };
        if (_.password.len > 0) out.password = try unsafe { alloc.dupe(u8, _.password) };
        if (_.hostname.len > 0) out.hostname = try unsafe { alloc.dupe(u8, _.hostname) };
        if (_.port.len > 0) out.port = try unsafe { alloc.dupe(u8, _.port) };
        if (_.pathname.len > 0) out.pathname = try unsafe { alloc.dupe(u8, _.pathname) };
        if (_.search.len > 0) out.search = try unsafe { alloc.dupe(u8, _.search) };
        if (_.hash.len > 0) out.hash = try unsafe { alloc.dupe(u8, _.hash) };
        return out;
    }

    /// Returns `scheme://hostname[:port]` (omitting default ports 80/443).
    pub fn origin(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        if (_.scheme.len > 0) {
            try buf.appendSlice(_.scheme);
            try buf.appendSlice("://");
        }
        try buf.appendSlice(_.hostname);
        if (_.port.len > 0 && !isDefaultPort(_.scheme, _.port)) {
            try buf.appendByte(':');
            try buf.appendSlice(_.port);
        }
        return try buf.toOwnedSlice();
    }

    /// Returns `hostname[:port]`.
    pub fn host(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        try buf.appendSlice(_.hostname);
        if (_.port.len > 0 && !isDefaultPort(_.scheme, _.port)) {
            try buf.appendByte(':');
            try buf.appendSlice(_.port);
        }
        return try buf.toOwnedSlice();
    }

    /// Formats full URL string including search and hash.
    pub fn href(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        if (_.scheme.len > 0) {
            try buf.appendSlice(_.scheme);
            try buf.appendSlice("://");
            if (_.username.len > 0) {
                try buf.appendSlice(_.username);
                if (_.password.len > 0) {
                    try buf.appendByte(':');
                    try buf.appendSlice(_.password);
                }
                try buf.appendByte('@');
            }
            try buf.appendSlice(_.hostname);
            if (_.port.len > 0 && !isDefaultPort(_.scheme, _.port)) {
                try buf.appendByte(':');
                try buf.appendSlice(_.port);
            }
        }
        if (_.pathname.len > 0) {
            try buf.appendSlice(_.pathname);
        } else if (_.scheme.len > 0) {
            try buf.appendByte('/');
        }
        if (_.search.len > 0) {
            if (_.search[0] != '?') try buf.appendByte('?');
            try buf.appendSlice(_.search);
        }
        if (_.hash.len > 0) {
            if (_.hash[0] != '#') try buf.appendByte('#');
            try buf.appendSlice(_.hash);
        }
        return try buf.toOwnedSlice();
    }

    /// Returns clean URL without query string or hash (`origin + pathname`).
    pub fn cleanUrl(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        if (_.scheme.len > 0) {
            try buf.appendSlice(_.scheme);
            try buf.appendSlice("://");
            try buf.appendSlice(_.hostname);
            if (_.port.len > 0 && !isDefaultPort(_.scheme, _.port)) {
                try buf.appendByte(':');
                try buf.appendSlice(_.port);
            }
        }
        if (_.pathname.len > 0) {
            try buf.appendSlice(_.pathname);
        } else if (_.scheme.len > 0) {
            try buf.appendByte('/');
        }
        return try buf.toOwnedSlice();
    }
}

/// Returns true if `port` is the default port for `scheme`.
pub fn isDefaultPort(scheme: []const u8, port: []const u8): bool {
    if ((eqIgnoreCase(scheme, "http") || eqIgnoreCase(scheme, "ws")) && bytesEq(port, "80")) {
        return true;
    }
    if ((eqIgnoreCase(scheme, "https") || eqIgnoreCase(scheme, "wss")) && bytesEq(port, "443")) {
        return true;
    }
    return false;
}

/// Checks whether a URL string starts with a valid scheme (e.g. `http://`, `https://`, `ws://`, `wss://`, `ftp://`).
/// Mirrors `core/utils/url/is-absolute-url.ts`.
pub fn isAbsoluteUrl(url: []const u8): bool {
    if (url.len < 4) return false;
    if (!isAlpha(url[0])) return false;
    let i: usize = 1;
    while (i < url.len) : (i += 1) {
        const c = url[i];
        if (c == ':') {
            return i + 2 < url.len && url[i + 1] == '/' && url[i + 2] == '/';
        }
        if (!isAlnum(c) && c != '+' && c != '-' && c != '.') {
            return false;
        }
    }
    return false;
}

/// Parses an absolute or relative URL string into `ParsedUrl`.
pub fn parseUrl(alloc: std.mem.Allocator, raw: []const u8): ParsedUrl! {
    let url = ParsedUrl {};
    errdefer url.deinit(alloc);

    let rest = trim(raw);
    if (rest.len == 0) return error.InvalidUrl;

    // Extract #hash
    if (hash_idx := findByte(rest, '#', 0)) {
        url.hash = try unsafe { alloc.dupe(u8, rest[hash_idx..]) };
        rest = rest[0..hash_idx];
    }

    // Extract ?search
    if (q_idx := findByte(rest, '?', 0)) {
        url.search = try unsafe { alloc.dupe(u8, rest[q_idx..]) };
        rest = rest[0..q_idx];
    }

    // Extract scheme://authority
    if (scheme_sep := findSubslice(rest, "://", 0)) {
        const scheme_raw = rest[0..scheme_sep];
        if (scheme_raw.len == 0) return error.InvalidUrl;
        url.scheme = try dupeLowercase(alloc, scheme_raw);
        rest = rest[scheme_sep + 3 ..];

        // Find end of authority (first '/')
        let auth_end = rest.len;
        if (slash := findByte(rest, '/', 0)) {
            auth_end = slash;
        }
        let authority = rest[0..auth_end];
        const path_part = rest[auth_end..];

        // Extract userinfo@
        if (at_idx := findByte(authority, '@', 0)) {
            const userinfo = authority[0..at_idx];
            authority = authority[at_idx + 1 ..];
            if (colon := findByte(userinfo, ':', 0)) {
                url.username = try unsafe { alloc.dupe(u8, userinfo[0..colon]) };
                url.password = try unsafe { alloc.dupe(u8, userinfo[colon + 1 ..]) };
            } else {
                url.username = try unsafe { alloc.dupe(u8, userinfo) };
            }
        }

        // Handle IPv6 literal [::1]:port or regular host:port
        if (authority.len > 0 && authority[0] == '[') {
            const close_bracket = findByte(authority, ']', 1) ?? return error.InvalidUrl;
            url.hostname = try dupeLowercase(alloc, authority[0 .. close_bracket + 1]);
            if (close_bracket + 1 < authority.len && authority[close_bracket + 1] == ':') {
                url.port = try unsafe { alloc.dupe(u8, authority[close_bracket + 2 ..]) };
            }
        } else if (colon := rfindByte(authority, ':')) {
            url.hostname = try dupeLowercase(alloc, authority[0..colon]);
            url.port = try unsafe { alloc.dupe(u8, authority[colon + 1 ..]) };
        } else {
            url.hostname = try dupeLowercase(alloc, authority);
        }

        if (path_part.len > 0) {
            url.pathname = try removeDotSegments(alloc, path_part);
        } else {
            url.pathname = try unsafe { alloc.dupe(u8, "/") };
        }
    } else {
        if (rest.len > 0) {
            url.pathname = try removeDotSegments(alloc, rest);
        } else {
            url.pathname = try unsafe { alloc.dupe(u8, "/") };
        }
    }

    return url;
}

/// RFC 3986 §5.2.4 dot-segment removal (`/a/b/../c/./d` -> `/a/c/d`).
pub fn removeDotSegments(alloc: std.mem.Allocator, path: []const u8): ([]u8)! {
    let segs = ManagedVec<[]const u8>.init(alloc);

    const leading_slash = path.len > 0 && path[0] == '/';
    const trailing_slash = path.len > 1 && path[path.len - 1] == '/';

    let pos: usize = if (leading_slash) 1 else 0;
    while (pos <= path.len) {
        const slash = findByte(path, '/', pos) ?? path.len;
        const seg = path[pos..slash];
        pos = if (slash < path.len) slash + 1 else path.len + 1;

        if (seg.len == 0 || bytesEq(seg, ".")) {
            continue;
        } else if (bytesEq(seg, "..")) {
            if (segs.items.len > 0) {
                * = segs.pop();
            }
        } else {
            try segs.push(seg);
        }
    }

    let out = OwnedBytes.init(alloc);
    if (leading_slash) {
        try out.appendByte('/');
    }
    let i: usize = 0;
    while (i < segs.items.len) : (i += 1) {
        if (i > 0) try out.appendByte('/');
        try out.appendSlice(segs.items[i]);
    }
    if (trailing_slash && segs.items.len > 0) {
        try out.appendByte('/');
    }
    return try out.toOwnedSlice();
}

/// Strips query parameters and hash fragment from a URL string.
/// Mirrors `utils/get-clean-url-string.ts` and `getCleanUrl`.
pub fn getCleanUrlString(alloc: std.mem.Allocator, url_str: []const u8): ([]u8)! {
    let end = url_str.len;
    if (q := findByte(url_str, '?', 0)) {
        if (q < end) end = q;
    }
    if (h := findByte(url_str, '#', 0)) {
        if (h < end) end = h;
    }
    return try unsafe { alloc.dupe(u8, url_str[0..end]) };
}

/// Returns clean URL (without search or hash) from a `ParsedUrl`.
pub fn getCleanUrl(alloc: std.mem.Allocator, url: *const ParsedUrl): ([]u8)! {
    return try url.cleanUrl(alloc);
}

/// Resolves a potentially relative path against `base_url`.
/// Mirrors `core/utils/url/get-absolute-url.ts`.
pub fn getAbsoluteUrl(alloc: std.mem.Allocator, path: []const u8, base_url: ([]const u8)?): ([]u8)! {
    if (isAbsoluteUrl(path)) {
        return try unsafe { alloc.dupe(u8, path) };
    }
    if (startsWith(path, "*")) {
        return try unsafe { alloc.dupe(u8, path) };
    }
    const base = base_url ?? return try unsafe { alloc.dupe(u8, path) };
    if (base.len == 0) {
        return try unsafe { alloc.dupe(u8, path) };
    }

    let parsed_base = parseUrl(alloc, base) catch return try unsafe { alloc.dupe(u8, path) };
    defer parsed_base.deinit(alloc);

    const origin_str = try parsed_base.origin(alloc);
    defer { unsafe { alloc.free(origin_str); } }

    let buf = OwnedBytes.init(alloc);
    try buf.appendSlice(origin_str);

    if (startsWith(path, "/")) {
        try buf.appendSlice(path);
    } else {
        // Resolve relative to base directory
        const base_path = parsed_base.pathname;
        if (last_slash := rfindByte(base_path, '/')) {
            try buf.appendSlice(base_path[0 .. last_slash + 1]);
        } else {
            try buf.appendByte('/');
        }
        try buf.appendSlice(path);
    }
    return try buf.toOwnedSlice();
}

/// Normalizes a handler path pattern against an optional `base_url`.
/// Mirrors `core/utils/matching/normalize-path.ts`.
pub fn normalizePath(alloc: std.mem.Allocator, path: []const u8, base_url: ([]const u8)?): ([]u8)! {
    // Preserve wildcard-prefixed patterns (`*`, `*/api`, `*.example.com`)
    if (startsWith(path, "*")) {
        return try unsafe { alloc.dupe(u8, path) };
    }
    if (isAbsoluteUrl(path)) {
        // Strip redundant query/hash if present while keeping wildcards intact
        return try getCleanUrlString(alloc, path);
    }
    if (base := base_url) {
        if (base.len > 0) {
            const abs = try getAbsoluteUrl(alloc, path, base);
            defer { unsafe { alloc.free(abs); } }
            return try getCleanUrlString(alloc, abs);
        }
    }
    // Relative path without base URL: prepend `*` wildcard origin or keep leading `/`
    const clean = try getCleanUrlString(alloc, path);
    return clean;
}

/// Formats a URL for public console display (strips origin if matching `base_url`).
/// Mirrors `core/utils/request/to-public-url.ts`.
pub fn toPublicUrl(alloc: std.mem.Allocator, url_str: []const u8, base_url: ([]const u8)?): ([]u8)! {
    if (base := base_url) {
        if (base.len > 0 && startsWith(url_str, base)) {
            const rel = url_str[base.len..];
            if (rel.len == 0) return try unsafe { alloc.dupe(u8, "/") };
            if (rel[0] == '/') return try unsafe { alloc.dupe(u8, rel) };
        }
    }
    return try unsafe { alloc.dupe(u8, url_str) };
}

/// Strips `/socket.io/` prefix from a WebSocket pathname (matching MSW's Socket.IO exception).
pub fn stripSocketIoPrefix(alloc: std.mem.Allocator, pathname: []const u8): ([]u8)! {
    if (startsWith(pathname, "/socket.io/")) {
        return try unsafe { alloc.dupe(u8, pathname[10..]) };
    }
    return try unsafe { alloc.dupe(u8, pathname) };
}

/// Resolves a relative WebSocket handler URL against `base_url`, converting `http(s)` to `ws(s)`.
pub fn resolveWebSocketUrl(alloc: std.mem.Allocator, path: []const u8, base_url: ([]const u8)?): ([]u8)! {
    if (isAbsoluteUrl(path) || startsWith(path, "*")) {
        return try unsafe { alloc.dupe(u8, path) };
    }
    const base = base_url ?? "http://localhost";
    const abs = try getAbsoluteUrl(alloc, path, base);
    defer { unsafe { alloc.free(abs); } }

    if (startsWith(abs, "https://")) {
        let out = try unsafe { alloc.alloc(u8, 6 + abs.len - 8) };
        std.mem.copyForwards(u8, out[0..6], "wss://");
        std.mem.copyForwards(u8, out[6..], abs[8..]);
        return out;
    }
    if (startsWith(abs, "http://")) {
        let out = try unsafe { alloc.alloc(u8, 5 + abs.len - 7) };
        std.mem.copyForwards(u8, out[0..5], "ws://");
        std.mem.copyForwards(u8, out[5..], abs[7..]);
        return out;
    }
    return try unsafe { alloc.dupe(u8, abs) };
}

/// Percent-decodes a URL component (`%XX` and optionally `+` as space).
pub fn percentDecode(alloc: std.mem.Allocator, input: []const u8, plus_as_space: bool): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    try out.appendByte((hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        }
        if (plus_as_space && input[i] == '+') {
            try out.appendByte(' ');
        } else {
            try out.appendByte(input[i]);
        }
        i += 1;
    }
    return try out.toOwnedSlice();
}

/// Percent-encodes a URL query component (RFC 3986 unreserved characters preserved).
pub fn percentEncode(alloc: std.mem.Allocator, input: []const u8): ([]u8)! {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) : (i += 1) {
        const c = input[i];
        if (isAlnum(c) || c == '-' || c == '_' || c == '.' || c == '~') {
            try out.appendByte(c);
        } else {
            try out.appendByte('%');
            try out.appendByte(hexCharUpper(c >> 4));
            try out.appendByte(hexCharUpper(c & 0x0F));
        }
    }
    return try out.toOwnedSlice();
}

/// Parsed URL query parameters (`URLSearchParams` equivalent).
pub struct QueryParams {
    entries: std.ArrayListUnmanaged(StringPair) = .empty,

    pub static fn init(): QueryParams {
        return QueryParams { entries: .empty };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            _.entries.items[i].deinit(alloc);
        }
        _.entries.deinit(alloc);
    }

    pub static fn parse(alloc: std.mem.Allocator, search: []const u8): QueryParams! {
        let qp = QueryParams.init();
        errdefer qp.deinit(alloc);

        let s = search;
        if (s.len > 0 && s[0] == '?') s = s[1..];
        let pos: usize = 0;
        while (pos < s.len) {
            const amp = findByte(s, '&', pos) ?? s.len;
            const pair = s[pos..amp];
            pos = if (amp < s.len) amp + 1 else s.len;
            if (pair.len == 0) continue;

            if (eq_idx := findByte(pair, '=', 0)) {
                const k = try percentDecode(alloc, pair[0..eq_idx], true);
                errdefer { unsafe { alloc.free(k); } }
                const v = try percentDecode(alloc, pair[eq_idx + 1 ..], true);
                try qp.entries.append(alloc, StringPair { key: k, value: v });
            } else {
                const k = try percentDecode(alloc, pair, true);
                errdefer { unsafe { alloc.free(k); } }
                const v = try unsafe { alloc.dupe(u8, "") };
                try qp.entries.append(alloc, StringPair { key: k, value: v });
            }
        }
        return qp;
    }

    pub fn get(key: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (bytesEq(_.entries.items[i].key, key)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn append(*_, alloc: std.mem.Allocator, key: []const u8, value: []const u8): void! {
        const k = try unsafe { alloc.dupe(u8, key) };
        errdefer { unsafe { alloc.free(k); } }
        const v = try unsafe { alloc.dupe(u8, value) };
        try _.entries.append(alloc, StringPair { key: k, value: v });
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }

    pub fn serialize(alloc: std.mem.Allocator): ([]u8)! {
        let buf = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (i > 0) try buf.appendByte('&');
            const ek = try percentEncode(alloc, _.entries.items[i].key);
            defer { unsafe { alloc.free(ek); } }
            const ev = try percentEncode(alloc, _.entries.items[i].value);
            defer { unsafe { alloc.free(ev); } }
            try buf.appendSlice(ek);
            try buf.appendByte('=');
            try buf.appendSlice(ev);
        }
        return try buf.toOwnedSlice();
    }
}

/// Segment kind in a compiled path pattern.
pub enum PathSegmentKind: u8 {
    Literal,
    Param,
    OptionalParam,
    OneOrMoreParam,
    ZeroOrMoreParam,
    Wildcard,
    Splat,
}

/// Single compiled segment of a URL path pattern.
pub struct PathSegment {
    kind: PathSegmentKind = PathSegmentKind.Literal,
    text: []u8 = "",
    prefix: []u8 = "",
    suffix: []u8 = "",

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.text.len > 0) unsafe { alloc.free(_.text); }
        if (_.prefix.len > 0) unsafe { alloc.free(_.prefix); }
        if (_.suffix.len > 0) unsafe { alloc.free(_.suffix); }
        _.text = "";
        _.prefix = "";
        _.suffix = "";
    }
}

/// Compiled path-to-regexp / `@msw/url` pattern matcher.
pub struct CompiledPathPattern {
    has_origin: bool = false,
    origin_pattern: []u8 = "",
    match_any_origin: bool = false,
    match_all: bool = false,
    segments: std.ArrayListUnmanaged(PathSegment) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.origin_pattern.len > 0) unsafe { alloc.free(_.origin_pattern); }
        let i: usize = 0;
        while (i < _.segments.items.len) : (i += 1) {
            _.segments.items[i].deinit(alloc);
        }
        _.segments.deinit(alloc);
        _.origin_pattern = "";
    }

    /// Compiles a normalized MSW URL/path pattern string.
    pub static fn compile(alloc: std.mem.Allocator, pattern: []const u8): CompiledPathPattern! {
        let compiled = CompiledPathPattern {};
        errdefer compiled.deinit(alloc);

        const clean = trim(pattern);
        if (bytesEq(clean, "*") || bytesEq(clean, "**") || bytesEq(clean, "/*")) {
            compiled.match_all = true;
            return compiled;
        }

        let path_part = clean;
        if (scheme_sep := findSubslice(clean, "://", 0)) {
            compiled.has_origin = true;
            const after_scheme = scheme_sep + 3;
            if (slash := findByte(clean, '/', after_scheme)) {
                compiled.origin_pattern = try unsafe { alloc.dupe(u8, clean[0..slash]) };
                path_part = clean[slash..];
            } else {
                compiled.origin_pattern = try unsafe { alloc.dupe(u8, clean) };
                path_part = "/";
            }
        } else if (startsWith(clean, "*/")) {
            compiled.match_any_origin = true;
            path_part = clean[1..];
        } else if (startsWith(clean, "/")) {
            compiled.match_any_origin = true;
            path_part = clean;
        } else {
            // Host-wildcard or relative pattern
            compiled.match_any_origin = true;
            path_part = clean;
        }

        // Tokenize path segments separated by '/'
        let pos: usize = 0;
        if (path_part.len > 0 && path_part[0] == '/') pos = 1;
        while (pos < path_part.len) {
            const slash = findByte(path_part, '/', pos) ?? path_part.len;
            const raw_seg = path_part[pos..slash];
            pos = if (slash < path_part.len) slash + 1 else path_part.len;
            if (raw_seg.len == 0) continue;

            let seg = try parsePathSegment(alloc, raw_seg);
            try compiled.segments.append(alloc, seg);
        }

        return compiled;
    }

    /// Matches a clean URL string against this compiled pattern.
    pub fn match(alloc: std.mem.Allocator, clean_url: []const u8): MatchResult! {
        if (_.match_all) {
            return MatchResult.matched(PathParams.init());
        }

        let parsed = parseUrl(alloc, clean_url) catch return MatchResult.noMatch();
        defer parsed.deinit(alloc);

        if (_.has_origin) {
            const actual_origin = try parsed.origin(alloc);
            defer { unsafe { alloc.free(actual_origin); } }
            if (!wildcardMatch(actual_origin, _.origin_pattern)) {
                return MatchResult.noMatch();
            }
        }

        // Split actual pathname into segments
        let actual_segs = ManagedVec<[]const u8>.init(alloc);
        const p = parsed.pathname;
        let pos: usize = if (p.len > 0 && p[0] == '/') 1 else 0;
        while (pos < p.len) {
            const slash = findByte(p, '/', pos) ?? p.len;
            const seg = p[pos..slash];
            pos = if (slash < p.len) slash + 1 else p.len;
            if (seg.len > 0) {
                try actual_segs.push(seg);
            }
        }

        let params = PathParams.init();
        errdefer params.deinit(alloc);

        if (try matchSegmentsRecursive(alloc, _.segments.items, 0, actual_segs.items, 0, *params)) {
            return MatchResult.matched(params);
        }
        params.deinit(alloc);
        return MatchResult.noMatch();
    }
}

fn parsePathSegment(alloc: std.mem.Allocator, raw: []const u8): PathSegment! {
    let seg = PathSegment {};
    errdefer seg.deinit(alloc);

    if (bytesEq(raw, "**")) {
        seg.kind = PathSegmentKind.Splat;
        return seg;
    }
    if (bytesEq(raw, "*")) {
        seg.kind = PathSegmentKind.Wildcard;
        return seg;
    }
    if (raw.len >= 2 && raw[0] == ':') {
        let name = raw[1..];
        let kind = PathSegmentKind.Param;
        if (name.len > 1) {
            const last = name[name.len - 1];
            if (last == '?') {
                kind = PathSegmentKind.OptionalParam;
                name = name[0 .. name.len - 1];
            } else if (last == '+') {
                kind = PathSegmentKind.OneOrMoreParam;
                name = name[0 .. name.len - 1];
            } else if (last == '*') {
                kind = PathSegmentKind.ZeroOrMoreParam;
                name = name[0 .. name.len - 1];
            }
        }
        // Strip optional inline regex constraint `:id(\d+)`
        if (lparen := findByte(name, '(', 0)) {
            name = name[0..lparen];
        }
        seg.kind = kind;
        seg.text = try unsafe { alloc.dupe(u8, name) };
        return seg;
    }
    // Check for inline param with prefix/suffix like `user-:id.json`
    if (colon := findByte(raw, ':', 0)) {
        if (colon + 1 < raw.len && (isAlpha(raw[colon + 1]) || raw[colon + 1] == '_')) {
            let name_end = colon + 1;
            while (name_end < raw.len && (isAlnum(raw[name_end]) || raw[name_end] == '_')) : (name_end += 1) {}
            seg.kind = PathSegmentKind.Param;
            seg.prefix = try unsafe { alloc.dupe(u8, raw[0..colon]) };
            seg.text = try unsafe { alloc.dupe(u8, raw[colon + 1 .. name_end]) };
            seg.suffix = try unsafe { alloc.dupe(u8, raw[name_end..]) };
            return seg;
        }
    }
    seg.kind = PathSegmentKind.Literal;
    seg.text = try unsafe { alloc.dupe(u8, raw) };
    return seg;
}

fn matchSegmentsRecursive(
    alloc: std.mem.Allocator,
    pat: []const PathSegment,
    pi: usize,
    act: []const []const u8,
    ai: usize,
    params: *PathParams,
): bool! {
    if (pi == pat.len && ai == act.len) return true;
    if (pi == pat.len) return false;

    const seg = pat[pi];
    switch (seg.kind) {
        PathSegmentKind.Literal => {
            if (ai >= act.len) return false;
            if (!wildcardMatch(act[ai], seg.text)) return false;
            return try matchSegmentsRecursive(alloc, pat, pi + 1, act, ai + 1, params);
        },
        PathSegmentKind.Param => {
            if (ai >= act.len) return false;
            const actual = act[ai];
            if (seg.prefix.len > 0 && !startsWith(actual, seg.prefix)) return false;
            if (seg.suffix.len > 0 && !endsWith(actual, seg.suffix)) return false;
            if (actual.len < seg.prefix.len + seg.suffix.len) return false;
            const captured = actual[seg.prefix.len .. actual.len - seg.suffix.len];
            const decoded = try percentDecode(alloc, captured, false);
            defer { unsafe { alloc.free(decoded); } }
            try params.set(alloc, seg.text, decoded);
            return try matchSegmentsRecursive(alloc, pat, pi + 1, act, ai + 1, params);
        },
        PathSegmentKind.OptionalParam => {
            // Try matching 1 segment first
            if (ai < act.len) {
                const decoded = try percentDecode(alloc, act[ai], false);
                defer { unsafe { alloc.free(decoded); } }
                try params.set(alloc, seg.text, decoded);
                if (try matchSegmentsRecursive(alloc, pat, pi + 1, act, ai + 1, params)) {
                    return true;
                }
            }
            // Or skip optional param
            return try matchSegmentsRecursive(alloc, pat, pi + 1, act, ai, params);
        },
        PathSegmentKind.OneOrMoreParam => {
            if (ai >= act.len) return false;
            let end_ai = act.len;
            while (end_ai > ai) : (end_ai -= 1) {
                const joined = try joinSegments(alloc, act[ai..end_ai]);
                defer { unsafe { alloc.free(joined); } }
                try params.set(alloc, seg.text, joined);
                if (try matchSegmentsRecursive(alloc, pat, pi + 1, act, end_ai, params)) {
                    return true;
                }
            }
            return false;
        },
        PathSegmentKind.ZeroOrMoreParam => {
            let end_ai = act.len;
            while (true) {
                if (end_ai > ai) {
                    const joined = try joinSegments(alloc, act[ai..end_ai]);
                    defer { unsafe { alloc.free(joined); } }
                    try params.set(alloc, seg.text, joined);
                }
                if (try matchSegmentsRecursive(alloc, pat, pi + 1, act, end_ai, params)) {
                    return true;
                }
                if (end_ai == ai) break;
                end_ai -= 1;
            }
            return false;
        },
        PathSegmentKind.Wildcard => {
            // Single `*` in MSW matches 1 or more segments when at end, or 0+ segments
            if (pi + 1 == pat.len) {
                // Capture remaining path under "0"
                const joined = try joinSegments(alloc, act[ai..]);
                defer { unsafe { alloc.free(joined); } }
                try params.set(alloc, "0", joined);
                return true;
            }
            let end_ai = ai;
            while (end_ai <= act.len) : (end_ai += 1) {
                if (try matchSegmentsRecursive(alloc, pat, pi + 1, act, end_ai, params)) {
                    return true;
                }
            }
            return false;
        },
        PathSegmentKind.Splat => {
            let end_ai = ai;
            while (end_ai <= act.len) : (end_ai += 1) {
                if (try matchSegmentsRecursive(alloc, pat, pi + 1, act, end_ai, params)) {
                    return true;
                }
            }
            return false;
        },
    }
}

fn joinSegments(alloc: std.mem.Allocator, segs: []const []const u8): ([]u8)! {
    let buf = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < segs.len) : (i += 1) {
        if (i > 0) try buf.appendByte('/');
        try buf.appendSlice(segs[i]);
    }
    return try buf.toOwnedSlice();
}

/// Glob-style wildcard matching supporting `*` (0+ chars) and `?` (1 char).
pub fn wildcardMatch(text: []const u8, pattern: []const u8): bool {
    let ti: usize = 0;
    let pi: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len && (pattern[pi] == '?' || pattern[pi] == text[ti])) {
            ti += 1;
            pi += 1;
        } else if (pi < pattern.len && pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.len && pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

/// Lightweight regular expression matcher for MSW `RegExp` path/method/operation patterns.
/// Supports `^`, `$`, `.`, `*`, `+`, `?`, `[abc]`, `[^abc]`, `[a-z]`, `\d`, `\w`, `\s`, `\D`, `\W`, `\S`,
/// escaping (`\.`, `\/`, etc.), alternation `|`, and capture groups `(...)`.
pub struct SimpleRegex {
    pattern: []u8 = "",
    ignore_case: bool = false,

    pub static fn compile(alloc: std.mem.Allocator, pattern: []const u8, ignore_case: bool): SimpleRegex! {
        const dup = try unsafe { alloc.dupe(u8, pattern) };
        return SimpleRegex {
            pattern: dup,
            ignore_case: ignore_case,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.pattern.len > 0) unsafe { alloc.free(_.pattern); }
        _.pattern = "";
    }

    pub fn testMatch(text: []const u8): bool {
        return regexMatchBranches(_.pattern, text, _.ignore_case);
    }

    /// Tests regex and extracts capture groups into `PathParams` (`"0"`, `"1"`, ...).
    pub fn execParams(alloc: std.mem.Allocator, text: []const u8): MatchResult! {
        let params = PathParams.init();
        errdefer params.deinit(alloc);

        if (!_.testMatch(text)) {
            params.deinit(alloc);
            return MatchResult.noMatch();
        }
        // Extract simple parenthesized capture groups if present
        try extractSimpleCaptures(alloc, _.pattern, text, _.ignore_case, *params);
        return MatchResult.matched(params);
    }
}

fn regexMatchBranches(pattern: []const u8, text: []const u8, ignore_case: bool): bool {
    // Split top-level `|` branches
    let start: usize = 0;
    let depth: usize = 0;
    let in_class: bool = false;
    let i: usize = 0;
    while (i <= pattern.len) : (i += 1) {
        if (i < pattern.len && pattern[i] == '\\') {
            i += 1;
            continue;
        }
        if (i < pattern.len && pattern[i] == '[' && !in_class) {
            in_class = true;
            continue;
        }
        if (i < pattern.len && pattern[i] == ']' && in_class) {
            in_class = false;
            continue;
        }
        if (!in_class && i < pattern.len) {
            if (pattern[i] == '(') depth += 1;
            if (pattern[i] == ')' && depth > 0) depth -= 1;
        }
        if (i == pattern.len || (!in_class && depth == 0 && pattern[i] == '|')) {
            const branch = pattern[start..i];
            if (regexMatchBranch(branch, text, ignore_case)) return true;
            start = i + 1;
        }
    }
    return false;
}

fn regexMatchBranch(branch: []const u8, text: []const u8, ignore_case: bool): bool {
    if (branch.len > 0 && branch[0] == '^') {
        return regexMatchHere(branch[1..], 0, text, 0, ignore_case);
    }
    let pos: usize = 0;
    while (pos <= text.len) : (pos += 1) {
        if (regexMatchHere(branch, 0, text, pos, ignore_case)) return true;
    }
    return false;
}

fn regexMatchHere(pat: []const u8, pi: usize, text: []const u8, ti: usize, ic: bool): bool {
    if (pi >= pat.len) return true;
    if (pat[pi] == '$' && pi + 1 == pat.len) return ti == text.len;

    // Handle parenthesized group `(...)`
    if (pat[pi] == '(') {
        const close = findMatchingParen(pat, pi) ?? return false;
        const inner = pat[pi + 1 .. close];
        const next_pi = close + 1;
        let quant: u8 = 0;
        let after_pi = next_pi;
        if (next_pi < pat.len && (pat[next_pi] == '?' || pat[next_pi] == '*' || pat[next_pi] == '+')) {
            quant = pat[next_pi];
            after_pi = next_pi + 1;
        }
        if (quant == '?') {
            if (regexMatchHere(pat, after_pi, text, ti, ic)) return true;
        }
        // Try matching inner group at `ti`
        let end_ti = ti;
        while (end_ti <= text.len) : (end_ti += 1) {
            if (regexMatchExact(inner, text[ti..end_ti], ic)) {
                if (regexMatchHere(pat, after_pi, text, end_ti, ic)) return true;
                if ((quant == '*' || quant == '+') && end_ti > ti) {
                    if (regexMatchHere(pat, pi, text, end_ti, ic)) return true;
                }
            }
        }
        if (quant == '*') {
            return regexMatchHere(pat, after_pi, text, ti, ic);
        }
        return false;
    }

    // Parse single atom
    const atom_end = regexAtomEnd(pat, pi);
    let quant: u8 = 0;
    let next_pi = atom_end;
    if (atom_end < pat.len && (pat[atom_end] == '*' || pat[atom_end] == '+' || pat[atom_end] == '?')) {
        quant = pat[atom_end];
        next_pi = atom_end + 1;
    }

    if (quant == '*') {
        return regexMatchStar(pat, pat[pi..atom_end], next_pi, text, ti, ic);
    }
    if (quant == '+') {
        if (ti < text.len && regexMatchAtom(pat[pi..atom_end], text[ti], ic)) {
            return regexMatchStar(pat, pat[pi..atom_end], next_pi, text, ti + 1, ic);
        }
        return false;
    }
    if (quant == '?') {
        if (ti < text.len && regexMatchAtom(pat[pi..atom_end], text[ti], ic)) {
            if (regexMatchHere(pat, next_pi, text, ti + 1, ic)) return true;
        }
        return regexMatchHere(pat, next_pi, text, ti, ic);
    }

    if (ti < text.len && regexMatchAtom(pat[pi..atom_end], text[ti], ic)) {
        return regexMatchHere(pat, next_pi, text, ti + 1, ic);
    }
    return false;
}

fn regexMatchStar(
    pat: []const u8,
    atom_slice: []const u8,
    next_pi: usize,
    text: []const u8,
    ti: usize,
    ic: bool,
): bool {
    let max_ti = ti;
    while (max_ti < text.len && regexMatchAtom(atom_slice, text[max_ti], ic)) : (max_ti += 1) {}
    let cur = max_ti;
    while (true) {
        if (regexMatchHere(pat, next_pi, text, cur, ic)) return true;
        if (cur == ti) break;
        cur -= 1;
    }
    return false;
}

fn regexMatchExact(pat: []const u8, text: []const u8, ic: bool): bool {
    // Match `^pat$`
    return regexMatchHereExact(pat, 0, text, 0, ic);
}

fn regexMatchHereExact(pat: []const u8, pi: usize, text: []const u8, ti: usize, ic: bool): bool {
    if (pi >= pat.len) return ti == text.len;
    const atom_end = regexAtomEnd(pat, pi);
    let quant: u8 = 0;
    let next_pi = atom_end;
    if (atom_end < pat.len && (pat[atom_end] == '*' || pat[atom_end] == '+' || pat[atom_end] == '?')) {
        quant = pat[atom_end];
        next_pi = atom_end + 1;
    }
    if (quant == '*') {
        let cur = ti;
        while (cur < text.len && regexMatchAtom(pat[pi..atom_end], text[cur], ic)) : (cur += 1) {}
        while (true) {
            if (regexMatchHereExact(pat, next_pi, text, cur, ic)) return true;
            if (cur == ti) break;
            cur -= 1;
        }
        return false;
    }
    if (quant == '+') {
        if (ti < text.len && regexMatchAtom(pat[pi..atom_end], text[ti], ic)) {
            let cur = ti + 1;
            while (cur < text.len && regexMatchAtom(pat[pi..atom_end], text[cur], ic)) : (cur += 1) {}
            while (true) {
                if (regexMatchHereExact(pat, next_pi, text, cur, ic)) return true;
                if (cur == ti + 1) break;
                cur -= 1;
            }
        }
        return false;
    }
    if (quant == '?') {
        if (ti < text.len && regexMatchAtom(pat[pi..atom_end], text[ti], ic)) {
            if (regexMatchHereExact(pat, next_pi, text, ti + 1, ic)) return true;
        }
        return regexMatchHereExact(pat, next_pi, text, ti, ic);
    }
    if (ti < text.len && regexMatchAtom(pat[pi..atom_end], text[ti], ic)) {
        return regexMatchHereExact(pat, next_pi, text, ti + 1, ic);
    }
    return false;
}

fn findMatchingParen(pat: []const u8, open_idx: usize): usize? {
    let depth: usize = 0;
    let i = open_idx;
    while (i < pat.len) : (i += 1) {
        if (pat[i] == '\\') {
            i += 1;
            continue;
        }
        if (pat[i] == '(') depth += 1;
        if (pat[i] == ')') {
            depth -= 1;
            if (depth == 0) return i;
        }
    }
    return null;
}

fn regexAtomEnd(pat: []const u8, pi: usize): usize {
    if (pat[pi] == '\\' && pi + 1 < pat.len) return pi + 2;
    if (pat[pi] == '[') {
        let j = pi + 1;
        if (j < pat.len && pat[j] == '^') j += 1;
        if (j < pat.len && pat[j] == ']') j += 1;
        while (j < pat.len) : (j += 1) {
            if (pat[j] == '\\') {
                j += 1;
                continue;
            }
            if (pat[j] == ']') return j + 1;
        }
        return pat.len;
    }
    return pi + 1;
}

fn regexMatchAtom(atom: []const u8, ch: u8, ic: bool): bool {
    if (atom.len == 0) return false;
    if (atom.len == 1) {
        if (atom[0] == '.') return ch != '\n';
        if (ic) return toLowerByte(atom[0]) == toLowerByte(ch);
        return atom[0] == ch;
    }
    if (atom[0] == '\\') {
        const esc = atom[1];
        return switch (esc) {
            'd' => isDigit(ch),
            'D' => !isDigit(ch),
            'w' => isAlnum(ch) || ch == '_',
            'W' => !(isAlnum(ch) || ch == '_'),
            's' => isSpace(ch),
            'S' => !isSpace(ch),
            else => if (ic) toLowerByte(esc) == toLowerByte(ch) else esc == ch,
        };
    }
    if (atom[0] == '[' && atom[atom.len - 1] == ']') {
        let inner = atom[1 .. atom.len - 1];
        let negate: bool = false;
        if (inner.len > 0 && inner[0] == '^') {
            negate = true;
            inner = inner[1..];
        }
        let matched: bool = false;
        let i: usize = 0;
        while (i < inner.len) {
            if (i + 2 < inner.len && inner[i + 1] == '-') {
                const lo = if (ic) toLowerByte(inner[i]) else inner[i];
                const hi = if (ic) toLowerByte(inner[i + 2]) else inner[i + 2];
                const c = if (ic) toLowerByte(ch) else ch;
                if (c >= lo && c <= hi) matched = true;
                i += 3;
            } else {
                const target = if (ic) toLowerByte(inner[i]) else inner[i];
                const c = if (ic) toLowerByte(ch) else ch;
                if (c == target) matched = true;
                i += 1;
            }
        }
        return if (negate) !matched else matched;
    }
    return false;
}

fn extractSimpleCaptures(
    alloc: std.mem.Allocator,
    pat: []const u8,
    text: []const u8,
    ic: bool,
    params: *PathParams,
): void! {
    let cap_idx: usize = 0;
    let i: usize = 0;
    while (i < pat.len) : (i += 1) {
        if (pat[i] == '\\') {
            i += 1;
            continue;
        }
        if (pat[i] == '(') {
            const close = findMatchingParen(pat, i) ?? break;
            const inner = pat[i + 1 .. close];
            // Find first substring matching `inner`
            let start: usize = 0;
            let found: bool = false;
            while (start < text.len && !found) : (start += 1) {
                let end = text.len;
                while (end > start) : (end -= 1) {
                    if (regexMatchExact(inner, text[start..end], ic)) {
                        let key_buf: [16]u8 = undefined;
                        const key = std.fmt.bufPrint(&key_buf, "{d}", .{ cap_idx }) catch "0";
                        try params.set(alloc, key, text[start..end]);
                        cap_idx += 1;
                        found = true;
                        break;
                    }
                }
            }
            i = close;
        }
    }
}

/// Matches a request URL string against a string path pattern (with optional `base_url`).
/// Mirrors `core/utils/matching/match-request-url.ts`.
pub fn matchRequestUrl(
    alloc: std.mem.Allocator,
    url_str: []const u8,
    pattern: []const u8,
    base_url: ([]const u8)?,
): MatchResult! {
    const clean_url = try getCleanUrlString(alloc, url_str);
    defer { unsafe { alloc.free(clean_url); } }

    const normalized = try normalizePath(alloc, pattern, base_url);
    defer { unsafe { alloc.free(normalized); } }

    let compiled = try CompiledPathPattern.compile(alloc, normalized);
    defer compiled.deinit(alloc);

    return try compiled.match(alloc, clean_url);
}

/// Matches a request URL string against a `SimpleRegex` pattern.
pub fn matchRequestUrlRegex(
    alloc: std.mem.Allocator,
    url_str: []const u8,
    regex: *const SimpleRegex,
): MatchResult! {
    const clean_url = try getCleanUrlString(alloc, url_str);
    defer { unsafe { alloc.free(clean_url); } }
    return try regex.execParams(alloc, clean_url);
}

/// Static asset extensions checked by `isCommonAssetRequest`.
const COMMON_ASSET_EXTENSIONS: [24][]const u8 = .{
    ".js",
    ".mjs",
    ".cjs",
    ".css",
    ".map",
    ".png",
    ".jpg",
    ".jpeg",
    ".gif",
    ".svg",
    ".ico",
    ".webp",
    ".avif",
    ".woff",
    ".woff2",
    ".ttf",
    ".otf",
    ".eot",
    ".mp4",
    ".webm",
    ".mp3",
    ".wav",
    ".wasm",
    ".webmanifest",
};

/// Determines whether `request` is for a common static asset (images, fonts, styles, scripts).
/// Mirrors `utils/is-common-asset-request.ts`.
pub fn isCommonAssetRequest(alloc: std.mem.Allocator, request: *const MswRequest): bool {
    // 1. Check Fetch `destination` property
    if (request.destination.len > 0) {
        if (eqIgnoreCase(request.destination, "image") ||
            eqIgnoreCase(request.destination, "font") ||
            eqIgnoreCase(request.destination, "style") ||
            eqIgnoreCase(request.destination, "script") ||
            eqIgnoreCase(request.destination, "audio") ||
            eqIgnoreCase(request.destination, "video") ||
            eqIgnoreCase(request.destination, "manifest"))
        {
            return true;
        }
    }

    // 2. Check `Sec-Fetch-Dest` header
    if (dest := request.headers.get("sec-fetch-dest")) {
        if (eqIgnoreCase(dest, "image") ||
            eqIgnoreCase(dest, "font") ||
            eqIgnoreCase(dest, "style") ||
            eqIgnoreCase(dest, "script") ||
            eqIgnoreCase(dest, "audio") ||
            eqIgnoreCase(dest, "video"))
        {
            return true;
        }
    }

    // 3. Check `Accept` header for image/font/css primary types
    if (accept := request.headers.get("accept")) {
        if (startsWith(accept, "image/") || startsWith(accept, "font/") || startsWith(accept, "text/css")) {
            return true;
        }
    }

    // 4. Check URL pathname extension
    const clean = getCleanUrlString(alloc, request.url) catch return false;
    defer { unsafe { alloc.free(clean); } }
    let i: usize = 0;
    while (i < COMMON_ASSET_EXTENSIONS.len) : (i += 1) {
        const ext = COMMON_ASSET_EXTENSIONS[i];
        if (clean.len >= ext.len && eqIgnoreCase(clean[clean.len - ext.len ..], ext)) {
            return true;
        }
    }
    return false;
}
