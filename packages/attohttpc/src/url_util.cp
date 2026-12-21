// attohttpc/src/url_util.cp
// HTTP/HTTPS URL parser, relative redirect resolution, and form-urlencoded builder.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase, isAlnum, hexCharUpper, toLowerByte } from "cap:ascii";
import { AttoErrorSet } from "./error.cp";

/// Parsed HTTP/HTTPS URL components.
pub struct ParsedUrl {
    pub allocator: std.mem.Allocator,
    pub scheme: []u8,
    pub username: []u8,
    pub password: []u8,
    pub host: []u8,
    pub port: u16?,
    pub path: []u8,
    pub query: []u8,
    pub fragment: []u8,

    /// Parses an absolute URL (e.g. `https://user:pass@example.com:8443/a/b?k=v#frag`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): !ParsedUrl {
        const scheme_sep = std.mem.indexOf(u8, raw, "://") ?? return AttoErrorSet.InvalidBaseUrl;
        if (scheme_sep == 0) return AttoErrorSet.InvalidBaseUrl;

        let scheme = try unsafe { allocator.alloc(u8, scheme_sep) };
        errdefer { unsafe { allocator.free(scheme); } }
        let si: usize = 0;
        while (si < scheme_sep) {
            scheme[si] = toLowerByte(raw[si]);
            si += 1;
        }

        let rest = raw[scheme_sep + 3 ..];

        // Extract fragment
        let frag_slice: []const u8 = "";
        if (fpos := std.mem.indexOfScalar(u8, rest, '#')) {
            frag_slice = rest[fpos + 1 ..];
            rest = rest[0..fpos];
        }

        // Extract query
        let query_slice: []const u8 = "";
        if (qpos := std.mem.indexOfScalar(u8, rest, '?')) {
            query_slice = rest[qpos + 1 ..];
            rest = rest[0..qpos];
        }

        // Split authority and path
        let auth_slice: []const u8 = rest;
        let path_slice: []const u8 = "/";
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            auth_slice = rest[0..slash];
            path_slice = rest[slash..];
        }

        // Split userinfo @ hostport
        let user_slice: []const u8 = "";
        let pass_slice: []const u8 = "";
        let hostport: []const u8 = auth_slice;
        if (at := std.mem.lastIndexOfScalar(u8, auth_slice, '@')) {
            const ui = auth_slice[0..at];
            hostport = auth_slice[at + 1 ..];
            if (colon := std.mem.indexOfScalar(u8, ui, ':')) {
                user_slice = ui[0..colon];
                pass_slice = ui[colon + 1 ..];
            } else {
                user_slice = ui;
            }
        }

        if (hostport.len == 0) return AttoErrorSet.InvalidUrlHost;

        let host_slice: []const u8 = hostport;
        let port_opt: u16? = null;
        if (hostport[0] == '[') {
            // IPv6 literal: [::1]:8080
            const close = std.mem.indexOfScalar(u8, hostport, ']') ?? return AttoErrorSet.InvalidUrlHost;
            host_slice = hostport[0 .. close + 1];
            if (close + 1 < hostport.len) {
                if (hostport[close + 1] != ':') return AttoErrorSet.InvalidUrlPort;
                port_opt = std.fmt.parseInt(u16, hostport[close + 2 ..], 10) catch return AttoErrorSet.InvalidUrlPort;
            }
        } else if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
            host_slice = hostport[0..colon];
            if (colon + 1 < hostport.len) {
                port_opt = std.fmt.parseInt(u16, hostport[colon + 1 ..], 10) catch return AttoErrorSet.InvalidUrlPort;
            }
        }

        if (host_slice.len == 0) return AttoErrorSet.InvalidUrlHost;

        return ParsedUrl {
            allocator: allocator,
            scheme: scheme,
            username: try unsafe { allocator.dupe(u8, user_slice) },
            password: try unsafe { allocator.dupe(u8, pass_slice) },
            host: try unsafe { allocator.dupe(u8, host_slice) },
            port: port_opt,
            path: try unsafe { allocator.dupe(u8, path_slice) },
            query: try unsafe { allocator.dupe(u8, query_slice) },
            fragment: try unsafe { allocator.dupe(u8, frag_slice) },
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.scheme); }
        unsafe { _.allocator.free(_.username); }
        unsafe { _.allocator.free(_.password); }
        unsafe { _.allocator.free(_.host); }
        unsafe { _.allocator.free(_.path); }
        unsafe { _.allocator.free(_.query); }
        unsafe { _.allocator.free(_.fragment); }
    }

    pub fn clone(allocator: std.mem.Allocator): !ParsedUrl {
        return ParsedUrl {
            allocator: allocator,
            scheme: try unsafe { allocator.dupe(u8, _.scheme) },
            username: try unsafe { allocator.dupe(u8, _.username) },
            password: try unsafe { allocator.dupe(u8, _.password) },
            host: try unsafe { allocator.dupe(u8, _.host) },
            port: _.port,
            path: try unsafe { allocator.dupe(u8, _.path) },
            query: try unsafe { allocator.dupe(u8, _.query) },
            fragment: try unsafe { allocator.dupe(u8, _.fragment) },
        };
    }

    pub fn isHttps(): bool {
        return eqIgnoreCase(_.scheme, "https");
    }

    pub fn defaultPort(): u16? {
        if (eqIgnoreCase(_.scheme, "http")) return 80;
        if (eqIgnoreCase(_.scheme, "https")) return 443;
        return null;
    }

    pub fn effectivePort(): !u16 {
        if (p := _.port) return p;
        return _.defaultPort() ?? AttoErrorSet.InvalidUrlPort;
    }

    /// Formats the `Host` header value (omitting default port 80/443).
    pub fn hostHeaderAlloc(allocator: std.mem.Allocator): ![]u8 {
        if (p := _.port) {
            const def = _.defaultPort();
            if (def == null or def.? != p) {
                return std.fmt.allocPrint(allocator, "{s}:{d}", .{ _.host, p });
            }
        }
        return unsafe { allocator.dupe(u8, _.host) };
    }

    /// Formats the origin-form request target (`path?query`).
    pub fn requestTargetAlloc(allocator: std.mem.Allocator): ![]u8 {
        if (_.query.len > 0) {
            return std.fmt.allocPrint(allocator, "{s}?{s}", .{ _.path, _.query });
        }
        return unsafe { allocator.dupe(u8, _.path) };
    }

    /// Formats the full canonical URL string.
    pub fn toStringAlloc(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.scheme);
        try out.appendSlice("://");
        if (_.username.len > 0) {
            try out.appendSlice(_.username);
            if (_.password.len > 0) {
                try out.appendByte(':');
                try out.appendSlice(_.password);
            }
            try out.appendByte('@');
        }
        try out.appendSlice(_.host);
        if (p := _.port) {
            const pstr = try std.fmt.allocPrint(allocator, ":{d}", .{p});
            defer { unsafe { allocator.free(pstr); } }
            try out.appendSlice(pstr);
        }
        try out.appendSlice(_.path);
        if (_.query.len > 0) {
            try out.appendByte('?');
            try out.appendSlice(_.query);
        }
        if (_.fragment.len > 0) {
            try out.appendByte('#');
            try out.appendSlice(_.fragment);
        }
        return out.toOwnedSlice();
    }

    /// Appends a URL-encoded query parameter `key=value`.
    pub fn appendQueryParam(*_, key: []const u8, value: []const u8): !void {
        const enc_k = try formUrlEncodeAlloc(_.allocator, key);
        defer { unsafe { _.allocator.free(enc_k); } }
        const enc_v = try formUrlEncodeAlloc(_.allocator, value);
        defer { unsafe { _.allocator.free(enc_v); } }

        let out = OwnedBytes.init(_.allocator);
        if (_.query.len > 0) {
            try out.appendSlice(_.query);
            try out.appendByte('&');
        }
        try out.appendSlice(enc_k);
        try out.appendByte('=');
        try out.appendSlice(enc_v);

        const next_q = try out.toOwnedSlice();
        unsafe { _.allocator.free(_.query); }
        _.query = next_q;
    }

    /// Resolves a `Location` header value (absolute, scheme-relative, root-relative, or relative) against this URL.
    pub fn resolveRelative(allocator: std.mem.Allocator, location: []const u8): !ParsedUrl {
        const loc = std.mem.trim(u8, location, " \t\r\n");
        if (loc.len == 0) return AttoErrorSet.InvalidResponse;
        if (std.mem.indexOf(u8, loc, "://") != null) {
            return ParsedUrl.parse(allocator, loc);
        }
        if (loc.len >= 2 and loc[0] == '/' and loc[1] == '/') {
            const full = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ _.scheme, loc });
            defer { unsafe { allocator.free(full); } }
            return ParsedUrl.parse(allocator, full);
        }

        let target = try _.clone(allocator);
        errdefer target.deinit();

        let path_and_q = loc;
        if (fpos := std.mem.indexOfScalar(u8, path_and_q, '#')) {
            unsafe { allocator.free(target.fragment); }
            target.fragment = try unsafe { allocator.dupe(u8, path_and_q[fpos + 1 ..]) };
            path_and_q = path_and_q[0..fpos];
        } else {
            unsafe { allocator.free(target.fragment); }
            target.fragment = try unsafe { allocator.dupe(u8, "") };
        }

        if (qpos := std.mem.indexOfScalar(u8, path_and_q, '?')) {
            unsafe { allocator.free(target.query); }
            target.query = try unsafe { allocator.dupe(u8, path_and_q[qpos + 1 ..]) };
            path_and_q = path_and_q[0..qpos];
        } else {
            unsafe { allocator.free(target.query); }
            target.query = try unsafe { allocator.dupe(u8, "") };
        }

        if (path_and_q.len > 0) {
            if (path_and_q[0] == '/') {
                unsafe { allocator.free(target.path); }
                target.path = try unsafe { allocator.dupe(u8, path_and_q) };
            } else {
                const last_slash = std.mem.lastIndexOfScalar(u8, _.path, '/') ?? 0;
                const joined = try std.fmt.allocPrint(allocator, "{s}/{s}", .{ _.path[0..last_slash], path_and_q });
                unsafe { allocator.free(target.path); }
                target.path = joined;
            }
        }
        return target;
    }

    /// Returns true if two URLs share the same scheme, host (case-insensitive), and effective port.
    pub fn sameOrigin(other: *const ParsedUrl): bool {
        if (!eqIgnoreCase(_.scheme, other.scheme)) return false;
        if (!eqIgnoreCase(_.host, other.host)) return false;
        const p1 = _.effectivePort() catch return false;
        const p2 = other.effectivePort() catch return false;
        return p1 == p2;
    }
}

/// Encodes a string using `application/x-www-form-urlencoded` rules.
pub fn formUrlEncodeAlloc(allocator: std.mem.Allocator, raw: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (b of raw) {
        if (isAlnum(b) or b == '-' or b == '_' or b == '.' or b == '~') {
            try out.appendByte(b);
        } else if (b == ' ') {
            try out.appendByte('+');
        } else {
            try out.appendByte('%');
            try out.appendByte(hexCharUpper((b >> 4) & 0xF));
            try out.appendByte(hexCharUpper(b & 0xF));
        }
    }
    return out.toOwnedSlice();
}

/// Key-value pair for query parameters or URL-encoded form bodies.
pub struct FormPair {
    pub key: []const u8,
    pub value: []const u8,
}

/// Serializes a slice of `FormPair`s into `application/x-www-form-urlencoded`.
pub fn encodeFormPairsAlloc(allocator: std.mem.Allocator, pairs: []const FormPair): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let idx: usize = 0;
    for (p of pairs) {
        if (idx > 0) try out.appendByte('&');
        const ek = try formUrlEncodeAlloc(allocator, p.key);
        defer { unsafe { allocator.free(ek); } }
        const ev = try formUrlEncodeAlloc(allocator, p.value);
        defer { unsafe { allocator.free(ev); } }
        try out.appendSlice(ek);
        try out.appendByte('=');
        try out.appendSlice(ev);
        idx += 1;
    }
    return out.toOwnedSlice();
}

export {
    ParsedUrl,
    formUrlEncodeAlloc,
    FormPair,
    encodeFormPairsAlloc,
};
