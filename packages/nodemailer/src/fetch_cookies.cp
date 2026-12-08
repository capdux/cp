// packages/nodemailer/src/fetch_cookies.cp
// RFC 6265 Cookies jar & HTTP fetch wire builder/parser migrated from
// nodemailer@10.6.4 (`fetch/cookies.js` & `fetch/index.js`).

import { trim } from "cap:ascii";

const std = @import("std");

pub const StoredCookie = struct {
    name: []u8,
    value: []u8,
    domain: []u8,
    path: []u8,
    expires_ms: i64? = null,
    secure: bool = false,
    http_only: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.name);
        alloc.free(_.value);
        alloc.free(_.domain);
        alloc.free(_.path);
    }

    pub fn isExpired(now_ms: i64): bool {
        if (exp := _.expires_ms) return exp <= now_ms;
        return false;
    }

    pub fn matchesHost(host: []const u8): bool {
        if (_.domain.len == 0) return true;
        if (std.ascii.eqlIgnoreCase(_.domain, host)) return true;
        if (host.len > _.domain.len) {
            const diff = host.len - _.domain.len;
            if (host[diff - 1] == '.' and std.ascii.eqlIgnoreCase(host[diff..], _.domain)) {
                return true;
            }
        }
        return false;
    }

    pub fn matchesPath(req_path: []const u8): bool {
        if (_.path.len == 0 or std.mem.eql(u8, _.path, "/")) return true;
        if (std.mem.eql(u8, req_path, _.path)) return true;
        if (std.mem.startsWith(u8, req_path, _.path)) {
            if (_.path[_.path.len - 1] == '/') return true;
            if (req_path.len > _.path.len and req_path[_.path.len] == '/') return true;
        }
        return false;
    }
};

pub struct CookieStore {
    alloc: std.mem.Allocator,
    cookies: std.ArrayList(StoredCookie),

    pub static fn init(alloc: std.mem.Allocator): CookieStore {
        return .{ alloc: alloc, cookies: .empty };
    }

    pub fn deinit(*_) {
        for (*c of _.cookies.items) c.deinit(_.alloc);
        _.cookies.deinit(_.alloc);
    }

    pub fn setFromHeader(*_, header: []const u8, default_domain: []const u8, default_path: []const u8, now_ms: i64): !void {
        let it = std.mem.splitScalar(u8, header, ';');
        const first = it.next() orelse return;
        const eq = std.mem.indexOfScalar(u8, first, '=') orelse return;
        const name = trim(first[0..eq]);
        if (name.len == 0) return;
        const value = trim(first[eq + 1 ..]);

        let cookie = StoredCookie{
            name: try _.alloc.dupe(u8, name),
            value: try _.alloc.dupe(u8, value),
            domain: try _.alloc.dupe(u8, default_domain),
            path: try _.alloc.dupe(u8, default_path),
            expires_ms: null,
            secure: false,
            http_only: false,
        };
        errdefer cookie.deinit(_.alloc);

        while (attr_raw := it.next()) {
            const attr = trim(attr_raw);
            if (attr.len == 0) continue;
            if (aeq := std.mem.indexOfScalar(u8, attr, '=')) {
                const ak = trim(attr[0..aeq]);
                const av = trim(attr[aeq + 1 ..]);
                if (std.ascii.eqlIgnoreCase(ak, "domain")) {
                    const clean_dom = if (av.len > 0 and av[0] == '.') av[1..] else av;
                    _.alloc.free(cookie.domain);
                    cookie.domain = try _.alloc.dupe(u8, clean_dom);
                } else if (std.ascii.eqlIgnoreCase(ak, "path")) {
                    _.alloc.free(cookie.path);
                    cookie.path = try _.alloc.dupe(u8, av);
                } else if (std.ascii.eqlIgnoreCase(ak, "max-age")) {
                    if (secs := std.fmt.parseInt(i64, av, 10) catch null) {
                        cookie.expires_ms = now_ms + secs * 1000;
                    }
                }
            } else {
                if (std.ascii.eqlIgnoreCase(attr, "secure")) cookie.secure = true;
                if (std.ascii.eqlIgnoreCase(attr, "httponly")) cookie.http_only = true;
            }
        }

        // Replace existing cookie with same (name, domain, path)
        for (*existing of _.cookies.items) {
            if (std.mem.eql(u8, existing.name, cookie.name) and
                std.ascii.eqlIgnoreCase(existing.domain, cookie.domain) and
                std.mem.eql(u8, existing.path, cookie.path))
            {
                existing.deinit(_.alloc);
                existing = cookie;
                return;
            }
        }
        try _.cookies.append(_.alloc, cookie);
    }

    pub fn getHeaderFor(*_, host: []const u8, req_path: []const u8, is_https: bool, now_ms: i64): ![]u8 {
        let out: std.ArrayList(u8) = .empty;
        errdefer out.deinit(_.alloc);
        let first = true;
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (_.cookies.items[i].isExpired(now_ms)) {
                _.cookies.items[i].deinit(_.alloc);
                * = _.cookies.orderedRemove(i);
                continue;
            }
            const c = _.cookies.items[i];
            if ((!c.secure or is_https) and c.matchesHost(host) and c.matchesPath(req_path)) {
                if (!first) try out.appendSlice(_.alloc, "; ");
                first = false;
                try out.appendSlice(_.alloc, c.name);
                try out.append(_.alloc, '=');
                try out.appendSlice(_.alloc, c.value);
            }
            i += 1;
        }
        return try out.toOwnedSlice(_.alloc);
    }

    pub fn count(): usize {
        return _.cookies.items.len;
    }
}

pub const FetchRequestSpec = struct {
    method: []const u8 = "GET",
    host: []const u8 = "localhost",
    path: []const u8 = "/",
    content_type: ([]const u8)? = null,
    user_agent: []const u8 = "nodemailer/10.6.4",
    body: ([]const u8)? = null,
    cookie_header: ([]const u8)? = null,
    max_redirects: u8 = 5,
};

pub fn buildHttpRequestWire(alloc: std.mem.Allocator, spec: FetchRequestSpec): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.appendSlice(alloc, spec.method);
    try out.append(alloc, ' ');
    try out.appendSlice(alloc, spec.path);
    try out.appendSlice(alloc, " HTTP/1.1\r\nHost: ");
    try out.appendSlice(alloc, spec.host);
    try out.appendSlice(alloc, "\r\nUser-Agent: ");
    try out.appendSlice(alloc, spec.user_agent);
    try out.appendSlice(alloc, "\r\n");
    if (ct := spec.content_type) {
        try out.appendSlice(alloc, "Content-Type: ");
        try out.appendSlice(alloc, ct);
        try out.appendSlice(alloc, "\r\n");
    }
    if (ck := spec.cookie_header) {
        if (ck.len > 0) {
            try out.appendSlice(alloc, "Cookie: ");
            try out.appendSlice(alloc, ck);
            try out.appendSlice(alloc, "\r\n");
        }
    }
    if (b := spec.body) {
        let cl_buf: [32]u8 = undefined;
        const cl = std.fmt.bufPrint(&cl_buf, "Content-Length: {d}\r\n", .{b.len}) catch "";
        try out.appendSlice(alloc, cl);
        try out.appendSlice(alloc, "\r\n");
        try out.appendSlice(alloc, b);
    } else {
        try out.appendSlice(alloc, "\r\n");
    }
    return try out.toOwnedSlice(alloc);
}

pub fn isRedirectStatus(status: u16): bool {
    return status == 301 or status == 302 or status == 303 or status == 307 or status == 308;
}
