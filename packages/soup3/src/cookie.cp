// packages/soup3/src/cookie.cp — HTTP Cookie, CookieJar, CookieJarText & CookieJarDB (cookie.rs + cookie_jar*.rs)

const std = @import("std");
import {
    CookieJarAcceptPolicy,
    SameSitePolicy,
    DateFormat,
    SoupErr,
    sameSitePolicyStr,
    parseSameSitePolicy,
} from "./enums_flags.cp";
import { Uri, HttpDateTime, appendSlice, tldGetBaseDomain } from "./uri_functions.cp";

pub struct Cookie {
    pub name: []const u8;
    pub value: []const u8;
    pub domain: []const u8;
    pub path: []const u8;
    pub expires_unix: (i64)?;
    pub secure: bool;
    pub http_only: bool;
    pub same_site: SameSitePolicy;

    pub static fn init(name: []const u8, value: []const u8, domain: []const u8, path: []const u8, max_age: i32): Cookie {
        const exp: (i64)? = if (max_age < 0) null else @as(i64, max_age);
        return Cookie {
            name: name,
            value: value,
            domain: domain,
            path: if (path.len > 0) path else "/",
            expires_unix: exp,
            secure: false,
            http_only: false,
            same_site: SameSitePolicy.Lax,
        };
    }

    pub static fn parse(header: []const u8, origin: (Uri)?): !Cookie {
        const trimmed = std.mem.trim(u8, header, " \t\r\n");
        if (trimmed.len == 0) { return SoupErr.InvalidCookie; }

        const first_semi = std.mem.indexOfScalar(u8, trimmed, ';') orelse trimmed.len;
        const nv = std.mem.trim(u8, trimmed[0..first_semi], " \t");
        const eq = std.mem.indexOfScalar(u8, nv, '=') orelse return SoupErr.InvalidCookie;
        const cname = std.mem.trim(u8, nv[0..eq], " \t");
        const cval = std.mem.trim(u8, nv[(eq + 1)..], " \t");
        if (cname.len == 0) { return SoupErr.InvalidCookie; }

        let c = Cookie {
            name: cname,
            value: cval,
            domain: if (orig := origin) orig.host else "",
            path: if (orig := origin) defaultCookiePath(orig.path) else "/",
            expires_unix: null,
            secure: false,
            http_only: false,
            same_site: SameSitePolicy.Lax,
        };

        if (first_semi < trimmed.len) {
            let pos = first_semi + 1;
            while (pos < trimmed.len) {
                const next_semi = std.mem.indexOfScalarPos(u8, trimmed, pos, ';') orelse trimmed.len;
                const attr = std.mem.trim(u8, trimmed[pos..next_semi], " \t");
                if (attr.len > 0) {
                    if (aeq := std.mem.indexOfScalar(u8, attr, '=')) {
                        const ak = std.mem.trim(u8, attr[0..aeq], " \t");
                        const av = std.mem.trim(u8, attr[(aeq + 1)..], " \t");
                        if (std.ascii.eqlIgnoreCase(ak, "Domain")) {
                            c.domain = std.mem.trimStart(u8, av, ".");
                        } else if (std.ascii.eqlIgnoreCase(ak, "Path")) {
                            if (av.len > 0 && av[0] == '/') { c.path = av; }
                        } else if (std.ascii.eqlIgnoreCase(ak, "Max-Age")) {
                            const ma = std.fmt.parseInt(i64, av, 10) catch 0;
                            c.expires_unix = if (ma <= 0) 0 else ma;
                        } else if (std.ascii.eqlIgnoreCase(ak, "SameSite")) {
                            c.same_site = parseSameSitePolicy(av);
                        }
                    } else {
                        if (std.ascii.eqlIgnoreCase(attr, "Secure")) {
                            c.secure = true;
                        } else if (std.ascii.eqlIgnoreCase(attr, "HttpOnly")) {
                            c.http_only = true;
                        }
                    }
                }
                if (next_semi >= trimmed.len) { break; }
                pos = next_semi + 1;
            }
        }
        return c;
    }

    pub fn setName(*_, n: []const u8) { _.name = n; }
    pub fn setValue(*_, v: []const u8) { _.value = v; }
    pub fn setDomain(*_, d: []const u8) { _.domain = std.mem.trimStart(u8, d, "."); }
    pub fn setPath(*_, p: []const u8) { _.path = p; }
    pub fn setSecure(*_, s: bool) { _.secure = s; }
    pub fn setHttpOnly(*_, h: bool) { _.http_only = h; }
    pub fn setSameSitePolicy(*_, p: SameSitePolicy) { _.same_site = p; }
    pub fn setExpires(*_, unix_ts: (i64)?) { _.expires_unix = unix_ts; }

    pub fn isExpired(now_unix: i64): bool {
        if (exp := _.expires_unix) {
            return exp <= now_unix;
        }
        return false;
    }

    pub fn domainMatches(host: []const u8): bool {
        if (_.domain.len == 0) { return false; }
        if (std.ascii.eqlIgnoreCase(host, _.domain)) { return true; }
        if (host.len > _.domain.len) {
            const diff = host.len - _.domain.len;
            if (host[diff - 1] == '.' && std.ascii.eqlIgnoreCase(host[diff..], _.domain)) {
                return true;
            }
        }
        return false;
    }

    pub fn pathMatches(req_path: []const u8): bool {
        if (_.path.len == 0 || std.mem.eql(u8, _.path, "/")) { return true; }
        if (!std.mem.startsWith(u8, req_path, _.path)) { return false; }
        if (req_path.len == _.path.len) { return true; }
        if (_.path[_.path.len - 1] == '/') { return true; }
        return req_path[_.path.len] == '/';
    }

    pub fn appliesToUri(uri: Uri): bool {
        if (_.secure && !uri.isHttps()) { return false; }
        if (!_.domainMatches(uri.host)) { return false; }
        return _.pathMatches(uri.path);
    }

    pub fn equal(other: Cookie): bool {
        return std.mem.eql(u8, _.name, other.name)
            && std.ascii.eqlIgnoreCase(_.domain, other.domain)
            && std.mem.eql(u8, _.path, other.path);
    }

    pub fn toCookieHeader(buf: []u8): []const u8 {
        let w: usize = 0;
        w = appendSlice(buf, w, _.name);
        w = appendSlice(buf, w, "=");
        w = appendSlice(buf, w, _.value);
        return buf[0..w];
    }

    pub fn toSetCookieHeader(buf: []u8): []const u8 {
        let w: usize = 0;
        w = appendSlice(buf, w, _.name);
        w = appendSlice(buf, w, "=");
        w = appendSlice(buf, w, _.value);
        if (_.domain.len > 0) {
            w = appendSlice(buf, w, "; Domain=");
            w = appendSlice(buf, w, _.domain);
        }
        if (_.path.len > 0) {
            w = appendSlice(buf, w, "; Path=");
            w = appendSlice(buf, w, _.path);
        }
        if (exp := _.expires_unix) {
            let dbuf: [64]u8 = std.mem.zeroes([64]u8);
            const dt = HttpDateTime.fromUnixSeconds(exp);
            const dstr = dt.format(DateFormat.Cookie, dbuf[0..]);
            w = appendSlice(buf, w, "; Expires=");
            w = appendSlice(buf, w, dstr);
        }
        if (_.secure) { w = appendSlice(buf, w, "; Secure"); }
        if (_.http_only) { w = appendSlice(buf, w, "; HttpOnly"); }
        w = appendSlice(buf, w, "; SameSite=");
        w = appendSlice(buf, w, sameSitePolicyStr(_.same_site));
        return buf[0..w];
    }
}

pub fn defaultCookiePath(uri_path: []const u8): []const u8 {
    if (uri_path.len == 0 || uri_path[0] != '/') { return "/"; }
    if (last := std.mem.lastIndexOfScalar(u8, uri_path, '/')) {
        if (last == 0) { return "/"; }
        return uri_path[0..last];
    }
    return "/";
}

pub const MAX_COOKIES: usize = 128;

pub struct CookieJar {
    pub cookies: [MAX_COOKIES]Cookie;
    pub len: usize;
    pub accept_policy: CookieJarAcceptPolicy;
    pub read_only: bool;
    pub persistent: bool;

    pub static fn init(): CookieJar {
        let jar = CookieJar {
            cookies: undefined,
            len: 0,
            accept_policy: CookieJarAcceptPolicy.Always,
            read_only: false,
            persistent: false,
        };
        let i: usize = 0;
        while (i < MAX_COOKIES) {
            jar.cookies[i] = Cookie.init("", "", "", "/", -1);
            i = i + 1;
        }
        return jar;
    }

    pub static fn initText(read_only: bool): CookieJar {
        let jar = CookieJar.init();
        jar.read_only = read_only;
        jar.persistent = true;
        return jar;
    }

    pub fn isPersistent(): bool { return _.persistent; }
    pub fn getAcceptPolicy(): CookieJarAcceptPolicy { return _.accept_policy; }
    pub fn setAcceptPolicy(*_, policy: CookieJarAcceptPolicy) { _.accept_policy = policy; }
    pub fn count(): usize { return _.len; }

    pub fn shouldAccept(uri: Uri, first_party: (Uri)?): bool {
        switch (_.accept_policy) {
            CookieJarAcceptPolicy.Always => return true,
            CookieJarAcceptPolicy.Never => return false,
            CookieJarAcceptPolicy.NoThirdParty, CookieJarAcceptPolicy.GrandfatheredThirdParty => {
                const fp = first_party orelse return true;
                const b1 = tldGetBaseDomain(uri.host) catch uri.host;
                const b2 = tldGetBaseDomain(fp.host) catch fp.host;
                return std.ascii.eqlIgnoreCase(b1, b2);
            },
        }
    }

    pub fn addCookie(*_, cookie: Cookie): !void {
        if (_.read_only) { return; }
        let i: usize = 0;
        while (i < _.len) {
            if (_.cookies[i].equal(cookie)) {
                _.cookies[i] = cookie;
                return;
            }
            i = i + 1;
        }
        if (_.len >= MAX_COOKIES) { return SoupErr.CapacityExceeded; }
        _.cookies[_.len] = cookie;
        _.len = _.len + 1;
    }

    pub fn deleteCookie(*_, cookie: Cookie) {
        let w: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            if (!_.cookies[i].equal(cookie)) {
                _.cookies[w] = _.cookies[i];
                w = w + 1;
            }
            i = i + 1;
        }
        _.len = w;
    }

    pub fn setCookie(*_, uri: Uri, cookie_header: []const u8): !void {
        if (!_.shouldAccept(uri, null)) { return; }
        const c = try Cookie.parse(cookie_header, uri);
        try _.addCookie(c);
    }

    pub fn setCookieWithFirstParty(*_, uri: Uri, first_party: Uri, cookie_header: []const u8): !void {
        if (!_.shouldAccept(uri, first_party)) { return; }
        const c = try Cookie.parse(cookie_header, uri);
        try _.addCookie(c);
    }

    pub fn getCookies(uri: Uri, for_http: bool, buf: []u8): []const u8 {
        let w: usize = 0;
        let first = true;
        let i: usize = 0;
        while (i < _.len) {
            const c = _.cookies[i];
            if (c.appliesToUri(uri) && (for_http || !c.http_only)) {
                if (!first) { w = appendSlice(buf, w, "; "); }
                w = appendSlice(buf, w, c.name);
                w = appendSlice(buf, w, "=");
                w = appendSlice(buf, w, c.value);
                first = false;
            }
            i = i + 1;
        }
        return buf[0..w];
    }

    pub fn purgeExpired(*_, now_unix: i64) {
        let w: usize = 0;
        let i: usize = 0;
        while (i < _.len) {
            if (!_.cookies[i].isExpired(now_unix)) {
                _.cookies[w] = _.cookies[i];
                w = w + 1;
            }
            i = i + 1;
        }
        _.len = w;
    }

    pub fn exportNetscapeText(buf: []u8): []const u8 {
        let w: usize = 0;
        w = appendSlice(buf, w, "# Netscape HTTP Cookie File\n");
        let i: usize = 0;
        while (i < _.len) {
            const c = _.cookies[i];
            w = appendSlice(buf, w, c.domain);
            w = appendSlice(buf, w, "\tTRUE\t");
            w = appendSlice(buf, w, c.path);
            w = appendSlice(buf, w, if (c.secure) "\tTRUE\t" else "\tFALSE\t");
            const exp_val: i64 = c.expires_unix orelse 0;
            const estr = std.fmt.bufPrint(buf[w..], "{d}", .{exp_val}) catch "";
            w = w + estr.len;
            w = appendSlice(buf, w, "\t");
            w = appendSlice(buf, w, c.name);
            w = appendSlice(buf, w, "\t");
            w = appendSlice(buf, w, c.value);
            w = appendSlice(buf, w, "\n");
            i = i + 1;
        }
        return buf[0..w];
    }
}
