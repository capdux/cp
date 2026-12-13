// packages/soup3/src/http_router_middleware.cp — Dynamic Path-Param Router, Security Headers & HMAC-SHA256 Signed Cookies

const std = @import("std");
import { SoupErr } from "./enums_flags.cp";
import { appendSlice } from "./uri_functions.cp";
import { MessageHeaders } from "./message_headers.cp";
import { base64Encode } from "./auth.cp";

pub const MAX_ROUTE_PARAMS: usize = 8;
pub const MAX_DYNAMIC_ROUTES: usize = 64;

pub struct RouteParam {
    pub name: []const u8;
    pub value: []const u8;
}

pub struct RouteMatch {
    pub matched: bool;
    pub route_id: u32;
    pub params: [MAX_ROUTE_PARAMS]RouteParam;
    pub param_count: usize;

    pub static fn none(): RouteMatch {
        let rm = RouteMatch {
            matched: false,
            route_id: 0,
            params: undefined,
            param_count: 0,
        };
        let i: usize = 0;
        while (i < MAX_ROUTE_PARAMS) {
            rm.params[i] = RouteParam { name: "", value: "" };
            i = i + 1;
        }
        return rm;
    }

    pub fn getParam(name: []const u8): ([]const u8)? {
        let i: usize = 0;
        while (i < _.param_count) {
            if (std.mem.eql(u8, _.params[i].name, name)) {
                return _.params[i].value;
            }
            i = i + 1;
        }
        return null;
    }
}

pub struct DynamicRoute {
    pub method: []const u8;
    pub pattern: []const u8;
    pub route_id: u32;
    pub active: bool;
}

pub fn matchPathPattern(pattern: []const u8, path: []const u8, out_match: *RouteMatch): bool {
    out_match.param_count = 0;
    let p_pos: usize = 0;
    let s_pos: usize = 0;
    if (p_pos < pattern.len && pattern[p_pos] == '/') { p_pos = p_pos + 1; }
    if (s_pos < path.len && path[s_pos] == '/') { s_pos = s_pos + 1; }

    while (p_pos < pattern.len && s_pos < path.len) {
        const p_slash = std.mem.indexOfScalarPos(u8, pattern, p_pos, '/') orelse pattern.len;
        const p_seg = pattern[p_pos..p_slash];
        if (std.mem.eql(u8, p_seg, "*")) {
            if (out_match.param_count < MAX_ROUTE_PARAMS) {
                out_match.params[out_match.param_count] = RouteParam { name: "*", value: path[s_pos..] };
                out_match.param_count = out_match.param_count + 1;
            }
            return true;
        }
        const s_slash = std.mem.indexOfScalarPos(u8, path, s_pos, '/') orelse path.len;
        const s_seg = path[s_pos..s_slash];
        if (p_seg.len > 1 && p_seg[0] == ':') {
            if (out_match.param_count < MAX_ROUTE_PARAMS) {
                out_match.params[out_match.param_count] = RouteParam { name: p_seg[1..], value: s_seg };
                out_match.param_count = out_match.param_count + 1;
            }
        } else if (!std.mem.eql(u8, p_seg, s_seg)) {
            return false;
        }
        p_pos = if (p_slash < pattern.len) p_slash + 1 else pattern.len;
        s_pos = if (s_slash < path.len) s_slash + 1 else path.len;
    }

    // Check trailing wildcard or both exhausted
    if (p_pos < pattern.len) {
        if (std.mem.eql(u8, pattern[p_pos..], "*")) { return true; }
        return false;
    }
    return s_pos >= path.len;
}

pub struct PathRouter {
    pub routes: [MAX_DYNAMIC_ROUTES]DynamicRoute;
    pub count: usize;

    pub static fn init(): PathRouter {
        let r = PathRouter { routes: undefined, count: 0 };
        let i: usize = 0;
        while (i < MAX_DYNAMIC_ROUTES) {
            r.routes[i] = DynamicRoute { method: "", pattern: "", route_id: 0, active: false };
            i = i + 1;
        }
        return r;
    }

    pub fn add(*_, method: []const u8, pattern: []const u8, route_id: u32): !void {
        if (_.count >= MAX_DYNAMIC_ROUTES) { return SoupErr.CapacityExceeded; }
        _.routes[_.count] = DynamicRoute {
            method: method,
            pattern: pattern,
            route_id: route_id,
            active: true,
        };
        _.count = _.count + 1;
    }

    pub fn match(method: []const u8, path: []const u8): RouteMatch {
        let res = RouteMatch.none();
        let i: usize = 0;
        while (i < _.count) {
            const rt = _.routes[i];
            if (rt.active && (std.mem.eql(u8, rt.method, "*") || std.ascii.eqlIgnoreCase(rt.method, method))) {
                if (matchPathPattern(rt.pattern, path, &res)) {
                    res.matched = true;
                    res.route_id = rt.route_id;
                    return res;
                }
            }
            i = i + 1;
        }
        return RouteMatch.none();
    }

    pub fn allowedMethodsForPath(path: []const u8, buf: []u8): []const u8 {
        let w: usize = 0;
        let first = true;
        let tmp = RouteMatch.none();
        let i: usize = 0;
        while (i < _.count) {
            const rt = _.routes[i];
            if (rt.active && matchPathPattern(rt.pattern, path, &tmp)) {
                if (!first) { w = appendSlice(buf, w, ", "); }
                w = appendSlice(buf, w, rt.method);
                first = false;
            }
            i = i + 1;
        }
        return buf[0..w];
    }
}

// Standard HTTP Security Response Headers Bundle
pub struct SecurityHeaders {
    pub hsts_max_age: u64;
    pub include_subdomains: bool;
    pub frame_options: []const u8;
    pub content_type_nosniff: bool;
    pub referrer_policy: []const u8;
    pub coop: []const u8;
    pub corp: []const u8;

    pub static fn strictDefaults(): SecurityHeaders {
        return SecurityHeaders {
            hsts_max_age: 31536000,
            include_subdomains: true,
            frame_options: "DENY",
            content_type_nosniff: true,
            referrer_policy: "strict-origin-when-cross-origin",
            coop: "same-origin",
            corp: "same-origin",
        };
    }

    pub fn apply(hdrs: *MessageHeaders, hsts_buf: []u8): !void {
        if (_.hsts_max_age > 0) {
            const hsts_val = if (_.include_subdomains)
                (std.fmt.bufPrint(hsts_buf, "max-age={d}; includeSubDomains", .{_.hsts_max_age}) catch "max-age=31536000")
            else
                (std.fmt.bufPrint(hsts_buf, "max-age={d}", .{_.hsts_max_age}) catch "max-age=31536000");
            try hdrs.setHeader("Strict-Transport-Security", hsts_val);
        }
        if (_.frame_options.len > 0) {
            try hdrs.setHeader("X-Frame-Options", _.frame_options);
        }
        if (_.content_type_nosniff) {
            try hdrs.setHeader("X-Content-Type-Options", "nosniff");
        }
        if (_.referrer_policy.len > 0) {
            try hdrs.setHeader("Referrer-Policy", _.referrer_policy);
        }
        if (_.coop.len > 0) {
            try hdrs.setHeader("Cross-Origin-Opener-Policy", _.coop);
        }
        if (_.corp.len > 0) {
            try hdrs.setHeader("Cross-Origin-Resource-Policy", _.corp);
        }
    }
}

// HMAC-SHA256 Signed Cookie Helper (for tamper-evident session cookies)
pub fn signCookieValue(value: []const u8, secret: []const u8, out_buf: []u8): ![]const u8 {
    let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    mac.update(value);
    let tag: [32]u8 = std.mem.zeroes([32]u8);
    mac.final(&tag);
    let sig_b64_buf: [64]u8 = std.mem.zeroes([64]u8);
    const sig_b64 = base64Encode(tag[0..], sig_b64_buf[0..]);
    const needed = value.len + 1 + sig_b64.len;
    if (needed > out_buf.len) { return SoupErr.CapacityExceeded; }
    let w: usize = 0;
    w = appendSlice(out_buf, w, value);
    w = appendSlice(out_buf, w, ".");
    w = appendSlice(out_buf, w, sig_b64);
    return out_buf[0..w];
}

pub fn verifySignedCookieValue(signed: []const u8, secret: []const u8): ([]const u8)? {
    const dot = std.mem.lastIndexOfScalar(u8, signed, '.') orelse return null;
    const val = signed[0..dot];
    const sig = signed[(dot + 1)..];
    let mac = std.crypto.auth.hmac.sha2.HmacSha256.init(secret);
    mac.update(val);
    let tag: [32]u8 = std.mem.zeroes([32]u8);
    mac.final(&tag);
    let exp_buf: [64]u8 = std.mem.zeroes([64]u8);
    const exp = base64Encode(tag[0..], exp_buf[0..]);
    if (sig.len != exp.len) { return null; }
    // Constant-time comparison
    let diff: u8 = 0;
    let i: usize = 0;
    while (i < sig.len) {
        diff = diff | (sig[i] ^ exp[i]);
        i = i + 1;
    }
    if (diff != 0) { return null; }
    return val;
}

// Simple HTTP Basic Auth credential builder for convenience
pub fn buildBasicAuthHeader(user: []const u8, pass: []const u8, out_buf: []u8): ![]const u8 {
    let raw: [256]u8 = std.mem.zeroes([256]u8);
    let rlen: usize = 0;
    rlen = appendSlice(raw[0..], rlen, user);
    rlen = appendSlice(raw[0..], rlen, ":");
    rlen = appendSlice(raw[0..], rlen, pass);
    let w: usize = 0;
    w = appendSlice(out_buf, w, "Basic ");
    const b64 = base64Encode(raw[0..rlen], out_buf[w..]);
    if (b64.len == 0 && rlen > 0) { return SoupErr.CapacityExceeded; }
    return out_buf[0..(w + b64.len)];
}

// URL Query Value Escaper / Unescaper Check
pub fn isValidHttpToken(s: []const u8): bool {
    if (s.len == 0) { return false; }
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        const ok = (c >= 'A' && c <= 'Z')
            || (c >= 'a' && c <= 'z')
            || (c >= '0' && c <= '9')
            || c == '!' || c == '#' || c == '$' || c == '%' || c == '&'
            || c == '\'' || c == '*' || c == '+' || c == '-' || c == '.'
            || c == '^' || c == '_' || c == '`' || c == '|' || c == '~';
        if (!ok) { return false; }
        i = i + 1;
    }
    return true;
}

pub fn isValidHeaderValue(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c == '\r' || c == '\n' || c == 0) { return false; }
        i = i + 1;
    }
    return true;
}

pub fn normalizeMethodUpper(method: []const u8, buf: []u8): []const u8 {
    const n = if (method.len < buf.len) method.len else buf.len;
    let i: usize = 0;
    while (i < n) {
        buf[i] = std.ascii.toUpper(method[i]);
        i = i + 1;
    }
    return buf[0..n];
}

pub fn isRedirectStatus(code: u32): bool {
    return code == 301 || code == 302 || code == 303 || code == 307 || code == 308;
}

pub fn isRetryableStatus(code: u32): bool {
    return code == 408 || code == 429 || code == 500 || code == 502 || code == 503 || code == 504;
}

pub fn hasRequestBodyMethod(method: []const u8): bool {
    return std.ascii.eqlIgnoreCase(method, "POST")
        || std.ascii.eqlIgnoreCase(method, "PUT")
        || std.ascii.eqlIgnoreCase(method, "PATCH");
}

pub fn defaultContentTypeForBody(is_json: bool): []const u8 {
    return if (is_json) "application/json; charset=utf-8" else "text/plain; charset=utf-8";
}
