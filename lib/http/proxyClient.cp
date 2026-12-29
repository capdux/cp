// Origin: Inspired by _ref/Moltskin-Browser proxy-bridge.mjs + RFC 9110 CONNECT / RFC 1928 / RFC 1929
// lib/http/proxyClient.cp
// Authenticated HTTP/SOCKS5 upstream proxy client for `cap:http`.
// Supports per-client and per-request proxy overrides, NO_PROXY bypass, RFC 9110 absolute-form
// HTTP forward-proxy requests with `Proxy-Authorization: Basic`, and SOCKS5/CONNECT tunneling.
// 100% Pure Safe CP Strict-RAII (zero opaque raw pointers, zero manual allocator calls).

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ProxyScheme,
    ProxyUrl,
    ProxyAuthError,
    ProxyDialOptions,
    ProxyTunnelConn,
    buildProxyBasicAuthHeader,
    shouldBypassProxy,
} from "cap:net";

const MAX_HTTP_RESPONSE_BYTES: usize = 16 * 1024 * 1024;

/// Client-level upstream proxy configuration.
pub struct HttpProxyClientOptions {
    pub proxy_url: []const u8 = "",
    pub no_proxy: []const u8 = "",
    pub timeout_ms: u32 = 10_000,
}

/// Per-request options (`proxy_url` overrides client-level `proxy_url` when non-empty).
pub struct HttpProxyRequestOptions {
    pub proxy_url: []const u8 = "",
    pub method: []const u8 = "GET",
    pub extra_headers: []const u8 = "",
    pub body: []const u8 = "",
}

/// Owned HTTP response returned by `HttpProxyClient.requestOverProxy` with automatic `~init()`.
pub struct HttpProxyResponse {
    pub status_code: u16 = 0,
    pub raw_headers: OwnedBytes,
    pub body: OwnedBytes,

    pub fn headersSlice(): []const u8 {
        return _.raw_headers.asSlice();
    }

    pub fn bodySlice(): []const u8 {
        return _.body.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.raw_headers.~init();
        _.body.~init();
    }
}

struct ParsedTargetUrl {
    is_https: bool = false,
    host: []const u8 = "",
    port: u16 = 80,
    explicit_port: bool = false,
    path: []const u8 = "/",
}

fn hasBadCtrl(s: []const u8): bool {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < 0x20 || c == 0x7F) return true;
    }
    return false;
}

fn parseTargetPort(s: []const u8): u16? {
    if (s.len == 0 || s.len > 5) return null;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c < '0' || c > '9') return null;
        val = val * 10 + @as(u32, c - '0');
        if (val > 65535) return null;
    }
    if (val == 0) return null;
    return @intCast(val);
}

fn parseTargetUrl(raw: []const u8): ParsedTargetUrl!ProxyAuthError {
    if (raw.len == 0 || hasBadCtrl(raw)) return ProxyAuthError.InvalidProxyUrl;
    if (std.mem.indexOfScalar(u8, raw, ' ') != null) return ProxyAuthError.InvalidProxyUrl;

    let is_https = false;
    let rest: []const u8 = "";
    if (std.mem.startsWith(u8, raw, "http://")) {
        is_https = false;
        rest = raw[7..];
    } else if (std.mem.startsWith(u8, raw, "https://")) {
        is_https = true;
        rest = raw[8..];
    } else {
        return ProxyAuthError.UnsupportedScheme;
    }

    // Strip fragment if present
    let no_frag = rest;
    if (hash_idx := std.mem.indexOfScalar(u8, rest, '#')) {
        no_frag = rest[0..hash_idx];
    }

    let authority = no_frag;
    let path: []const u8 = "/";
    if (slash := std.mem.indexOfScalar(u8, no_frag, '/')) {
        authority = no_frag[0..slash];
        path = no_frag[slash..];
    } else if (qmark := std.mem.indexOfScalar(u8, no_frag, '?')) {
        authority = no_frag[0..qmark];
        path = no_frag[qmark..];
    }

    if (authority.len == 0) return ProxyAuthError.InvalidProxyUrl;
    // Strip any userinfo from target URL authority so it does not pollute Host header
    if (at_pos := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        authority = authority[at_pos + 1 ..];
    }
    if (authority.len == 0) return ProxyAuthError.InvalidProxyUrl;

    let host: []const u8 = "";
    let port: u16 = if (is_https) 443 else 80;
    let explicit_port = false;

    if (authority[0] == '[') {
        const close_idx = std.mem.indexOfScalar(u8, authority, ']') ?? return ProxyAuthError.InvalidProxyUrl;
        host = authority[1..close_idx];
        if (host.len == 0) return ProxyAuthError.InvalidProxyUrl;
        if (close_idx + 1 < authority.len) {
            if (authority[close_idx + 1] != ':') return ProxyAuthError.InvalidProxyUrl;
            const p = parseTargetPort(authority[close_idx + 2 ..]) ?? return ProxyAuthError.InvalidProxyUrl;
            port = p;
            explicit_port = true;
        }
    } else {
        let colon_pos: usize? = null;
        let k: usize = 0;
        while (k < authority.len) : (k += 1) {
            if (authority[k] == ':') {
                if (colon_pos != null) return ProxyAuthError.InvalidProxyUrl;
                colon_pos = k;
            }
        }
        if (cp := colon_pos) {
            host = authority[0..cp];
            const p = parseTargetPort(authority[cp + 1 ..]) ?? return ProxyAuthError.InvalidProxyUrl;
            port = p;
            explicit_port = true;
        } else {
            host = authority;
        }
    }

    if (host.len == 0) return ProxyAuthError.InvalidProxyUrl;

    return ParsedTargetUrl{
        is_https: is_https,
        host: host,
        port: port,
        explicit_port: explicit_port,
        path: path,
    };
}

fn appendHostHeaderValue(out: *OwnedBytes, target: ParsedTargetUrl): void!ProxyAuthError {
    const is_v6 = std.mem.indexOfScalar(u8, target.host, ':') != null;
    if (is_v6) {
        out.appendByte('[') catch return ProxyAuthError.OutOfMemory;
    }
    out.appendSlice(target.host) catch return ProxyAuthError.OutOfMemory;
    if (is_v6) {
        out.appendByte(']') catch return ProxyAuthError.OutOfMemory;
    }
    const default_port: u16 = if (target.is_https) 443 else 80;
    if (target.explicit_port || target.port != default_port) {
        out.appendFmt(":{d}", .{target.port}) catch return ProxyAuthError.OutOfMemory;
    }
}

fn parseHttpStatusLine(header_block: []const u8): u16!ProxyAuthError {
    const line_end = std.mem.indexOf(u8, header_block, "\r\n") ?? header_block.len;
    const line = header_block[0..line_end];
    if (line.len < 12 || !std.mem.startsWith(u8, line, "HTTP/1.") || line[8] != ' ') {
        return ProxyAuthError.IoError;
    }
    const d0 = line[9];
    const d1 = line[10];
    const d2 = line[11];
    if (d0 < '0' || d0 > '9' || d1 < '0' || d1 > '9' || d2 < '0' || d2 > '9') {
        return ProxyAuthError.IoError;
    }
    return (@as(u16, d0 - '0') * 100) + (@as(u16, d1 - '0') * 10) + @as(u16, d2 - '0');
}

fn findHeaderValueIgnoreCase(header_block: []const u8, needle: []const u8): ([]const u8)? {
    let lines = std.mem.splitSequence(u8, header_block, "\r\n");
    * = lines.next(); // skip status line
    while (line := lines.next()) {
        if (line.len == 0) break;
        if (colon := std.mem.indexOfScalar(u8, line, ':')) {
            const name = std.mem.trim(u8, line[0..colon], " \t");
            if (std.ascii.eqlIgnoreCase(name, needle)) {
                return std.mem.trim(u8, line[colon + 1 ..], " \t");
            }
        }
    }
    return null;
}

fn decodeChunkedInto(out: *OwnedBytes, raw: []const u8): bool {
    let pos: usize = 0;
    while (pos < raw.len) {
        const crlf = std.mem.indexOfPos(u8, raw, pos, "\r\n") ?? return false;
        let size_part = std.mem.trim(u8, raw[pos..crlf], " \t");
        if (semi := std.mem.indexOfScalar(u8, size_part, ';')) {
            size_part = std.mem.trim(u8, size_part[0..semi], " \t");
        }
        const chunk_len = std.fmt.parseInt(usize, size_part, 16) catch return false;
        pos = crlf + 2;
        if (chunk_len == 0) return true;
        if (pos + chunk_len + 2 > raw.len) return false;
        out.appendSlice(raw[pos .. pos + chunk_len]) catch return false;
        pos += chunk_len + 2;
    }
    return false;
}

fn containsAsciiIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) : (i += 1) {
        if (std.ascii.eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
    }
    return false;
}

fn readHttpResponseFromConn(
    alloc: std.mem.Allocator,
    conn: *ProxyTunnelConn,
): HttpProxyResponse!ProxyAuthError {
    let raw = OwnedBytes.init(alloc);
    let tmp: [4096]u8 = undefined;

    while (true) {
        const n = conn.recv(&tmp)?;
        if (n == 0) break;
        if (raw.len + n > MAX_HTTP_RESPONSE_BYTES) return ProxyAuthError.IoError;
        raw.appendSlice(tmp[0..n]) catch return ProxyAuthError.OutOfMemory;
    }

    const hdr_end = std.mem.indexOf(u8, raw.asSlice(), "\r\n\r\n") ?? return ProxyAuthError.IoError;
    const hdr_slice = raw.asSlice()[0..hdr_end];
    const body_raw = raw.asSlice()[hdr_end + 4 ..];
    const status = parseHttpStatusLine(hdr_slice)?;

    let raw_headers = OwnedBytes.init(alloc);
    raw_headers.appendSlice(hdr_slice) catch return ProxyAuthError.OutOfMemory;

    let body = OwnedBytes.init(alloc);
    let is_chunked = false;
    if (te := findHeaderValueIgnoreCase(hdr_slice, "Transfer-Encoding")) {
        if (containsAsciiIgnoreCase(te, "chunked")) {
            is_chunked = true;
        }
    }

    if (is_chunked) {
        if (!decodeChunkedInto(*body, body_raw)) {
            body.clearRetainingCapacity();
            body.appendSlice(body_raw) catch return ProxyAuthError.OutOfMemory;
        }
    } else {
        body.appendSlice(body_raw) catch return ProxyAuthError.OutOfMemory;
    }

    return HttpProxyResponse{
        status_code: status,
        raw_headers: move raw_headers,
        body: move body,
    };
}

/// Production HTTP client with authenticated HTTP forward-proxy, HTTP CONNECT, SOCKS5, and NO_PROXY support.
pub struct HttpProxyClient {
    pub options: HttpProxyClientOptions = HttpProxyClientOptions{},

    pub static fn init(opts: HttpProxyClientOptions): HttpProxyClient {
        return HttpProxyClient{ options: opts };
    }

    /// Resolves the effective proxy URL for `(target_host, target_port)`:
    /// per-request `req_proxy_url` overrides client-level `options.proxy_url`,
    /// and returns `""` when bypassed by `options.no_proxy` or unconfigured.
    pub fn resolveEffectiveProxy(
        target_host: []const u8,
        target_port: u16,
        req_proxy_url: []const u8,
    ): []const u8 {
        const chosen = if (req_proxy_url.len > 0) req_proxy_url else _.options.proxy_url;
        if (chosen.len == 0) return "";
        if (shouldBypassProxy(_.options.no_proxy, target_host, target_port)) {
            return "";
        }
        return chosen;
    }

    /// Builds an RFC 9110 HTTP/1.1 wire request.
    /// - Plain `http://` over an HTTP/HTTPS proxy uses absolute-form request-target
    ///   (`GET http://host:port/path HTTP/1.1`) and injects `Proxy-Authorization: Basic <b64>`
    ///   when proxy credentials exist (never leaking them into origin `Authorization`).
    /// - Direct, `no_proxy`-bypassed, or SOCKS5-tunneled requests use origin-form `/path`
    ///   with zero `Proxy-Authorization` header.
    pub fn buildProxiedHttpRequest(
        alloc: std.mem.Allocator,
        target_url: []const u8,
        req_opts: HttpProxyRequestOptions,
    ): OwnedBytes!ProxyAuthError {
        const target = parseTargetUrl(target_url)?;
        const method = if (req_opts.method.len > 0) req_opts.method else "GET";
        if (hasBadCtrl(method) || std.mem.indexOfScalar(u8, method, ' ') != null) {
            return ProxyAuthError.InvalidProxyUrl;
        }

        const effective = _.resolveEffectiveProxy(target.host, target.port, req_opts.proxy_url);
        let use_forward_proxy = false;
        let auth_hdr = OwnedBytes.init(alloc);

        if (effective.len > 0 && !target.is_https) {
            const parsed_proxy = ProxyUrl.parse(alloc, effective)?;
            if (parsed_proxy.scheme == .Http || parsed_proxy.scheme == .Https) {
                use_forward_proxy = true;
                if (parsed_proxy.has_auth) {
                    const built = buildProxyBasicAuthHeader(
                        alloc,
                        parsed_proxy.username.asSlice(),
                        parsed_proxy.password.asSlice(),
                    )?;
                    auth_hdr.appendSlice(built.asSlice()) catch return ProxyAuthError.OutOfMemory;
                }
            }
        }

        let req = OwnedBytes.init(alloc);
        req.appendSlice(method) catch return ProxyAuthError.OutOfMemory;
        req.appendByte(' ') catch return ProxyAuthError.OutOfMemory;

        if (use_forward_proxy) {
            req.appendSlice("http://") catch return ProxyAuthError.OutOfMemory;
            appendHostHeaderValue(*req, target)?;
            if (target.path.len == 0 || target.path[0] != '/') {
                req.appendByte('/') catch return ProxyAuthError.OutOfMemory;
            }
            req.appendSlice(target.path) catch return ProxyAuthError.OutOfMemory;
        } else {
            if (target.path.len == 0 || target.path[0] != '/') {
                req.appendByte('/') catch return ProxyAuthError.OutOfMemory;
            }
            req.appendSlice(target.path) catch return ProxyAuthError.OutOfMemory;
        }

        req.appendSlice(" HTTP/1.1\r\nHost: ") catch return ProxyAuthError.OutOfMemory;
        appendHostHeaderValue(*req, target)?;
        req.appendSlice("\r\n") catch return ProxyAuthError.OutOfMemory;

        if (use_forward_proxy && auth_hdr.len > 0) {
            req.appendSlice(auth_hdr.asSlice()) catch return ProxyAuthError.OutOfMemory;
            req.appendSlice("\r\n") catch return ProxyAuthError.OutOfMemory;
        }

        if (req_opts.extra_headers.len > 0) {
            req.appendSlice(req_opts.extra_headers) catch return ProxyAuthError.OutOfMemory;
            if (!std.mem.endsWith(u8, req_opts.extra_headers, "\r\n")) {
                req.appendSlice("\r\n") catch return ProxyAuthError.OutOfMemory;
            }
        }

        if (use_forward_proxy) {
            req.appendSlice("Proxy-Connection: close\r\n") catch return ProxyAuthError.OutOfMemory;
        }
        req.appendSlice("Connection: close\r\n") catch return ProxyAuthError.OutOfMemory;

        if (req_opts.body.len > 0) {
            req.appendFmt("Content-Length: {d}\r\n", .{req_opts.body.len}) catch return ProxyAuthError.OutOfMemory;
        }
        req.appendSlice("\r\n") catch return ProxyAuthError.OutOfMemory;
        if (req_opts.body.len > 0) {
            req.appendSlice(req_opts.body) catch return ProxyAuthError.OutOfMemory;
        }
        return req;
    }

    /// Opens a TCP tunnel to `(target_host, target_port)` via `lib/net/proxyTunnel.cp`,
    /// supporting HTTP CONNECT, SOCKS5/SOCKS5h authentication, per-request overrides, and NO_PROXY bypass.
    pub fn openTunnel(
        alloc: std.mem.Allocator,
        target_host: []const u8,
        target_port: u16,
        req_proxy_url: []const u8,
    ): ProxyTunnelConn!ProxyAuthError {
        const effective = _.resolveEffectiveProxy(target_host, target_port, req_proxy_url);
        return ProxyTunnelConn.dial(alloc, target_host, target_port, ProxyDialOptions{
            proxy_url: effective,
            no_proxy: _.options.no_proxy,
            timeout_ms: _.options.timeout_ms,
        });
    }

    /// Executes a plain `http://` request either directly (when bypassed/unconfigured),
    /// via an HTTP forward proxy (`Proxy-Authorization: Basic` + absolute-form URL),
    /// or through an authenticated SOCKS5/SOCKS5h tunnel.
    pub fn requestOverProxy(
        alloc: std.mem.Allocator,
        target_url: []const u8,
        req_opts: HttpProxyRequestOptions,
    ): HttpProxyResponse!ProxyAuthError {
        const target = parseTargetUrl(target_url)?;
        if (target.is_https) {
            return ProxyAuthError.UnsupportedScheme;
        }

        const effective = _.resolveEffectiveProxy(target.host, target.port, req_opts.proxy_url);
        const wire_req = _.buildProxiedHttpRequest(alloc, target_url, req_opts)?;

        if (effective.len == 0) {
            // Direct connection
            let conn = ProxyTunnelConn.dial(alloc, target.host, target.port, ProxyDialOptions{
                proxy_url: "",
                no_proxy: "",
                timeout_ms: _.options.timeout_ms,
            })?;
            conn.sendAll(wire_req.asSlice())?;
            return readHttpResponseFromConn(alloc, *conn);
        }

        const parsed_proxy = ProxyUrl.parse(alloc, effective)?;
        if (parsed_proxy.scheme == .Http) {
            // Plain HTTP forward proxy: connect to proxy host:port and send absolute-form request
            let conn = ProxyTunnelConn.dial(alloc, parsed_proxy.host.asSlice(), parsed_proxy.port, ProxyDialOptions{
                proxy_url: "",
                no_proxy: "",
                timeout_ms: _.options.timeout_ms,
            })?;
            conn.sendAll(wire_req.asSlice())?;
            return readHttpResponseFromConn(alloc, *conn);
        }

        if (parsed_proxy.scheme.isSocks5()) {
            // SOCKS5 / SOCKS5h tunnel: establish authenticated tunnel, then send origin-form HTTP/1.1
            let conn = ProxyTunnelConn.dial(alloc, target.host, target.port, ProxyDialOptions{
                proxy_url: effective,
                no_proxy: "",
                timeout_ms: _.options.timeout_ms,
            })?;
            conn.sendAll(wire_req.asSlice())?;
            return readHttpResponseFromConn(alloc, *conn);
        }

        return ProxyAuthError.UnsupportedScheme;
    }
}
