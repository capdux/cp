// packages/engine.io-client/src/contrib.cp
// URI parser (parseuri), query string codec (parseqs), CookieJar (RFC 6265),
// and byte-length / random yeast utilities for Engine.IO client.

import { isAscii, toLower, trim } from "cap:ascii";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const hasCORS: bool = true;
pub const defaultBinaryType: []const u8 = "arraybuffer";

pub const QueryParam = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
};

pub const ParsedUri = struct {
    source: []u8,
    protocol: []u8,
    authority: []u8,
    userInfo: []u8,
    user: []u8,
    password: []u8,
    host: []u8,
    port: []u8,
    relative: []u8,
    path: []u8,
    directory: []u8,
    file: []u8,
    query: []u8,
    anchor: []u8,
    pathNames: std.ArrayList([]u8),
    queryKey: std.ArrayList(QueryParam),
    ipv6: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.source); }
        unsafe { alloc.free(_.protocol); }
        unsafe { alloc.free(_.authority); }
        unsafe { alloc.free(_.userInfo); }
        unsafe { alloc.free(_.user); }
        unsafe { alloc.free(_.password); }
        unsafe { alloc.free(_.host); }
        unsafe { alloc.free(_.port); }
        unsafe { alloc.free(_.relative); }
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.directory); }
        unsafe { alloc.free(_.file); }
        unsafe { alloc.free(_.query); }
        unsafe { alloc.free(_.anchor); }
        for (p of _.pathNames.items) {
            unsafe { alloc.free(p); }
        }
        _.pathNames.deinit(alloc);
        for (*q of _.queryKey.items) {
            q.deinit(alloc);
        }
        _.queryKey.deinit(alloc);
    }

    pub fn getQueryValue(key: []const u8): ([]const u8)? {
        for (q of _.queryKey.items) {
            if (std.mem.eql(u8, q.key, key)) return q.value;
        }
        return null;
    }

    pub fn isSecure(): bool {
        return std.mem.eql(u8, _.protocol, "https") or std.mem.eql(u8, _.protocol, "wss");
    }

    pub fn effectivePort(): u16 {
        const def_port: u16 = if (_.isSecure()) 443 else 80;
        if (_.port.len > 0) {
            return std.fmt.parseInt(u16, _.port, 10) catch def_port;
        }
        return def_port;
    }
};

pub fn parseUri(alloc: std.mem.Allocator, raw: []const u8): !ParsedUri {
    let uri = ParsedUri{
        source: try unsafe { alloc.dupe(u8, raw) },
        protocol: try unsafe { alloc.dupe(u8, "") },
        authority: try unsafe { alloc.dupe(u8, "") },
        userInfo: try unsafe { alloc.dupe(u8, "") },
        user: try unsafe { alloc.dupe(u8, "") },
        password: try unsafe { alloc.dupe(u8, "") },
        host: try unsafe { alloc.dupe(u8, "") },
        port: try unsafe { alloc.dupe(u8, "") },
        relative: try unsafe { alloc.dupe(u8, "") },
        path: try unsafe { alloc.dupe(u8, "") },
        directory: try unsafe { alloc.dupe(u8, "") },
        file: try unsafe { alloc.dupe(u8, "") },
        query: try unsafe { alloc.dupe(u8, "") },
        anchor: try unsafe { alloc.dupe(u8, "") },
        pathNames: .empty,
        queryKey: .empty,
        ipv6: false,
    };
    errdefer uri.deinit(alloc);

    let rest = raw;

    // 1. Extract anchor (#...)
    if (hash_idx := std.mem.indexOfScalar(u8, rest, '#')) {
        unsafe { alloc.free(uri.anchor); }
        uri.anchor = try unsafe { alloc.dupe(u8, rest[hash_idx + 1 ..]) };
        rest = rest[0..hash_idx];
    }

    // 2. Extract scheme (protocol://)
    if (scheme_idx := std.mem.indexOf(u8, rest, "://")) {
        let proto = try unsafe { alloc.dupe(u8, rest[0..scheme_idx]) };
        * = toLower(rest[0..scheme_idx], proto);
        unsafe { alloc.free(uri.protocol); }
        uri.protocol = proto;
        rest = rest[scheme_idx + 3 ..];
    } else if (std.mem.startsWith(u8, rest, "//")) {
        rest = rest[2..];
    }

    // 3. Split authority and relative path
    let rel_start: usize = rest.len;
    let idx: usize = 0;
    while (idx < rest.len) {
        const c = rest[idx];
        if (c == '/' or c == '?' or c == '#') {
            rel_start = idx;
            break;
        }
        idx += 1;
    }
    const auth_slice = rest[0..rel_start];
    const rel_slice = rest[rel_start..];

    unsafe { alloc.free(uri.authority); }
    uri.authority = try unsafe { alloc.dupe(u8, auth_slice) };
    unsafe { alloc.free(uri.relative); }
    uri.relative = try unsafe { alloc.dupe(u8, rel_slice) };

    // 4. Parse userInfo@host:port
    let host_port = auth_slice;
    if (at_idx := std.mem.lastIndexOfScalar(u8, host_port, '@')) {
        const ui = host_port[0..at_idx];
        unsafe { alloc.free(uri.userInfo); }
        uri.userInfo = try unsafe { alloc.dupe(u8, ui) };
        if (colon_idx := std.mem.indexOfScalar(u8, ui, ':')) {
            unsafe { alloc.free(uri.user); }
            uri.user = try unsafe { alloc.dupe(u8, ui[0..colon_idx]) };
            unsafe { alloc.free(uri.password); }
            uri.password = try unsafe { alloc.dupe(u8, ui[colon_idx + 1 ..]) };
        } else {
            unsafe { alloc.free(uri.user); }
            uri.user = try unsafe { alloc.dupe(u8, ui) };
        }
        host_port = host_port[at_idx + 1 ..];
    }

    // Handle IPv6 literal [::1]:port
    if (host_port.len > 0 and host_port[0] == '[') {
        uri.ipv6 = true;
        if (rb := std.mem.indexOfScalar(u8, host_port, ']')) {
            unsafe { alloc.free(uri.host); }
            uri.host = try unsafe { alloc.dupe(u8, host_port[1..rb]) };
            if (rb + 1 < host_port.len and host_port[rb + 1] == ':') {
                unsafe { alloc.free(uri.port); }
                uri.port = try unsafe { alloc.dupe(u8, host_port[rb + 2 ..]) };
            }
        } else {
            unsafe { alloc.free(uri.host); }
            uri.host = try unsafe { alloc.dupe(u8, host_port) };
        }
    } else if (colon_idx := std.mem.lastIndexOfScalar(u8, host_port, ':')) {
        unsafe { alloc.free(uri.host); }
        uri.host = try unsafe { alloc.dupe(u8, host_port[0..colon_idx]) };
        unsafe { alloc.free(uri.port); }
        uri.port = try unsafe { alloc.dupe(u8, host_port[colon_idx + 1 ..]) };
    } else {
        unsafe { alloc.free(uri.host); }
        uri.host = try unsafe { alloc.dupe(u8, host_port) };
    }

    // 5. Split relative into path and query
    let path_slice = rel_slice;
    if (q_idx := std.mem.indexOfScalar(u8, rel_slice, '?')) {
        path_slice = rel_slice[0..q_idx];
        unsafe { alloc.free(uri.query); }
        uri.query = try unsafe { alloc.dupe(u8, rel_slice[q_idx + 1 ..]) };
    }
    unsafe { alloc.free(uri.path); }
    uri.path = try unsafe { alloc.dupe(u8, path_slice) };

    if (slash_idx := std.mem.lastIndexOfScalar(u8, path_slice, '/')) {
        unsafe { alloc.free(uri.directory); }
        uri.directory = try unsafe { alloc.dupe(u8, path_slice[0 .. slash_idx + 1]) };
        unsafe { alloc.free(uri.file); }
        uri.file = try unsafe { alloc.dupe(u8, path_slice[slash_idx + 1 ..]) };
    } else {
        unsafe { alloc.free(uri.file); }
        uri.file = try unsafe { alloc.dupe(u8, path_slice) };
    }

    // 6. Populate pathNames (collapsing consecutive slashes like upstream parseuri)
    let path_it = std.mem.splitScalar(u8, path_slice, '/');
    while (seg := path_it.next()) {
        if (seg.len > 0) {
            try uri.pathNames.append(alloc, try unsafe { alloc.dupe(u8, seg) });
        }
    }

    // 7. Populate queryKey
    if (uri.query.len > 0) {
        let decoded = try decodeQueryString(alloc, uri.query);
        uri.queryKey = decoded;
    }

    return uri;
}

pub fn encodeQueryString(alloc: std.mem.Allocator, params: []const QueryParam): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    for (p of params) {
        if (i > 0) try out.append(alloc, '&');
        try appendPercentEncoded(alloc, &out, p.key);
        try out.append(alloc, '=');
        try appendPercentEncoded(alloc, &out, p.value);
        i += 1;
    }
    return try out.toOwnedSlice(alloc);
}

pub fn decodeQueryString(alloc: std.mem.Allocator, qs: []const u8): !std.ArrayList(QueryParam) {
    let list: std.ArrayList(QueryParam) = .empty;
    errdefer {
        for (*q of list.items) q.deinit(alloc);
        list.deinit(alloc);
    }
    if (qs.len == 0) return list;
    let it = std.mem.splitScalar(u8, qs, '&');
    while (pair := it.next()) {
        if (pair.len == 0) continue;
        if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
            const k = try percentDecodeAlloc(alloc, pair[0..eq]);
            errdefer { unsafe { alloc.free(k); } }
            const v = try percentDecodeAlloc(alloc, pair[eq + 1 ..]);
            try list.append(alloc, .{ key: k, value: v });
        } else {
            const k = try percentDecodeAlloc(alloc, pair);
            errdefer { unsafe { alloc.free(k); } }
            const v = try unsafe { alloc.dupe(u8, "") };
            try list.append(alloc, .{ key: k, value: v });
        }
    }
    return list;
}

pub fn appendPercentEncoded(alloc: std.mem.Allocator, out: *std.ArrayList(u8), input: []const u8): !void {
    const hex = "0123456789ABCDEF";
    for (b of input) {
        const unreserved = (b >= 'A' and b <= 'Z') or (b >= 'a' and b <= 'z') or
            (b >= '0' and b <= '9') or b == '-' or b == '_' or b == '.' or b == '~';
        if (unreserved) {
            try out.append(alloc, b);
        } else {
            try out.append(alloc, '%');
            try out.append(alloc, hex[b >> 4]);
            try out.append(alloc, hex[b & 0x0F]);
        }
    }
}

pub fn percentDecodeAlloc(alloc: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' and i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null and lo != null) {
                try out.appendByte((hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        } else if (input[i] == '+') {
            try out.appendByte(' ');
            i += 1;
            continue;
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

fn hexVal(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn utf8Length(str: []const u8): usize {
    return str.len;
}

pub fn byteLength(data: []const u8): usize {
    return data.len;
}

pub fn randomString(alloc: std.mem.Allocator, seed: u64): ![]u8 {
    const alphabet = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz-_";
    let state: u64 = seed ^ 0x9E3779B97F4A7C15;
    if (state == 0) state = 0xCAFEBABE12345678;
    let buf: [8]u8 = undefined;
    for (i of 0..8) {
        state ^= state << 13;
        state ^= state >> 7;
        state ^= state << 17;
        buf[i] = alphabet[usize(state & 63)];
    }
    return try unsafe { alloc.dupe(u8, buf[0..]) };
}

pub const CookieEntry = struct {
    name: []u8,
    value: []u8,
    expires_ms: i64? = null,
    http_only: bool = false,
    secure: bool = false,
    path: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
        if (p := _.path) unsafe { alloc.free(p); }
    }

    pub fn isExpired(now_ms: i64): bool {
        if (exp := _.expires_ms) {
            return exp <= now_ms;
        }
        return false;
    }
};

pub fn parseSetCookie(alloc: std.mem.Allocator, header: []const u8, now_ms: i64): !CookieEntry? {
    let it = std.mem.splitScalar(u8, header, ';');
    const first = it.next() orelse return null;
    const eq = std.mem.indexOfScalar(u8, first, '=') orelse return null;
    const raw_name = trim(first[0..eq]);
    if (raw_name.len == 0) return null;
    const raw_val = trim(first[eq + 1 ..]);

    let entry = CookieEntry{
        name: try unsafe { alloc.dupe(u8, raw_name) },
        value: try unsafe { alloc.dupe(u8, raw_val) },
        expires_ms: null,
        http_only: false,
        secure: false,
        path: null,
    };
    errdefer entry.deinit(alloc);

    while (attr_raw := it.next()) {
        const attr = trim(attr_raw);
        if (attr.len == 0) continue;
        if (aeq := std.mem.indexOfScalar(u8, attr, '=')) {
            const ak = trim(attr[0..aeq]);
            const av = trim(attr[aeq + 1 ..]);
            if (std.ascii.eqlIgnoreCase(ak, "max-age")) {
                if (secs := std.fmt.parseInt(i64, av, 10) catch null) {
                    entry.expires_ms = now_ms + secs * 1000;
                }
            } else if (std.ascii.eqlIgnoreCase(ak, "path")) {
                if (old := entry.path) unsafe { alloc.free(old); }
                entry.path = try unsafe { alloc.dupe(u8, av) };
            }
        } else {
            if (std.ascii.eqlIgnoreCase(attr, "httponly")) {
                entry.http_only = true;
            } else if (std.ascii.eqlIgnoreCase(attr, "secure")) {
                entry.secure = true;
            }
        }
    }
    return entry;
}

pub struct CookieJar {
    alloc: std.mem.Allocator,
    cookies: std.ArrayList(CookieEntry),

    pub static fn init(alloc: std.mem.Allocator): CookieJar {
        return .{ alloc: alloc, cookies: .empty };
    }

    pub fn deinit(*_) {
        for (*c of _.cookies.items) {
            c.deinit(_.alloc);
        }
        _.cookies.deinit(_.alloc);
    }

    pub fn parseCookies(*_, headers: []const []const u8, now_ms: i64): !void {
        for (h of headers) {
            if (entry := try parseSetCookie(_.alloc, h, now_ms)) {
                let replaced = false;
                for (*existing of _.cookies.items) {
                    if (std.mem.eql(u8, existing.name, entry.name)) {
                        existing.deinit(_.alloc);
                        existing = entry;
                        replaced = true;
                        break;
                    }
                }
                if (!replaced) {
                    try _.cookies.append(_.alloc, entry);
                }
            }
        }
    }

    pub fn buildCookieHeader(*_, now_ms: i64): ![]u8 {
        let out = OwnedBytes.init(_.alloc);
        let first = true;
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (_.cookies.items[i].isExpired(now_ms)) {
                _.cookies.items[i].deinit(_.alloc);
                * = _.cookies.orderedRemove(i);
                continue;
            }
            if (!first) try out.appendSlice("; ");
            first = false;
            try out.appendSlice(_.cookies.items[i].name);
            try out.appendByte('=');
            try out.appendSlice(_.cookies.items[i].value);
            i += 1;
        }
        return try out.toOwnedSlice();
    }

    pub fn count(): usize {
        return _.cookies.items.len;
    }
}

pub fn isAsciiSafe(s: []const u8): bool {
    return isAscii(s);
}
