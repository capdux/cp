// packages/httpmock/src/common_types.cp
// Core HTTP data types for httpmock: Method, HttpMockBytes, HttpMockRegex,
// KeyValuePair, HttpMockRequest, HttpMockResponse, HttpMockResponseBuilder,
// MockServerHttpResponse, and ErrorResponse.
// Mirrors crates.io/httpmock@0.9.0 src/common/data.rs & src/common/util.rs.
const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isValidUtf8 } from "cap:utf8";
import { isSpace, isDigit } from "cap:ascii";
import { CompiledRegex } from "./regex_engine.cp";

pub const HttpMockError = error {
    InvalidMethod,
    InvalidUri,
    InvalidHeader,
    InvalidStatusCode,
    InvalidRegex,
    InvalidJson,
    InvalidYaml,
    InvalidBase64,
    InvalidRequirement,
    ZeroUpToNTimes,
    MockNotFound,
    RuleNotFound,
    RecordingNotFound,
    IoError,
    SerializationError,
    DeserializationError,
    ConnectionError,
    ProtocolError,
    TlsError,
    OutOfMemory,
};

/// Represents an HTTP method (mirrors `httpmock::Method`).
pub enum Method: u8 {
    GET,
    HEAD,
    POST,
    PUT,
    DELETE,
    CONNECT,
    OPTIONS,
    TRACE,
    PATCH,

    pub static fn fromStr(s: []const u8): Method! {
        if (std.ascii.eqlIgnoreCase(s, "GET")) return Method.GET;
        if (std.ascii.eqlIgnoreCase(s, "HEAD")) return Method.HEAD;
        if (std.ascii.eqlIgnoreCase(s, "POST")) return Method.POST;
        if (std.ascii.eqlIgnoreCase(s, "PUT")) return Method.PUT;
        if (std.ascii.eqlIgnoreCase(s, "DELETE")) return Method.DELETE;
        if (std.ascii.eqlIgnoreCase(s, "CONNECT")) return Method.CONNECT;
        if (std.ascii.eqlIgnoreCase(s, "OPTIONS")) return Method.OPTIONS;
        if (std.ascii.eqlIgnoreCase(s, "TRACE")) return Method.TRACE;
        if (std.ascii.eqlIgnoreCase(s, "PATCH")) return Method.PATCH;
        return error.InvalidMethod;
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            Method.GET => "GET",
            Method.HEAD => "HEAD",
            Method.POST => "POST",
            Method.PUT => "PUT",
            Method.DELETE => "DELETE",
            Method.CONNECT => "CONNECT",
            Method.OPTIONS => "OPTIONS",
            Method.TRACE => "TRACE",
            Method.PATCH => "PATCH",
        };
    }

    pub fn isSafe(): bool {
        return switch (_) {
            Method.GET, Method.HEAD, Method.OPTIONS, Method.TRACE => true,
            else => false,
        };
    }

    pub fn isIdempotent(): bool {
        return switch (_) {
            Method.GET, Method.HEAD, Method.PUT, Method.DELETE, Method.OPTIONS, Method.TRACE => true,
            else => false,
        };
    }

    pub fn eq(other: Method): bool {
        return _ == other;
    }
}

/// Owned byte buffer wrapper mirroring `httpmock::common::util::HttpMockBytes`.
pub struct HttpMockBytes {
    data: []u8 = "",
    owned: bool = false,

    pub static fn empty(): HttpMockBytes {
        return HttpMockBytes { data: "", owned: false };
    }

    pub static fn fromSlice(alloc: std.mem.Allocator, bytes: []const u8): HttpMockBytes! {
        if (bytes.len == 0) {
            return HttpMockBytes { data: "", owned: false };
        }
        const copy = try unsafe { alloc.dupe(u8, bytes) };
        return HttpMockBytes { data: copy, owned: true };
    }

    pub static fn fromOwned(bytes: []u8): HttpMockBytes {
        if (bytes.len == 0) {
            return HttpMockBytes { data: "", owned: false };
        }
        return HttpMockBytes { data: bytes, owned: true };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owned && _.data.len > 0) {
            unsafe { alloc.free(_.data); }
        }
        _.data = "";
        _.owned = false;
    }

    pub fn clone(alloc: std.mem.Allocator): HttpMockBytes! {
        return try HttpMockBytes.fromSlice(alloc, _.data);
    }

    pub fn asSlice(): []const u8 {
        return _.data;
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    pub fn isUtf8(): bool {
        return isValidUtf8(_.data);
    }

    pub fn toUtf8Lossy(alloc: std.mem.Allocator): []u8! {
        if (isValidUtf8(_.data)) {
            return try unsafe { alloc.dupe(u8, _.data) };
        }
        let out = OwnedBytes.init(alloc);
        let i: usize = 0;
        while (i < _.data.len) {
            const b = _.data[i];
            if (b < 0x80) {
                try out.appendByte(b);
                i += 1;
            } else {
                const seq_len = std.unicode.utf8ByteSequenceLength(b) catch 0;
                if (seq_len > 0 && i + seq_len <= _.data.len) {
                    const slice = _.data[i .. i + seq_len];
                    if (isValidUtf8(slice)) {
                        try out.appendSlice(slice);
                        i += seq_len;
                        continue;
                    }
                }
                // UTF-8 replacement character U+FFFD
                try out.appendSlice("\xEF\xBF\xBD");
                i += 1;
            }
        }
        return try out.toOwnedSlice();
    }

    pub fn toHexString(alloc: std.mem.Allocator): []u8! {
        const hex = "0123456789abcdef";
        let out = try unsafe { alloc.alloc(u8, _.data.len * 2) };
        let i: usize = 0;
        while (i < _.data.len) : (i += 1) {
            out[i * 2] = hex[_.data[i] >> 4];
            out[i * 2 + 1] = hex[_.data[i] & 0x0F];
        }
        return out;
    }

    pub fn eq(other: HttpMockBytes): bool {
        return std.mem.eql(u8, _.data, other.data);
    }

    pub fn eqSlice(other: []const u8): bool {
        return std.mem.eql(u8, _.data, other);
    }

    pub fn startsWith(prefix: []const u8): bool {
        return std.mem.startsWith(u8, _.data, prefix);
    }

    pub fn endsWith(suffix: []const u8): bool {
        return std.mem.endsWith(u8, _.data, suffix);
    }

    pub fn contains(needle: []const u8): bool {
        if (needle.len == 0) return true;
        return std.mem.indexOf(u8, _.data, needle) != null;
    }
}

/// Regex wrapper mirroring `httpmock::common::data::HttpMockRegex`.
pub struct HttpMockRegex {
    compiled: CompiledRegex,

    pub static fn init(alloc: std.mem.Allocator, pattern: []const u8): HttpMockRegex! {
        const re = try CompiledRegex.compile(alloc, pattern);
        return HttpMockRegex { compiled: re };
    }

    pub fn deinit(*_) {
        _.compiled.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): HttpMockRegex! {
        const re = try _.compiled.clone(alloc);
        return HttpMockRegex { compiled: re };
    }

    pub fn asStr(): []const u8 {
        return _.compiled.asStr();
    }

    pub fn isMatch(text: []const u8): bool {
        return _.compiled.isMatch(text);
    }

    pub fn unmatchedLength(text: []const u8): usize {
        return _.compiled.unmatchedLength(text);
    }

    pub fn eq(other: HttpMockRegex): bool {
        return std.mem.eql(u8, _.asStr(), other.asStr());
    }

    pub fn order(other: HttpMockRegex): std.math.Order {
        return std.mem.order(u8, _.asStr(), other.asStr());
    }
}

/// Owned `(key, value)` string pair used for headers, query params, cookies, and form tuples.
pub struct KeyValuePair {
    key: []u8,
    value: []u8,

    pub static fn init(alloc: std.mem.Allocator, k: []const u8, v: []const u8): KeyValuePair! {
        const kd = try unsafe { alloc.dupe(u8, k) };
        errdefer { unsafe { alloc.free(kd); } }
        const vd = try unsafe { alloc.dupe(u8, v) };
        return KeyValuePair { key: kd, value: vd };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.key.len > 0) unsafe { alloc.free(_.key); }
        if (_.value.len > 0) unsafe { alloc.free(_.value); }
        _.key = "";
        _.value = "";
    }

    pub fn clone(alloc: std.mem.Allocator): KeyValuePair! {
        return try KeyValuePair.init(alloc, _.key, _.value);
    }

    pub fn eq(other: KeyValuePair): bool {
        return std.mem.eql(u8, _.key, other.key) && std.mem.eql(u8, _.value, other.value);
    }
}

/// Owned `(key_pattern, value_pattern)` regex pair.
pub struct KeyValuePatternPair {
    key: HttpMockRegex,
    value: HttpMockRegex,

    pub static fn init(alloc: std.mem.Allocator, k_pat: []const u8, v_pat: []const u8): KeyValuePatternPair! {
        let kr = try HttpMockRegex.init(alloc, k_pat);
        errdefer kr.deinit();
        const vr = try HttpMockRegex.init(alloc, v_pat);
        return KeyValuePatternPair { key: kr, value: vr };
    }

    pub fn deinit(*_) {
        _.key.deinit();
        _.value.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): KeyValuePatternPair! {
        let kr = try _.key.clone(alloc);
        errdefer kr.deinit();
        const vr = try _.value.clone(alloc);
        return KeyValuePatternPair { key: kr, value: vr };
    }
}

/// Owned `(key_pattern, value_pattern, count)` triple for count-based KV matchers.
pub struct KeyValuePatternCountTriple {
    key: HttpMockRegex,
    value: HttpMockRegex,
    count: usize,

    pub static fn init(
        alloc: std.mem.Allocator,
        k_pat: []const u8,
        v_pat: []const u8,
        count: usize,
    ): KeyValuePatternCountTriple! {
        let kr = try HttpMockRegex.init(alloc, k_pat);
        errdefer kr.deinit();
        const vr = try HttpMockRegex.init(alloc, v_pat);
        return KeyValuePatternCountTriple { key: kr, value: vr, count: count };
    }

    pub fn deinit(*_) {
        _.key.deinit();
        _.value.deinit();
    }

    pub fn clone(alloc: std.mem.Allocator): KeyValuePatternCountTriple! {
        let kr = try _.key.clone(alloc);
        errdefer kr.deinit();
        const vr = try _.value.clone(alloc);
        return KeyValuePatternCountTriple { key: kr, value: vr, count: _.count };
    }
}

/// URI representation inside `HttpMockRequest`.
pub struct RequestUri {
    scheme: ([]u8)? = null,
    host: ([]u8)? = null,
    port: u16? = null,
    path: []u8 = "",
    query: ([]u8)? = null,

    pub static fn initPath(alloc: std.mem.Allocator, path: []const u8): RequestUri! {
        const p = try unsafe { alloc.dupe(u8, if (path.len == 0) "/" else path) };
        return RequestUri { path: p };
    }

    pub static fn parse(alloc: std.mem.Allocator, raw: []const u8): RequestUri! {
        let out = RequestUri {};
        errdefer out.deinit(alloc);

        let rest = raw;
        if (scheme_end := std.mem.indexOf(u8, rest, "://")) {
            out.scheme = try unsafe { alloc.dupe(u8, rest[0..scheme_end]) };
            rest = rest[scheme_end + 3 ..];

            // Authority up to '/' or '?'
            let auth_end = rest.len;
            if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
                if (slash < auth_end) auth_end = slash;
            }
            if (qmark := std.mem.indexOfScalar(u8, rest, '?')) {
                if (qmark < auth_end) auth_end = qmark;
            }

            const authority = rest[0..auth_end];
            rest = rest[auth_end..];

            if (authority.len > 0) {
                if (authority[0] == '[') {
                    // IPv6 literal [::1]:port
                    if (close_b := std.mem.indexOfScalar(u8, authority, ']')) {
                        out.host = try unsafe { alloc.dupe(u8, authority[0 .. close_b + 1]) };
                        if (close_b + 1 < authority.len && authority[close_b + 1] == ':') {
                            const port_str = authority[close_b + 2 ..];
                            out.port = std.fmt.parseInt(u16, port_str, 10) catch return error.InvalidUri;
                        }
                    } else {
                        return error.InvalidUri;
                    }
                } else if (colon := std.mem.lastIndexOfScalar(u8, authority, ':')) {
                    out.host = try unsafe { alloc.dupe(u8, authority[0..colon]) };
                    const port_str = authority[colon + 1 ..];
                    out.port = std.fmt.parseInt(u16, port_str, 10) catch return error.InvalidUri;
                } else {
                    out.host = try unsafe { alloc.dupe(u8, authority) };
                }
            }
        }

        if (qmark := std.mem.indexOfScalar(u8, rest, '?')) {
            const p = rest[0..qmark];
            out.path = try unsafe { alloc.dupe(u8, if (p.len == 0) "/" else p) };
            out.query = try unsafe { alloc.dupe(u8, rest[qmark + 1 ..]) };
        } else {
            out.path = try unsafe { alloc.dupe(u8, if (rest.len == 0) "/" else rest) };
        }

        return out;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (s := _.scheme) unsafe { alloc.free(s); }
        if (h := _.host) unsafe { alloc.free(h); }
        if (_.path.len > 0) unsafe { alloc.free(_.path); }
        if (q := _.query) unsafe { alloc.free(q); }
        _.scheme = null;
        _.host = null;
        _.port = null;
        _.path = "";
        _.query = null;
    }

    pub fn clone(alloc: std.mem.Allocator): RequestUri! {
        let out = RequestUri { port: _.port };
        errdefer out.deinit(alloc);
        if (s := _.scheme) out.scheme = try unsafe { alloc.dupe(u8, s) };
        if (h := _.host) out.host = try unsafe { alloc.dupe(u8, h) };
        if (_.path.len > 0) out.path = try unsafe { alloc.dupe(u8, _.path) };
        if (q := _.query) out.query = try unsafe { alloc.dupe(u8, q) };
        return out;
    }

    pub fn formatOriginForm(alloc: std.mem.Allocator): []u8! {
        const p = if (_.path.len == 0) "/" else _.path;
        if (q := _.query) {
            return try std.fmt.allocPrint(alloc, "{s}?{s}", .{ p, q });
        }
        return try unsafe { alloc.dupe(u8, p) };
    }

    pub fn formatAbsoluteForm(alloc: std.mem.Allocator): []u8! {
        const sch = _.scheme ?? "http";
        const h = _.host ?? "localhost";
        const p = if (_.path.len == 0) "/" else _.path;
        let out = OwnedBytes.init(alloc);
        try out.appendSlice(sch);
        try out.appendSlice("://");
        try out.appendSlice(h);
        if (pt := _.port) {
            const port_s = try std.fmt.allocPrint(alloc, ":{d}", .{pt});
            defer { unsafe { alloc.free(port_s); } }
            try out.appendSlice(port_s);
        }
        try out.appendSlice(p);
        if (q := _.query) {
            try out.appendByte('?');
            try out.appendSlice(q);
        }
        return try out.toOwnedSlice();
    }
}

/// General HTTP request abstraction mirroring `httpmock::common::data::HttpMockRequest`.
pub struct HttpMockRequest {
    uri: RequestUri,
    method: []u8,
    headers: ManagedVec<KeyValuePair> = ManagedVec<KeyValuePair>.init(std.heap.page_allocator),
    body: HttpMockBytes = HttpMockBytes.empty(),

    pub static fn init(
        alloc: std.mem.Allocator,
        method_str: []const u8,
        raw_uri: []const u8,
    ): HttpMockRequest! {
        let uri = try RequestUri.parse(alloc, raw_uri);
        errdefer uri.deinit(alloc);
        const m = try unsafe { alloc.dupe(u8, method_str) };
        return HttpMockRequest {
            uri: uri,
            method: m,
            headers: ManagedVec<KeyValuePair>.init(alloc),
            body: HttpMockBytes.empty(),
        };
    }

    pub static fn new(
        alloc: std.mem.Allocator,
        method: Method,
        raw_uri: []const u8,
    ): HttpMockRequest! {
        return try HttpMockRequest.init(alloc, method.asStr(), raw_uri);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.uri.deinit(alloc);
        if (_.method.len > 0) unsafe { alloc.free(_.method); }
        _.method = "";
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit();
        _.body.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): HttpMockRequest! {
        let uri = try _.uri.clone(alloc);
        errdefer uri.deinit(alloc);
        const m = try unsafe { alloc.dupe(u8, _.method) };
        errdefer { unsafe { alloc.free(m); } }
        let hdrs = ManagedVec<KeyValuePair>.init(alloc);
        errdefer {
            for (*h of hdrs.items) h.deinit(alloc);
            hdrs.deinit();
        }
        for (h of _.headers.items) {
            try hdrs.push(try h.clone(alloc));
        }
        const b = try _.body.clone(alloc);
        return HttpMockRequest {
            uri: uri,
            method: m,
            headers: hdrs,
            body: b,
        };
    }

    pub fn withHeader(*_, alloc: std.mem.Allocator, name: []const u8, value: []const u8): void! {
        try _.headers.push(try KeyValuePair.init(alloc, name, value));
    }

    pub fn setBody(*_, alloc: std.mem.Allocator, data: []const u8): void! {
        const nb = try HttpMockBytes.fromSlice(alloc, data);
        _.body.deinit(alloc);
        _.body = nb;
    }

    pub fn setScheme(*_, alloc: std.mem.Allocator, scheme_val: []const u8): void! {
        const ns = try unsafe { alloc.dupe(u8, scheme_val) };
        if (old := _.uri.scheme) unsafe { alloc.free(old); }
        _.uri.scheme = ns;
    }

    pub fn setHost(*_, alloc: std.mem.Allocator, host_val: []const u8): void! {
        const nh = try unsafe { alloc.dupe(u8, host_val) };
        if (old := _.uri.host) unsafe { alloc.free(old); }
        _.uri.host = nh;
    }

    pub fn setPort(*_, port_val: u16) {
        _.uri.port = port_val;
    }

    pub fn scheme(): ([]const u8)? {
        if (s := _.uri.scheme) return s;
        return null;
    }

    pub fn host(): ([]const u8)? {
        if (h := _.uri.host) return h;
        // Fallback to Host header
        for (hdr of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(hdr.key, "host")) {
                if (hdr.value.len > 0 && hdr.value[0] == '[') {
                    if (cb := std.mem.indexOfScalar(u8, hdr.value, ']')) {
                        return hdr.value[0 .. cb + 1];
                    }
                    return hdr.value;
                }
                if (colon := std.mem.lastIndexOfScalar(u8, hdr.value, ':')) {
                    return hdr.value[0..colon];
                }
                return hdr.value;
            }
        }
        return null;
    }

    pub fn port(): u16? {
        if (p := _.uri.port) return p;
        // Fallback to Host header port
        for (hdr of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(hdr.key, "host")) {
                if (hdr.value.len > 0 && hdr.value[0] == '[') {
                    if (cb := std.mem.indexOfScalar(u8, hdr.value, ']')) {
                        if (cb + 1 < hdr.value.len && hdr.value[cb + 1] == ':') {
                            return std.fmt.parseInt(u16, hdr.value[cb + 2 ..], 10) catch null;
                        }
                    }
                } else if (colon := std.mem.lastIndexOfScalar(u8, hdr.value, ':')) {
                    return std.fmt.parseInt(u16, hdr.value[colon + 1 ..], 10) catch null;
                }
            }
        }
        if (s := _.uri.scheme) {
            if (std.ascii.eqlIgnoreCase(s, "https")) return 443;
            if (std.ascii.eqlIgnoreCase(s, "http")) return 80;
        }
        return null;
    }

    pub fn methodStr(): []const u8 {
        return _.method;
    }

    pub fn path(): []const u8 {
        return if (_.uri.path.len == 0) "/" else _.uri.path;
    }

    pub fn queryStr(): ([]const u8)? {
        if (q := _.uri.query) return q;
        return null;
    }

    pub fn bodyBytes(): []const u8 {
        return _.body.asSlice();
    }

    pub fn headerValue(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, name)) return h.value;
        }
        return null;
    }

    pub fn queryParams(alloc: std.mem.Allocator): ManagedVec<KeyValuePair>! {
        let out = ManagedVec<KeyValuePair>.init(alloc);
        errdefer {
            for (*kv of out.items) kv.deinit(alloc);
            out.deinit();
        }
        const q = _.uri.query ?? return out;
        try parseFormUrlencodedInto(alloc, q, &out);
        return out;
    }

    pub fn formUrlencodedTuples(alloc: std.mem.Allocator): ManagedVec<KeyValuePair>! {
        let out = ManagedVec<KeyValuePair>.init(alloc);
        errdefer {
            for (*kv of out.items) kv.deinit(alloc);
            out.deinit();
        }
        const raw = _.body.asSlice();
        if (raw.len == 0) return out;
        try parseFormUrlencodedInto(alloc, raw, &out);
        return out;
    }

    pub fn cookies(alloc: std.mem.Allocator): ManagedVec<KeyValuePair>! {
        let out = ManagedVec<KeyValuePair>.init(alloc);
        errdefer {
            for (*kv of out.items) kv.deinit(alloc);
            out.deinit();
        }
        for (h of _.headers.items) {
            if (!std.ascii.eqlIgnoreCase(h.key, "cookie")) continue;
            try parseCookieHeaderInto(alloc, h.value, &out);
        }
        return out;
    }
}

/// Percent-decode a URL/form component (`+` -> space when `plus_as_space` is true).
pub fn percentDecodeComponent(alloc: std.mem.Allocator, input: []const u8, plus_as_space: bool): []u8! {
    let out = OwnedBytes.init(alloc);

    let i: usize = 0;
    while (i < input.len) {
        const c = input[i];
        if (plus_as_space && c == '+') {
            try out.appendByte(' ');
            i += 1;
        } else if (c == '%' && i + 2 < input.len) {
            const hi = hmHexVal(input[i + 1]);
            const lo = hmHexVal(input[i + 2]);
            if (hi != null && lo != null) {
                const byte: u8 = (hi.? << 4) | lo.?;
                try out.appendByte(byte);
                i += 3;
                continue;
            }
            try out.appendByte(c);
            i += 1;
        } else {
            try out.appendByte(c);
            i += 1;
        }
    }
    return try out.toOwnedSlice();
}

fn hmHexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

/// Parse `application/x-www-form-urlencoded` or query string into `(key, value)` pairs.
pub fn parseFormUrlencodedInto(
    alloc: std.mem.Allocator,
    raw: []const u8,
    out: *ManagedVec<KeyValuePair>,
): void! {
    if (raw.len == 0) return;
    let start: usize = 0;
    while (start <= raw.len) {
        const amp = std.mem.indexOfScalarPos(u8, raw, start, '&') ?? raw.len;
        const segment = raw[start..amp];
        if (segment.len > 0) {
            if (eq_pos := std.mem.indexOfScalar(u8, segment, '=')) {
                const k = try percentDecodeComponent(alloc, segment[0..eq_pos], true);
                errdefer { unsafe { alloc.free(k); } }
                const v = try percentDecodeComponent(alloc, segment[eq_pos + 1 ..], true);
                try out.push(KeyValuePair { key: k, value: v });
            } else {
                const k = try percentDecodeComponent(alloc, segment, true);
                try out.push(KeyValuePair { key: k, value: "" });
            }
        }
        if (amp >= raw.len) break;
        start = amp + 1;
    }
}

/// Parse a `Cookie: a=1; b=2` header value into `(name, value)` pairs.
pub fn parseCookieHeaderInto(
    alloc: std.mem.Allocator,
    raw: []const u8,
    out: *ManagedVec<KeyValuePair>,
): void! {
    let start: usize = 0;
    while (start < raw.len) {
        const semi = std.mem.indexOfScalarPos(u8, raw, start, ';') ?? raw.len;
        const seg = trimAsciiSpaces(raw[start..semi]);
        if (seg.len > 0) {
            if (eq_pos := std.mem.indexOfScalar(u8, seg, '=')) {
                const k = trimAsciiSpaces(seg[0..eq_pos]);
                let v = trimAsciiSpaces(seg[eq_pos + 1 ..]);
                if (v.len >= 2 && v[0] == '"' && v[v.len - 1] == '"') {
                    v = v[1 .. v.len - 1];
                }
                try out.push(try KeyValuePair.init(alloc, k, v));
            } else {
                try out.push(try KeyValuePair.init(alloc, seg, ""));
            }
        }
        if (semi >= raw.len) break;
        start = semi + 1;
    }
}

pub fn trimAsciiSpaces(s: []const u8): []const u8 {
    let a: usize = 0;
    let b: usize = s.len;
    while (a < b && isSpace(s[a])) a += 1;
    while (b > a && isSpace(s[b - 1])) b -= 1;
    return s[a..b];
}

/// Concrete HTTP response returned by callbacks or mock execution.
/// Mirrors `httpmock::common::data::HttpMockResponse`.
pub struct HttpMockResponse {
    status: u16 = 200,
    headers: ManagedVec<KeyValuePair> = ManagedVec<KeyValuePair>.init(std.heap.page_allocator),
    body: HttpMockBytes = HttpMockBytes.empty(),

    pub static fn ok(): HttpMockResponse {
        return HttpMockResponse {
            status: 200,
            headers: ManagedVec<KeyValuePair>.init(std.heap.page_allocator),
            body: HttpMockBytes.empty(),
        };
    }

    pub static fn builder(alloc: std.mem.Allocator): HttpMockResponseBuilder {
        return HttpMockResponseBuilder.init(alloc);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit();
        _.body.deinit(alloc);
    }

    pub fn clone(alloc: std.mem.Allocator): HttpMockResponse! {
        let hdrs = ManagedVec<KeyValuePair>.init(alloc);
        errdefer {
            for (*h of hdrs.items) h.deinit(alloc);
            hdrs.deinit();
        }
        for (h of _.headers.items) {
            try hdrs.push(try h.clone(alloc));
        }
        const b = try _.body.clone(alloc);
        return HttpMockResponse {
            status: _.status,
            headers: hdrs,
            body: b,
        };
    }

    pub fn statusCode(): u16 {
        return _.status;
    }

    pub fn bodyBytes(): []const u8 {
        return _.body.asSlice();
    }

    pub fn headerValue(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.key, name)) return h.value;
        }
        return null;
    }
}

/// Fluent builder for `HttpMockResponse` (mirrors `HttpMockResponseBuilder`).
pub struct HttpMockResponseBuilder {
    alloc: std.mem.Allocator,
    resp: HttpMockResponse,

    pub static fn init(alloc: std.mem.Allocator): HttpMockResponseBuilder {
        return HttpMockResponseBuilder {
            alloc: alloc,
            resp: HttpMockResponse {
                status: 200,
                headers: ManagedVec<KeyValuePair>.init(alloc),
                body: HttpMockBytes.empty(),
            },
        };
    }

    pub fn deinit(*_) {
        _.resp.deinit(_.alloc);
    }

    pub fn status(*_, code: u16): *HttpMockResponseBuilder {
        _.resp.status = code;
        return _;
    }

    pub fn header(*_, name: []const u8, value: []const u8): (*HttpMockResponseBuilder)! {
        try _.resp.headers.push(try KeyValuePair.init(_.alloc, name, value));
        return _;
    }

    pub fn body(*_, data: []const u8): (*HttpMockResponseBuilder)! {
        const nb = try HttpMockBytes.fromSlice(_.alloc, data);
        _.resp.body.deinit(_.alloc);
        _.resp.body = nb;
        return _;
    }

    pub fn contentType(*_, mime: []const u8): (*HttpMockResponseBuilder)! {
        return try _.header("content-type", mime);
    }

    pub fn build(*_): HttpMockResponse {
        const out = _.resp;
        _.resp = HttpMockResponse.ok();
        return out;
    }
}

/// Callback function type for dynamic mock responses.
pub type ResponseCallbackFn = *const fn (std.mem.Allocator, *const HttpMockRequest) anyerror!HttpMockResponse;

/// Predicate function type for custom `when.isTrue(...)` matchers.
pub type RequestPredicateFn = *const fn (*const HttpMockRequest) bool;

/// Invoke a `RequestPredicateFn` against a request (cross-module callable helper).
pub fn evalRequestPredicate(pred: RequestPredicateFn, req: *const HttpMockRequest): bool {
    return pred(req);
}

/// Server-side mock response specification mirroring `MockServerHttpResponse`.
pub struct MockServerHttpResponse {
    status: u16? = null,
    headers: ManagedVec<KeyValuePair> = ManagedVec<KeyValuePair>.init(std.heap.page_allocator),
    body: HttpMockBytes? = null,
    delay_ms: u64? = null,
    respond_with: ResponseCallbackFn? = null,

    pub static fn init(): MockServerHttpResponse {
        return MockServerHttpResponse {};
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (*h of _.headers.items) h.deinit(alloc);
        _.headers.deinit();
        if (_.body != null) {
            _.body.?.deinit(alloc);
            _.body = null;
        }
    }

    pub fn clone(alloc: std.mem.Allocator): MockServerHttpResponse! {
        let out = MockServerHttpResponse {
            status: _.status,
            headers: ManagedVec<KeyValuePair>.init(alloc),
            body: null,
            delay_ms: _.delay_ms,
            respond_with: _.respond_with,
        };
        errdefer out.deinit(alloc);
        for (h of _.headers.items) {
            try out.headers.push(try h.clone(alloc));
        }
        if (b := _.body) {
            out.body = try b.clone(alloc);
        }
        return out;
    }

    pub fn effectiveStatus(): u16 {
        return _.status ?? 200;
    }

    pub fn toHttpMockResponse(alloc: std.mem.Allocator, req: (*const HttpMockRequest)?): HttpMockResponse! {
        if (cb := _.respond_with) {
            if (r := req) {
                return try cb(alloc, r);
            }
        }
        let resp = HttpMockResponse {
            status: _.effectiveStatus(),
            headers: ManagedVec<KeyValuePair>.init(alloc),
            body: HttpMockBytes.empty(),
        };
        errdefer resp.deinit(alloc);
        for (h of _.headers.items) {
            try resp.headers.push(try h.clone(alloc));
        }
        if (b := _.body) {
            resp.body = try b.clone(alloc);
        }
        return resp;
    }
}

/// Structured error response returned by admin endpoints.
pub struct ErrorResponse {
    message: []u8,

    pub static fn init(alloc: std.mem.Allocator, msg: []const u8): ErrorResponse! {
        return ErrorResponse { message: try unsafe { alloc.dupe(u8, msg) } };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) unsafe { alloc.free(_.message); }
        _.message = "";
    }

    pub fn toJson(alloc: std.mem.Allocator): []u8! {
        let out = OwnedBytes.init(alloc);
        try out.appendSlice("{\"message\":\"");
        for (c of _.message) {
            switch (c) {
                '"' => try out.appendSlice("\\\""),
                '\\' => try out.appendSlice("\\\\"),
                '\n' => try out.appendSlice("\\n"),
                '\r' => try out.appendSlice("\\r"),
                '\t' => try out.appendSlice("\\t"),
                else => try out.appendByte(c),
            }
        }
        try out.appendSlice("\"}");
        return try out.toOwnedSlice();
    }
}

/// Standard HTTP reason phrase lookup.
pub fn statusReasonPhrase(code: u16): []const u8 {
    return switch (code) {
        100 => "Continue",
        101 => "Switching Protocols",
        200 => "OK",
        201 => "Created",
        202 => "Accepted",
        204 => "No Content",
        206 => "Partial Content",
        301 => "Moved Permanently",
        302 => "Found",
        303 => "See Other",
        304 => "Not Modified",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        408 => "Request Timeout",
        409 => "Conflict",
        410 => "Gone",
        413 => "Payload Too Large",
        415 => "Unsupported Media Type",
        422 => "Unprocessable Entity",
        429 => "Too Many Requests",
        500 => "Internal Server Error",
        501 => "Not Implemented",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        504 => "Gateway Timeout",
        else => "Unknown",
    };
}
