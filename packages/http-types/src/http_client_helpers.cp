// Additional RFC HTTP headers: Host, Strict-Transport-Security (HSTS), Referrer-Policy,
// Via (RFC 7230), Warning (RFC 7234), and Alt-Svc (RFC 7838).

import { eqIgnoreCase } from "cap:ascii";
import {
    Headers,
    HOST,
    STRICT_TRANSPORT_SECURITY,
    REFERRER_POLICY,
    VIA,
    WARNING,
    ALT_SVC,
} from "./headers.cp";
import { trimOws, parseU64, appendU64, parseQuotedString } from "./parse_utils.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

// ============================================================================
// Host Header (RFC 7230 Section 5.4)
// ============================================================================

/// The `Host` HTTP/1.1 request header (`host` + optional `port`, supporting IPv6 literals).
pub struct HostHeader {
    pub hostname_str: []u8,
    pub port_val: u16?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, hname: []const u8, p: u16?): !HostHeader {
        const dup = try unsafe { allocator.dupe(u8, hname) };
        return HostHeader {
            hostname_str: dup,
            port_val: p,
            allocator: allocator,
        };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): HostHeader? {
        const s = trimOws(raw);
        if (s.len == 0) return null;
        if (s[0] == '[') {
            let rb: usize? = null;
            let i: usize = 1;
            while (i < s.len) {
                if (s[i] == ']') {
                    rb = i;
                    break;
                }
                i += 1;
            }
            if (rb == null) return null;
            const host_part = s[0 .. rb.? + 1];
            let port_opt: u16? = null;
            if (rb.? + 1 < s.len) {
                if (s[rb.? + 1] != ':') return null;
                const pv = parseU64(s[rb.? + 2 .. s.len]) orelse return null;
                if (pv > 65535) return null;
                port_opt = @intCast(pv);
            }
            return HostHeader.init(allocator, host_part, port_opt) catch null;
        }

        let colon: usize? = null;
        let i: usize = 0;
        while (i < s.len) {
            if (s[i] == ':') {
                colon = i;
                break;
            }
            i += 1;
        }
        if (colon == null) {
            return HostHeader.init(allocator, s, null) catch null;
        }
        const host_part = s[0..colon.?];
        if (host_part.len == 0) return null;
        const pv = parseU64(s[colon.? + 1 .. s.len]) orelse return null;
        if (pv > 65535) return null;
        return HostHeader.init(allocator, host_part, @intCast(pv)) catch null;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): HostHeader? {
        const val = headers.getStr(HOST) orelse return null;
        return HostHeader.parse(allocator, val);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.hostname_str); }
    }

    pub fn hostname(): []const u8 {
        return _.hostname_str;
    }

    pub fn port(): u16? {
        return _.port_val;
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.hostname_str);
        if (_.port_val != null) {
            try out.append(allocator, ':');
            try appendU64(allocator, &out, @as(u64, _.port_val.?));
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(HOST, val);
    }
}

// ============================================================================
// Strict-Transport-Security (RFC 6797 HSTS)
// ============================================================================

/// The `Strict-Transport-Security` response header (`max-age`, `includeSubDomains`, `preload`).
pub struct StrictTransportSecurity {
    pub max_age_secs: u64,
    pub include_sub_domains: bool,
    pub preload: bool,

    pub static fn init(max_age: u64, include_sub_domains: bool, preload: bool): StrictTransportSecurity {
        return StrictTransportSecurity {
            max_age_secs: max_age,
            include_sub_domains: include_sub_domains,
            preload: preload,
        };
    }

    pub static fn parse(raw: []const u8): StrictTransportSecurity? {
        let ma: u64? = null;
        let sub = false;
        let pre = false;
        let pos: usize = 0;
        while (pos <= raw.len) {
            let end = pos;
            while (end < raw.len && raw[end] != ';') end += 1;
            const part = trimOws(raw[pos..end]);
            if (part.len > 0) {
                let eq: usize? = null;
                let k: usize = 0;
                while (k < part.len) {
                    if (part[k] == '=') {
                        eq = k;
                        break;
                    }
                    k += 1;
                }
                if (eq != null) {
                    const key = trimOws(part[0..eq.?]);
                    const val = trimOws(part[eq.? + 1 .. part.len]);
                    if (eqIgnoreCase(key, "max-age")) {
                        ma = parseU64(val) orelse return null;
                    }
                } else {
                    if (eqIgnoreCase(part, "includeSubDomains")) {
                        sub = true;
                    } else if (eqIgnoreCase(part, "preload")) {
                        pre = true;
                    }
                }
            }
            if (end >= raw.len) break;
            pos = end + 1;
        }
        if (ma == null) return null;
        return StrictTransportSecurity {
            max_age_secs: ma.?,
            include_sub_domains: sub,
            preload: pre,
        };
    }

    pub static fn fromHeaders(headers: *const Headers): StrictTransportSecurity? {
        const val = headers.getStr(STRICT_TRANSPORT_SECURITY) orelse return null;
        return StrictTransportSecurity.parse(val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, "max-age=");
        try appendU64(allocator, &out, _.max_age_secs);
        if (_.include_sub_domains) try out.appendSlice(allocator, "; includeSubDomains");
        if (_.preload) try out.appendSlice(allocator, "; preload");
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(STRICT_TRANSPORT_SECURITY, val);
    }
}

// ============================================================================
// Referrer-Policy (W3C Referrer Policy)
// ============================================================================

/// The W3C `Referrer-Policy` HTTP response header.
pub enum ReferrerPolicy {
    NoReferrer,
    NoReferrerWhenDowngrade,
    Origin,
    OriginWhenCrossOrigin,
    SameOrigin,
    StrictOrigin,
    StrictOriginWhenCrossOrigin,
    UnsafeUrl,

    pub fn asStr(): []const u8 {
        switch (_) {
            ReferrerPolicy.NoReferrer => return "no-referrer",
            ReferrerPolicy.NoReferrerWhenDowngrade => return "no-referrer-when-downgrade",
            ReferrerPolicy.Origin => return "origin",
            ReferrerPolicy.OriginWhenCrossOrigin => return "origin-when-cross-origin",
            ReferrerPolicy.SameOrigin => return "same-origin",
            ReferrerPolicy.StrictOrigin => return "strict-origin",
            ReferrerPolicy.StrictOriginWhenCrossOrigin => return "strict-origin-when-cross-origin",
            ReferrerPolicy.UnsafeUrl => return "unsafe-url",
        }
    }

    pub static fn parse(raw: []const u8): ReferrerPolicy? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "no-referrer")) return ReferrerPolicy.NoReferrer;
        if (eqIgnoreCase(s, "no-referrer-when-downgrade")) return ReferrerPolicy.NoReferrerWhenDowngrade;
        if (eqIgnoreCase(s, "origin")) return ReferrerPolicy.Origin;
        if (eqIgnoreCase(s, "origin-when-cross-origin")) return ReferrerPolicy.OriginWhenCrossOrigin;
        if (eqIgnoreCase(s, "same-origin")) return ReferrerPolicy.SameOrigin;
        if (eqIgnoreCase(s, "strict-origin")) return ReferrerPolicy.StrictOrigin;
        if (eqIgnoreCase(s, "strict-origin-when-cross-origin")) return ReferrerPolicy.StrictOriginWhenCrossOrigin;
        if (eqIgnoreCase(s, "unsafe-url")) return ReferrerPolicy.UnsafeUrl;
        return null;
    }

    pub static fn fromHeaders(headers: *const Headers): ReferrerPolicy? {
        const val = headers.getStr(REFERRER_POLICY) orelse return null;
        return ReferrerPolicy.parse(val);
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(REFERRER_POLICY, _.asStr());
    }
}

// ============================================================================
// Warning Header (RFC 7234 Section 5.5)
// ============================================================================

/// Standard RFC 7234 `Warning` header entry (`<warn-code> <warn-agent> "<warn-text>"`).
pub struct WarningHeader {
    pub code: u16,
    pub agent: []u8,
    pub text: []u8,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, warn_code: u16, agent_in: []const u8, text_in: []const u8): !WarningHeader {
        const a = try unsafe { allocator.dupe(u8, agent_in) };
        errdefer { unsafe { allocator.free(a); } }
        const t = try unsafe { allocator.dupe(u8, text_in) };
        return WarningHeader {
            code: warn_code,
            agent: a,
            text: t,
            allocator: allocator,
        };
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): WarningHeader? {
        const s = trimOws(raw);
        if (s.len < 7) return null;
        const code_u64 = parseU64(s[0..3]) orelse return null;
        if (s[3] != ' ') return null;
        const rest = trimOws(s[4..s.len]);
        let sp: usize? = null;
        let i: usize = 0;
        while (i < rest.len) {
            if (rest[i] == ' ') {
                sp = i;
                break;
            }
            i += 1;
        }
        if (sp == null) return null;
        const ag = rest[0..sp.?];
        const txt_raw = trimOws(rest[sp.? + 1 .. rest.len]);
        let txt_buf = std.ArrayList(u8).empty;
        defer txt_buf.deinit(allocator);
        * = parseQuotedString(allocator, txt_raw, &txt_buf) orelse return null;
        return WarningHeader.init(allocator, @intCast(code_u64), ag, txt_buf.items) catch null;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): WarningHeader? {
        const val = headers.getStr(WARNING) orelse return null;
        return WarningHeader.parse(allocator, val);
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.agent); }
        unsafe { _.allocator.free(_.text); }
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let cbuf: [8]u8 = undefined;
        const cs = std.fmt.bufPrint(&cbuf, "{d:0>3}", .{_.code}) catch return error.OutOfMemory;
        try out.appendSlice(allocator, cs);
        try out.append(allocator, ' ');
        try out.appendSlice(allocator, _.agent);
        try out.appendSlice(allocator, " \"");
        try out.appendSlice(allocator, _.text);
        try out.append(allocator, '"');
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.append(WARNING, val);
    }
}

// ============================================================================
// Alt-Svc Header (RFC 7838 HTTP Alternative Services)
// ============================================================================

/// A single RFC 7838 `Alt-Svc` advertisement (e.g. `h3=":443"; ma=2592000`).
pub struct AltSvcEntry {
    pub protocol_id: []u8,
    pub authority: []u8,
    pub max_age: u64?,
    pub persist: bool,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, proto: []const u8, auth: []const u8, ma: u64?, persist: bool): !AltSvcEntry {
        const p = try unsafe { allocator.dupe(u8, proto) };
        errdefer { unsafe { allocator.free(p); } }
        const a = try unsafe { allocator.dupe(u8, auth) };
        return AltSvcEntry {
            protocol_id: p,
            authority: a,
            max_age: ma,
            persist: persist,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.protocol_id); }
        unsafe { _.allocator.free(_.authority); }
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        try out.appendSlice(allocator, _.protocol_id);
        try out.appendSlice(allocator, "=\"");
        try out.appendSlice(allocator, _.authority);
        try out.append(allocator, '"');
        if (_.max_age != null) {
            try out.appendSlice(allocator, "; ma=");
            try appendU64(allocator, &out, _.max_age.?);
        }
        if (_.persist) {
            try out.appendSlice(allocator, "; persist=1");
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ALT_SVC, val);
    }
}

// ============================================================================
// Via Header (RFC 7230 Section 5.7.1)
// ============================================================================

/// A single proxy hop in an HTTP `Via` header (`1.1 proxy.example.com`).
pub struct ViaEntry {
    pub protocol_version: []u8,
    pub received_by: []u8,
    pub comment: ([]u8)?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, proto_ver: []const u8, recv_by: []const u8, comment_in: ([]const u8)?): !ViaEntry {
        const pv = try unsafe { allocator.dupe(u8, proto_ver) };
        errdefer { unsafe { allocator.free(pv); } }
        const rb = try unsafe { allocator.dupe(u8, recv_by) };
        errdefer { unsafe { allocator.free(rb); } }
        let cm: ([]u8)? = null;
        if (comment_in != null) cm = try unsafe { allocator.dupe(u8, comment_in.?) };
        return ViaEntry {
            protocol_version: pv,
            received_by: rb,
            comment: cm,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.protocol_version); }
        unsafe { _.allocator.free(_.received_by); }
        if (_.comment != null) unsafe { _.allocator.free(_.comment.?); }
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        try out.appendSlice(_.protocol_version);
        try out.appendByte(' ');
        try out.appendSlice(_.received_by);
        if (_.comment != null) {
            try out.appendSlice(" (");
            try out.appendSlice(_.comment.?);
            try out.appendByte(')');
        }
        return out.toOwnedSlice();
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.append(VIA, val);
    }
}
