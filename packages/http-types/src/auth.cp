// HTTP Authentication headers: AuthenticationScheme, Authorization, BasicAuth, WwwAuthenticate.
// Ported 1:1 from crates.io/http-types@2.12.0 src/auth/*.rs.
// Reuses built-in `cap:base64` and `cap:ascii`.

import { eqIgnoreCase } from "cap:ascii";
import { encodeAlloc, decodeAlloc, Base64Variant } from "cap:base64";
import { Headers, AUTHORIZATION, WWW_AUTHENTICATE } from "./headers.cp";
import { trimOws, parseQuotedString } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// AuthenticationScheme (from src/auth/authentication_scheme.rs)
// ============================================================================

/// HTTP authentication schemes as registered in the IANA HTTP Authentication Scheme Registry.
pub enum AuthenticationScheme {
    Basic,
    Bearer,
    Digest,
    Hoba,
    Mutual,
    Negotiate,
    OAuth,
    ScramSha1,
    ScramSha256,
    Vapid,

    /// Return the canonical scheme token string.
    pub fn asStr(): []const u8 {
        switch (_) {
            AuthenticationScheme.Basic => return "Basic",
            AuthenticationScheme.Bearer => return "Bearer",
            AuthenticationScheme.Digest => return "Digest",
            AuthenticationScheme.Hoba => return "HOBA",
            AuthenticationScheme.Mutual => return "Mutual",
            AuthenticationScheme.Negotiate => return "Negotiate",
            AuthenticationScheme.OAuth => return "OAuth",
            AuthenticationScheme.ScramSha1 => return "SCRAM-SHA-1",
            AuthenticationScheme.ScramSha256 => return "SCRAM-SHA-256",
            AuthenticationScheme.Vapid => return "vapid",
        }
    }

    /// Parse an authentication scheme name (case-insensitive per RFC 7235).
    pub static fn fromStr(s: []const u8): AuthenticationScheme? {
        if (eqIgnoreCase(s, "Basic")) return AuthenticationScheme.Basic;
        if (eqIgnoreCase(s, "Bearer")) return AuthenticationScheme.Bearer;
        if (eqIgnoreCase(s, "Digest")) return AuthenticationScheme.Digest;
        if (eqIgnoreCase(s, "HOBA")) return AuthenticationScheme.Hoba;
        if (eqIgnoreCase(s, "Mutual")) return AuthenticationScheme.Mutual;
        if (eqIgnoreCase(s, "Negotiate")) return AuthenticationScheme.Negotiate;
        if (eqIgnoreCase(s, "OAuth")) return AuthenticationScheme.OAuth;
        if (eqIgnoreCase(s, "SCRAM-SHA-1")) return AuthenticationScheme.ScramSha1;
        if (eqIgnoreCase(s, "SCRAM-SHA-256")) return AuthenticationScheme.ScramSha256;
        if (eqIgnoreCase(s, "vapid")) return AuthenticationScheme.Vapid;
        return null;
    }
}

// ============================================================================
// Authorization (from src/auth/authorization.rs)
// ============================================================================

/// The `Authorization` HTTP request header (`http_types::auth::Authorization`).
pub struct Authorization {
    pub scheme_val: AuthenticationScheme,
    pub param_str: []u8,
    pub allocator: std.mem.Allocator,

    /// Construct a new `Authorization` header with a scheme and credentials parameter.
    pub static fn init(allocator: std.mem.Allocator, sch: AuthenticationScheme, p: []const u8): !Authorization {
        const dup = try unsafe { allocator.dupe(u8, p) };
        return Authorization {
            scheme_val: sch,
            param_str: dup,
            allocator: allocator,
        };
    }

    /// Parse an `Authorization` header value (`"<scheme> <param>"`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Authorization? {
        const s = trimOws(raw);
        let sp: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == ' ' || s[i] == '\t') {
                sp = i;
                break;
            }
            i += 1;
        }
        if (sp == null) return null;
        const sch = AuthenticationScheme.fromStr(s[0..sp.?]) orelse return null;
        const p = trimOws(s[sp.? + 1 .. s.len]);
        if (p.len == 0) return null;
        return Authorization.init(allocator, sch, p) catch null;
    }

    /// Extract and parse `Authorization` from `Headers`.
    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Authorization? {
        const val = headers.getStr(AUTHORIZATION) orelse return null;
        return Authorization.parse(allocator, val);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.param_str); }
    }

    /// Get the authentication scheme.
    pub fn scheme(): AuthenticationScheme {
        return _.scheme_val;
    }

    /// Get the credentials parameter.
    pub fn param(): []const u8 {
        return _.param_str;
    }

    /// Format as `"<scheme> <param>"`.
    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        const sc = _.scheme_val.asStr();
        let out = try unsafe { allocator.alloc(u8, sc.len + 1 + _.param_str.len) };
        let i: usize = 0;
        while (i < sc.len) {
            out[i] = sc[i];
            i += 1;
        }
        out[sc.len] = ' ';
        i = 0;
        while (i < _.param_str.len) {
            out[sc.len + 1 + i] = _.param_str[i];
            i += 1;
        }
        return out;
    }

    /// Apply this `Authorization` header to `Headers`.
    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(AUTHORIZATION, val);
    }
}

// ============================================================================
// BasicAuth (from src/auth/basic_auth.rs — reuses cap:base64)
// ============================================================================

/// HTTP Basic Authentication credentials per RFC 7617 (`http_types::auth::BasicAuth`).
pub struct BasicAuth {
    pub user_str: []u8,
    pub pass_str: []u8,
    pub allocator: std.mem.Allocator,

    /// Construct a `BasicAuth` from username and password.
    pub static fn init(allocator: std.mem.Allocator, user: []const u8, pass: []const u8): !BasicAuth {
        const u = try unsafe { allocator.dupe(u8, user) };
        errdefer { unsafe { allocator.free(u); } }
        const p = try unsafe { allocator.dupe(u8, pass) };
        return BasicAuth {
            user_str: u,
            pass_str: p,
            allocator: allocator,
        };
    }

    /// Decode a `BasicAuth` from an `Authorization: Basic <base64>` header value.
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): BasicAuth? {
        let auth = Authorization.parse(allocator, raw) orelse return null;
        defer auth.deinit();
        if (auth.scheme() != AuthenticationScheme.Basic) return null;
        const decoded = decodeAlloc(allocator, auth.param(), Base64Variant.Standard) catch return null;
        defer { unsafe { allocator.free(decoded); } }
        let colon: usize? = null;
        let i: usize = 0;
        while (i < decoded.len) {
            if (decoded[i] == ':') {
                colon = i;
                break;
            }
            i += 1;
        }
        if (colon == null) return null;
        return BasicAuth.init(allocator, decoded[0..colon.?], decoded[colon.? + 1 .. decoded.len]) catch null;
    }

    /// Extract `BasicAuth` from `Headers`.
    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): BasicAuth? {
        const val = headers.getStr(AUTHORIZATION) orelse return null;
        return BasicAuth.parse(allocator, val);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.user_str); }
        unsafe { _.allocator.free(_.pass_str); }
    }

    /// Get the username.
    pub fn username(): []const u8 {
        return _.user_str;
    }

    /// Get the password.
    pub fn password(): []const u8 {
        return _.pass_str;
    }

    /// Format as `"Basic <base64(username:password)>"`.
    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let raw = try unsafe { allocator.alloc(u8, _.user_str.len + 1 + _.pass_str.len) };
        defer { unsafe { allocator.free(raw); } }
        let i: usize = 0;
        while (i < _.user_str.len) {
            raw[i] = _.user_str[i];
            i += 1;
        }
        raw[_.user_str.len] = ':';
        i = 0;
        while (i < _.pass_str.len) {
            raw[_.user_str.len + 1 + i] = _.pass_str[i];
            i += 1;
        }

        const encoded = try encodeAlloc(allocator, raw, Base64Variant.Standard);
        defer { unsafe { allocator.free(encoded); } }

        let out = try unsafe { allocator.alloc(u8, 6 + encoded.len) };
        const prefix = "Basic ";
        i = 0;
        while (i < 6) {
            out[i] = prefix[i];
            i += 1;
        }
        i = 0;
        while (i < encoded.len) {
            out[6 + i] = encoded[i];
            i += 1;
        }
        return out;
    }

    /// Apply this `BasicAuth` credential as an `Authorization` header on `Headers`.
    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(AUTHORIZATION, val);
    }
}

// ============================================================================
// WwwAuthenticate (from src/auth/www_authenticate.rs)
// ============================================================================

/// The `WWW-Authenticate` HTTP response header (`http_types::auth::WwwAuthenticate`).
pub struct WwwAuthenticate {
    pub scheme_val: AuthenticationScheme,
    pub realm_str: []u8,
    pub charset_utf8: bool,
    pub allocator: std.mem.Allocator,

    /// Create a new `WWW-Authenticate` challenge with `scheme` and `realm`.
    pub static fn init(allocator: std.mem.Allocator, sch: AuthenticationScheme, rlm: []const u8): !WwwAuthenticate {
        const r = try unsafe { allocator.dupe(u8, rlm) };
        return WwwAuthenticate {
            scheme_val: sch,
            realm_str: r,
            charset_utf8: false,
            allocator: allocator,
        };
    }

    /// Parse a `WWW-Authenticate` header value (e.g. `Basic realm="Access to staging", charset="UTF-8"`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): WwwAuthenticate? {
        const s = trimOws(raw);
        let sp: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == ' ' || s[i] == '\t') {
                sp = i;
                break;
            }
            i += 1;
        }
        if (sp == null) return null;
        const sch = AuthenticationScheme.fromStr(s[0..sp.?]) orelse return null;
        const param_src = trimOws(s[sp.? + 1 .. s.len]);

        let realm_owned: ([]u8)? = null;
        let has_utf8 = false;
        let pos: usize = 0;

        while (pos < param_src.len) {
            while (pos < param_src.len && (param_src[pos] == ' ' || param_src[pos] == '\t' || param_src[pos] == ',')) {
                pos += 1;
            }
            if (pos >= param_src.len) break;
            const cur = param_src[pos..param_src.len];
            let eq: usize? = null;
            let k: usize = 0;
            while (k < cur.len && cur[k] != ',') {
                if (cur[k] == '=') {
                    eq = k;
                    break;
                }
                k += 1;
            }
            if (eq == null) break;
            const key = trimOws(cur[0..eq.?]);
            const is_realm = eqIgnoreCase(key, "realm");
            const is_charset = eqIgnoreCase(key, "charset");
            let vpos = pos + eq.? + 1;
            while (vpos < param_src.len && (param_src[vpos] == ' ' || param_src[vpos] == '\t')) {
                vpos += 1;
            }
            let val_list = std.ArrayList(u8).empty;
            defer val_list.deinit(allocator);
            if (vpos < param_src.len && param_src[vpos] == '"') {
                const after = parseQuotedString(allocator, param_src[vpos..param_src.len], &val_list) orelse {
                    if (realm_owned != null) unsafe { allocator.free(realm_owned.?); }
                    return null;
                };
                pos = param_src.len - after.len;
            } else {
                let end = vpos;
                while (end < param_src.len && param_src[end] != ',') end += 1;
                val_list.appendSlice(allocator, trimOws(param_src[vpos..end])) catch {
                    if (realm_owned != null) unsafe { allocator.free(realm_owned.?); }
                    return null;
                };
                pos = if (end < param_src.len) end + 1 else param_src.len;
            }
            if (is_realm) {
                if (realm_owned != null) unsafe { allocator.free(realm_owned.?); }
                realm_owned = unsafe { allocator.dupe(u8, val_list.items) } catch return null;
            } else if (is_charset) {
                if (eqIgnoreCase(val_list.items, "UTF-8")) {
                    has_utf8 = true;
                }
            }
        }

        if (realm_owned == null) return null;
        return WwwAuthenticate {
            scheme_val: sch,
            realm_str: realm_owned.?,
            charset_utf8: has_utf8,
            allocator: allocator,
        };
    }

    /// Extract `WwwAuthenticate` from `Headers`.
    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): WwwAuthenticate? {
        const val = headers.getStr(WWW_AUTHENTICATE) orelse return null;
        return WwwAuthenticate.parse(allocator, val);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.realm_str); }
    }

    pub fn scheme(): AuthenticationScheme {
        return _.scheme_val;
    }

    pub fn realm(): []const u8 {
        return _.realm_str;
    }

    pub fn isUtf8(): bool {
        return _.charset_utf8;
    }

    pub fn setUtf8(*_, enabled: bool) {
        _.charset_utf8 = enabled;
    }

    /// Format as `"<Scheme> realm=\"<realm>\"[, charset=\"UTF-8\"]"`.
    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.scheme_val.asStr());
        try out.appendSlice(" realm=\"");
        for (i of 0.._.realm_str.len) {
            if (_.realm_str[i] == '"' || _.realm_str[i] == '\\') {
                try out.appendByte('\\');
            }
            try out.appendByte(_.realm_str[i]);
        }
        try out.appendByte('"');
        if (_.charset_utf8) {
            try out.appendSlice(", charset=\"UTF-8\"");
        }
        return out.toOwnedSlice();
    }

    /// Apply this `WWW-Authenticate` header to `Headers`.
    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(WWW_AUTHENTICATE, val);
    }
}
