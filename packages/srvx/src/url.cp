const std = @import("std");
import { OwnedBytes } from "cap:col";

import { SrvxError } from "./types.cp";

pub struct QueryParam {
    pub key: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct FastSearchParams {
    pub params: std.ArrayList(QueryParam) = .empty,

    pub static fn parse(allocator: std.mem.Allocator, raw_search: []const u8): !FastSearchParams {
        let out = FastSearchParams{};
        errdefer out.deinit(allocator);
        let q = raw_search;
        if (q.len > 0 && q[0] == '?') q = q[1..];
        if (q.len == 0) return out;

        let it = std.mem.splitScalar(u8, q, '&');
        while (part := it.next()) {
            if (part.len == 0) continue;
            if (eq := std.mem.indexOfScalar(u8, part, '=')) {
                const k = try percentDecode(allocator, part[0..eq]);
                errdefer { unsafe { allocator.free(k); } }
                const v = try percentDecode(allocator, part[eq + 1 ..]);
                errdefer { unsafe { allocator.free(v); } }
                try out.params.append(allocator, QueryParam{ key: k, value: v });
            } else {
                const k = try percentDecode(allocator, part);
                errdefer { unsafe { allocator.free(k); } }
                try out.params.append(allocator, QueryParam{ key: k, value: "" });
            }
        }
        return out;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (p of _.params.items) {
            if (p.key.len > 0) unsafe { allocator.free(p.key); }
            if (p.value.len > 0) unsafe { allocator.free(p.value); }
        }
        _.params.deinit(allocator);
    }

    pub fn get(key: []const u8): ([]const u8)? {
        for (p of _.params.items) {
            if (std.mem.eql(u8, p.key, key)) return p.value;
        }
        return null;
    }

    pub fn has(key: []const u8): bool {
        return _.get(key) != null;
    }

    pub fn append(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        try _.params.append(allocator, QueryParam{
            key: try unsafe { allocator.dupe(u8, key) },
            value: try unsafe { allocator.dupe(u8, value) },
        });
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, value: []const u8): !void {
        * = _.delete(allocator, key);
        try _.append(allocator, key, value);
    }

    pub fn delete(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.params.items.len) {
            if (std.mem.eql(u8, _.params.items[i].key, key)) {
                if (_.params.items[i].key.len > 0) unsafe { allocator.free(_.params.items[i].key); }
                if (_.params.items[i].value.len > 0) unsafe { allocator.free(_.params.items[i].value); }
                * = _.params.orderedRemove(i);
                removed = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.params.items.len) : (i += 1) {
            if (i > 0) try out.appendByte('&');
            try out.appendSlice(_.params.items[i].key);
            try out.appendByte('=');
            try out.appendSlice(_.params.items[i].value);
        }
        return out.toOwnedSlice();
    }
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '+') {
            try out.appendByte(' ');
            i += 1;
        } else if (input[i] == '%' && i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null && lo != null) {
                try out.appendByte((hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
            try out.appendByte(input[i]);
            i += 1;
        } else {
            try out.appendByte(input[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

pub struct FastURL {
    pub href: []const u8 = "",
    pub protocol: []const u8 = "http:",
    pub username: []const u8 = "",
    pub password: []const u8 = "",
    pub hostname: []const u8 = "",
    pub port: []const u8 = "",
    pub host: []const u8 = "",
    pub pathname: []const u8 = "/",
    pub search: []const u8 = "",
    pub hash: []const u8 = "",
    pub owned_buf: []const u8 = "",

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !FastURL {
        const buf = try unsafe { allocator.dupe(u8, raw) };
        errdefer { unsafe { allocator.free(buf); } }

        const scheme_end = std.mem.indexOf(u8, buf, "://") ?? return SrvxError.InvalidUrl;
        if (scheme_end == 0) return SrvxError.InvalidUrl;

        let u = FastURL{
            href: buf,
            protocol: buf[0 .. scheme_end + 1],
            owned_buf: buf,
        };

        let rest = buf[scheme_end + 3 ..];
        if (hash_idx := std.mem.indexOfScalar(u8, rest, '#')) {
            u.hash = rest[hash_idx..];
            rest = rest[0..hash_idx];
        }
        if (q_idx := std.mem.indexOfScalar(u8, rest, '?')) {
            u.search = rest[q_idx..];
            rest = rest[0..q_idx];
        }
        let authority = rest;
        if (slash_idx := std.mem.indexOfScalar(u8, rest, '/')) {
            u.pathname = rest[slash_idx..];
            authority = rest[0..slash_idx];
        } else {
            u.pathname = "/";
        }
        if (authority.len == 0) return SrvxError.InvalidUrl;

        let hostport = authority;
        if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) {
            const userinfo = authority[0..at];
            hostport = authority[at + 1 ..];
            if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
                u.username = userinfo[0..colon];
                u.password = userinfo[colon + 1 ..];
            } else {
                u.username = userinfo;
            }
        }
        if (hostport.len == 0) return SrvxError.InvalidUrl;
        u.host = hostport;

        if (hostport[0] == '[') {
            const close_b = std.mem.indexOfScalar(u8, hostport, ']') ?? return SrvxError.InvalidUrl;
            u.hostname = hostport[0 .. close_b + 1];
            if (close_b + 1 < hostport.len && hostport[close_b + 1] == ':') {
                u.port = hostport[close_b + 2 ..];
            }
        } else if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            u.hostname = hostport[0..colon];
            u.port = hostport[colon + 1 ..];
        } else {
            u.hostname = hostport;
        }
        return u;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.owned_buf.len > 0) unsafe { allocator.free(_.owned_buf); }
        _.owned_buf = "";
    }

    pub fn origin(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{s}//{s}", .{ _.protocol, _.host });
    }

    pub fn searchParams(allocator: std.mem.Allocator): !FastSearchParams {
        return FastSearchParams.parse(allocator, _.search);
    }

    pub fn effectivePort(): u16 {
        if (_.port.len > 0) {
            return std.fmt.parseInt(u16, _.port, 10) catch 0;
        }
        if (std.mem.eql(u8, _.protocol, "https:")) return 443;
        if (std.mem.eql(u8, _.protocol, "http:")) return 80;
        return 0;
    }

    pub fn formatHref(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{s}//{s}{s}{s}{s}", .{
            _.protocol,
            _.host,
            _.pathname,
            _.search,
            _.hash,
        });
    }
}

pub fn buildServerUrl(allocator: std.mem.Allocator, is_tls: bool, hostname: []const u8, port: u16): ![]u8 {
    const scheme = if (is_tls) "https" else "http";
    const display_host = if (std.mem.eql(u8, hostname, "0.0.0.0") || std.mem.eql(u8, hostname, "::"))
        "localhost"
    else
        hostname;
    const is_default = (is_tls && port == 443) || (!is_tls && port == 80);
    if (is_default) {
        return std.fmt.allocPrint(allocator, "{s}://{s}/", .{ scheme, display_host });
    }
    return std.fmt.allocPrint(allocator, "{s}://{s}:{d}/", .{ scheme, display_host, port });
}
