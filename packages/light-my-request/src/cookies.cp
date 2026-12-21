// light-my-request RFC 6265 cookie path matching, request cookie encoding, and Set-Cookie parsing
const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Request cookie descriptor passed in `InjectOptions.cookies`.
pub struct RequestCookie {
    pub name: []const u8,
    pub value: []const u8,
    pub path: ([]const u8)? = null,

    pub static fn init(name: []const u8, value: []const u8): RequestCookie {
        return RequestCookie { name: name, value: value, path: null };
    }

    pub static fn withPath(name: []const u8, value: []const u8, path: []const u8): RequestCookie {
        return RequestCookie { name: name, value: value, path: path };
    }
}

/// Parsed response `Set-Cookie` record (`Response.cookies`).
pub struct ResponseCookie {
    pub name: []const u8,
    pub value: []const u8,
    pub path: ([]const u8)? = null,
    pub domain: ([]const u8)? = null,
    pub expires: ([]const u8)? = null,
    pub max_age: i64? = null,
    pub secure: bool = false,
    pub http_only: bool = false,
    pub same_site: ([]const u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
        if (p := _.path) unsafe { alloc.free(p); }
        if (d := _.domain) unsafe { alloc.free(d); }
        if (e := _.expires) unsafe { alloc.free(e); }
        if (s := _.same_site) unsafe { alloc.free(s); }
    }
}

/// RFC 6265 §5.1.4 cookie-path matching (`cookiePathMatches`).
/// A cookie with no Path is treated as `"/"`, matching every request path.
pub fn cookiePathMatches(cookie_path_opt: ([]const u8)?, request_path: []const u8): bool {
    let path: []const u8 = "/";
    if (cp := cookie_path_opt) {
        if (cp.len > 0) path = cp;
    }
    if (std.mem.eql(u8, request_path, path)) {
        return true;
    }
    if (!std.mem.startsWith(u8, request_path, path)) {
        return false;
    }
    if (path[path.len - 1] == '/') {
        return true;
    }
    return request_path.len > path.len && request_path[path.len] == '/';
}

/// Encode matching request cookies into a single `Cookie` header string (`name=value; name2=value2`).
pub fn encodeCookiesHeader(
    alloc: std.mem.Allocator,
    cookies: []const RequestCookie,
    request_path: []const u8,
): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let count: usize = 0;
    for (c of cookies) {
        if (!cookiePathMatches(c.path, request_path)) continue;
        if (count > 0) {
            try out.appendSlice("; ");
        }
        try out.appendSlice(c.name);
        try out.appendByte('=');
        try out.appendSlice(c.value);
        count += 1;
    }
    return try out.toOwnedSlice();
}

/// Encode matching request cookies into individual `name=value` strings (`encodeCookies`).
pub fn encodeCookies(
    alloc: std.mem.Allocator,
    cookies: []const RequestCookie,
    request_path: []const u8,
): ![][]u8 {
    let out = std.ArrayListUnmanaged([]u8).empty;
    errdefer out.deinit(alloc);
    for (c of cookies) {
        if (!cookiePathMatches(c.path, request_path)) continue;
        try out.append(alloc, try std.fmt.allocPrint(alloc, "{s}={s}", .{ c.name, c.value }));
    }
    return try out.toOwnedSlice(alloc);
}

fn trimSpaces(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

fn eqIgnoreCaseAscii(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        let ca = a[i];
        let cb = b[i];
        if (ca >= 'A' && ca <= 'Z') ca += 32;
        if (cb >= 'A' && cb <= 'Z') cb += 32;
        if (ca != cb) return false;
    }
    return true;
}

/// Parse a single `Set-Cookie` header line into a `ResponseCookie`.
pub fn parseSetCookieHeader(alloc: std.mem.Allocator, header_val: []const u8): !ResponseCookie? {
    const trimmed = trimSpaces(header_val);
    if (trimmed.len == 0) return null;

    // Split on ';'
    let pos: usize = 0;
    let first_part_end: usize = trimmed.len;
    for (i of 0..trimmed.len) {
        if (trimmed[i] == ';') {
            first_part_end = @intCast(i);
            break;
        }
    }
    const nv = trimSpaces(trimmed[0..first_part_end]);
    let eq_idx: usize? = null;
    for (i of 0..nv.len) {
        if (nv[i] == '=') {
            eq_idx = @intCast(i);
            break;
        }
    }
    const eqp = eq_idx orelse return null;
    const raw_name = trimSpaces(nv[0..eqp]);
    let raw_value = trimSpaces(nv[(eqp + 1)..]);
    if (raw_value.len >= 2 && raw_value[0] == '"' && raw_value[raw_value.len - 1] == '"') {
        raw_value = raw_value[1..(raw_value.len - 1)];
    }

    let cookie = ResponseCookie {
        name: try unsafe { alloc.dupe(u8, raw_name) },
        value: try unsafe { alloc.dupe(u8, raw_value) },
    };
    errdefer cookie.deinit(alloc);

    pos = first_part_end;
    while (pos < trimmed.len) {
        if (trimmed[pos] == ';') pos += 1;
        let next_semi = pos;
        while (next_semi < trimmed.len && trimmed[next_semi] != ';') : (next_semi += 1) {}
        const part = trimSpaces(trimmed[pos..next_semi]);
        pos = next_semi;
        if (part.len == 0) continue;

        let attr_eq: usize? = null;
        for (i of 0..part.len) {
            if (part[i] == '=') {
                attr_eq = @intCast(i);
                break;
            }
        }
        if (aep := attr_eq) {
            const k = trimSpaces(part[0..aep]);
            const v = trimSpaces(part[(aep + 1)..]);
            if (eqIgnoreCaseAscii(k, "path")) {
                if (old := cookie.path) unsafe { alloc.free(old); }
                cookie.path = try unsafe { alloc.dupe(u8, v) };
            } else if (eqIgnoreCaseAscii(k, "domain")) {
                if (old := cookie.domain) unsafe { alloc.free(old); }
                cookie.domain = try unsafe { alloc.dupe(u8, v) };
            } else if (eqIgnoreCaseAscii(k, "expires")) {
                if (old := cookie.expires) unsafe { alloc.free(old); }
                cookie.expires = try unsafe { alloc.dupe(u8, v) };
            } else if (eqIgnoreCaseAscii(k, "max-age")) {
                cookie.max_age = std.fmt.parseInt(i64, v, 10) catch null;
            } else if (eqIgnoreCaseAscii(k, "samesite")) {
                if (old := cookie.same_site) unsafe { alloc.free(old); }
                cookie.same_site = try unsafe { alloc.dupe(u8, v) };
            }
        } else {
            if (eqIgnoreCaseAscii(part, "secure")) {
                cookie.secure = true;
            } else if (eqIgnoreCaseAscii(part, "httponly")) {
                cookie.http_only = true;
            }
        }
    }

    return cookie;
}

/// Parse an array of `Set-Cookie` header strings into `[]ResponseCookie`.
pub fn parseSetCookieHeaders(alloc: std.mem.Allocator, headers: []const []const u8): ![]ResponseCookie {
    let out = std.ArrayListUnmanaged(ResponseCookie).empty;
    errdefer {
        for (i of 0..out.items.len) out.items[i].deinit(alloc);
        out.deinit(alloc);
    }
    for (h of headers) {
        if (parsed := try parseSetCookieHeader(alloc, h)) {
            try out.append(alloc, parsed);
        }
    }
    return try out.toOwnedSlice(alloc);
}
