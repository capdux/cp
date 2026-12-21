// URL sanitizer & percent-decoding fast paths (port of find-my-way lib/url-sanitizer.js)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { fastDecodeURIComponent } from "fast-decode-uri-component";

pub const UrlError = error {
    BadUrl,
    InvalidPercentEncoding,
};

pub struct SanitizedUrl {
    pub path: []const u8,
    pub querystring: []const u8,
    pub should_decode_param: bool,
    pub owned_path: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (p := _.owned_path) {
            unsafe { alloc.free(p); }
            _.owned_path = null;
        }
    }
}

/// Returns the decoded ASCII byte for reserved URI component percent-sequences
/// (`%23`, `%24`, `%25`, `%26`, `%2B`, `%2C`, `%2F`, `%3A`, `%3B`, `%3D`, `%3F`, `%40`),
/// or 0 when `decodeURI` already handles the sequence.
pub fn decodeComponentCharCode(high: u8, low: u8): u8 {
    if (high == '2') {
        return switch (low) {
            '3' => '#',
            '4' => '$',
            '5' => '%',
            '6' => '&',
            'B', 'b' => '+',
            'C', 'c' => ',',
            'F', 'f' => '/',
            else => 0,
        };
    }
    if (high == '3') {
        return switch (low) {
            'A', 'a' => ':',
            'B', 'b' => ';',
            'D', 'd' => '=',
            'F', 'f' => '?',
            else => 0,
        };
    }
    if (high == '4' && low == '0') return '@';
    return 0;
}

fn hexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Strips scheme and authority from full URLs (`http://host:port/path?q=1` -> `/path?q=1`).
pub fn extractPathFromUrl(raw: []const u8): []const u8 {
    if (raw.len == 0) return "/";
    if (raw[0] == '/') return raw;
    if (scheme := std.mem.indexOf(u8, raw, "://")) {
        const after_scheme = raw[scheme + 3 ..];
        if (slash := std.mem.indexOfScalar(u8, after_scheme, '/')) {
            return after_scheme[slash..];
        }
        if (q := std.mem.indexOfScalar(u8, after_scheme, '?')) {
            return after_scheme[q..];
        }
        return "/";
    }
    return raw;
}

/// Finds the first query/fragment delimiter (`?`, `#`, and optionally `;`).
pub fn findQueryDelimiter(path: []const u8, use_semicolon: bool): usize? {
    for (i of 0..path.len) {
        const c = path[i];
        if (c == '?' || c == '#' || (use_semicolon && c == ';')) return i;
    }
    return null;
}

/// Safely decodes a URI path while preserving reserved component escapes (`%2F`, `%3F`, etc.)
/// for parameter extraction and separating the raw querystring.
pub fn safeDecodeURI(
    alloc: std.mem.Allocator,
    raw_input: []const u8,
    use_semicolon_delimiter: bool,
): !SanitizedUrl {
    const raw = extractPathFromUrl(raw_input);
    const delim_opt = findQueryDelimiter(raw, use_semicolon_delimiter);
    const path_part = if (d := delim_opt) raw[0..d] else raw;
    const query_part = if (d := delim_opt) raw[d + 1 ..] else "";

    const first_pct = std.mem.indexOfScalar(u8, path_part, '%');
    if (first_pct == null) {
        return SanitizedUrl {
            path: path_part,
            querystring: query_part,
            should_decode_param: false,
            owned_path: null,
        };
    }

    let should_decode = false;
    let should_decode_param = false;
    let i: usize = first_pct.?;
    while (i < path_part.len) {
        if (path_part[i] == '%') {
            if (i + 2 >= path_part.len) return UrlError.InvalidPercentEncoding;
            const hi = path_part[i + 1];
            const lo = path_part[i + 2];
            if (hexDigit(hi) == null || hexDigit(lo) == null) return UrlError.InvalidPercentEncoding;
            if (decodeComponentCharCode(hi, lo) != 0) {
                should_decode_param = true;
            } else {
                should_decode = true;
            }
            i += 3;
        } else {
            i += 1;
        }
    }

    if (!should_decode) {
        return SanitizedUrl {
            path: path_part,
            querystring: query_part,
            should_decode_param: should_decode_param,
            owned_path: null,
        };
    }

    // Decode only non-reserved percent-sequences; preserve reserved ones (`%2F`, `%25`, etc.)
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    while (pos < path_part.len) {
        if (path_part[pos] == '%' && pos + 2 < path_part.len) {
            const hi = path_part[pos + 1];
            const lo = path_part[pos + 2];
            if (decodeComponentCharCode(hi, lo) != 0) {
                try out.appendSlice(path_part[pos .. pos + 3]);
                pos += 3;
                continue;
            }
            const h_val = hexDigit(hi) ?? return UrlError.InvalidPercentEncoding;
            const l_val = hexDigit(lo) ?? return UrlError.InvalidPercentEncoding;
            try out.appendByte((h_val << 4) | l_val);
            pos += 3;
        } else {
            try out.appendByte(path_part[pos]);
            pos += 1;
        }
    }
    const owned = try out.toOwnedSlice();
    return SanitizedUrl {
        path: owned,
        querystring: query_part,
        should_decode_param: should_decode_param,
        owned_path: owned,
    };
}

/// Decodes a single extracted route parameter value using `fast-decode-uri-component`.
pub fn safeDecodeParam(alloc: std.mem.Allocator, raw: []const u8): ![]u8 {
    if (std.mem.indexOfScalar(u8, raw, '%') == null) {
        return try unsafe { alloc.dupe(u8, raw) };
    }
    const decoded = try fastDecodeURIComponent(alloc, raw);
    if (d := decoded) return d;
    return UrlError.InvalidPercentEncoding;
}

/// Trims a trailing slash unless the path is just `"/"`.
pub fn trimTrailingSlash(path: []const u8): []const u8 {
    if (path.len > 1 && path[path.len - 1] == '/') {
        return path[0 .. path.len - 1];
    }
    return path;
}

/// Collapses consecutive slashes (`//` -> `/`) into a freshly allocated slice.
pub fn collapseDuplicateSlashes(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let prev_slash = false;
    for (c of path) {
        if (c == '/') {
            if (!prev_slash) {
                try out.appendByte('/');
                prev_slash = true;
            }
        } else {
            try out.appendByte(c);
            prev_slash = false;
        }
    }
    return try out.toOwnedSlice();
}

/// Lowercases an ASCII path into a freshly allocated slice (for `case_sensitive = false`).
pub fn lowercasePath(alloc: std.mem.Allocator, path: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, path.len) };
    for (i of 0..path.len) {
        out[i] = std.ascii.toLower(path[i]);
    }
    return out;
}

/// Normalizes a lookup path according to `ignore_duplicate_slashes`, `ignore_trailing_slash`,
/// and `case_sensitive` router options. Returns owned slice if transformed, or null if unchanged.
pub fn normalizeLookupPath(
    alloc: std.mem.Allocator,
    path: []const u8,
    ignore_duplicate_slashes: bool,
    ignore_trailing_slash: bool,
    case_sensitive: bool,
): !([]u8)? {
    let cur: []const u8 = path;
    let owned: ([]u8)? = null;
    errdefer if (o := owned) unsafe { alloc.free(o); }

    if (ignore_duplicate_slashes && std.mem.indexOf(u8, cur, "//") != null) {
        const collapsed = try collapseDuplicateSlashes(alloc, cur);
        if (o := owned) unsafe { alloc.free(o); }
        owned = collapsed;
        cur = collapsed;
    }

    if (ignore_trailing_slash && cur.len > 1 && cur[cur.len - 1] == '/') {
        const trimmed = cur[0 .. cur.len - 1];
        if (o := owned) {
            const dup = try unsafe { alloc.dupe(u8, trimmed) };
            unsafe { alloc.free(o); }
            owned = dup;
            cur = dup;
        } else {
            const dup = try unsafe { alloc.dupe(u8, trimmed) };
            owned = dup;
            cur = dup;
        }
    }

    if (!case_sensitive) {
        let has_upper = false;
        for (c of cur) {
            if (c >= 'A' && c <= 'Z') {
                has_upper = true;
                break;
            }
        }
        if (has_upper) {
            const lower = try lowercasePath(alloc, cur);
            if (o := owned) unsafe { alloc.free(o); }
            owned = lower;
            cur = lower;
        }
    }

    return owned;
}
