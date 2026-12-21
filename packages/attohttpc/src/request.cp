// attohttpc/src/request.cp
// BaseSettings, RequestBuilder, PreparedRequest, RequestInspector, and Session
// matching crates.io/attohttpc@0.32.0 (src/request/mod.rs, builder.rs, body.rs, settings.rs, session.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";
import { Base64 } from "cap:encoding";
import { AttoError, AttoErrorSet } from "./error.cp";
import { Charset } from "./charsets.cp";
import {
    Method,
    HeaderMap,
    HEADER_ACCEPT,
    HEADER_ACCEPT_ENCODING,
    HEADER_AUTHORIZATION,
    HEADER_CONNECTION,
    HEADER_CONTENT_LENGTH,
    HEADER_CONTENT_TYPE,
    HEADER_HOST,
    HEADER_USER_AGENT,
} from "./headers.cp";
import { ParsedUrl, FormPair, encodeFormPairsAlloc } from "./url_util.cp";
import { ProxySettings } from "./proxy.cp";
import { Multipart } from "./multipart.cp";

/// Default `User-Agent` string sent by `attohttpc`.
pub const DEFAULT_USER_AGENT: []const u8 = "attohttpc/0.32.0";

/// Default maximum HTTP redirect hops.
pub const DEFAULT_MAX_REDIRECTIONS: u32 = 5;

/// Shared client settings inherited by `RequestBuilder` and `Session` (`BaseSettings`).
pub struct BaseSettings {
    pub allocator: std.mem.Allocator,
    pub headers: HeaderMap,
    pub max_redirections: u32,
    pub follow_redirects: bool,
    pub connect_timeout_ms: u64?,
    pub read_timeout_ms: u64?,
    pub total_timeout_ms: u64?,
    pub allow_compression: bool,
    pub allow_insecure_tls: bool,
    pub allow_invalid_hostnames: bool,
    pub default_charset: Charset,
    pub proxy_settings: ProxySettings,

    pub static fn init(allocator: std.mem.Allocator): BaseSettings {
        return BaseSettings {
            allocator: allocator,
            headers: HeaderMap.init(allocator),
            max_redirections: DEFAULT_MAX_REDIRECTIONS,
            follow_redirects: true,
            connect_timeout_ms: null,
            read_timeout_ms: null,
            total_timeout_ms: null,
            allow_compression: true,
            allow_insecure_tls: false,
            allow_invalid_hostnames: false,
            default_charset: Charset.Utf8,
            proxy_settings: ProxySettings.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.headers.deinit();
        _.proxy_settings.deinit();
    }

    pub fn clone(allocator: std.mem.Allocator): !BaseSettings {
        let h = try _.headers.clone(allocator);
        errdefer h.deinit();
        let p = try _.proxy_settings.clone(allocator);
        errdefer p.deinit();
        return BaseSettings {
            allocator: allocator,
            headers: h,
            max_redirections: _.max_redirections,
            follow_redirects: _.follow_redirects,
            connect_timeout_ms: _.connect_timeout_ms,
            read_timeout_ms: _.read_timeout_ms,
            total_timeout_ms: _.total_timeout_ms,
            allow_compression: _.allow_compression,
            allow_insecure_tls: _.allow_insecure_tls,
            allow_invalid_hostnames: _.allow_invalid_hostnames,
            default_charset: _.default_charset,
            proxy_settings: p,
        };
    }
}

/// Kind of HTTP request body payload (`attohttpc::body::Body`).
pub enum BodyKind: u8 {
    Empty = 0,
    Bytes = 1,
    Text = 2,
    Form = 3,
    Json = 4,
    Multipart = 5,
}

/// Owned HTTP request body.
pub struct RequestBody {
    pub allocator: std.mem.Allocator,
    pub kind: BodyKind,
    pub data: []u8,
    pub content_type: ([]u8)?,

    pub static fn empty(allocator: std.mem.Allocator): RequestBody {
        return RequestBody {
            allocator: allocator,
            kind: BodyKind.Empty,
            data: &.{},
            content_type: null,
        };
    }

    pub static fn fromBytes(allocator: std.mem.Allocator, bytes: []const u8, kind: BodyKind, ct: ([]const u8)?): !RequestBody {
        const d = try unsafe { allocator.dupe(u8, bytes) };
        errdefer { unsafe { allocator.free(d); } }
        const c = if (s := ct) try unsafe { allocator.dupe(u8, s) } else null;
        return RequestBody {
            allocator: allocator,
            kind: kind,
            data: d,
            content_type: c,
        };
    }

    pub fn deinit(*_) {
        if (_.data.len > 0) unsafe { _.allocator.free(_.data); }
        if (ct := _.content_type) unsafe { _.allocator.free(ct); }
    }

    pub fn clone(allocator: std.mem.Allocator): !RequestBody {
        return RequestBody {
            allocator: allocator,
            kind: _.kind,
            data: if (_.data.len > 0) try unsafe { allocator.dupe(u8, _.data) } else &.{},
            content_type: if (ct := _.content_type) try unsafe { allocator.dupe(u8, ct) } else null,
        };
    }

    pub fn len(): usize {
        return _.data.len;
    }

    pub fn isEmpty(): bool {
        return _.kind == BodyKind.Empty or _.data.len == 0;
    }
}

/// Read-only view of an outgoing HTTP request (`attohttpc::RequestInspector`).
pub struct RequestInspector {
    pub method: Method,
    pub url: *const ParsedUrl,
    pub headers: *const HeaderMap,
    pub body: []const u8,

    pub fn header(name: []const u8): ([]const u8)? {
        return _.headers.get(name);
    }

    pub fn bodyLen(): usize {
        return _.body.len;
    }
}

/// Finalized, ready-to-send HTTP/1.1 request (`attohttpc::PreparedRequest`).
pub struct PreparedRequest {
    pub allocator: std.mem.Allocator,
    pub method: Method,
    pub url: ParsedUrl,
    pub settings: BaseSettings,
    pub body: RequestBody,

    pub fn deinit(*_) {
        _.url.deinit();
        _.settings.deinit();
        _.body.deinit();
    }

    /// Returns a `RequestInspector` referencing this prepared request.
    pub fn inspect(*_): RequestInspector {
        return RequestInspector {
            method: _.method,
            url: &_.url,
            headers: &_.settings.headers,
            body: _.body.data,
        };
    }

    /// Ensures required HTTP/1.1 default headers (`Host`, `User-Agent`, `Accept`, `Connection`, `Content-Type`, `Content-Length`) are set.
    pub fn applyDefaultHeaders(*_): !void {
        const host_hdr = try _.url.hostHeaderAlloc(_.allocator);
        defer { unsafe { _.allocator.free(host_hdr); } }
        try _.settings.headers.insertIfMissing(HEADER_HOST, host_hdr);
        try _.settings.headers.insertIfMissing(HEADER_USER_AGENT, DEFAULT_USER_AGENT);
        try _.settings.headers.insertIfMissing(HEADER_ACCEPT, "*/*");
        try _.settings.headers.insertIfMissing(HEADER_CONNECTION, "close");

        if (_.settings.allow_compression) {
            try _.settings.headers.insertIfMissing(HEADER_ACCEPT_ENCODING, "gzip, deflate");
        }

        if (ct := _.body.content_type) {
            try _.settings.headers.insertIfMissing(HEADER_CONTENT_TYPE, ct);
        }

        const needs_cl = _.body.len() > 0 or _.method == Method.POST or _.method == Method.PUT or _.method == Method.PATCH;
        if (needs_cl) {
            const cl_str = try std.fmt.allocPrint(_.allocator, "{d}", .{ _.body.len() });
            defer { unsafe { _.allocator.free(cl_str); } }
            try _.settings.headers.insertIfMissing(HEADER_CONTENT_LENGTH, cl_str);
        }
    }

    /// Serializes this prepared request into an HTTP/1.1 wire byte buffer.
    /// If `use_absolute_form` is true (plain HTTP proxy), uses the full absolute URL as request-target.
    pub fn serializeWireAlloc(*_, allocator: std.mem.Allocator, use_absolute_form: bool): ![]u8 {
        try _.applyDefaultHeaders();

        let out = OwnedBytes.init(allocator);

        const target = if (use_absolute_form)
            try _.url.toStringAlloc(allocator)
        else
            try _.url.requestTargetAlloc(allocator);
        defer { unsafe { allocator.free(target); } }

        try out.appendSlice(_.method.asStr());
        try out.appendByte(' ');
        try out.appendSlice(target);
        try out.appendSlice(" HTTP/1.1\r\n");

        for (e of _.settings.headers.entries.items) {
            try out.appendSlice(e.name);
            try out.appendSlice(": ");
            try out.appendSlice(e.value);
            try out.appendSlice("\r\n");
        }
        try out.appendSlice("\r\n");
        if (_.body.data.len > 0) {
            try out.appendSlice(_.body.data);
        }
        return out.toOwnedSlice();
    }

    /// Applies an HTTP redirect (301/302/303/307/308) to `location` per RFC 9110.
    /// Strips sensitive `Authorization` header on cross-origin redirects and rewrites method/body for 301/302/303.
    pub fn applyRedirect(*_, status_code: u16, location: []const u8): !void {
        const next_url = try _.url.resolveRelative(_.allocator, location);
        const same_origin = _.url.sameOrigin(&next_url);

        if (!same_origin) {
            _.settings.headers.remove(HEADER_AUTHORIZATION);
            _.settings.headers.remove("cookie");
        }

        // Rewrite method to GET and drop body for 303 (or 301/302 when method was POST)
        const should_get = status_code == 303 or
            ((status_code == 301 or status_code == 302) and _.method == Method.POST);
        if (should_get) {
            _.method = Method.GET;
            _.body.deinit();
            _.body = RequestBody.empty(_.allocator);
            _.settings.headers.remove(HEADER_CONTENT_LENGTH);
            _.settings.headers.remove(HEADER_CONTENT_TYPE);
        }

        _.url.deinit();
        _.url = next_url;

        // Refresh Host header for new target
        const host_hdr = try _.url.hostHeaderAlloc(_.allocator);
        defer { unsafe { _.allocator.free(host_hdr); } }
        try _.settings.headers.insert(HEADER_HOST, host_hdr);
    }
}

/// Fluent HTTP request builder (`attohttpc::RequestBuilder`).
pub struct RequestBuilder {
    pub allocator: std.mem.Allocator,
    pub method: Method,
    pub base_url: []u8,
    pub settings: BaseSettings,
    pub body: RequestBody,
    pub query_params: std.ArrayList(OwnedParam),

    pub static fn init(allocator: std.mem.Allocator, method: Method, base_url: []const u8): !RequestBuilder {
        return RequestBuilder {
            allocator: allocator,
            method: method,
            base_url: try unsafe { allocator.dupe(u8, base_url) },
            settings: BaseSettings.init(allocator),
            body: RequestBody.empty(allocator),
            query_params: .empty,
        };
    }

    pub static fn withSettings(
        allocator: std.mem.Allocator,
        method: Method,
        base_url: []const u8,
        settings: *const BaseSettings,
    ): !RequestBuilder {
        let cloned = try settings.clone(allocator);
        errdefer cloned.deinit();
        return RequestBuilder {
            allocator: allocator,
            method: method,
            base_url: try unsafe { allocator.dupe(u8, base_url) },
            settings: cloned,
            body: RequestBody.empty(allocator),
            query_params: .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.base_url); }
        _.settings.deinit();
        _.body.deinit();
        for (qp of _.query_params.items) {
            unsafe { _.allocator.free(qp.key); }
            unsafe { _.allocator.free(qp.value); }
        }
        _.query_params.deinit(_.allocator);
    }

    /// Sets (replaces) a request header.
    pub fn header(*_, name: []const u8, value: []const u8): !void {
        try _.settings.headers.insert(name, value);
    }

    /// Appends a request header without replacing existing values.
    pub fn headerAppend(*_, name: []const u8, value: []const u8): !void {
        try _.settings.headers.append(name, value);
    }

    /// Appends a query parameter (`?k=v&...`).
    pub fn param(*_, key: []const u8, value: []const u8): !void {
        const k = try unsafe { _.allocator.dupe(u8, key) };
        errdefer { unsafe { _.allocator.free(k); } }
        const v = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.query_params.append(_.allocator, OwnedParam { key: k, value: v });
    }

    /// Appends multiple query parameters.
    pub fn params(*_, pairs: []const FormPair): !void {
        for (p of pairs) {
            try _.param(p.key, p.value);
        }
    }

    /// Sets HTTP Basic Authentication header (`Authorization: Basic <base64>`).
    pub fn basicAuth(*_, username: []const u8, password: ([]const u8)?): !void {
        const pwd = password ?? "";
        const raw = try std.fmt.allocPrint(_.allocator, "{s}:{s}", .{ username, pwd });
        defer { unsafe { _.allocator.free(raw); } }
        const enc_len = Base64.encodeLen(raw.len);
        const b64_buf = try unsafe { _.allocator.alloc(u8, enc_len) };
        defer { unsafe { _.allocator.free(b64_buf); } }
        const n = Base64.encode(b64_buf, raw);
        const hdr = try std.fmt.allocPrint(_.allocator, "Basic {s}", .{ b64_buf[0..n] });
        defer { unsafe { _.allocator.free(hdr); } }
        try _.settings.headers.insert(HEADER_AUTHORIZATION, hdr);
    }

    /// Sets HTTP Bearer Authentication header (`Authorization: Bearer <token>`).
    pub fn bearerAuth(*_, token: []const u8): !void {
        const hdr = try std.fmt.allocPrint(_.allocator, "Bearer {s}", .{token});
        defer { unsafe { _.allocator.free(hdr); } }
        try _.settings.headers.insert(HEADER_AUTHORIZATION, hdr);
    }

    /// Sets a plain text body (`text/plain; charset=utf-8`).
    pub fn text(*_, data: []const u8): !void {
        _.body.deinit();
        _.body = try RequestBody.fromBytes(_.allocator, data, BodyKind.Text, "text/plain; charset=utf-8");
    }

    /// Sets a raw binary body (`application/octet-stream`).
    pub fn bytes(*_, data: []const u8): !void {
        _.body.deinit();
        _.body = try RequestBody.fromBytes(_.allocator, data, BodyKind.Bytes, "application/octet-stream");
    }

    /// Sets an `application/x-www-form-urlencoded` body from key-value pairs.
    pub fn form(*_, pairs: []const FormPair): !void {
        const encoded = try encodeFormPairsAlloc(_.allocator, pairs);
        defer { unsafe { _.allocator.free(encoded); } }
        _.body.deinit();
        _.body = try RequestBody.fromBytes(_.allocator, encoded, BodyKind.Form, "application/x-www-form-urlencoded");
    }

    /// Sets an `application/json` body from serialized JSON bytes.
    pub fn jsonBytes(*_, json_str: []const u8): !void {
        _.body.deinit();
        _.body = try RequestBody.fromBytes(_.allocator, json_str, BodyKind.Json, "application/json");
    }

    /// Sets a `multipart/form-data` body from a built `Multipart`.
    pub fn multipart(*_, mp: *const Multipart): !void {
        const ct = try mp.contentTypeAlloc(_.allocator);
        defer { unsafe { _.allocator.free(ct); } }
        _.body.deinit();
        _.body = try RequestBody.fromBytes(_.allocator, mp.bytes(), BodyKind.Multipart, ct);
    }

    pub fn followRedirects(*_, follow: bool) { _.settings.follow_redirects = follow; }
    pub fn maxRedirections(*_, max_hops: u32) { _.settings.max_redirections = max_hops; }
    pub fn timeoutMs(*_, ms: u64) { _.settings.total_timeout_ms = ms; }
    pub fn connectTimeoutMs(*_, ms: u64) { _.settings.connect_timeout_ms = ms; }
    pub fn readTimeoutMs(*_, ms: u64) { _.settings.read_timeout_ms = ms; }
    pub fn allowCompression(*_, enabled: bool) { _.settings.allow_compression = enabled; }
    pub fn dangerAcceptInvalidCerts(*_, accept: bool) { _.settings.allow_insecure_tls = accept; }
    pub fn dangerAcceptInvalidHostnames(*_, accept: bool) { _.settings.allow_invalid_hostnames = accept; }
    pub fn defaultCharset(*_, cs: Charset) { _.settings.default_charset = cs; }

    pub fn proxySettings(*_, ps: ProxySettings) {
        _.settings.proxy_settings.deinit();
        _.settings.proxy_settings = ps;
    }

    /// Validates the URL, appends query params, and builds a `PreparedRequest`.
    pub fn prepare(allocator: std.mem.Allocator): !PreparedRequest {
        let parsed = try ParsedUrl.parse(allocator, _.base_url);
        errdefer parsed.deinit();
        for (qp of _.query_params.items) {
            try parsed.appendQueryParam(qp.key, qp.value);
        }
        let cloned_settings = try _.settings.clone(allocator);
        errdefer cloned_settings.deinit();
        let cloned_body = try _.body.clone(allocator);
        errdefer cloned_body.deinit();

        // If URL contains embedded userinfo and no Authorization header is set, inject Basic Auth.
        if (parsed.username.len > 0 and !cloned_settings.headers.containsKey(HEADER_AUTHORIZATION)) {
            const raw = try std.fmt.allocPrint(allocator, "{s}:{s}", .{ parsed.username, parsed.password });
            defer { unsafe { allocator.free(raw); } }
            const enc_len = Base64.encodeLen(raw.len);
            const b64_buf = try unsafe { allocator.alloc(u8, enc_len) };
            defer { unsafe { allocator.free(b64_buf); } }
            const n = Base64.encode(b64_buf, raw);
            const hdr = try std.fmt.allocPrint(allocator, "Basic {s}", .{ b64_buf[0..n] });
            defer { unsafe { allocator.free(hdr); } }
            try cloned_settings.headers.insert(HEADER_AUTHORIZATION, hdr);
        }

        let prep = PreparedRequest {
            allocator: allocator,
            method: _.method,
            url: parsed,
            settings: cloned_settings,
            body: cloned_body,
        };
        try prep.applyDefaultHeaders();
        return prep;
    }
}

pub struct OwnedParam {
    pub key: []u8,
    pub value: []u8,
}

/// Persistent HTTP session sharing default headers, timeouts, TLS, and proxy settings (`attohttpc::Session`).
pub struct Session {
    pub allocator: std.mem.Allocator,
    pub settings: BaseSettings,

    pub static fn init(allocator: std.mem.Allocator): Session {
        return Session {
            allocator: allocator,
            settings: BaseSettings.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.settings.deinit();
    }

    pub fn header(*_, name: []const u8, value: []const u8): !void {
        try _.settings.headers.insert(name, value);
    }

    pub fn headerAppend(*_, name: []const u8, value: []const u8): !void {
        try _.settings.headers.append(name, value);
    }

    pub fn followRedirects(*_, follow: bool) { _.settings.follow_redirects = follow; }
    pub fn maxRedirections(*_, max_hops: u32) { _.settings.max_redirections = max_hops; }
    pub fn timeoutMs(*_, ms: u64) { _.settings.total_timeout_ms = ms; }
    pub fn connectTimeoutMs(*_, ms: u64) { _.settings.connect_timeout_ms = ms; }
    pub fn readTimeoutMs(*_, ms: u64) { _.settings.read_timeout_ms = ms; }
    pub fn allowCompression(*_, enabled: bool) { _.settings.allow_compression = enabled; }
    pub fn defaultCharset(*_, cs: Charset) { _.settings.default_charset = cs; }

    pub fn proxySettings(*_, ps: ProxySettings) {
        _.settings.proxy_settings.deinit();
        _.settings.proxy_settings = ps;
    }

    pub fn request(*_, method: Method, url: []const u8): !RequestBuilder {
        return RequestBuilder.withSettings(_.allocator, method, url, &_.settings);
    }

    pub fn get(*_, url: []const u8): !RequestBuilder { return _.request(Method.GET, url); }
    pub fn post(*_, url: []const u8): !RequestBuilder { return _.request(Method.POST, url); }
    pub fn put(*_, url: []const u8): !RequestBuilder { return _.request(Method.PUT, url); }
    pub fn delete(*_, url: []const u8): !RequestBuilder { return _.request(Method.DELETE, url); }
    pub fn patch(*_, url: []const u8): !RequestBuilder { return _.request(Method.PATCH, url); }
    pub fn head(*_, url: []const u8): !RequestBuilder { return _.request(Method.HEAD, url); }
    pub fn options(*_, url: []const u8): !RequestBuilder { return _.request(Method.OPTIONS, url); }
}

export {
    DEFAULT_USER_AGENT,
    DEFAULT_MAX_REDIRECTIONS,
    BaseSettings,
    BodyKind,
    RequestBody,
    RequestInspector,
    PreparedRequest,
    OwnedParam,
    RequestBuilder,
    Session,
};
