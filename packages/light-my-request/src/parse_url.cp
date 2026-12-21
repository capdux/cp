// light-my-request URL & query string parser (lib/parse-url.js 1:1 port)
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const BASE_URL: []const u8 = "http://localhost";

pub struct QueryParam {
    pub key: []const u8,
    pub value: []const u8,

    pub static fn init(key: []const u8, value: []const u8): QueryParam {
        return QueryParam { key: key, value: value };
    }
}

pub struct ParsedUrl {
    pub alloc: std.mem.Allocator,
    pub protocol: []const u8,
    pub hostname: []const u8,
    pub port: []const u8,
    pub pathname: []const u8,
    pub params: std.ArrayListUnmanaged(QueryParam),

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.protocol); }
        unsafe { _.alloc.free(_.hostname); }
        unsafe { _.alloc.free(_.port); }
        unsafe { _.alloc.free(_.pathname); }
        for (p of _.params.items) {
            unsafe { _.alloc.free(p.key); }
            unsafe { _.alloc.free(p.value); }
        }
        _.params.deinit(_.alloc);
    }

    /// Return `hostname:port` or default `:80` / `:443` (`hostHeaderFromURL`).
    pub fn hostHeader(alloc: std.mem.Allocator): ![]u8 {
        if (_.port.len > 0) {
            return try std.fmt.allocPrint(alloc, "{s}:{s}", .{ _.hostname, _.port });
        }
        const default_port: []const u8 = if (std.mem.eql(u8, _.protocol, "https:")) "443" else "80";
        return try std.fmt.allocPrint(alloc, "{s}:{s}", .{ _.hostname, default_port });
    }

    /// Format `pathname + ?query` for `req.url`.
    pub fn pathWithQuery(alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try out.appendSlice(alloc, _.pathname);
        if (_.params.items.len > 0) {
            try out.append(alloc, '?');
            for (i of 0.._.params.items.len) {
                if (i > 0) try out.append(alloc, '&');
                try appendPercentEncoded(alloc, &out, _.params.items[i].key);
                try out.append(alloc, '=');
                try appendPercentEncoded(alloc, &out, _.params.items[i].value);
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Replace all occurrences of `key` with a single `value` (`searchParams.set`).
    pub fn setParam(*_, key: []const u8, value: []const u8): !void {
        _.deleteParam(key);
        try _.appendParam(key, value);
    }

    /// Append a `(key, value)` query parameter (`searchParams.append`).
    pub fn appendParam(*_, key: []const u8, value: []const u8): !void {
        try _.params.append(_.alloc, QueryParam {
            key: try unsafe { _.alloc.dupe(u8, key) },
            value: try unsafe { _.alloc.dupe(u8, value) },
        });
    }

    /// Delete all query parameters matching `key` (`searchParams.delete`).
    pub fn deleteParam(*_, key: []const u8) {
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (std.mem.eql(u8, _.params.items[i].key, key)) {
                unsafe { _.alloc.free(_.params.items[i].key); }
                unsafe { _.alloc.free(_.params.items[i].value); }
                let * = _.params.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    pub fn getParam(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }
}

fn isUnreserved(ch: u8): bool {
    return (ch >= 'A' && ch <= 'Z') ||
        (ch >= 'a' && ch <= 'z') ||
        (ch >= '0' && ch <= '9') ||
        ch == '-' || ch == '_' || ch == '.' || ch == '~';
}

pub fn appendPercentEncoded(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    const hex = "0123456789ABCDEF";
    for (ch of s) {
        if (isUnreserved(ch)) {
            try out.append(alloc, ch);
        } else if (ch == ' ') {
            try out.append(alloc, '+');
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, hex[(ch >> 4) & 0x0F]);
            try out.append(alloc, hex[ch & 0x0F]);
        }
    }
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return (ch - 'a') + 10;
    if (ch >= 'A' && ch <= 'F') return (ch - 'A') + 10;
    return null;
}

pub fn percentDecode(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '+') {
            try out.appendByte(' ');
            i += 1;
        } else if (s[i] == '%' && i + 2 < s.len) {
            const hi_opt = hexVal(s[i + 1]);
            const lo_opt = hexVal(s[i + 2]);
            if (hi_opt != null && lo_opt != null) {
                try out.appendByte((hi_opt.? << 4) | lo_opt.?);
                i += 3;
            } else {
                try out.appendByte(s[i]);
                i += 1;
            }
        } else {
            try out.appendByte(s[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}

/// Parse a `k=v&k2=v2` query string and append decoded pairs into `out`.
pub fn parseQueryStringInto(alloc: std.mem.Allocator, raw_query: []const u8, out: *std.ArrayListUnmanaged(QueryParam)): !void {
    let q = raw_query;
    if (q.len > 0 && q[0] == '?') q = q[1..];
    if (q.len == 0) return;

    let start: usize = 0;
    while (start <= q.len) {
        let end = start;
        while (end < q.len && q[end] != '&') : (end += 1) {}
        const seg = q[start..end];
        if (seg.len > 0) {
            let eq_pos: usize? = null;
            for (k of 0..seg.len) {
                if (seg[k] == '=') {
                    eq_pos = @intCast(k);
                    break;
                }
            }
            if (ep := eq_pos) {
                const dk = try percentDecode(alloc, seg[0..ep]);
                const dv = try percentDecode(alloc, seg[(ep + 1)..]);
                try out.append(alloc, QueryParam { key: dk, value: dv });
            } else {
                const dk = try percentDecode(alloc, seg);
                const dv = try unsafe { alloc.dupe(u8, "") };
                try out.append(alloc, QueryParam { key: dk, value: dv });
            }
        }
        if (end >= q.len) break;
        start = end + 1;
    }
}

/// Parse a URL string (relative, protocol-relative `//...`, or absolute `http(s)://...`)
/// and merge optional query string / query parameter overrides (`parseURL`).
pub fn parseURL(
    alloc: std.mem.Allocator,
    raw_url: []const u8,
    extra_query_str: ([]const u8)?,
    extra_params: []const QueryParam,
): !ParsedUrl {
    let protocol: []const u8 = "http:";
    let hostname: []const u8 = "localhost";
    let port: []const u8 = "";
    let rest: []const u8 = raw_url;

    // Strip fragment `#...`
    for (i of 0..rest.len) {
        if (rest[i] == '#') {
            const cut: usize = @intCast(i);
            rest = rest[0..cut];
            break;
        }
    }

    if (std.mem.startsWith(u8, rest, "http://")) {
        protocol = "http:";
        rest = rest[7..];
        let slash: usize = rest.len;
        for (i of 0..rest.len) {
            if (rest[i] == '/' || rest[i] == '?') {
                slash = @intCast(i);
                break;
            }
        }
        const auth = rest[0..slash];
        rest = rest[slash..];
        let colon: usize? = null;
        for (i of 0..auth.len) {
            if (auth[i] == ':') {
                colon = @intCast(i);
                break;
            }
        }
        if (cp := colon) {
            hostname = auth[0..cp];
            port = auth[(cp + 1)..];
        } else if (auth.len > 0) {
            hostname = auth;
        }
    } else if (std.mem.startsWith(u8, rest, "https://")) {
        protocol = "https:";
        rest = rest[8..];
        let slash: usize = rest.len;
        for (i of 0..rest.len) {
            if (rest[i] == '/' || rest[i] == '?') {
                slash = @intCast(i);
                break;
            }
        }
        const auth = rest[0..slash];
        rest = rest[slash..];
        let colon: usize? = null;
        for (i of 0..auth.len) {
            if (auth[i] == ':') {
                colon = @intCast(i);
                break;
            }
        }
        if (cp := colon) {
            hostname = auth[0..cp];
            port = auth[(cp + 1)..];
        } else if (auth.len > 0) {
            hostname = auth;
        }
    }

    // Split pathname and query string
    let q_idx: usize? = null;
    for (i of 0..rest.len) {
        if (rest[i] == '?') {
            q_idx = @intCast(i);
            break;
        }
    }

    let pathname_slice: []const u8 = rest;
    let inline_query: []const u8 = "";
    if (qi := q_idx) {
        pathname_slice = rest[0..qi];
        inline_query = rest[(qi + 1)..];
    }

    let pathname_owned: []u8 = undefined;
    if (pathname_slice.len == 0) {
        pathname_owned = try unsafe { alloc.dupe(u8, "/") };
    } else if (pathname_slice[0] != '/') {
        pathname_owned = try std.fmt.allocPrint(alloc, "/{s}", .{pathname_slice});
    } else {
        pathname_owned = try unsafe { alloc.dupe(u8, pathname_slice) };
    }

    let result = ParsedUrl {
        alloc: alloc,
        protocol: try unsafe { alloc.dupe(u8, protocol) },
        hostname: try unsafe { alloc.dupe(u8, hostname) },
        port: try unsafe { alloc.dupe(u8, port) },
        pathname: pathname_owned,
        params: std.ArrayListUnmanaged(QueryParam).empty,
    };
    errdefer result.deinit();

    if (inline_query.len > 0) {
        try parseQueryStringInto(alloc, inline_query, &result.params);
    }

    if (eqs := extra_query_str) {
        let parsed_extra = std.ArrayListUnmanaged(QueryParam).empty;
        defer {
            for (p of parsed_extra.items) {
                unsafe { alloc.free(p.key); }
                unsafe { alloc.free(p.value); }
            }
            parsed_extra.deinit(alloc);
        }
        try parseQueryStringInto(alloc, eqs, &parsed_extra);
        for (p of parsed_extra.items) {
            result.deleteParam(p.key);
        }
        for (p of parsed_extra.items) {
            try result.appendParam(p.key, p.value);
        }
    }

    for (ep of extra_params) {
        try result.setParam(ep.key, ep.value);
    }

    return result;
}
