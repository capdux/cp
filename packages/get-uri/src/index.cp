// Source: npm/get-uri@8.0.2 (https://github.com/TooTallNate/proxy-agents, MIT) | Upstream LOC: 445 -> CP LOC: 451 (101.3%)

import { eqIgnoreCase, startsWith, findByte, trim, strEq, hexVal, hexCharLower } from "cap:ascii";
import { exists, readFileSync, statSize } from "cap:fs";
import { parseDataUri, decodeDataUri } from "../../data-uri-to-buffer/src/index.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const GetUriError = error{
    EmptyUri,
    UnsupportedProtocol,
    NotFound,
    NotModified,
    HttpError,
    MissingPathname,
    TooManyRedirects,
    CachedRedirectUnsupported,
    InvalidDataUri,
    MissingTransport,
    IoError,
    OutOfMemory,
};

pub enum Protocol {
    Data,
    File,
    Ftp,
    Http,
    Https,
}

pub fn isValidProtocol(proto: string): bool {
    return eqIgnoreCase(proto, "data") ||
        eqIgnoreCase(proto, "file") ||
        eqIgnoreCase(proto, "ftp") ||
        eqIgnoreCase(proto, "http") ||
        eqIgnoreCase(proto, "https");
}

pub fn parseProtocol(uri: string): Protocol? {
    const colon = findByte(uri, ':', 0) orelse return null;
    const proto = uri[0..colon];
    if (eqIgnoreCase(proto, "data")) { return Protocol.Data; }
    if (eqIgnoreCase(proto, "file")) { return Protocol.File; }
    if (eqIgnoreCase(proto, "ftp")) { return Protocol.Ftp; }
    if (eqIgnoreCase(proto, "http")) { return Protocol.Http; }
    if (eqIgnoreCase(proto, "https")) { return Protocol.Https; }
    return null;
}

pub fn errorCodeName(err: GetUriError): string {
    if (err == GetUriError.NotFound) { return "ENOTFOUND"; }
    if (err == GetUriError.NotModified) { return "ENOTMODIFIED"; }
    if (err == GetUriError.HttpError) { return "EHTTP"; }
    if (err == GetUriError.UnsupportedProtocol) { return "EUNSUPPORTED"; }
    return "EGETURI";
}

// ---------------------------------------------------------------------------
// Percent-decoding & File URL conversion (file.js)
// ---------------------------------------------------------------------------

pub fn percentDecode(alloc: std.mem.Allocator, input: string): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '%' && i + 2 < input.len) {
            const hi = hexVal(input[i + 1]);
            const lo = hexVal(input[i + 2]);
            if (hi != null && lo != null) {
                try out.appendByte((hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.appendByte(input[i]);
        i += 1;
    }
    return out.toOwnedSlice();
}

/// Converts a `file://` URI to a normalized filesystem path.
pub fn fileUrlToPath(alloc: std.mem.Allocator, uri: string): ![]u8 {
    if (!startsWith(uri, "file://") && !startsWith(uri, "FILE://")) {
        return GetUriError.UnsupportedProtocol;
    }
    let rest = uri[7..uri.len];
    if (startsWith(rest, "localhost/")) {
        rest = rest[9..rest.len];
    }
    if (q := findByte(rest, '?', 0)) { rest = rest[0..q]; }
    if (h := findByte(rest, '#', 0)) { rest = rest[0..h]; }
    return percentDecode(alloc, rest);
}

// ---------------------------------------------------------------------------
// Result & Cache Types
// ---------------------------------------------------------------------------

pub struct HttpHeader {
    pub name: string,
    pub value: string,
}

pub struct HttpResponse {
    pub status_code: u16,
    pub url: string,
    pub date_ms: i64,
    pub cache_control: string = "",
    pub expires_ms: i64 = 0,
    pub last_modified: string = "",
    pub etag: string = "",
    pub location: string = "",
    pub body: []const u8 = "",
}

pub struct UriResult {
    pub protocol: Protocol,
    pub data: []u8,
    pub hash: []u8,
    pub media_type: string,
    pub status_code: u16,
    pub mtime_ns: i128,
    pub last_modified_ms: i64,
    pub date_ms: i64,
    pub redirect_count: usize,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.data.len > 0) { unsafe { alloc.free(_.data); } }
        if (_.hash.len > 0) { unsafe { alloc.free(_.hash); } }
    }
}

pub struct FtpEndpoint {
    pub host: []u8,
    pub port: u16,
    pub user: []u8,
    pub password: []u8,
    pub pathname: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.host); }
        unsafe { alloc.free(_.user); }
        unsafe { alloc.free(_.password); }
        unsafe { alloc.free(_.pathname); }
    }
}

pub struct FtpResponse {
    pub status_code: u16,
    pub last_modified_ms: i64,
    pub body: []const u8,
}

pub struct GetUriOptions {
    pub cache_hash: string? = null,
    pub cache_mtime_ns: i128? = null,
    pub cache_last_modified_ms: i64? = null,
    pub cache_http: (*const HttpResponse)? = null,
    pub now_ms: i64 = 0,
    pub max_redirects: usize = 5,
    pub http_transport: (*const fn (string, []const HttpHeader) HttpResponse)? = null,
    pub ftp_transport: (*const fn (FtpEndpoint) FtpResponse)? = null,
}

// ---------------------------------------------------------------------------
// 1. data: Protocol (data.js)
// ---------------------------------------------------------------------------

pub fn sha1Hex(alloc: std.mem.Allocator, input: string): ![]u8 {
    let digest: [20]u8 = undefined;
    std.crypto.hash.Sha1.hash(input, &digest, .{});
    let out = try unsafe { alloc.alloc(u8, 40) };
    for (i of 0..20) {
        const b = digest[i];
        out[i * 2] = hexCharLower(b >> 4);
        out[i * 2 + 1] = hexCharLower(b & 0x0F);
    }
    return out;
}

pub fn getDataUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult {
    const hash = try sha1Hex(alloc, uri);
    if (opts.cache_hash != null && strEq(opts.cache_hash.?, hash)) {
        unsafe { alloc.free(hash); }
        return GetUriError.NotModified;
    }
    const parsed = parseDataUri(uri);
    if (!parsed.ok) {
        unsafe { alloc.free(hash); }
        return GetUriError.InvalidDataUri;
    }
    let tmp_buf = try unsafe { alloc.alloc(u8, uri.len + 16) };
    defer { unsafe { alloc.free(tmp_buf); } }
    const decoded = decodeDataUri(uri, tmp_buf) orelse {
        unsafe { alloc.free(hash); }
        return GetUriError.InvalidDataUri;
    };
    const owned = try unsafe { alloc.dupe(u8, decoded) };
    return UriResult{
        protocol: Protocol.Data,
        data: owned,
        hash: hash,
        media_type: parsed.media_type,
        status_code: 200,
        mtime_ns: 0,
        last_modified_ms: 0,
        date_ms: opts.now_ms,
        redirect_count: 0,
    };
}

// ---------------------------------------------------------------------------
// 2. file: Protocol (file.js)
// ---------------------------------------------------------------------------

pub fn getFileUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult {
    const filepath = try fileUrlToPath(alloc, uri);
    defer { unsafe { alloc.free(filepath); } }

    if (!exists(filepath)) {
        return GetUriError.NotFound;
    }
    const fsize = statSize(filepath);
    if (fsize < 0) {
        return GetUriError.NotFound;
    }
    const raw_content = readFileSync(filepath);
    const content_hash = try sha1Hex(alloc, raw_content);
    const sig: i128 = @as(i128, fsize) * 1000000 + @as(i128, content_hash[0]) * 256 + @as(i128, content_hash[1]);
    if (opts.cache_mtime_ns != null && opts.cache_mtime_ns.? == sig) {
        unsafe { alloc.free(content_hash); }
        return GetUriError.NotModified;
    }
    const data = try unsafe { alloc.dupe(u8, raw_content) };
    return UriResult{
        protocol: Protocol.File,
        data: data,
        hash: content_hash,
        media_type: "application/octet-stream",
        status_code: 200,
        mtime_ns: sig,
        last_modified_ms: 0,
        date_ms: opts.now_ms,
        redirect_count: 0,
    };
}

// ---------------------------------------------------------------------------
// 3. http: / https: Protocol & Cache Freshness (http.js, https.js)
// ---------------------------------------------------------------------------

fn parseIntI64(s: string): i64? {
    const trimmed = trim(s);
    if (trimmed.len == 0) { return null; }
    return std.fmt.parseInt(i64, trimmed, 10) catch null;
}

/// Returns true if the cached HTTP response is still fresh per Cache-Control or Expires.
pub fn isCacheFresh(cache: HttpResponse, now_ms: i64): bool {
    if (cache.cache_control.len > 0) {
        let pos: usize = 0;
        while (pos < cache.cache_control.len) {
            const comma = findByte(cache.cache_control, ',', pos) orelse cache.cache_control.len;
            const part = trim(cache.cache_control[pos..comma]);
            const eq = findByte(part, '=', 0);
            const directive = trim(if (eq != null) part[0..eq.?] else part);
            if (eqIgnoreCase(directive, "max-age") && eq != null) {
                const val_str = part[(eq.? + 1)..part.len];
                if (secs := parseIntI64(val_str)) {
                    const expires = cache.date_ms + secs * 1000;
                    return now_ms < expires;
                }
            } else if (eqIgnoreCase(directive, "no-cache") || eqIgnoreCase(directive, "no-store")) {
                return false;
            }
            pos = if (comma < cache.cache_control.len) comma + 1 else cache.cache_control.len;
        }
        return false;
    }
    if (cache.expires_ms > 0) {
        return now_ms < cache.expires_ms;
    }
    return false;
}

pub fn resolveRedirectUrl(alloc: std.mem.Allocator, base_url: string, location: string): ![]u8 {
    if (startsWith(location, "http://") || startsWith(location, "https://")) {
        return unsafe { alloc.dupe(u8, location) };
    }
    const scheme_end = std.mem.indexOf(u8, base_url, "://") orelse return unsafe { alloc.dupe(u8, location) };
    const origin_end = findByte(base_url, '/', scheme_end + 3) orelse base_url.len;
    if (location.len > 0 && location[0] == '/') {
        let out = try unsafe { alloc.alloc(u8, origin_end + location.len) };
        @memcpy(out[0..origin_end], base_url[0..origin_end]);
        @memcpy(out[origin_end..out.len], location);
        return out;
    }
    let out = try unsafe { alloc.alloc(u8, origin_end + 1 + location.len) };
    @memcpy(out[0..origin_end], base_url[0..origin_end]);
    out[origin_end] = '/';
    @memcpy(out[(origin_end + 1)..out.len], location);
    return out;
}

pub fn getHttpUri(alloc: std.mem.Allocator, uri: string, proto: Protocol, opts: GetUriOptions): !UriResult {
    if (opts.cache_http != null) {
        const cached = opts.cache_http.?.*;
        if (strEq(cached.url, uri) && isCacheFresh(cached, opts.now_ms)) {
            const status_class = cached.status_code / 100;
            if (status_class == 3 && cached.location.len > 0) {
                return GetUriError.CachedRedirectUnsupported;
            }
            return GetUriError.NotModified;
        }
    }
    const transport = opts.http_transport orelse return GetUriError.MissingTransport;

    let req_headers_buf: [2]HttpHeader = undefined;
    let req_header_count: usize = 0;
    if (opts.cache_http != null && strEq(opts.cache_http.?.*.url, uri)) {
        const cached = opts.cache_http.?.*;
        if (cached.last_modified.len > 0) {
            req_headers_buf[req_header_count] = HttpHeader{ name: "If-Modified-Since", value: cached.last_modified };
            req_header_count += 1;
        }
        if (cached.etag.len > 0) {
            req_headers_buf[req_header_count] = HttpHeader{ name: "If-None-Match", value: cached.etag };
            req_header_count += 1;
        }
    }

    let current_url = try unsafe { alloc.dupe(u8, uri) };
    defer { unsafe { alloc.free(current_url); } }
    let redirects: usize = 0;

    while (true) {
        const res = transport(current_url, req_headers_buf[0..req_header_count]);
        const code = res.status_code;
        const status_class = code / 100;

        if (status_class == 3 && res.location.len > 0) {
            if (redirects >= opts.max_redirects) {
                return GetUriError.TooManyRedirects;
            }
            const next_url = try resolveRedirectUrl(alloc, current_url, res.location);
            unsafe { alloc.free(current_url); }
            current_url = next_url;
            redirects += 1;
            req_header_count = 0;
            continue;
        }
        if (status_class != 2) {
            if (code == 304) { return GetUriError.NotModified; }
            if (code == 404) { return GetUriError.NotFound; }
            return GetUriError.HttpError;
        }
        return UriResult{
            protocol: proto,
            data: try unsafe { alloc.dupe(u8, res.body) },
            hash: try unsafe { alloc.alloc(u8, 0) },
            media_type: "application/octet-stream",
            status_code: code,
            mtime_ns: 0,
            last_modified_ms: 0,
            date_ms: if (res.date_ms != 0) res.date_ms else opts.now_ms,
            redirect_count: redirects,
        };
    }
}

// ---------------------------------------------------------------------------
// 4. ftp: Protocol (ftp.js)
// ---------------------------------------------------------------------------

pub fn parseFtpUrl(alloc: std.mem.Allocator, uri: string): !FtpEndpoint {
    if (!startsWith(uri, "ftp://") && !startsWith(uri, "FTP://")) {
        return GetUriError.UnsupportedProtocol;
    }
    const rest = uri[6..uri.len];
    const slash = findByte(rest, '/', 0) orelse return GetUriError.MissingPathname;
    const authority = rest[0..slash];
    const raw_path = rest[slash..rest.len];
    if (raw_path.len == 0) { return GetUriError.MissingPathname; }

    let user_raw: string = "";
    let pass_raw: string = "";
    let host_port = authority;
    if (at_idx := findByte(authority, '@', 0)) {
        const userinfo = authority[0..at_idx];
        host_port = authority[(at_idx + 1)..authority.len];
        if (c_idx := findByte(userinfo, ':', 0)) {
            user_raw = userinfo[0..c_idx];
            pass_raw = userinfo[(c_idx + 1)..userinfo.len];
        } else {
            user_raw = userinfo;
        }
    }

    let host_raw = host_port;
    let port: u16 = 21;
    if (c_idx := findByte(host_port, ':', 0)) {
        host_raw = host_port[0..c_idx];
        port = std.fmt.parseInt(u16, host_port[(c_idx + 1)..host_port.len], 10) catch 21;
    }
    if (host_raw.len == 0) { host_raw = "localhost"; }

    return FtpEndpoint{
        host: try unsafe { alloc.dupe(u8, host_raw) },
        port: port,
        user: try percentDecode(alloc, user_raw),
        password: try percentDecode(alloc, pass_raw),
        pathname: try percentDecode(alloc, raw_path),
    };
}

pub fn getFtpUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult {
    let ep = try parseFtpUrl(alloc, uri);
    defer ep.deinit(alloc);
    const transport = opts.ftp_transport orelse return GetUriError.MissingTransport;
    const res = transport(ep);
    if (res.status_code == 550 || res.last_modified_ms == 0) {
        return GetUriError.NotFound;
    }
    if (opts.cache_last_modified_ms != null && opts.cache_last_modified_ms.? == res.last_modified_ms) {
        return GetUriError.NotModified;
    }
    return UriResult{
        protocol: Protocol.Ftp,
        data: try unsafe { alloc.dupe(u8, res.body) },
        hash: try unsafe { alloc.alloc(u8, 0) },
        media_type: "application/octet-stream",
        status_code: res.status_code,
        mtime_ns: 0,
        last_modified_ms: res.last_modified_ms,
        date_ms: opts.now_ms,
        redirect_count: 0,
    };
}

// ---------------------------------------------------------------------------
// Unified Entrypoint: getUri()
// ---------------------------------------------------------------------------

pub fn getUri(alloc: std.mem.Allocator, uri: string, opts: GetUriOptions): !UriResult {
    if (uri.len == 0) { return GetUriError.EmptyUri; }
    const proto = parseProtocol(uri) orelse return GetUriError.UnsupportedProtocol;
    if (proto == Protocol.Data) { return getDataUri(alloc, uri, opts); }
    if (proto == Protocol.File) { return getFileUri(alloc, uri, opts); }
    if (proto == Protocol.Ftp) { return getFtpUri(alloc, uri, opts); }
    return getHttpUri(alloc, uri, proto, opts);
}
