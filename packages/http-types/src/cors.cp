// CORS (Cross-Origin Resource Sharing) HTTP headers and preflight policy evaluation.
// Covers Origin, Access-Control-Allow-Origin, Access-Control-Allow-Methods,
// Access-Control-Allow-Headers, Access-Control-Allow-Credentials,
// Access-Control-Expose-Headers, Access-Control-Max-Age,
// Access-Control-Request-Method, and Access-Control-Request-Headers.

import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    ORIGIN,
    VARY,
    ACCESS_CONTROL_ALLOW_ORIGIN,
    ACCESS_CONTROL_ALLOW_METHODS,
    ACCESS_CONTROL_ALLOW_HEADERS,
    ACCESS_CONTROL_ALLOW_CREDENTIALS,
    ACCESS_CONTROL_EXPOSE_HEADERS,
    ACCESS_CONTROL_MAX_AGE,
    ACCESS_CONTROL_REQUEST_METHOD,
    ACCESS_CONTROL_REQUEST_HEADERS,
} from "./headers.cp";
import { Method } from "./method.cp";
import { trimOws, parseU64, appendU64 } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Origin Header (RFC 6454)
// ============================================================================

/// The `Origin` HTTP request header representing a scheme + host + optional port tuple,
/// or `"null"` for opaque origins.
pub struct OriginHeader {
    pub raw_str: []u8,
    pub is_null_origin: bool,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, origin_in: []const u8): !OriginHeader {
        const s = trimOws(origin_in);
        const dup = try unsafe { allocator.dupe(u8, s) };
        return OriginHeader {
            raw_str: dup,
            is_null_origin: eqIgnoreCase(s, "null"),
            allocator: allocator,
        };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): OriginHeader? {
        const val = headers.getStr(ORIGIN) orelse return null;
        return OriginHeader.init(allocator, val) catch null;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.raw_str); }
    }

    pub fn asStr(): []const u8 {
        return _.raw_str;
    }

    pub fn isNull(): bool {
        return _.is_null_origin;
    }

    pub fn eqlStr(other: []const u8): bool {
        return std.mem.eql(u8, _.raw_str, trimOws(other));
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(ORIGIN, _.raw_str);
    }
}

// ============================================================================
// Access-Control-Allow-Origin
// ============================================================================

/// The `Access-Control-Allow-Origin` response header (`*`, `null`, or a specific origin).
pub struct AccessControlAllowOrigin {
    pub allow_any: bool,
    pub origin_str: ([]u8)?,
    pub allocator: std.mem.Allocator,

    pub static fn any(allocator: std.mem.Allocator): AccessControlAllowOrigin {
        return AccessControlAllowOrigin {
            allow_any: true,
            origin_str: null,
            allocator: allocator,
        };
    }

    pub static fn exact(allocator: std.mem.Allocator, origin_in: []const u8): !AccessControlAllowOrigin {
        const s = trimOws(origin_in);
        if (std.mem.eql(u8, s, "*")) {
            return AccessControlAllowOrigin.any(allocator);
        }
        const dup = try unsafe { allocator.dupe(u8, s) };
        return AccessControlAllowOrigin {
            allow_any: false,
            origin_str: dup,
            allocator: allocator,
        };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): AccessControlAllowOrigin? {
        const val = headers.getStr(ACCESS_CONTROL_ALLOW_ORIGIN) orelse return null;
        return AccessControlAllowOrigin.exact(allocator, val) catch null;
    }

    pub fn deinit(*_) {
        if (_.origin_str != null) {
            unsafe { _.allocator.free(_.origin_str.?); }
            _.origin_str = null;
        }
    }

    pub fn isAny(): bool {
        return _.allow_any;
    }

    pub fn asStr(): []const u8 {
        if (_.allow_any) return "*";
        if (_.origin_str != null) return _.origin_str.?;
        return "null";
    }

    pub fn allowsOrigin(origin_in: []const u8): bool {
        if (_.allow_any) return true;
        if (_.origin_str != null) return std.mem.eql(u8, _.origin_str.?, trimOws(origin_in));
        return false;
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(ACCESS_CONTROL_ALLOW_ORIGIN, _.asStr());
        if (!_.allow_any) {
            * = try headers.append(VARY, ORIGIN);
        }
    }
}

// ============================================================================
// Access-Control-Allow-Methods
// ============================================================================

/// The `Access-Control-Allow-Methods` response header.
pub struct AccessControlAllowMethods {
    pub allow_any: bool,
    pub methods: std.ArrayList(Method),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): AccessControlAllowMethods {
        return AccessControlAllowMethods {
            allow_any: false,
            methods: std.ArrayList(Method).empty,
            allocator: allocator,
        };
    }

    pub static fn any(allocator: std.mem.Allocator): AccessControlAllowMethods {
        return AccessControlAllowMethods {
            allow_any: true,
            methods: std.ArrayList(Method).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.methods.deinit(_.allocator);
    }

    pub fn push(*_, m: Method): !void {
        if (!_.contains(m)) {
            try _.methods.append(_.allocator, m);
        }
    }

    pub fn contains(m: Method): bool {
        if (_.allow_any) return true;
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (_.methods.items[i] == m) return true;
            i += 1;
        }
        return false;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): AccessControlAllowMethods? {
        const s = trimOws(raw);
        if (std.mem.eql(u8, s, "*")) return AccessControlAllowMethods.any(allocator);
        let list = AccessControlAllowMethods.init(allocator);
        let start: usize = 0;
        while (start <= s.len) {
            let end = start;
            while (end < s.len && s[end] != ',') end += 1;
            const part = trimOws(s[start..end]);
            if (part.len > 0) {
                const m = Method.fromStr(part) orelse {
                    list.deinit();
                    return null;
                };
                list.push(m) catch {
                    list.deinit();
                    return null;
                };
            }
            if (end >= s.len) break;
            start = end + 1;
        }
        return list;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): AccessControlAllowMethods? {
        const val = headers.getStr(ACCESS_CONTROL_ALLOW_METHODS) orelse return null;
        return AccessControlAllowMethods.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.allow_any) return unsafe { allocator.dupe(u8, "*") };
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (i > 0) try out.appendSlice(", ");
            try out.appendSlice(_.methods.items[i].asStr());
            i += 1;
        }
        return out.toOwnedSlice();
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ACCESS_CONTROL_ALLOW_METHODS, val);
    }
}

// ============================================================================
// Access-Control-Allow-Headers & Expose-Headers & Request-Headers
// ============================================================================

/// Case-insensitive comma-separated header name list used by
/// `Access-Control-Allow-Headers`, `Access-Control-Expose-Headers`, and
/// `Access-Control-Request-Headers`.
pub struct CorsHeaderList {
    pub allow_any: bool,
    pub names: std.ArrayList([]u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): CorsHeaderList {
        return CorsHeaderList {
            allow_any: false,
            names: std.ArrayList([]u8).empty,
            allocator: allocator,
        };
    }

    pub static fn any(allocator: std.mem.Allocator): CorsHeaderList {
        return CorsHeaderList {
            allow_any: true,
            names: std.ArrayList([]u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.names.items.len) {
            unsafe { _.allocator.free(_.names.items[i]); }
            i += 1;
        }
        _.names.deinit(_.allocator);
    }

    pub fn push(*_, hname: []const u8): !void {
        const trimmed = trimOws(hname);
        if (std.mem.eql(u8, trimmed, "*")) {
            _.allow_any = true;
            return;
        }
        if (_.contains(trimmed)) return;
        const dup = try unsafe { _.allocator.dupe(u8, trimmed) };
        try _.names.append(_.allocator, dup);
    }

    pub fn contains(hname: []const u8): bool {
        if (_.allow_any) return true;
        let i: usize = 0;
        while (i < _.names.items.len) {
            if (eqIgnoreCase(_.names.items[i], hname)) return true;
            i += 1;
        }
        return false;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): CorsHeaderList? {
        const s = trimOws(raw);
        if (std.mem.eql(u8, s, "*")) return CorsHeaderList.any(allocator);
        let list = CorsHeaderList.init(allocator);
        let start: usize = 0;
        while (start <= s.len) {
            let end = start;
            while (end < s.len && s[end] != ',') end += 1;
            const part = trimOws(s[start..end]);
            if (part.len > 0) {
                list.push(part) catch {
                    list.deinit();
                    return null;
                };
            }
            if (end >= s.len) break;
            start = end + 1;
        }
        return list;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.allow_any) return unsafe { allocator.dupe(u8, "*") };
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.names.items.len) {
            if (i > 0) try out.appendSlice(", ");
            try out.appendSlice(_.names.items[i]);
            i += 1;
        }
        return out.toOwnedSlice();
    }
}

// ============================================================================
// CorsPolicy (Complete CORS Configuration & Preflight Applicator)
// ============================================================================

/// High-level CORS policy that evaluates incoming requests and populates all
/// `Access-Control-*` response headers accurately per the Fetch Standard.
pub struct CorsPolicy {
    pub allow_origin: AccessControlAllowOrigin,
    pub allow_methods: AccessControlAllowMethods,
    pub allow_headers: CorsHeaderList,
    pub expose_headers: CorsHeaderList,
    pub allow_credentials: bool,
    pub max_age_secs: u64?,
    pub allocator: std.mem.Allocator,

    /// Create a permissive CORS policy allowing any origin and common REST methods.
    pub static fn permissive(allocator: std.mem.Allocator): !CorsPolicy {
        let p = CorsPolicy {
            allow_origin: AccessControlAllowOrigin.any(allocator),
            allow_methods: AccessControlAllowMethods.init(allocator),
            allow_headers: CorsHeaderList.any(allocator),
            expose_headers: CorsHeaderList.init(allocator),
            allow_credentials: false,
            max_age_secs: 86400,
            allocator: allocator,
        };
        errdefer p.deinit();
        try p.allow_methods.push(Method.Get);
        try p.allow_methods.push(Method.Post);
        try p.allow_methods.push(Method.Put);
        try p.allow_methods.push(Method.Patch);
        try p.allow_methods.push(Method.Delete);
        try p.allow_methods.push(Method.Options);
        try p.allow_methods.push(Method.Head);
        return p;
    }

    pub fn deinit(*_) {
        _.allow_origin.deinit();
        _.allow_methods.deinit();
        _.allow_headers.deinit();
        _.expose_headers.deinit();
    }

    /// Check whether an incoming request with `origin`, `method`, and optional
    /// `Access-Control-Request-Headers` is permitted by this policy.
    pub fn isPreflightAllowed(req_origin: []const u8, req_method: Method, req_headers: ([]const u8)?): bool {
        if (!_.allow_origin.allowsOrigin(req_origin)) return false;
        if (!_.allow_methods.contains(req_method)) return false;
        if (req_headers != null) {
            let parsed = CorsHeaderList.parse(_.allocator, req_headers.?) orelse return false;
            defer parsed.deinit();
            let i: usize = 0;
            while (i < parsed.names.items.len) {
                if (!_.allow_headers.contains(parsed.names.items[i])) return false;
                i += 1;
            }
        }
        return true;
    }

    /// Apply all configured CORS response headers onto `res_headers`.
    pub fn applyToResponse(res_headers: *Headers): !void {
        try _.allow_origin.apply(res_headers);
        try _.allow_methods.apply(res_headers);
        if (_.allow_headers.allow_any || _.allow_headers.names.items.len > 0) {
            const ah = try _.allow_headers.toHeaderValue(res_headers.allocator);
            defer { unsafe { res_headers.allocator.free(ah); } }
            * = try res_headers.insert(ACCESS_CONTROL_ALLOW_HEADERS, ah);
        }
        if (_.expose_headers.allow_any || _.expose_headers.names.items.len > 0) {
            const eh = try _.expose_headers.toHeaderValue(res_headers.allocator);
            defer { unsafe { res_headers.allocator.free(eh); } }
            * = try res_headers.insert(ACCESS_CONTROL_EXPOSE_HEADERS, eh);
        }
        if (_.allow_credentials) {
            * = try res_headers.insert(ACCESS_CONTROL_ALLOW_CREDENTIALS, "true");
        }
        if (_.max_age_secs != null) {
            let mbuf = std.ArrayList(u8).empty;
            defer mbuf.deinit(res_headers.allocator);
            try appendU64(res_headers.allocator, &mbuf, _.max_age_secs.?);
            * = try res_headers.insert(ACCESS_CONTROL_MAX_AGE, mbuf.items);
        }
    }
}

/// Extract `Access-Control-Request-Method` from request `Headers`.
pub fn parseAccessControlRequestMethod(headers: *const Headers): Method? {
    const val = headers.getStr(ACCESS_CONTROL_REQUEST_METHOD) orelse return null;
    return Method.fromStr(trimOws(val));
}

/// Extract `Access-Control-Max-Age` seconds from response `Headers`.
pub fn parseAccessControlMaxAge(headers: *const Headers): u64? {
    const val = headers.getStr(ACCESS_CONTROL_MAX_AGE) orelse return null;
    return parseU64(val);
}

/// Extract `Access-Control-Request-Headers` from request `Headers`.
pub fn parseAccessControlRequestHeaders(allocator: std.mem.Allocator, headers: *const Headers): CorsHeaderList? {
    const val = headers.getStr(ACCESS_CONTROL_REQUEST_HEADERS) orelse return null;
    return CorsHeaderList.parse(allocator, val);
}
