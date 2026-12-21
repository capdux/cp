// attohttpc/src/cookie_jar.cp
// HTTP Cookie / Set-Cookie parsing, Cache-Control, and Content-Disposition helpers.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";

/// Parsed `Set-Cookie` HTTP response header.
pub struct Cookie {
    pub allocator: std.mem.Allocator,
    pub name: []u8,
    pub value: []u8,
    pub domain: ([]u8)?,
    pub path: ([]u8)?,
    pub max_age: i64?,
    pub secure: bool,
    pub http_only: bool,

    pub static fn parseSetCookie(allocator: std.mem.Allocator, header_val: []const u8): !Cookie? {
        let i: usize = 0;
        // First segment: name=value
        const first_semi = std.mem.indexOfScalar(u8, header_val, ';') ?? header_val.len;
        const nv = std.mem.trim(u8, header_val[0..first_semi], " \t");
        const eq = std.mem.indexOfScalar(u8, nv, '=') ?? return null;
        const name_slice = std.mem.trim(u8, nv[0..eq], " \t");
        const val_slice = std.mem.trim(u8, nv[eq + 1 ..], " \t");
        if (name_slice.len == 0) return null;

        let cookie = Cookie {
            allocator: allocator,
            name: try unsafe { allocator.dupe(u8, name_slice) },
            value: try unsafe { allocator.dupe(u8, val_slice) },
            domain: null,
            path: null,
            max_age: null,
            secure: false,
            http_only: false,
        };
        errdefer cookie.deinit();

        i = if (first_semi < header_val.len) first_semi + 1 else header_val.len;
        while (i < header_val.len) {
            const next_semi = std.mem.indexOfScalarPos(u8, header_val, i, ';') ?? header_val.len;
            const attr = std.mem.trim(u8, header_val[i..next_semi], " \t");
            i = if (next_semi < header_val.len) next_semi + 1 else header_val.len;
            if (attr.len == 0) continue;

            if (aeq := std.mem.indexOfScalar(u8, attr, '=')) {
                const k = std.mem.trim(u8, attr[0..aeq], " \t");
                const v = std.mem.trim(u8, attr[aeq + 1 ..], " \t");
                if (eqIgnoreCase(k, "domain")) {
                    if (old := cookie.domain) unsafe { allocator.free(old); }
                    cookie.domain = try unsafe { allocator.dupe(u8, v) };
                } else if (eqIgnoreCase(k, "path")) {
                    if (old := cookie.path) unsafe { allocator.free(old); }
                    cookie.path = try unsafe { allocator.dupe(u8, v) };
                } else if (eqIgnoreCase(k, "max-age")) {
                    cookie.max_age = std.fmt.parseInt(i64, v, 10) catch null;
                }
            } else {
                if (eqIgnoreCase(attr, "secure")) {
                    cookie.secure = true;
                } else if (eqIgnoreCase(attr, "httponly")) {
                    cookie.http_only = true;
                }
            }
        }
        return cookie;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.name); }
        unsafe { _.allocator.free(_.value); }
        if (d := _.domain) unsafe { _.allocator.free(d); }
        if (p := _.path) unsafe { _.allocator.free(p); }
    }

    /// Formats `name=value` for inclusion in an outgoing `Cookie:` request header.
    pub fn toRequestPairAlloc(allocator: std.mem.Allocator): ![]u8 {
        return std.fmt.allocPrint(allocator, "{s}={s}", .{ _.name, _.value });
    }
}

/// Simple in-memory cookie jar for `Session` reuse.
pub struct CookieJar {
    pub allocator: std.mem.Allocator,
    pub cookies: std.ArrayList(Cookie),

    pub static fn init(allocator: std.mem.Allocator): CookieJar {
        return CookieJar { allocator: allocator, cookies: .empty };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            _.cookies.items[i].deinit();
            i += 1;
        }
        _.cookies.deinit(_.allocator);
    }

    /// Stores or updates a cookie parsed from a `Set-Cookie` header value.
    pub fn storeSetCookie(*_, header_val: []const u8): !void {
        const parsed_opt = try Cookie.parseSetCookie(_.allocator, header_val);
        if (parsed_opt == null) return;
        let c = parsed_opt.?;

        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name, c.name)) {
                _.cookies.items[i].deinit();
                _.cookies.items[i] = c;
                return;
            }
            i += 1;
        }
        try _.cookies.append(_.allocator, c);
    }

    /// Formats all stored cookies matching `is_https` into a single `Cookie` header value.
    pub fn cookieHeaderAlloc(allocator: std.mem.Allocator, is_https: bool): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let count: usize = 0;
        for (c of _.cookies.items) {
            if (c.secure and !is_https) continue;
            if (ma := c.max_age) {
                if (ma <= 0) continue;
            }
            if (count > 0) try out.appendSlice("; ");
            try out.appendSlice(c.name);
            try out.appendByte('=');
            try out.appendSlice(c.value);
            count += 1;
        }
        return out.toOwnedSlice();
    }

    pub fn len(): usize {
        return _.cookies.items.len;
    }
}

/// Parsed `Cache-Control` response directives.
pub struct CacheControl {
    pub no_cache: bool,
    pub no_store: bool,
    pub must_revalidate: bool,
    pub is_public: bool,
    pub is_private: bool,
    pub max_age: u64?,

    pub static fn parse(raw: []const u8): CacheControl {
        let cc = CacheControl {
            no_cache: false,
            no_store: false,
            must_revalidate: false,
            is_public: false,
            is_private: false,
            max_age: null,
        };
        let i: usize = 0;
        while (i < raw.len) {
            const next = std.mem.indexOfScalarPos(u8, raw, i, ',') ?? raw.len;
            const dir = std.mem.trim(u8, raw[i..next], " \t");
            i = if (next < raw.len) next + 1 else raw.len;
            if (dir.len == 0) continue;

            if (eq := std.mem.indexOfScalar(u8, dir, '=')) {
                const k = std.mem.trim(u8, dir[0..eq], " \t");
                const v = std.mem.trim(u8, dir[eq + 1 ..], " \t\"");
                if (eqIgnoreCase(k, "max-age")) {
                    cc.max_age = std.fmt.parseInt(u64, v, 10) catch null;
                }
            } else {
                if (eqIgnoreCase(dir, "no-cache")) cc.no_cache = true
                else if (eqIgnoreCase(dir, "no-store")) cc.no_store = true
                else if (eqIgnoreCase(dir, "must-revalidate")) cc.must_revalidate = true
                else if (eqIgnoreCase(dir, "public")) cc.is_public = true
                else if (eqIgnoreCase(dir, "private")) cc.is_private = true;
            }
        }
        return cc;
    }
}

export {
    Cookie,
    CookieJar,
    CacheControl,
};
