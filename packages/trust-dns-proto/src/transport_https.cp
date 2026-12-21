// Source: crates.io/trust-dns-proto@0.23.2 (src/https/*)
// DNS-over-HTTPS (DoH, RFC 8484): HttpsError, HttpsMethod, HttpsRequest (GET base64url + POST application/dns-message),
// HttpsResponse (Cache-Control max-age from min TTL), HttpsClientStream, and HttpsServer.

import { bytesEq } from "cap:bin";
import { Base64Variant, encodeAlloc, decodeAlloc } from "cap:base64";
import { ProtoErr, fmtStrInto, fmtU64Into } from "./error.cp";
import { MAX_DNS_MESSAGE_SIZE, dupeBytes } from "./serialize_binary.cp";
import { DNS_HEADER_LEN, patchMessageId } from "./op_header.cp";
import { DnsMessage } from "./op_message.cp";
import {
    DNS_PORT_HTTPS,
    DnsAddr,
    Protocol,
    DnsRequest,
    DnsResponse,
} from "./xfer_request.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// RFC 8484 §6 DNS wire format MIME media type.
pub const MIME_APPLICATION_DNS: []const u8 = "application/dns-message";
/// Default DoH URI template path (RFC 8484 §4.1).
pub const DEFAULT_DOH_PATH: []const u8 = "/dns-query";
/// HTTP/2 ALPN identifier for DoH.
pub const DOH_ALPN_H2: []const u8 = "h2";
/// Maximum DoH DNS payload length (65535 bytes).
pub const MAX_DOH_PAYLOAD_LEN: usize = MAX_DNS_MESSAGE_SIZE;
/// Default DoH HTTP status codes.
pub const HTTP_STATUS_OK: u16 = 200;
pub const HTTP_STATUS_BAD_REQUEST: u16 = 400;
pub const HTTP_STATUS_METHOD_NOT_ALLOWED: u16 = 405;
pub const HTTP_STATUS_PAYLOAD_TOO_LARGE: u16 = 413;
pub const HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE: u16 = 415;
pub const HTTP_STATUS_INTERNAL_ERROR: u16 = 500;

// ============================================================================
// HttpsError & HttpsMethod (src/https/error.rs)
// ============================================================================

/// Categorized DoH protocol & HTTP/2 validation error (mirrors `https::HttpsError`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HttpsErrorKind: u8 {
    None = 0,
    InvalidMethod = 1,
    InvalidMediaType = 2,
    InvalidAcceptHeader = 3,
    InvalidStatus = 4,
    MissingDnsQueryParam = 5,
    InvalidBase64Url = 6,
    PayloadTooLarge = 7,
    PayloadTooShort = 8,
    InvalidHostHeader = 9,
    StreamClosed = 10,
    DnsDecodeError = 11,

    pub fn toHttpStatus(): u16 {
        return switch (_) {
            .None => HTTP_STATUS_OK,
            .InvalidMethod => HTTP_STATUS_METHOD_NOT_ALLOWED,
            .InvalidMediaType => HTTP_STATUS_UNSUPPORTED_MEDIA_TYPE,
            .InvalidAcceptHeader => HTTP_STATUS_BAD_REQUEST,
            .InvalidStatus => HTTP_STATUS_INTERNAL_ERROR,
            .MissingDnsQueryParam => HTTP_STATUS_BAD_REQUEST,
            .InvalidBase64Url => HTTP_STATUS_BAD_REQUEST,
            .PayloadTooLarge => HTTP_STATUS_PAYLOAD_TOO_LARGE,
            .PayloadTooShort => HTTP_STATUS_BAD_REQUEST,
            .InvalidHostHeader => HTTP_STATUS_BAD_REQUEST,
            .StreamClosed => HTTP_STATUS_INTERNAL_ERROR,
            .DnsDecodeError => HTTP_STATUS_BAD_REQUEST,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "None",
            .InvalidMethod => "InvalidMethod",
            .InvalidMediaType => "InvalidMediaType",
            .InvalidAcceptHeader => "InvalidAcceptHeader",
            .InvalidStatus => "InvalidStatus",
            .MissingDnsQueryParam => "MissingDnsQueryParam",
            .InvalidBase64Url => "InvalidBase64Url",
            .PayloadTooLarge => "PayloadTooLarge",
            .PayloadTooShort => "PayloadTooShort",
            .InvalidHostHeader => "InvalidHostHeader",
            .StreamClosed => "StreamClosed",
            .DnsDecodeError => "DnsDecodeError",
        };
    }
}

/// Structured DoH error with HTTP status code and diagnostic message.
@[Copy, Clone, Debug]
pub struct HttpsError {
    kind: HttpsErrorKind = HttpsErrorKind.None;
    http_status: u16 = HTTP_STATUS_OK;

    pub static fn fromKind(kind: HttpsErrorKind): HttpsError {
        return HttpsError {
            kind: kind,
            http_status: kind.toHttpStatus(),
        };
    }

    pub static fn invalidStatus(status: u16): HttpsError {
        return HttpsError {
            kind: HttpsErrorKind.InvalidStatus,
            http_status: status,
        };
    }

    pub fn getKind(): HttpsErrorKind { return _.kind; }
    pub fn getHttpStatus(): u16 { return _.http_status; }
    pub fn isError(): bool { return _.kind != HttpsErrorKind.None; }
}

/// HTTP method supported by RFC 8484 DoH (`GET` or `POST`).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum HttpsMethod: u8 {
    Get = 0,
    Post = 1,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Get => "GET",
            .Post => "POST",
        };
    }

    pub static fn fromStr(s: []const u8): ProtoErr!HttpsMethod {
        if (bytesEq(s, "GET")) { return HttpsMethod.Get; }
        if (bytesEq(s, "POST")) { return HttpsMethod.Post; }
        return error.FormError;
    }
}

/// Case-insensitive media type prefix check (allows optional parameters like `; charset=...`).
pub fn isDnsMediaType(content_type: []const u8): bool {
    if (content_type.len < MIME_APPLICATION_DNS.len) {
        return false;
    }
    let i: usize = 0;
    while (i < MIME_APPLICATION_DNS.len) {
        let a = content_type[i];
        if (a >= 'A' && a <= 'Z') { a = a + 32; }
        if (a != MIME_APPLICATION_DNS[i]) {
            return false;
        }
        i += 1;
    }
    if (content_type.len == MIME_APPLICATION_DNS.len) {
        return true;
    }
    const next = content_type[MIME_APPLICATION_DNS.len];
    return next == ';' || next == ' ';
}

/// Extract the value of the `dns=` query parameter from a URI query string (e.g. `"foo=1&dns=AAAB..."`).
pub fn extractDnsQueryParam(query_string: []const u8): ([]const u8)? {
    let start: usize = 0;
    while (start < query_string.len) {
        let end = start;
        while (end < query_string.len && query_string[end] != '&') {
            end += 1;
        }
        const pair = query_string[start..end];
        if (pair.len > 4
            && pair[0] == 'd'
            && pair[1] == 'n'
            && pair[2] == 's'
            && pair[3] == '=')
        {
            return pair[4..pair.len];
        }
        start = if (end < query_string.len) (end + 1) else query_string.len;
    }
    return null;
}

// ============================================================================
// HttpsRequest (RFC 8484 §4.1 GET & POST Builder / Validator)
// ============================================================================

/// DNS-over-HTTPS request supporting both RFC 8484 `POST` (`application/dns-message`)
/// and `GET` (`?dns=<base64url-no-pad>`).
pub struct HttpsRequest {
    method: HttpsMethod = HttpsMethod.Post;
    scheme: [8]u8 = [0; 8];
    scheme_len: usize = 0;
    host: [256]u8 = [0; 256];
    host_len: usize = 0;
    path: [512]u8 = [0; 512];
    path_len: usize = 0;
    accept: [64]u8 = [0; 64];
    accept_len: usize = 0;
    content_type: [64]u8 = [0; 64];
    content_type_len: usize = 0;
    /// Base64url-encoded query string for GET requests (without leading `?`).
    query_str: []u8 = "";
    query_str_owned: bool = false;
    /// Raw DNS wire payload for POST requests (or decoded payload).
    body: []u8 = "";
    body_owned: bool = false;

    static fn setFixed(dst: []u8, src: []const u8): ProtoErr!usize {
        if (src.len > dst.len) {
            return error.BufferTooSmall;
        }
        let i: usize = 0;
        while (i < src.len) {
            dst[i] = src[i];
            i += 1;
        }
        return src.len;
    }

    /// Build an RFC 8484 `POST` DoH request with `Content-Type: application/dns-message`.
    /// Enforces RFC 8484 §4.1 recommendation: zeroes the 16-bit DNS message ID for HTTP caching.
    pub static fn buildPost(
        alloc: std.mem.Allocator,
        host: []const u8,
        path: []const u8,
        dns_wire: []const u8,
    ): ProtoErr!HttpsRequest {
        if (dns_wire.len < DNS_HEADER_LEN || dns_wire.len > MAX_DOH_PAYLOAD_LEN) {
            return error.FormError;
        }
        let payload = dupeBytes(alloc, dns_wire)?;
        errdefer { unsafe { alloc.free(payload); } }
        * = patchMessageId(payload, 0)?;

        let req = HttpsRequest {
            method: HttpsMethod.Post,
            body: payload,
            body_owned: true,
        };
        req.scheme_len = HttpsRequest.setFixed(req.scheme[0..8], "https")?;
        req.host_len = HttpsRequest.setFixed(req.host[0..256], host)?;
        req.path_len = HttpsRequest.setFixed(req.path[0..512], if (path.len == 0) DEFAULT_DOH_PATH else path)?;
        req.accept_len = HttpsRequest.setFixed(req.accept[0..64], MIME_APPLICATION_DNS)?;
        req.content_type_len = HttpsRequest.setFixed(req.content_type[0..64], MIME_APPLICATION_DNS)?;
        return req;
    }

    /// Build an RFC 8484 `GET` DoH request encoding `dns_wire` with Base64url (no padding)
    /// via `cap:base64` into `dns=<base64url>`.
    pub static fn buildGet(
        alloc: std.mem.Allocator,
        host: []const u8,
        path: []const u8,
        dns_wire: []const u8,
    ): ProtoErr!HttpsRequest {
        if (dns_wire.len < DNS_HEADER_LEN || dns_wire.len > MAX_DOH_PAYLOAD_LEN) {
            return error.FormError;
        }
        let payload = dupeBytes(alloc, dns_wire)?;
        defer { unsafe { alloc.free(payload); } }
        * = patchMessageId(payload, 0)?;

        const b64 = encodeAlloc(alloc, payload, Base64Variant.UrlSafeNoPad) catch return error.InvalidBase64;
        defer { unsafe { alloc.free(b64); } }

        let qbuf = unsafe { alloc.alloc(u8, 4 + b64.len) } catch return error.OutOfMemory;
        qbuf[0] = 'd';
        qbuf[1] = 'n';
        qbuf[2] = 's';
        qbuf[3] = '=';
        let i: usize = 0;
        while (i < b64.len) {
            qbuf[4 + i] = b64[i];
            i += 1;
        }

        let req = HttpsRequest {
            method: HttpsMethod.Get,
            query_str: qbuf,
            query_str_owned: true,
        };
        req.scheme_len = HttpsRequest.setFixed(req.scheme[0..8], "https") catch {
            unsafe { alloc.free(qbuf); }
            return error.BufferTooSmall;
        };
        req.host_len = HttpsRequest.setFixed(req.host[0..256], host) catch {
            unsafe { alloc.free(qbuf); }
            return error.BufferTooSmall;
        };
        req.path_len = HttpsRequest.setFixed(req.path[0..512], if (path.len == 0) DEFAULT_DOH_PATH else path) catch {
            unsafe { alloc.free(qbuf); }
            return error.BufferTooSmall;
        };
        req.accept_len = HttpsRequest.setFixed(req.accept[0..64], MIME_APPLICATION_DNS) catch {
            unsafe { alloc.free(qbuf); }
            return error.BufferTooSmall;
        };
        return req;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.query_str_owned && _.query_str.len > 0) {
            unsafe { alloc.free(_.query_str); }
        }
        if (_.body_owned && _.body.len > 0) {
            unsafe { alloc.free(_.body); }
        }
        _.query_str = "";
        _.query_str_owned = false;
        _.body = "";
        _.body_owned = false;
    }

    pub fn getMethod(): HttpsMethod { return _.method; }
    pub fn getHost(*_): []const u8 { return _.host[0.._.host_len]; }
    pub fn getPath(*_): []const u8 { return _.path[0.._.path_len]; }
    pub fn getAccept(*_): []const u8 { return _.accept[0.._.accept_len]; }
    pub fn getContentType(*_): []const u8 { return _.content_type[0.._.content_type_len]; }
    pub fn getQueryString(): []const u8 { return _.query_str; }
    pub fn getBody(): []const u8 { return _.body; }

    /// Validate RFC 8484 request headers & payload constraints.
    pub fn validate(): HttpsError {
        if (_.host_len == 0) {
            return HttpsError.fromKind(HttpsErrorKind.InvalidHostHeader);
        }
        if (_.accept_len > 0 && !isDnsMediaType(_.accept[0.._.accept_len])) {
            return HttpsError.fromKind(HttpsErrorKind.InvalidAcceptHeader);
        }
        if (_.method == HttpsMethod.Post) {
            if (!isDnsMediaType(_.content_type[0.._.content_type_len])) {
                return HttpsError.fromKind(HttpsErrorKind.InvalidMediaType);
            }
            if (_.body.len < DNS_HEADER_LEN) {
                return HttpsError.fromKind(HttpsErrorKind.PayloadTooShort);
            }
            if (_.body.len > MAX_DOH_PAYLOAD_LEN) {
                return HttpsError.fromKind(HttpsErrorKind.PayloadTooLarge);
            }
        } else {
            if (extractDnsQueryParam(_.query_str) == null) {
                return HttpsError.fromKind(HttpsErrorKind.MissingDnsQueryParam);
            }
        }
        return HttpsError.fromKind(HttpsErrorKind.None);
    }

    /// Extract the raw DNS wire message bytes from either a `POST` body or `GET ?dns=` parameter.
    pub fn extractDnsWire(alloc: std.mem.Allocator): ProtoErr![]u8 {
        if (_.method == HttpsMethod.Post) {
            if (_.body.len < DNS_HEADER_LEN) {
                return error.NotEnoughBytes;
            }
            return dupeBytes(alloc, _.body);
        }
        const b64_val = extractDnsQueryParam(_.query_str) orelse return error.FormError;
        const decoded = decodeAlloc(alloc, b64_val, Base64Variant.UrlSafeNoPad) catch return error.InvalidBase64;
        if (decoded.len < DNS_HEADER_LEN || decoded.len > MAX_DOH_PAYLOAD_LEN) {
            unsafe { alloc.free(decoded); }
            return error.FormError;
        }
        return decoded;
    }

    /// Serialize this DoH request to HTTP/1.1 wire bytes (useful for diagnostics & proxies).
    pub fn toHttp1Bytes(*_, alloc: std.mem.Allocator): ProtoErr![]u8 {
        let out = OwnedBytes.init(alloc);

        out.appendSlice(_.method.asStr()) catch return error.OutOfMemory;
        out.appendSlice(" ") catch return error.OutOfMemory;
        out.appendSlice(_.getPath()) catch return error.OutOfMemory;
        if (_.method == HttpsMethod.Get && _.query_str.len > 0) {
            out.appendSlice("?") catch return error.OutOfMemory;
            out.appendSlice(_.query_str) catch return error.OutOfMemory;
        }
        out.appendSlice(" HTTP/1.1\r\nHost: ") catch return error.OutOfMemory;
        out.appendSlice(_.getHost()) catch return error.OutOfMemory;
        out.appendSlice("\r\nAccept: ") catch return error.OutOfMemory;
        out.appendSlice(_.getAccept()) catch return error.OutOfMemory;
        if (_.method == HttpsMethod.Post) {
            out.appendSlice("\r\nContent-Type: ") catch return error.OutOfMemory;
            out.appendSlice(_.getContentType()) catch return error.OutOfMemory;
            out.appendSlice("\r\nContent-Length: ") catch return error.OutOfMemory;
            let len_buf: [24]u8 = [0; 24];
            const len_pos = fmtU64Into(len_buf[0..24], 0, _.body.len as u64);
            out.appendSlice(len_buf[0..len_pos]) catch return error.OutOfMemory;
            out.appendSlice("\r\n\r\n") catch return error.OutOfMemory;
            out.appendSlice(_.body) catch return error.OutOfMemory;
        } else {
            out.appendSlice("\r\n\r\n") catch return error.OutOfMemory;
        }
        return out.toOwnedSlice() catch return error.OutOfMemory;
    }
}

// ============================================================================
// HttpsResponse (RFC 8484 §4.2 & §5.1 HTTP Caching)
// ============================================================================

/// DNS-over-HTTPS HTTP response wrapper with RFC 8484 status, media-type, and Cache-Control helpers.
pub struct HttpsResponse {
    status_code: u16 = HTTP_STATUS_OK;
    content_type: [64]u8 = [0; 64];
    content_type_len: usize = 0;
    cache_max_age_secs: u32? = null;
    body: []u8 = "";
    body_owned: bool = false;

    pub static fn ok(
        alloc: std.mem.Allocator,
        dns_wire: []const u8,
        cache_max_age_secs: u32?,
    ): ProtoErr!HttpsResponse {
        const copy = dupeBytes(alloc, dns_wire)?;
        let resp = HttpsResponse {
            status_code: HTTP_STATUS_OK,
            cache_max_age_secs: cache_max_age_secs,
            body: copy,
            body_owned: true,
        };
        let i: usize = 0;
        while (i < MIME_APPLICATION_DNS.len) {
            resp.content_type[i] = MIME_APPLICATION_DNS[i];
            i += 1;
        }
        resp.content_type_len = MIME_APPLICATION_DNS.len;
        return resp;
    }

    /// Construct a 200 OK `HttpsResponse` directly from a DNS `DnsMessage`, setting
    /// `Cache-Control: max-age=<min_ttl>` per RFC 8484 §5.1.
    pub static fn fromDnsMessage(alloc: std.mem.Allocator, msg: *const DnsMessage): ProtoErr!HttpsResponse {
        const wire = msg.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }
        return HttpsResponse.ok(alloc, wire, msg.minTtl());
    }

    pub static fn fromError(err_val: HttpsError): HttpsResponse {
        return HttpsResponse {
            status_code: err_val.getHttpStatus(),
            cache_max_age_secs: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.body_owned && _.body.len > 0) {
            unsafe { alloc.free(_.body); }
        }
        _.body = "";
        _.body_owned = false;
    }

    pub fn getStatusCode(): u16 { return _.status_code; }
    pub fn getContentType(*_): []const u8 { return _.content_type[0.._.content_type_len]; }
    pub fn getCacheMaxAge(): u32? { return _.cache_max_age_secs; }
    pub fn getBody(): []const u8 { return _.body; }
    pub fn isSuccess(): bool { return _.status_code == HTTP_STATUS_OK; }

    /// Validate HTTP status code, Content-Type, and payload length per RFC 8484 §4.2.
    pub fn validate(): HttpsError {
        if (_.status_code != HTTP_STATUS_OK) {
            return HttpsError.invalidStatus(_.status_code);
        }
        if (!isDnsMediaType(_.content_type[0.._.content_type_len])) {
            return HttpsError.fromKind(HttpsErrorKind.InvalidMediaType);
        }
        if (_.body.len < DNS_HEADER_LEN) {
            return HttpsError.fromKind(HttpsErrorKind.PayloadTooShort);
        }
        if (_.body.len > MAX_DOH_PAYLOAD_LEN) {
            return HttpsError.fromKind(HttpsErrorKind.PayloadTooLarge);
        }
        return HttpsError.fromKind(HttpsErrorKind.None);
    }

    /// Decode the HTTP body into a structured `DnsResponse`.
    pub fn toDnsResponse(alloc: std.mem.Allocator, peer_addr: DnsAddr): ProtoErr!DnsResponse {
        const v = _.validate();
        if (v.isError()) {
            return error.FormError;
        }
        return DnsResponse.fromBuffer(alloc, _.body, peer_addr, Protocol.Https);
    }

    /// Format the `Cache-Control` header value (e.g. `"max-age=300"` or `"no-cache"`).
    pub fn formatCacheControlInto(dst: []u8): ProtoErr![]const u8 {
        if (dst.len < 24) {
            return error.BufferTooSmall;
        }
        if (age := _.cache_max_age_secs) {
            let pos = fmtStrInto(dst, 0, "max-age=");
            pos = fmtU64Into(dst, pos, age as u64);
            return dst[0..pos];
        }
        const pos = fmtStrInto(dst, 0, "no-cache");
        return dst[0..pos];
    }
}

// ============================================================================
// HttpsClientStream & HttpsServer (src/https/https_client_stream.rs, https_server.rs)
// ============================================================================

/// Telemetry counters for DoH client & server streams.
@[Copy, Clone, Debug]
pub struct HttpsStreamStats {
    requests_sent: u64 = 0;
    responses_received: u64 = 0;
    get_requests: u64 = 0;
    post_requests: u64 = 0;
    http_errors: u64 = 0;
    bytes_sent: u64 = 0;
    bytes_received: u64 = 0;

    pub static fn zero(): HttpsStreamStats {
        return HttpsStreamStats {};
    }
}

/// Client-side DNS-over-HTTPS stream (mirrors `https::HttpsClientStream`).
/// Manages HTTP/2 odd stream IDs, GET vs POST encoding, and response decoding.
pub struct HttpsClientStream {
    remote_addr: DnsAddr;
    host: [256]u8 = [0; 256];
    host_len: usize = 0;
    path: [512]u8 = [0; 512];
    path_len: usize = 0;
    default_method: HttpsMethod = HttpsMethod.Post;
    next_h2_stream_id: u32 = 1;
    closed: bool = false;
    stats: HttpsStreamStats = HttpsStreamStats.zero();

    pub static fn init(remote_addr: DnsAddr, host: []const u8, path: []const u8): ProtoErr!HttpsClientStream {
        if (host.len == 0 || host.len > 256 || path.len > 512) {
            return error.FormError;
        }
        let s = HttpsClientStream {
            remote_addr: remote_addr,
        };
        let i: usize = 0;
        while (i < host.len) {
            s.host[i] = host[i];
            i += 1;
        }
        s.host_len = host.len;
        const p = if (path.len == 0) DEFAULT_DOH_PATH else path;
        i = 0;
        while (i < p.len) {
            s.path[i] = p[i];
            i += 1;
        }
        s.path_len = p.len;
        return s;
    }

    pub fn setMethod(*_, method: HttpsMethod) { _.default_method = method; }
    pub fn getMethod(): HttpsMethod { return _.default_method; }
    pub fn getRemoteAddr(): DnsAddr { return _.remote_addr; }
    pub fn getStats(): HttpsStreamStats { return _.stats; }
    pub fn isClosed(): bool { return _.closed; }
    pub fn close(*_) { _.closed = true; }

    /// Allocate the next odd HTTP/2 client-initiated stream ID (1, 3, 5, ...).
    pub fn nextStreamId(*_): u32 {
        const id = _.next_h2_stream_id;
        _.next_h2_stream_id += 2;
        return id;
    }

    /// Build an `HttpsRequest` for a `DnsRequest` using the configured method (GET or POST).
    pub fn buildRequest(*_, alloc: std.mem.Allocator, request: *DnsRequest): ProtoErr!HttpsRequest {
        if (_.closed) {
            return error.Canceled;
        }
        request.prepareForSend(alloc);
        const wire = request.message.toBytes(alloc)?;
        defer { unsafe { alloc.free(wire); } }

        let http_req: HttpsRequest = undefined;
        if (_.default_method == HttpsMethod.Get) {
            http_req = HttpsRequest.buildGet(alloc, _.host[0.._.host_len], _.path[0.._.path_len], wire)?;
            _.stats.get_requests += 1;
        } else {
            http_req = HttpsRequest.buildPost(alloc, _.host[0.._.host_len], _.path[0.._.path_len], wire)?;
            _.stats.post_requests += 1;
        }
        _.stats.requests_sent += 1;
        _.stats.bytes_sent += wire.len as u64;
        return http_req;
    }

    /// Decode an incoming `HttpsResponse` into a `DnsResponse`, restoring `original_id`.
    pub fn handleResponse(
        *_,
        alloc: std.mem.Allocator,
        http_resp: *const HttpsResponse,
        original_id: u16,
    ): ProtoErr!DnsResponse {
        const check = http_resp.validate();
        if (check.isError()) {
            _.stats.http_errors += 1;
            return error.FormError;
        }
        let resp = http_resp.toDnsResponse(alloc, _.remote_addr)?;
        resp.messageMut().setId(original_id);
        _.stats.responses_received += 1;
        _.stats.bytes_received += http_resp.getBody().len as u64;
        return resp;
    }
}

/// Server-side DNS-over-HTTPS request validator & dispatcher (mirrors `https::HttpsServer`).
pub struct HttpsServer {
    bind_addr: DnsAddr = DnsAddr.unspecifiedV4(DNS_PORT_HTTPS);
    expected_path: [256]u8 = [0; 256];
    expected_path_len: usize = 0;
    stats: HttpsStreamStats = HttpsStreamStats.zero();

    pub static fn init(bind_addr: DnsAddr, path: []const u8): ProtoErr!HttpsServer {
        const p = if (path.len == 0) DEFAULT_DOH_PATH else path;
        if (p.len > 256) {
            return error.BufferTooSmall;
        }
        let srv = HttpsServer {
            bind_addr: bind_addr,
        };
        let i: usize = 0;
        while (i < p.len) {
            srv.expected_path[i] = p[i];
            i += 1;
        }
        srv.expected_path_len = p.len;
        return srv;
    }

    pub fn getBindAddr(): DnsAddr { return _.bind_addr; }
    pub fn getStats(): HttpsStreamStats { return _.stats; }

    /// Validate an incoming `HttpsRequest` and decode its embedded DNS `DnsMessage`.
    pub fn decodeRequest(*_, alloc: std.mem.Allocator, req: *const HttpsRequest): ProtoErr!DnsMessage {
        const v = req.validate();
        if (v.isError()) {
            _.stats.http_errors += 1;
            return error.FormError;
        }
        if (!bytesEq(req.path[0..req.path_len], _.expected_path[0.._.expected_path_len])) {
            _.stats.http_errors += 1;
            return error.FormError;
        }
        const wire = req.extractDnsWire(alloc) catch |e| {
            _.stats.http_errors += 1;
            return e;
        };
        defer { unsafe { alloc.free(wire); } }
        const msg = DnsMessage.fromBytes(alloc, wire) catch |e| {
            _.stats.http_errors += 1;
            return e;
        };
        _.stats.requests_sent += 1;
        _.stats.bytes_received += wire.len as u64;
        return msg;
    }

    /// Encode a DNS response `DnsMessage` into an RFC 8484 `HttpsResponse`.
    pub fn encodeResponse(*_, alloc: std.mem.Allocator, msg: *const DnsMessage): ProtoErr!HttpsResponse {
        const resp = HttpsResponse.fromDnsMessage(alloc, msg)?;
        _.stats.responses_received += 1;
        _.stats.bytes_sent += resp.getBody().len as u64;
        return resp;
    }
}
