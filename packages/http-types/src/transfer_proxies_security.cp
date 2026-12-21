// HTTP Transfer, Proxies (RFC 7239 Forwarded), Security (CSP, TimingAllowOrigin),
// Server (Allow), Other (Date, Expect, Referer, RetryAfter, SourceMap),
// Trace (W3C TraceContext, ServerTiming), and Upgrade headers.
// Ported 1:1 from crates.io/http-types@2.12.0 src/{transfer,proxies,security,server,other,trace,upgrade}/*.rs.

import { eqIgnoreCase, isHexDigit } from "cap:ascii";
import {
    Headers,
    ALLOW,
    CONTENT_SECURITY_POLICY,
    CONTENT_SECURITY_POLICY_REPORT_ONLY,
    DATE,
    EXPECT,
    FORWARDED,
    REFERER,
    REFERRER_POLICY,
    RETRY_AFTER,
    SERVER_TIMING,
    SOURCE_MAP,
    STRICT_TRANSPORT_SECURITY,
    TE,
    TIMING_ALLOW_ORIGIN,
    TRACEPARENT,
    TRACESTATE,
    TRANSFER_ENCODING,
    X_CONTENT_TYPE_OPTIONS,
    X_FRAME_OPTIONS,
    X_XSS_PROTECTION,
} from "./headers.cp";
import { Method } from "./method.cp";
import {
    HttpDateTime,
    trimOws,
    parseWeightedItem,
    appendQualityParam,
    parseQuotedString,
    parseU64,
    appendU64,
} from "./parse_utils.cp";

const std = @import("std");

// ============================================================================
// Transfer-Encoding & TE (from src/transfer/*.rs)
// ============================================================================

/// HTTP transfer coding algorithms (RFC 7230 Section 4).
pub enum TransferCoding {
    Chunked,
    Compress,
    Deflate,
    Gzip,
    Identity,
    Trailers,

    pub fn asStr(): []const u8 {
        switch (_) {
            TransferCoding.Chunked => return "chunked",
            TransferCoding.Compress => return "compress",
            TransferCoding.Deflate => return "deflate",
            TransferCoding.Gzip => return "gzip",
            TransferCoding.Identity => return "identity",
            TransferCoding.Trailers => return "trailers",
        }
    }

    pub static fn fromStr(raw: []const u8): TransferCoding? {
        const s = trimOws(raw);
        if (eqIgnoreCase(s, "chunked")) return TransferCoding.Chunked;
        if (eqIgnoreCase(s, "compress") || eqIgnoreCase(s, "x-compress")) return TransferCoding.Compress;
        if (eqIgnoreCase(s, "deflate")) return TransferCoding.Deflate;
        if (eqIgnoreCase(s, "gzip") || eqIgnoreCase(s, "x-gzip")) return TransferCoding.Gzip;
        if (eqIgnoreCase(s, "identity")) return TransferCoding.Identity;
        if (eqIgnoreCase(s, "trailers")) return TransferCoding.Trailers;
        return null;
    }
}

/// The `Transfer-Encoding` HTTP header.
pub struct TransferEncoding {
    pub coding: TransferCoding,

    pub static fn init(coding: TransferCoding): TransferEncoding {
        return TransferEncoding { coding: coding };
    }

    pub static fn parse(raw: []const u8): TransferEncoding? {
        const c = TransferCoding.fromStr(raw) orelse return null;
        return TransferEncoding { coding: c };
    }

    pub static fn fromHeaders(headers: *const Headers): TransferEncoding? {
        const val = headers.getStr(TRANSFER_ENCODING) orelse return null;
        return TransferEncoding.parse(val);
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(TRANSFER_ENCODING, _.coding.asStr());
    }
}

/// A weighted `TE` transfer-encoding proposal.
pub struct TransferEncodingProposal {
    pub coding: TransferCoding,
    pub quality: f32?,

    pub static fn init(coding: TransferCoding, quality: f32?): TransferEncodingProposal {
        return TransferEncodingProposal { coding: coding, quality: quality };
    }

    pub fn weight(): f32 {
        return _.quality ?? 1.0;
    }

    pub static fn parse(raw: []const u8): TransferEncodingProposal? {
        const wi = parseWeightedItem(raw) orelse return null;
        const c = TransferCoding.fromStr(wi.item) orelse return null;
        return TransferEncodingProposal { coding: c, quality: wi.quality };
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, _.coding.asStr());
        try appendQualityParam(allocator, out, _.quality);
    }
}

/// The `TE` HTTP request header.
pub struct Te {
    pub entries: std.ArrayList(TransferEncodingProposal),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Te {
        return Te {
            entries: std.ArrayList(TransferEncodingProposal).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.allocator);
    }

    pub fn push(*_, prop: TransferEncodingProposal): !void {
        try _.entries.append(_.allocator, prop);
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Te? {
        let te = Te.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const prop = TransferEncodingProposal.parse(part) orelse {
                    te.deinit();
                    return null;
                };
                te.push(prop) catch {
                    te.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return te;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Te? {
        const val = headers.getStr(TE) orelse return null;
        return Te.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.entries.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(TE, val);
    }
}

// ============================================================================
// RFC 7239 Forwarded Proxy Header (from src/proxies/forwarded.rs)
// ============================================================================

/// A single RFC 7239 `Forwarded` header element (`by`, `for`, `host`, `proto`).
pub struct Forwarded {
    pub by_val: ([]u8)?,
    pub for_val: ([]u8)?,
    pub host_val: ([]u8)?,
    pub proto_val: ([]u8)?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Forwarded {
        return Forwarded {
            by_val: null,
            for_val: null,
            host_val: null,
            proto_val: null,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        if (_.by_val != null) unsafe { _.allocator.free(_.by_val.?); }
        if (_.for_val != null) unsafe { _.allocator.free(_.for_val.?); }
        if (_.host_val != null) unsafe { _.allocator.free(_.host_val.?); }
        if (_.proto_val != null) unsafe { _.allocator.free(_.proto_val.?); }
    }

    pub fn setBy(*_, v: []const u8): !void {
        if (_.by_val != null) unsafe { _.allocator.free(_.by_val.?); }
        _.by_val = try unsafe { _.allocator.dupe(u8, v) };
    }

    pub fn setForwardedFor(*_, v: []const u8): !void {
        if (_.for_val != null) unsafe { _.allocator.free(_.for_val.?); }
        _.for_val = try unsafe { _.allocator.dupe(u8, v) };
    }

    pub fn setHost(*_, v: []const u8): !void {
        if (_.host_val != null) unsafe { _.allocator.free(_.host_val.?); }
        _.host_val = try unsafe { _.allocator.dupe(u8, v) };
    }

    pub fn setProto(*_, v: []const u8): !void {
        if (_.proto_val != null) unsafe { _.allocator.free(_.proto_val.?); }
        _.proto_val = try unsafe { _.allocator.dupe(u8, v) };
    }

    pub fn by(): ([]const u8)? {
        if (_.by_val != null) return _.by_val.?;
        return null;
    }

    pub fn forwardedFor(): ([]const u8)? {
        if (_.for_val != null) return _.for_val.?;
        return null;
    }

    pub fn host(): ([]const u8)? {
        if (_.host_val != null) return _.host_val.?;
        return null;
    }

    pub fn proto(): ([]const u8)? {
        if (_.proto_val != null) return _.proto_val.?;
        return null;
    }

    /// Parse an RFC 7239 `Forwarded` header value (e.g. `for=192.0.2.60;proto=http;by=203.0.113.43`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Forwarded? {
        let f = Forwarded.init(allocator);
        const src = trimOws(raw);
        let pos: usize = 0;
        let parsed_any = false;
        while (pos < src.len) {
            while (pos < src.len && (src[pos] == ' ' || src[pos] == '\t' || src[pos] == ';')) {
                pos += 1;
            }
            if (pos >= src.len) break;
            const cur = src[pos..src.len];
            let eq: usize? = null;
            let k: usize = 0;
            while (k < cur.len && cur[k] != ';') {
                if (cur[k] == '=') {
                    eq = k;
                    break;
                }
                k += 1;
            }
            if (eq == null) {
                f.deinit();
                return null;
            }
            const key = trimOws(cur[0..eq.?]);
            const is_by = eqIgnoreCase(key, "by");
            const is_for = eqIgnoreCase(key, "for");
            const is_host = eqIgnoreCase(key, "host");
            const is_proto = eqIgnoreCase(key, "proto");
            let vpos = pos + eq.? + 1;
            while (vpos < src.len && (src[vpos] == ' ' || src[vpos] == '\t')) {
                vpos += 1;
            }
            let val_list = std.ArrayList(u8).empty;
            defer val_list.deinit(allocator);
            if (vpos < src.len && src[vpos] == '"') {
                const after = parseQuotedString(allocator, src[vpos..src.len], &val_list) orelse {
                    f.deinit();
                    return null;
                };
                pos = src.len - after.len;
            } else {
                let end = vpos;
                while (end < src.len && src[end] != ';') end += 1;
                val_list.appendSlice(allocator, trimOws(src[vpos..end])) catch {
                    f.deinit();
                    return null;
                };
                pos = if (end < src.len) end + 1 else src.len;
            }
            if (is_by) {
                f.setBy(val_list.items) catch { f.deinit(); return null; };
                parsed_any = true;
            } else if (is_for) {
                f.setForwardedFor(val_list.items) catch { f.deinit(); return null; };
                parsed_any = true;
            } else if (is_host) {
                f.setHost(val_list.items) catch { f.deinit(); return null; };
                parsed_any = true;
            } else if (is_proto) {
                f.setProto(val_list.items) catch { f.deinit(); return null; };
                parsed_any = true;
            }
        }
        if (!parsed_any) {
            f.deinit();
            return null;
        }
        return f;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Forwarded? {
        const val = headers.getStr(FORWARDED) orelse return null;
        return Forwarded.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let first = true;
        if (_.by_val != null) {
            try appendForwardedPair(allocator, &out, "by", _.by_val.?, first);
            first = false;
        }
        if (_.for_val != null) {
            try appendForwardedPair(allocator, &out, "for", _.for_val.?, first);
            first = false;
        }
        if (_.host_val != null) {
            try appendForwardedPair(allocator, &out, "host", _.host_val.?, first);
            first = false;
        }
        if (_.proto_val != null) {
            try appendForwardedPair(allocator, &out, "proto", _.proto_val.?, first);
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(FORWARDED, val);
    }
}

fn appendForwardedPair(allocator: std.mem.Allocator, out: *std.ArrayList(u8), key: []const u8, val: []const u8, first: bool): !void {
    if (!first) try out.append(allocator, ';');
    try out.appendSlice(allocator, key);
    try out.append(allocator, '=');
    // Quote values containing ':' or '[' (e.g. IPv6 or host:port)
    let needs_quote = false;
    for (i of 0..val.len) {
        if (val[i] == ':' || val[i] == '[' || val[i] == ']' || val[i] == ' ') {
            needs_quote = true;
            break;
        }
    }
    if (needs_quote) try out.append(allocator, '"');
    try out.appendSlice(allocator, val);
    if (needs_quote) try out.append(allocator, '"');
}

// ============================================================================
// Security Headers: ContentSecurityPolicy, TimingAllowOrigin, defaultSecurityHeaders
// (from src/security/*.rs)
// ============================================================================

/// A single directive in a `Content-Security-Policy` header (e.g. `default-src 'self'`).
pub struct CspDirectiveEntry {
    pub directive: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.directive); }
        unsafe { allocator.free(_.value); }
    }
}

/// The `Content-Security-Policy` (and Report-Only) HTTP response header.
pub struct ContentSecurityPolicy {
    pub entries: std.ArrayList(CspDirectiveEntry),
    pub report_only: bool,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ContentSecurityPolicy {
        return ContentSecurityPolicy {
            entries: std.ArrayList(CspDirectiveEntry).empty,
            report_only: false,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn setReportOnly(*_, ro: bool) {
        _.report_only = ro;
    }

    pub fn pushDirective(*_, directive: []const u8, value: []const u8): !void {
        const d = try unsafe { _.allocator.dupe(u8, directive) };
        errdefer { unsafe { _.allocator.free(d); } }
        const v = try unsafe { _.allocator.dupe(u8, value) };
        try _.entries.append(_.allocator, CspDirectiveEntry { directive: d, value: v });
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.appendSlice(allocator, "; ");
            try out.appendSlice(allocator, _.entries.items[i].directive);
            if (_.entries.items[i].value.len > 0) {
                try out.append(allocator, ' ');
                try out.appendSlice(allocator, _.entries.items[i].value);
            }
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        const hdr = if (_.report_only) CONTENT_SECURITY_POLICY_REPORT_ONLY else CONTENT_SECURITY_POLICY;
        * = try headers.insert(hdr, val);
    }
}

/// Apply standard OWASP/http-types default security headers to `Headers`
/// (`http_types::security::default`).
pub fn applyDefaultSecurityHeaders(headers: *Headers): !void {
    * = try headers.insert(X_CONTENT_TYPE_OPTIONS, "nosniff");
    * = try headers.insert(X_FRAME_OPTIONS, "SAMEORIGIN");
    * = try headers.insert(X_XSS_PROTECTION, "1; mode=block");
    * = try headers.insert(STRICT_TRANSPORT_SECURITY, "max-age=5184000");
    * = try headers.insert(REFERRER_POLICY, "strict-origin-when-cross-origin");
}

/// The `Timing-Allow-Origin` HTTP response header.
pub struct TimingAllowOrigin {
    pub allow_all: bool,
    pub origins: std.ArrayList([]u8),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): TimingAllowOrigin {
        return TimingAllowOrigin {
            allow_all: false,
            origins: std.ArrayList([]u8).empty,
            allocator: allocator,
        };
    }

    pub static fn all(allocator: std.mem.Allocator): TimingAllowOrigin {
        return TimingAllowOrigin {
            allow_all: true,
            origins: std.ArrayList([]u8).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.origins.items.len) {
            unsafe { _.allocator.free(_.origins.items[i]); }
            i += 1;
        }
        _.origins.deinit(_.allocator);
    }

    pub fn push(*_, origin: []const u8): !void {
        if (std.mem.eql(u8, trimOws(origin), "*")) {
            _.allow_all = true;
            return;
        }
        const dup = try unsafe { _.allocator.dupe(u8, trimOws(origin)) };
        try _.origins.append(_.allocator, dup);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.allow_all) return unsafe { allocator.dupe(u8, "*") };
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.origins.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, _.origins.items[i]);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(TIMING_ALLOW_ORIGIN, val);
    }
}

// ============================================================================
// Server Allow Header (from src/server/allow.rs)
// ============================================================================

/// The `Allow` HTTP response header listing supported `Method`s for a resource.
pub struct Allow {
    pub methods: std.ArrayList(Method),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Allow {
        return Allow {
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
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (_.methods.items[i] == m) return true;
            i += 1;
        }
        return false;
    }

    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): Allow? {
        let a = Allow.init(allocator);
        let start: usize = 0;
        while (start <= raw.len) {
            let end = start;
            while (end < raw.len && raw[end] != ',') end += 1;
            const part = trimOws(raw[start..end]);
            if (part.len > 0) {
                const m = Method.fromStr(part) orelse {
                    a.deinit();
                    return null;
                };
                a.push(m) catch {
                    a.deinit();
                    return null;
                };
            }
            if (end >= raw.len) break;
            start = end + 1;
        }
        return a;
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Allow? {
        const val = headers.getStr(ALLOW) orelse return null;
        return Allow.parse(allocator, val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.methods.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try out.appendSlice(allocator, _.methods.items[i].asStr());
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(ALLOW, val);
    }
}

// ============================================================================
// Other Headers: DateHeader, Expect, Referer, RetryAfter, SourceMap
// (from src/other/*.rs)
// ============================================================================

/// The `Date` HTTP header.
pub struct DateHeader {
    pub date: HttpDateTime,

    pub static fn init(date: HttpDateTime): DateHeader {
        return DateHeader { date: date };
    }

    pub static fn parse(raw: []const u8): DateHeader? {
        const dt = HttpDateTime.parse(raw) orelse return null;
        return DateHeader { date: dt };
    }

    pub static fn fromHeaders(headers: *const Headers): DateHeader? {
        const val = headers.getStr(DATE) orelse return null;
        return DateHeader.parse(val);
    }

    pub fn apply(headers: *Headers): !void {
        let buf: [32]u8 = undefined;
        * = try headers.insert(DATE, _.date.formatImf(&buf));
    }
}

/// The `Expect` HTTP request header (`100-continue`).
pub struct Expect {
    pub is_continue: bool,

    pub static fn expectContinue(): Expect {
        return Expect { is_continue: true };
    }

    pub static fn parse(raw: []const u8): Expect? {
        if (eqIgnoreCase(trimOws(raw), "100-continue")) {
            return Expect { is_continue: true };
        }
        return null;
    }

    pub static fn fromHeaders(headers: *const Headers): Expect? {
        const val = headers.getStr(EXPECT) orelse return null;
        return Expect.parse(val);
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(EXPECT, "100-continue");
    }
}

/// The `Referer` HTTP request header.
pub struct Referer {
    pub url_str: []u8,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, url_in: []const u8): !Referer {
        const dup = try unsafe { allocator.dupe(u8, url_in) };
        return Referer { url_str: dup, allocator: allocator };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): Referer? {
        const val = headers.getStr(REFERER) orelse return null;
        return Referer.init(allocator, trimOws(val)) catch null;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.url_str); }
    }

    pub fn url(): []const u8 {
        return _.url_str;
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(REFERER, _.url_str);
    }
}

/// The `Retry-After` HTTP response header (either delay seconds or an HTTP-date).
pub struct RetryAfter {
    pub delay_seconds: u64?,
    pub date: HttpDateTime?,

    pub static fn fromSeconds(secs: u64): RetryAfter {
        return RetryAfter { delay_seconds: secs, date: null };
    }

    pub static fn fromDate(dt: HttpDateTime): RetryAfter {
        return RetryAfter { delay_seconds: null, date: dt };
    }

    pub static fn parse(raw: []const u8): RetryAfter? {
        const s = trimOws(raw);
        const secs = parseU64(s);
        if (secs != null) return RetryAfter.fromSeconds(secs.?);
        const dt = HttpDateTime.parse(s) orelse return null;
        return RetryAfter.fromDate(dt);
    }

    pub static fn fromHeaders(headers: *const Headers): RetryAfter? {
        const val = headers.getStr(RETRY_AFTER) orelse return null;
        return RetryAfter.parse(val);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        if (_.delay_seconds != null) {
            let out = std.ArrayList(u8).empty;
            errdefer out.deinit(allocator);
            try appendU64(allocator, &out, _.delay_seconds.?);
            return out.toOwnedSlice(allocator);
        }
        let buf: [32]u8 = undefined;
        return unsafe { allocator.dupe(u8, _.date.?.formatImf(&buf)) };
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(RETRY_AFTER, val);
    }
}

/// The `SourceMap` HTTP response header.
pub struct SourceMap {
    pub url_str: []u8,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, url_in: []const u8): !SourceMap {
        const dup = try unsafe { allocator.dupe(u8, url_in) };
        return SourceMap { url_str: dup, allocator: allocator };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): SourceMap? {
        const val = headers.getStr(SOURCE_MAP) orelse return null;
        return SourceMap.init(allocator, trimOws(val)) catch null;
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.url_str); }
    }

    pub fn url(): []const u8 {
        return _.url_str;
    }

    pub fn apply(headers: *Headers): !void {
        * = try headers.insert(SOURCE_MAP, _.url_str);
    }
}

// ============================================================================
// W3C TraceContext & ServerTiming (from src/trace/*.rs)
// ============================================================================

/// W3C `traceparent` / `tracestate` distributed tracing context (`http_types::trace::TraceContext`).
pub struct TraceContext {
    pub version: u8,
    pub trace_id: [32]u8,
    pub parent_id: [16]u8,
    pub flags: u8,
    pub tracestate: ([]u8)?,
    pub allocator: std.mem.Allocator,

    /// Parse a W3C `traceparent` header (`"00-<32hex>-<16hex>-<2hex>"`).
    pub static fn parse(allocator: std.mem.Allocator, raw: []const u8): TraceContext? {
        const s = trimOws(raw);
        if (s.len != 55) return null;
        if (s[2] != '-' || s[35] != '-' || s[52] != '-') return null;
        const ver = parseHexByte(s[0], s[1]) orelse return null;
        if (ver == 0xFF) return null;
        let tid: [32]u8 = undefined;
        let tid_all_zero = true;
        for (i of 0..32) {
            const c = s[3 + i];
            if (!isLowerHex(c)) return null;
            if (c != '0') tid_all_zero = false;
            tid[i] = c;
        }
        if (tid_all_zero) return null;
        let pid: [16]u8 = undefined;
        let pid_all_zero = true;
        for (i of 0..16) {
            const c = s[36 + i];
            if (!isLowerHex(c)) return null;
            if (c != '0') pid_all_zero = false;
            pid[i] = c;
        }
        if (pid_all_zero) return null;
        const fl = parseHexByte(s[53], s[54]) orelse return null;
        return TraceContext {
            version: ver,
            trace_id: tid,
            parent_id: pid,
            flags: fl,
            tracestate: null,
            allocator: allocator,
        };
    }

    pub static fn fromHeaders(allocator: std.mem.Allocator, headers: *const Headers): TraceContext? {
        const tp = headers.getStr(TRACEPARENT) orelse return null;
        let tc = TraceContext.parse(allocator, tp) orelse return null;
        const ts = headers.getStr(TRACESTATE);
        if (ts != null) {
            tc.tracestate = unsafe { allocator.dupe(u8, ts.?) } catch null;
        }
        return tc;
    }

    pub fn deinit(*_) {
        if (_.tracestate != null) {
            unsafe { _.allocator.free(_.tracestate.?); }
            _.tracestate = null;
        }
    }

    pub fn isSampled(): bool {
        return (_.flags & 0x01) != 0;
    }

    pub fn setSampled(*_, sampled: bool) {
        if (sampled) {
            _.flags |= 0x01;
        } else {
            _.flags &= 0xFE;
        }
    }

    pub fn toTraceparent(buf: *[55]u8): []const u8 {
        const HEX = "0123456789abcdef";
        buf[0] = HEX[@as(usize, _.version >> 4)];
        buf[1] = HEX[@as(usize, _.version & 0xF)];
        buf[2] = '-';
        for (i of 0..32) buf[3 + i] = _.trace_id[i];
        buf[35] = '-';
        for (i of 0..16) buf[36 + i] = _.parent_id[i];
        buf[52] = '-';
        buf[53] = HEX[@as(usize, _.flags >> 4)];
        buf[54] = HEX[@as(usize, _.flags & 0xF)];
        return buf[0..55];
    }

    pub fn apply(headers: *Headers): !void {
        let buf: [55]u8 = undefined;
        * = try headers.insert(TRACEPARENT, _.toTraceparent(&buf));
        if (_.tracestate != null) {
            * = try headers.insert(TRACESTATE, _.tracestate.?);
        }
    }
}

fn isLowerHex(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'a' && b <= 'f');
}

fn parseHexByte(hi: u8, lo: u8): u8? {
    if (!isHexDigit(hi) || !isHexDigit(lo)) return null;
    const h = hexNibble(hi);
    const l = hexNibble(lo);
    return (h << 4) | l;
}

fn hexNibble(b: u8): u8 {
    if (b >= '0' && b <= '9') return b - '0';
    if (b >= 'a' && b <= 'f') return b - 'a' + 10;
    return b - 'A' + 10;
}

/// A single W3C `Server-Timing` metric (`name;dur=12.3;desc="db query"`).
pub struct ServerTimingMetric {
    pub name: []u8,
    pub duration_ms: f64?,
    pub description: ([]u8)?,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, name: []const u8, duration_ms: f64?, desc: ([]const u8)?): !ServerTimingMetric {
        const n = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(n); } }
        let d: ([]u8)? = null;
        if (desc != null) {
            d = try unsafe { allocator.dupe(u8, desc.?) };
        }
        return ServerTimingMetric {
            name: n,
            duration_ms: duration_ms,
            description: d,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.name); }
        if (_.description != null) unsafe { _.allocator.free(_.description.?); }
    }

    pub fn writeTo(allocator: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try out.appendSlice(allocator, _.name);
        if (_.duration_ms != null) {
            let dbuf: [32]u8 = undefined;
            const ds = std.fmt.bufPrint(&dbuf, ";dur={d:.1}", .{_.duration_ms.?}) catch ";dur=0.0";
            try out.appendSlice(allocator, ds);
        }
        if (_.description != null) {
            try out.appendSlice(allocator, ";desc=\"");
            try out.appendSlice(allocator, _.description.?);
            try out.append(allocator, '"');
        }
    }
}

/// The `Server-Timing` HTTP response header (`http_types::trace::ServerTiming`).
pub struct ServerTiming {
    pub metrics: std.ArrayList(ServerTimingMetric),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): ServerTiming {
        return ServerTiming {
            metrics: std.ArrayList(ServerTimingMetric).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.metrics.items.len) {
            _.metrics.items[i].deinit();
            i += 1;
        }
        _.metrics.deinit(_.allocator);
    }

    pub fn push(*_, metric: ServerTimingMetric): !void {
        try _.metrics.append(_.allocator, metric);
    }

    pub fn toHeaderValue(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(allocator);
        let i: usize = 0;
        while (i < _.metrics.items.len) {
            if (i > 0) try out.appendSlice(allocator, ", ");
            try _.metrics.items[i].writeTo(allocator, &out);
            i += 1;
        }
        return out.toOwnedSlice(allocator);
    }

    pub fn apply(headers: *Headers): !void {
        const val = try _.toHeaderValue(headers.allocator);
        defer { unsafe { headers.allocator.free(val); } }
        * = try headers.insert(SERVER_TIMING, val);
    }
}

// ============================================================================
// HTTP Upgrade Connection Channel (from src/upgrade/*.rs)
// ============================================================================

/// Represents an upgraded HTTP connection handle (`http_types::upgrade::Connection`).
pub struct UpgradeConnection {
    pub protocol: []u8,
    pub fd: i32,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, protocol: []const u8, fd: i32): !UpgradeConnection {
        const p = try unsafe { allocator.dupe(u8, protocol) };
        return UpgradeConnection { protocol: p, fd: fd, allocator: allocator };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.protocol); }
    }
}
