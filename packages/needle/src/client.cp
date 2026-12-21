// Needle HTTP client: options, defaults, request/response lifecycle, redirects, auth challenge retry, and cookies.
import { eqIgnoreCase } from "cap:ascii";
const std = @import("std");
import { ManagedVec } from "cap:col";

import { basicAuthHeader, getAuthHeader } from "./auth.cp";
import { CookieMap, readCookies, writeCookies } from "./cookies.cp";
import { QueryPair, buildQueryString } from "./querystring.cp";
import { MultipartPart, buildMultipart, multipartContentType, DEFAULT_BOUNDARY } from "./multipart.cp";
import {
    BodyKind,
    classifyContentType,
    extractCharset,
    decodeCharset,
    resolveRedirectUrl,
    extractUrlPath,
    normalizeUrl,
} from "./parsers.cp";

pub const NeedleError = error{
    MissingUrl,
    TooManyRedirects,
    TransportNotAttached,
    AuthFailed,
    ResponseTooLarge,
    InvalidMethod,
};

pub enum AuthMode {
    Auto,
    Basic,
    Digest,
}

pub enum ParseMode {
    Auto,
    Json,
    Xml,
    None,
}

pub struct HeaderKV {
    name: []u8,
    value: []u8,
}

pub struct NeedleOptions {
    user_agent: []const u8 = "Needle/3.5.0 (CP)",
    accept: []const u8 = "*/*",
    compressed: bool = false,
    json: bool = false,
    multipart: bool = false,
    boundary: []const u8 = DEFAULT_BOUNDARY,
    parse_response: ParseMode = ParseMode.Auto,
    decode_response: bool = true,
    follow_max: u8 = 0,
    follow_set_cookies: bool = false,
    follow_set_referer: bool = false,
    follow_keep_method: bool = false,
    follow_if_same_host: bool = false,
    auth: AuthMode = AuthMode.Auto,
    username: ([]const u8)? = null,
    password: ([]const u8)? = null,
    read_timeout_ms: u64 = 0,
    open_timeout_ms: u64 = 10000,
    max_body_bytes: usize = 32 * 1024 * 1024,
}

pub struct NeedleRequest {
    allocator: std.mem.Allocator,
    method: []u8,
    url: []u8,
    headers: std.ArrayListUnmanaged(HeaderKV) = .empty,
    body: std.ArrayListUnmanaged(u8) = .empty,

    pub static fn init(allocator: std.mem.Allocator, method: []const u8, url: []const u8): !NeedleRequest {
        return NeedleRequest{
            .allocator = allocator,
            .method = try unsafe { allocator.dupe(u8, method) },
            .url = try unsafe { allocator.dupe(u8, url) },
            .headers = .empty,
            .body = .empty,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.method); }
        unsafe { _.allocator.free(_.url); }
        for (h of _.headers.items) {
            unsafe { _.allocator.free(h.name); }
            unsafe { _.allocator.free(h.value); }
        }
        _.headers.deinit(_.allocator);
        _.body.deinit(_.allocator);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        for (i of 0.._.headers.items.len) {
            if (eqIgnoreCase(_.headers.items[i].name, name)) {
                unsafe { _.allocator.free(_.headers.items[i].value); }
                _.headers.items[i].value = try unsafe { _.allocator.dupe(u8, value) };
                return;
            }
        }
        try _.headers.append(_.allocator, HeaderKV{
            .name = try unsafe { _.allocator.dupe(u8, name) },
            .value = try unsafe { _.allocator.dupe(u8, value) },
        });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn setBody(*_, data: []const u8): !void {
        _.body.clearRetainingCapacity();
        try _.body.appendSlice(_.allocator, data);
    }
}

pub struct NeedleResponse {
    allocator: std.mem.Allocator,
    status_code: u16 = 200,
    headers: std.ArrayListUnmanaged(HeaderKV) = .empty,
    raw: std.ArrayListUnmanaged(u8) = .empty,
    body: []u8 = &.{},
    body_kind: BodyKind = BodyKind.Raw,
    cookies: CookieMap,
    bytes: usize = 0,
    redirects_followed: u8 = 0,

    pub static fn init(allocator: std.mem.Allocator, status_code: u16): NeedleResponse {
        return NeedleResponse{
            .allocator = allocator,
            .status_code = status_code,
            .headers = .empty,
            .raw = .empty,
            .body = &.{},
            .body_kind = BodyKind.Raw,
            .cookies = CookieMap.init(allocator),
            .bytes = 0,
            .redirects_followed = 0,
        };
    }

    pub fn deinit(*_) {
        for (h of _.headers.items) {
            unsafe { _.allocator.free(h.name); }
            unsafe { _.allocator.free(h.value); }
        }
        _.headers.deinit(_.allocator);
        _.raw.deinit(_.allocator);
        if (_.body.len > 0) unsafe { _.allocator.free(_.body); }
        _.cookies.deinit();
    }

    pub fn addHeader(*_, name: []const u8, value: []const u8): !void {
        try _.headers.append(_.allocator, HeaderKV{
            .name = try unsafe { _.allocator.dupe(u8, name) },
            .value = try unsafe { _.allocator.dupe(u8, value) },
        });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (eqIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn setRaw(*_, data: []const u8): !void {
        _.raw.clearRetainingCapacity();
        try _.raw.appendSlice(_.allocator, data);
        _.bytes = data.len;
    }
}

pub const TransportFn = *const fn (allocator: std.mem.Allocator, req: *const NeedleRequest, res: *NeedleResponse, ctx: usize) anyerror!void;

pub struct NeedleClient {
    allocator: std.mem.Allocator,
    defaults: NeedleOptions = NeedleOptions{},
    transport: TransportFn? = null,
    transport_ctx: usize = 0,
    cookies: CookieMap,

    pub static fn init(allocator: std.mem.Allocator): NeedleClient {
        return NeedleClient{
            .allocator = allocator,
            .defaults = NeedleOptions{},
            .transport = null,
            .transport_ctx = 0,
            .cookies = CookieMap.init(allocator),
        };
    }

    pub fn deinit(*_) {
        _.cookies.deinit();
    }

    pub fn setTransport(*_, tf: TransportFn, ctx: usize) {
        _.transport = tf;
        _.transport_ctx = ctx;
    }

    pub fn setDefaults(*_, opts: NeedleOptions) {
        _.defaults = opts;
    }

    static fn isRedirectStatus(code: u16): bool {
        return code == 301 or code == 302 or code == 303 or code == 307 or code == 308;
    }

    static fn extractHost(url: []const u8): []const u8 {
        const scheme_end = std.mem.indexOf(u8, url, "://") orelse return "";
        const after = scheme_end + 3;
        const slash = std.mem.indexOfScalarPos(u8, url, after, '/') orelse url.len;
        return url[after..slash];
    }

    /// Execute an HTTP request with full needle pipeline: URL normalization, headers, Basic/Digest auth,
    /// redirect loop, cookie extraction, and charset/content-type decoding.
    pub fn request(
        *_,
        method: []const u8,
        raw_url: []const u8,
        payload: ([]const u8)?,
        opts: NeedleOptions,
    ): !NeedleResponse {
        if (raw_url.len == 0) return NeedleError.MissingUrl;
        const tf = _.transport orelse return NeedleError.TransportNotAttached;

        let current_url = try normalizeUrl(_.allocator, raw_url);
        defer { unsafe { _.allocator.free(current_url); } }
        let current_method = try unsafe { _.allocator.dupe(u8, method) };
        defer { unsafe { _.allocator.free(current_method); } }

        let extra_auth: ([]u8)? = null;
        defer if (ea := extra_auth) unsafe { _.allocator.free(ea); }

        let referer: ([]u8)? = null;
        defer if (rf := referer) unsafe { _.allocator.free(rf); }

        let redirects: u8 = 0;
        let auth_retried = false;

        while (true) {
            let req = try NeedleRequest.init(_.allocator, current_method, current_url);
            defer req.deinit();

            try req.setHeader("User-Agent", opts.user_agent);
            try req.setHeader("Accept", opts.accept);
            if (opts.compressed) {
                try req.setHeader("Accept-Encoding", "gzip, deflate");
            }
            if (opts.json) {
                try req.setHeader("Content-Type", "application/json");
            }
            if (rf := referer) {
                try req.setHeader("Referer", rf);
            }
            if (_.cookies.len() > 0) {
                const ck = try writeCookies(_.allocator, &_.cookies, true);
                defer { unsafe { _.allocator.free(ck); } }
                try req.setHeader("Cookie", ck);
            }

            if (ea := extra_auth) {
                try req.setHeader("Authorization", ea);
            } else if (opts.auth == AuthMode.Basic) {
                if (u := opts.username) {
                    const hdr = try basicAuthHeader(_.allocator, u, opts.password);
                    defer { unsafe { _.allocator.free(hdr); } }
                    try req.setHeader("Authorization", hdr);
                }
            }

            if (p := payload) {
                if (!eqIgnoreCase(current_method, "GET") and !eqIgnoreCase(current_method, "HEAD")) {
                    try req.setBody(p);
                }
            }

            let res = NeedleResponse.init(_.allocator, 200);
            errdefer res.deinit();
            try tf(_.allocator, &req, &res, _.transport_ctx);

            // Extract Set-Cookie headers
            let sc_list = ManagedVec<[]const u8>.init(_.allocator);
            for (h of res.headers.items) {
                if (eqIgnoreCase(h.name, "Set-Cookie")) {
                    try sc_list.push(h.value);
                }
            }
            if (sc_list.items.len > 0) {
                let parsed_cookies = try readCookies(_.allocator, sc_list.items);
                defer parsed_cookies.deinit();
                try res.cookies.mergeFrom(&parsed_cookies);
                if (opts.follow_set_cookies) {
                    try _.cookies.mergeFrom(&parsed_cookies);
                }
            }

            // Handle 401 Digest/Basic challenge auto-retry
            if (res.status_code == 401 and !auth_retried) {
                if (u := opts.username) {
                    if (www := res.getHeader("WWW-Authenticate")) {
                        const path = extractUrlPath(current_url);
                        const pass = opts.password orelse "";
                        const auth_hdr_opt = try getAuthHeader(_.allocator, www, u, pass, current_method, path);
                        if (auth_hdr := auth_hdr_opt) {
                            if (old := extra_auth) unsafe { _.allocator.free(old); }
                            extra_auth = auth_hdr;
                            auth_retried = true;
                            res.deinit();
                            continue;
                        }
                    }
                }
            }

            // Handle redirects
            if (NeedleClient.isRedirectStatus(res.status_code) and redirects < opts.follow_max) {
                if (loc := res.getHeader("Location")) {
                    const next_url = try resolveRedirectUrl(_.allocator, current_url, loc);
                    if (opts.follow_if_same_host) {
                        const old_host = NeedleClient.extractHost(current_url);
                        const new_host = NeedleClient.extractHost(next_url);
                        if (!eqIgnoreCase(old_host, new_host)) {
                            unsafe { _.allocator.free(next_url); }
                            // Do not follow cross-host redirect
                            try _.finalizeResponse(&res, opts, redirects);
                            return res;
                        }
                    }
                    if (opts.follow_set_referer) {
                        if (old_rf := referer) unsafe { _.allocator.free(old_rf); }
                        referer = try unsafe { _.allocator.dupe(u8, current_url) };
                    }
                    unsafe { _.allocator.free(current_url); }
                    current_url = next_url;
                    if (!opts.follow_keep_method and (res.status_code == 301 or res.status_code == 302 or res.status_code == 303)) {
                        unsafe { _.allocator.free(current_method); }
                        current_method = try unsafe { _.allocator.dupe(u8, "GET") };
                    }
                    redirects += 1;
                    res.deinit();
                    continue;
                }
            }

            try _.finalizeResponse(&res, opts, redirects);
            return res;
        }
    }

    fn finalizeResponse(*_, res: *NeedleResponse, opts: NeedleOptions, redirects: u8): !void {
        if (res.raw.items.len > opts.max_body_bytes) {
            return NeedleError.ResponseTooLarge;
        }
        res.redirects_followed = redirects;
        const ctype = res.getHeader("Content-Type") orelse "";
        res.body_kind = switch (opts.parse_response) {
            ParseMode.None => BodyKind.Raw,
            ParseMode.Json => BodyKind.Json,
            ParseMode.Xml => BodyKind.Xml,
            ParseMode.Auto => classifyContentType(ctype),
        };
        if (opts.decode_response) {
            const cs = extractCharset(ctype);
            res.body = try decodeCharset(_.allocator, res.raw.items, cs);
        } else {
            res.body = try unsafe { _.allocator.dupe(u8, res.raw.items) };
        }
    }

    pub fn get(*_, url: []const u8, opts: NeedleOptions): !NeedleResponse {
        return _.request("GET", url, null, opts);
    }

    pub fn head(*_, url: []const u8, opts: NeedleOptions): !NeedleResponse {
        return _.request("HEAD", url, null, opts);
    }

    pub fn post(*_, url: []const u8, payload: []const u8, opts: NeedleOptions): !NeedleResponse {
        return _.request("POST", url, payload, opts);
    }

    pub fn put(*_, url: []const u8, payload: []const u8, opts: NeedleOptions): !NeedleResponse {
        return _.request("PUT", url, payload, opts);
    }

    pub fn patch(*_, url: []const u8, payload: []const u8, opts: NeedleOptions): !NeedleResponse {
        return _.request("PATCH", url, payload, opts);
    }

    pub fn delete(*_, url: []const u8, payload: ([]const u8)?, opts: NeedleOptions): !NeedleResponse {
        return _.request("DELETE", url, payload, opts);
    }

    /// Convenience helper: POST form-urlencoded query pairs.
    pub fn postForm(*_, url: []const u8, pairs: []const QueryPair, opts: NeedleOptions): !NeedleResponse {
        const body = try buildQueryString(_.allocator, pairs);
        defer { unsafe { _.allocator.free(body); } }
        return _.request("POST", url, body, opts);
    }

    /// Convenience helper: POST multipart/form-data parts.
    pub fn postMultipart(*_, url: []const u8, parts: []const MultipartPart, opts: NeedleOptions): !NeedleResponse {
        const body = try buildMultipart(_.allocator, parts, opts.boundary);
        defer { unsafe { _.allocator.free(body); } }
        const ct = try multipartContentType(_.allocator, opts.boundary);
        defer { unsafe { _.allocator.free(ct); } }
        * = ct;
        return _.request("POST", url, body, opts);
    }
}
