// RFC 6265 HTTP Cookie & Set-Cookie parsing, serialization, and CookieJar management.
// Supports `Cookie` request headers, `Set-Cookie` response headers, `SameSite`, `Secure`,
// `HttpOnly`, `Domain`, `Path`, `Max-Age`, `Expires`, and `CookieJar`.

import { eqIgnoreCase } from "cap:ascii";
import { Headers, COOKIE, SET_COOKIE } from "./headers.cp";
import { HttpDateTime, trimOws, parseU64, appendU64 } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// SameSite Attribute
// ============================================================================

/// The `SameSite` cookie attribute controlling cross-site request sending.
pub enum SameSite {
    Strict,
    Lax,
    None,

    /// Return the canonical `SameSite` attribute value.
    pub fn asStr(): []const u8 {
        switch (_) {
            SameSite.Strict => return "Strict",
            SameSite.Lax => return "Lax",
            SameSite.None => return "None",
        }
    }

    /// Parse a `SameSite` attribute value (case-insensitive).
    pub static fn fromStr(raw: []const u8): SameSite? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "strict")) return SameSite.Strict;
        if (eqIgnoreCase(s, "lax")) return SameSite.Lax;
        if (eqIgnoreCase(s, "none")) return SameSite.None;
        return null;
    }
}

// ============================================================================
// Cookie (RFC 6265)
// ============================================================================

/// An HTTP cookie representing either a `Cookie` request pair or a full `Set-Cookie`
/// response header with all RFC 6265 attributes.
pub struct Cookie {
    pub name_str: []u8,
    pub value_str: []u8,
    pub path_str: ([]u8)?,
    pub domain_str: ([]u8)?,
    pub expires_val: HttpDateTime?,
    pub max_age_secs: i64?,
    pub secure_flag: bool,
    pub http_only_flag: bool,
    pub same_site_val: SameSite?,
    pub partitioned_flag: bool,
    pub allocator: std.mem.Allocator,

    /// Create a new `Cookie` with the given `name` and `value`.
    pub static fn init(allocator: std.mem.Allocator, c_name: []const u8, c_val: []const u8): !Cookie {
        const n = try unsafe { allocator.dupe(u8, c_name) };
        errdefer { unsafe { allocator.free(n); } }
        const v = try unsafe { allocator.dupe(u8, c_val) };
        return Cookie {
            name_str: n,
            value_str: v,
            path_str: null,
            domain_str: null,
            expires_val: null,
            max_age_secs: null,
            secure_flag: false,
            http_only_flag: false,
            same_site_val: null,
            partitioned_flag: false,
            allocator: allocator,
        };
    }

    /// Release all memory owned by this `Cookie`.
    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.name_str); }
        unsafe { _.allocator.free(_.value_str); }
        if (_.path_str != null) unsafe { _.allocator.free(_.path_str.?); }
        if (_.domain_str != null) unsafe { _.allocator.free(_.domain_str.?); }
    }

    /// Deep-clone this `Cookie`.
    pub fn clone(allocator: std.mem.Allocator): !Cookie {
        let out = try Cookie.init(allocator, _.name_str, _.value_str);
        errdefer out.deinit();
        if (_.path_str != null) try out.setPath(_.path_str.?);
        if (_.domain_str != null) try out.setDomain(_.domain_str.?);
        out.expires_val = _.expires_val;
        out.max_age_secs = _.max_age_secs;
        out.secure_flag = _.secure_flag;
        out.http_only_flag = _.http_only_flag;
        out.same_site_val = _.same_site_val;
        out.partitioned_flag = _.partitioned_flag;
        return out;
    }

    /// Get the cookie name.
    pub fn name(): []const u8 {
        return _.name_str;
    }

    /// Get the cookie value.
    pub fn value(): []const u8 {
        return _.value_str;
    }

    /// Update the cookie value.
    pub fn setValue(*_, new_val: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, new_val) };
        unsafe { _.allocator.free(_.value_str); }
        _.value_str = dup;
    }

    /// Get the `Path` attribute, if set.
    pub fn path(): ([]const u8)? {
        if (_.path_str != null) return _.path_str.?;
        return null;
    }

    /// Set the `Path` attribute.
    pub fn setPath(*_, p: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, p) };
        if (_.path_str != null) unsafe { _.allocator.free(_.path_str.?); }
        _.path_str = dup;
    }

    /// Get the `Domain` attribute, if set.
    pub fn domain(): ([]const u8)? {
        if (_.domain_str != null) return _.domain_str.?;
        return null;
    }

    /// Set the `Domain` attribute.
    pub fn setDomain(*_, d: []const u8): !void {
        const dup = try unsafe { _.allocator.dupe(u8, d) };
        if (_.domain_str != null) unsafe { _.allocator.free(_.domain_str.?); }
        _.domain_str = dup;
    }

    /// Get the `Expires` attribute, if set.
    pub fn expires(): HttpDateTime? {
        return _.expires_val;
    }

    /// Set the `Expires` attribute.
    pub fn setExpires(*_, dt: HttpDateTime?) {
        _.expires_val = dt;
    }

    /// Get the `Max-Age` attribute in seconds, if set.
    pub fn maxAge(): i64? {
        return _.max_age_secs;
    }

    /// Set the `Max-Age` attribute in seconds.
    pub fn setMaxAge(*_, secs: i64?) {
        _.max_age_secs = secs;
    }

    /// Check whether the `Secure` flag is set.
    pub fn isSecure(): bool {
        return _.secure_flag;
    }

    /// Set the `Secure` flag.
    pub fn setSecure(*_, s: bool) {
        _.secure_flag = s;
    }

    /// Check whether the `HttpOnly` flag is set.
    pub fn isHttpOnly(): bool {
        return _.http_only_flag;
    }

    /// Set the `HttpOnly` flag.
    pub fn setHttpOnly(*_, h: bool) {
        _.http_only_flag = h;
    }

    /// Get the `SameSite` attribute, if set.
    pub fn sameSite(): SameSite? {
        return _.same_site_val;
    }

    /// Set the `SameSite` attribute.
    pub fn setSameSite(*_, ss: SameSite?) {
        _.same_site_val = ss;
    }

    /// Check whether the `Partitioned` flag is set.
    pub fn isPartitioned(): bool {
        return _.partitioned_flag;
    }

    /// Set the `Partitioned` flag.
    pub fn setPartitioned(*_, p: bool) {
        _.partitioned_flag = p;
    }

    /// Mark this cookie as a removal cookie (`Max-Age=0`, empty value, epoch `Expires`).
    pub fn makeRemoval(*_): !void {
        try _.setValue("");
        _.max_age_secs = 0;
        _.expires_val = HttpDateTime.fromUnixSeconds(0);
    }

    /// Format as a `Cookie` request pair (`"name=value"`).
    pub fn toPairString(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.name_str);
        try out.appendByte('=');
        try out.appendSlice(_.value_str);
        return out.toOwnedSlice();
    }

    /// Format as a full RFC 6265 `Set-Cookie` header value with all configured attributes.
    pub fn toSetCookieHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.name_str);
        try out.append(allocator, '=');
        try out.appendSlice(allocator, _.value_str);
        if (_.expires_val != null) {
            try out.appendSlice(allocator, "; Expires=");
            let dbuf: [32]u8 = undefined;
            try out.appendSlice(allocator, _.expires_val.?.formatImf(&dbuf));
        }
        if (_.max_age_secs != null) {
            try out.appendSlice(allocator, "; Max-Age=");
            const ma = _.max_age_secs.?;
            if (ma < 0) {
                try out.append(allocator, '-');
                const abs_ma: u64 = @intCast(-ma);
                try appendU64(allocator, &out, abs_ma);
            } else {
                const pos_ma: u64 = @intCast(ma);
                try appendU64(allocator, &out, pos_ma);
            }
        }
        if (_.domain_str != null) {
            try out.appendSlice(allocator, "; Domain=");
            try out.appendSlice(allocator, _.domain_str.?);
        }
        if (_.path_str != null) {
            try out.appendSlice(allocator, "; Path=");
            try out.appendSlice(allocator, _.path_str.?);
        }
        if (_.secure_flag) {
            try out.appendSlice(allocator, "; Secure");
        }
        if (_.http_only_flag) {
            try out.appendSlice(allocator, "; HttpOnly");
        }
        if (_.same_site_val != null) {
            try out.appendSlice(allocator, "; SameSite=");
            try out.appendSlice(allocator, _.same_site_val.?.asStr());
        }
        if (_.partitioned_flag) {
            try out.appendSlice(allocator, "; Partitioned");
        }
        return out.toOwnedSlice(allocator);
    }

    /// Append this cookie as a `Set-Cookie` header on `Headers`.
    pub fn applySetCookie(headers: *Headers): !void {
        const val = try _.toSetCookieHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.append(SET_COOKIE, val);
    }

    /// Parse a single `Set-Cookie` header value into a `Cookie` with all attributes.
    pub static fn parseSetCookie(allocator: std.mem.Allocator, raw: []const u8): Cookie? {
        const trimmed = trimOws(raw);
        if (trimmed.len == 0) return null;

        // First segment before ';' is name=value
        let semi: usize = trimmed.len;
        let i: usize = 0;
        while (i < trimmed.len) {
            if (trimmed[i] == ';') {
                semi = i;
                break;
            }
            i += 1;
        }
        const pair = trimOws(trimmed[0..semi]);
        let eq: usize? = null;
        let j: usize = 0;
        while (j < pair.len) {
            if (pair[j] == '=') {
                eq = j;
                break;
            }
            j += 1;
        }
        if (eq == null) return null;
        const cname = trimOws(pair[0..eq.?]);
        if (cname.len == 0) return null;
        let cval = trimOws(pair[eq.? + 1 .. pair.len]);
        // Strip optional surrounding double quotes on cookie value
        if (cval.len >= 2 && cval[0] == '"' && cval[cval.len - 1] == '"') {
            cval = cval[1 .. cval.len - 1];
        }
        let cookie = Cookie.init(allocator, cname, cval) catch return null;

        // Parse remaining semicolon-separated attributes
        if (semi < trimmed.len) {
            let pos = semi + 1;
            while (pos < trimmed.len) {
                let end = pos;
                while (end < trimmed.len && trimmed[end] != ';') end += 1;
                const attr = trimOws(trimmed[pos..end]);
                if (attr.len > 0) {
                    let aeq: usize? = null;
                    let k: usize = 0;
                    while (k < attr.len) {
                        if (attr[k] == '=') {
                            aeq = k;
                            break;
                        }
                        k += 1;
                    }
                    if (aeq == null) {
                        if (eqIgnoreCase(attr, "secure")) {
                            cookie.secure_flag = true;
                        } else if (eqIgnoreCase(attr, "httponly")) {
                            cookie.http_only_flag = true;
                        } else if (eqIgnoreCase(attr, "partitioned")) {
                            cookie.partitioned_flag = true;
                        }
                    } else {
                        const akey = trimOws(attr[0..aeq.?]);
                        const aval = trimOws(attr[aeq.? + 1 .. attr.len]);
                        if (eqIgnoreCase(akey, "path")) {
                            cookie.setPath(aval) catch { cookie.deinit(); return null; };
                        } else if (eqIgnoreCase(akey, "domain")) {
                            cookie.setDomain(aval) catch { cookie.deinit(); return null; };
                        } else if (eqIgnoreCase(akey, "expires")) {
                            const dt = HttpDateTime.parse(aval);
                            if (dt != null) cookie.expires_val = dt;
                        } else if (eqIgnoreCase(akey, "max-age")) {
                            const parsed_ma = parseSignedI64(aval);
                            if (parsed_ma != null) cookie.max_age_secs = parsed_ma;
                        } else if (eqIgnoreCase(akey, "samesite")) {
                            const ss = SameSite.fromStr(aval);
                            if (ss != null) cookie.same_site_val = ss;
                        }
                    }
                }
                if (end >= trimmed.len) break;
                pos = end + 1;
            }
        }
        return cookie;
    }
}

fn parseSignedI64(raw: []const u8): i64? {
    const s = trimOws(raw);
    if (s.len == 0) return null;
    if (s[0] == '-') {
        const mag = parseU64(s[1..s.len]) orelse return null;
        if (mag > 9223372036854775807) return null;
        return -@as(i64, @intCast(mag));
    }
    const mag = parseU64(s) orelse return null;
    if (mag > 9223372036854775807) return null;
    return @intCast(mag);
}

// ============================================================================
// CookieJar
// ============================================================================

/// A collection of HTTP cookies supporting request `Cookie:` parsing,
/// response `Set-Cookie:` collection, lookup, mutation, and removal.
pub struct CookieJar {
    pub cookies: std.ArrayList(Cookie),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): CookieJar {
        return CookieJar {
            cookies: std.ArrayList(Cookie).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            _.cookies.items[i].deinit();
            i += 1;
        }
        _.cookies.deinit(_.allocator);
    }

    /// Add or replace a cookie by name.
    pub fn add(*_, c: Cookie): !void {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name(), c.name())) {
                _.cookies.items[i].deinit();
                _.cookies.items[i] = c;
                return;
            }
            i += 1;
        }
        try _.cookies.append(_.allocator, c);
    }

    /// Look up a cookie by name.
    pub fn get(*_, c_name: []const u8): (*const Cookie)? {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name(), c_name)) {
                return &_.cookies.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Look up a cookie's value string by name.
    pub fn getValue(c_name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name(), c_name)) {
                return _.cookies.items[i].value();
            }
            i += 1;
        }
        return null;
    }

    /// Remove a cookie by name. Returns `true` if a cookie was removed.
    pub fn remove(*_, c_name: []const u8): bool {
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (std.mem.eql(u8, _.cookies.items[i].name(), c_name)) {
                let removed = _.cookies.orderedRemove(i);
                removed.deinit();
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn len(): usize {
        return _.cookies.items.len;
    }

    pub fn isEmpty(): bool {
        return _.cookies.items.len == 0;
    }

    /// Parse a `Cookie` request header (`"a=1; b=2; c=3"`) into this jar.
    pub fn parseCookieHeader(*_, raw: []const u8): !void {
        let pos: usize = 0;
        while (pos < raw.len) {
            let end = pos;
            while (end < raw.len && raw[end] != ';') end += 1;
            const pair = trimOws(raw[pos..end]);
            if (pair.len > 0) {
                let eq: usize? = null;
                let k: usize = 0;
                while (k < pair.len) {
                    if (pair[k] == '=') {
                        eq = k;
                        break;
                    }
                    k += 1;
                }
                if (eq != null) {
                    const cname = trimOws(pair[0..eq.?]);
                    let cval = trimOws(pair[eq.? + 1 .. pair.len]);
                    if (cval.len >= 2 && cval[0] == '"' && cval[cval.len - 1] == '"') {
                        cval = cval[1 .. cval.len - 1];
                    }
                    if (cname.len > 0) {
                        const c = try Cookie.init(_.allocator, cname, cval);
                        try _.add(c);
                    }
                }
            }
            if (end >= raw.len) break;
            pos = end + 1;
        }
    }

    /// Parse all `Cookie` headers from a `Headers` map into a new `CookieJar`.
    pub static fn fromRequestHeaders(allocator: std.mem.Allocator, headers: *Headers): !CookieJar {
        let jar = CookieJar.init(allocator);
        errdefer jar.deinit();
        const vals = headers.get(COOKIE);
        if (vals != null) {
            let i: usize = 0;
            while (i < vals.?.len()) {
                const hv = vals.?.get(i).?;
                try jar.parseCookieHeader(hv.asStr());
                i += 1;
            }
        }
        return jar;
    }

    /// Parse all `Set-Cookie` headers from a `Headers` map into a new `CookieJar`.
    pub static fn fromResponseHeaders(allocator: std.mem.Allocator, headers: *Headers): !CookieJar {
        let jar = CookieJar.init(allocator);
        errdefer jar.deinit();
        const vals = headers.get(SET_COOKIE);
        if (vals != null) {
            let i: usize = 0;
            while (i < vals.?.len()) {
                const hv = vals.?.get(i).?;
                const parsed = Cookie.parseSetCookie(allocator, hv.asStr());
                if (parsed != null) {
                    try jar.add(parsed.?);
                }
                i += 1;
            }
        }
        return jar;
    }

    /// Format all cookies in this jar as a single `Cookie` request header value (`"a=1; b=2"`).
    pub fn toCookieHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.cookies.items.len) {
            if (i > 0) try out.appendSlice("; ");
            try out.appendSlice(_.cookies.items[i].name());
            try out.appendByte('=');
            try out.appendSlice(_.cookies.items[i].value());
            i += 1;
        }
        return out.toOwnedSlice();
    }

    /// Apply this jar as a `Cookie` header on request `Headers`.
    pub fn applyToRequestHeaders(headers: *Headers): !void {
        if (_.cookies.items.len == 0) return;
        const val = try _.toCookieHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(COOKIE, val);
    }
}
