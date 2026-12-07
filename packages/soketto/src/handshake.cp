// RFC 6455 WebSocket HTTP Upgrade Handshake (Client & Server).
// Mirrors soketto/src/handshake.rs, handshake/client.rs, handshake/server.rs, handshake/http.rs.
// Reuses CP standard library `cap:crypto` (sha1Raw) and `cap:base64` (encodeToSlice).
const std = @import("std");
import { sha1Raw } from "cap:crypto";
import { encodeToSlice, Base64Variant } from "cap:base64";
import { Deflate, parseExtensionEntry } from "./extension.cp";

pub const WEBSOCKET_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";
pub const MAX_NUM_HEADERS: usize = 32;
pub const MAX_HEADERS_SIZE: usize = 8 * 1024;
pub const SEC_WEBSOCKET_EXTENSIONS: []const u8 = "Sec-WebSocket-Extensions";
pub const SEC_WEBSOCKET_PROTOCOL: []const u8 = "Sec-WebSocket-Protocol";
pub const SEC_WEBSOCKET_KEY: []const u8 = "Sec-WebSocket-Key";
pub const SEC_WEBSOCKET_ACCEPT: []const u8 = "Sec-WebSocket-Accept";
pub const SEC_WEBSOCKET_VERSION: []const u8 = "Sec-WebSocket-Version";

pub error HandshakeError {
    IncompleteHttp,
    InvalidHttpRequest,
    InvalidHttpResponse,
    HeadersTooLarge,
    TooManyHeaders,
    UnsupportedMethod,
    UnsupportedHttpVersion,
    HeaderNotFound,
    UnexpectedHeaderValue,
    InvalidWebSocketKey,
    InvalidAcceptKey,
    InvalidStatusCode,
    ExtensionNegotiationFailed,
    ProtocolNotAccepted,
}

/// An HTTP header key/value pair borrowed from a request or response buffer.
pub struct HttpHeader {
    pub name: []const u8,
    pub value: []const u8,
}

/// Computes the 28-byte Base64 `Sec-WebSocket-Accept` header value from a 24-byte `Sec-WebSocket-Key`
/// per RFC 6455 Section 1.3 using `cap:crypto` SHA-1 and `cap:base64`.
pub fn generateAcceptKey(key_base64: *const [24]u8): [28]u8 {
    let combined: [60]u8 = undefined;
    @memcpy(combined[0..24], key_base64);
    @memcpy(combined[24..60], WEBSOCKET_GUID);

    let digest: [20]u8 = undefined;
    sha1Raw(&digest, &combined);

    let accept: [28]u8 = undefined;
    * = encodeToSlice(&accept, &digest, Base64Variant.Standard) catch unreachable;
    return accept;
}

/// Encodes 16 random seed bytes into a 24-byte Base64 `Sec-WebSocket-Key` using `cap:base64`.
pub fn generateClientKey(nonce16: [16]u8): [24]u8 {
    let key: [24]u8 = undefined;
    * = encodeToSlice(&key, &nonce16, Base64Variant.Standard) catch unreachable;
    return key;
}

/// Returns true if a comma-separated HTTP header value contains `token` (ASCII case-insensitive).
pub fn headerValueContainsToken(value: []const u8, token: []const u8): bool {
    let it = std.mem.splitScalar(u8, value, ',');
    while (part := it.next()) {
        const trimmed = std.mem.trim(u8, part, " \t");
        if (std.ascii.eqlIgnoreCase(trimmed, token)) {
            return true;
        }
    }
    return false;
}

/// Finds the first header matching `name` (ASCII case-insensitive).
pub fn findHeader(headers: []const HttpHeader, name: []const u8): ([]const u8)? {
    for (i of 0..headers.len) {
        if (std.ascii.eqlIgnoreCase(headers[i].name, name)) {
            return headers[i].value;
        }
    }
    return null;
}

/// Checks that at least one header with `name` contains `expected_token` (ASCII case-insensitive).
pub fn expectHeaderToken(headers: []const HttpHeader, name: []const u8, expected_token: []const u8): HandshakeError!void {
    let found_any = false;
    for (i of 0..headers.len) {
        if (std.ascii.eqlIgnoreCase(headers[i].name, name)) {
            found_any = true;
            if (headerValueContainsToken(headers[i].value, expected_token)) {
                return;
            }
        }
    }
    if (!found_any) return HandshakeError.HeaderNotFound;
    return HandshakeError.UnexpectedHeaderValue;
}

/// Parsed HTTP/1.1 request head.
pub struct ParsedHttpRequest {
    pub method: []const u8,
    pub path: []const u8,
    pub version: []const u8,
    pub headers: [MAX_NUM_HEADERS]HttpHeader,
    pub header_count: usize,
    pub bytes_consumed: usize,

    pub fn headerSlice(): []const HttpHeader {
        return _.headers[0.._.header_count];
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        return findHeader(_.headerSlice(), name);
    }
}

/// Parsed HTTP/1.1 response head.
pub struct ParsedHttpResponse {
    pub version: []const u8,
    pub status: u16,
    pub reason: []const u8,
    pub headers: [MAX_NUM_HEADERS]HttpHeader,
    pub header_count: usize,
    pub bytes_consumed: usize,

    pub fn headerSlice(): []const HttpHeader {
        return _.headers[0.._.header_count];
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        return findHeader(_.headerSlice(), name);
    }
}

/// Parses raw HTTP/1.1 request headers terminated by `\r\n\r\n`.
pub fn parseHttpRequest(buf: []const u8): HandshakeError!ParsedHttpRequest {
    if (buf.len > MAX_HEADERS_SIZE) return HandshakeError.HeadersTooLarge;
    const end_idx = std.mem.indexOf(u8, buf, "\r\n\r\n") orelse return HandshakeError.IncompleteHttp;
    const head = buf[0..end_idx];

    let lines = std.mem.splitSequence(u8, head, "\r\n");
    const req_line = lines.next() orelse return HandshakeError.InvalidHttpRequest;

    let parts = std.mem.splitScalar(u8, req_line, ' ');
    const method = parts.next() orelse return HandshakeError.InvalidHttpRequest;
    const path = parts.next() orelse return HandshakeError.InvalidHttpRequest;
    const version = parts.next() orelse return HandshakeError.InvalidHttpRequest;
    if (parts.next() != null) return HandshakeError.InvalidHttpRequest;

    let res = ParsedHttpRequest {
        method: method,
        path: path,
        version: version,
        headers: undefined,
        header_count: 0,
        bytes_consumed: end_idx + 4,
    };

    while (line := lines.next()) {
        if (line.len == 0) continue;
        if (res.header_count >= MAX_NUM_HEADERS) return HandshakeError.TooManyHeaders;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse return HandshakeError.InvalidHttpRequest;
        const hname = std.mem.trim(u8, line[0..colon], " \t");
        const hval = std.mem.trim(u8, line[colon + 1 ..], " \t");
        res.headers[res.header_count] = HttpHeader { name: hname, value: hval };
        res.header_count += 1;
    }
    return res;
}

/// Parses raw HTTP/1.1 response headers terminated by `\r\n\r\n`.
pub fn parseHttpResponse(buf: []const u8): HandshakeError!ParsedHttpResponse {
    if (buf.len > MAX_HEADERS_SIZE) return HandshakeError.HeadersTooLarge;
    const end_idx = std.mem.indexOf(u8, buf, "\r\n\r\n") orelse return HandshakeError.IncompleteHttp;
    const head = buf[0..end_idx];

    let lines = std.mem.splitSequence(u8, head, "\r\n");
    const status_line = lines.next() orelse return HandshakeError.InvalidHttpResponse;

    const sp1 = std.mem.indexOfScalar(u8, status_line, ' ') orelse return HandshakeError.InvalidHttpResponse;
    const version = status_line[0..sp1];
    const rest = status_line[sp1 + 1 ..];
    const sp2 = std.mem.indexOfScalar(u8, rest, ' ') orelse rest.len;
    const code_str = rest[0..sp2];
    const reason = if (sp2 < rest.len) rest[sp2 + 1 ..] else "";
    const status = std.fmt.parseInt(u16, code_str, 10) catch return HandshakeError.InvalidStatusCode;

    let res = ParsedHttpResponse {
        version: version,
        status: status,
        reason: reason,
        headers: undefined,
        header_count: 0,
        bytes_consumed: end_idx + 4,
    };

    while (line := lines.next()) {
        if (line.len == 0) continue;
        if (res.header_count >= MAX_NUM_HEADERS) return HandshakeError.TooManyHeaders;
        const colon = std.mem.indexOfScalar(u8, line, ':') orelse return HandshakeError.InvalidHttpResponse;
        const hname = std.mem.trim(u8, line[0..colon], " \t");
        const hval = std.mem.trim(u8, line[colon + 1 ..], " \t");
        res.headers[res.header_count] = HttpHeader { name: hname, value: hval };
        res.header_count += 1;
    }
    return res;
}

/// Returns standard HTTP reason phrase for common WebSocket handshake status codes.
pub fn statusReasonPhrase(code: u16): []const u8 {
    return switch (code) {
        101 => "Switching Protocols",
        200 => "OK",
        301 => "Moved Permanently",
        302 => "Found",
        303 => "See Other",
        307 => "Temporary Redirect",
        308 => "Permanent Redirect",
        400 => "Bad Request",
        401 => "Unauthorized",
        403 => "Forbidden",
        404 => "Not Found",
        405 => "Method Not Allowed",
        426 => "Upgrade Required",
        500 => "Internal Server Error",
        502 => "Bad Gateway",
        503 => "Service Unavailable",
        else => "Unknown",
    };
}

/// Result of validating a server's WebSocket handshake HTTP response.
pub enum ServerResponseKind {
    Accepted,
    Redirect,
    Rejected,
}

pub struct ServerResponse {
    pub kind: ServerResponseKind,
    pub status_code: u16,
    pub protocol: ([]const u8)?,
    pub location: ([]const u8)?,
    pub bytes_consumed: usize,

    pub fn isAccepted(): bool { return _.kind == .Accepted; }
    pub fn isRedirect(): bool { return _.kind == .Redirect; }
    pub fn isRejected(): bool { return _.kind == .Rejected; }
}

/// WebSocket Client handshake builder & response validator.
pub struct ClientHandshake {
    pub host: []const u8,
    pub resource: []const u8,
    pub origin: ([]const u8)?,
    pub key: [24]u8,
    pub protocols: []const []const u8,
    pub deflate: Deflate?,

    pub static fn init(host: []const u8, resource: []const u8, nonce16: [16]u8): ClientHandshake {
        return ClientHandshake {
            host: host,
            resource: resource,
            origin: null,
            key: generateClientKey(nonce16),
            protocols: &.{},
            deflate: null,
        };
    }

    pub static fn withKey(host: []const u8, resource: []const u8, key: [24]u8): ClientHandshake {
        return ClientHandshake {
            host: host,
            resource: resource,
            origin: null,
            key: key,
            protocols: &.{},
            deflate: null,
        };
    }

    pub fn setOrigin(*_, origin: []const u8) {
        _.origin = origin;
    }

    pub fn setProtocols(*_, protos: []const []const u8) {
        _.protocols = protos;
    }

    pub fn enableDeflate(*_, cfg: Deflate) {
        _.deflate = cfg;
    }

    /// Serializes the HTTP/1.1 WebSocket Upgrade request into `out`.
    pub fn buildRequest(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        try out.appendSlice(alloc, "GET ");
        try out.appendSlice(alloc, _.resource);
        try out.appendSlice(alloc, " HTTP/1.1\r\nHost: ");
        try out.appendSlice(alloc, _.host);
        try out.appendSlice(alloc, "\r\nUpgrade: websocket\r\nConnection: upgrade\r\nSec-WebSocket-Key: ");
        try out.appendSlice(alloc, &_.key);
        try out.appendSlice(alloc, "\r\nSec-WebSocket-Version: 13\r\n");

        if (orig := _.origin) {
            try out.appendSlice(alloc, "Origin: ");
            try out.appendSlice(alloc, orig);
            try out.appendSlice(alloc, "\r\n");
        }
        if (_.protocols.len > 0) {
            try out.appendSlice(alloc, "Sec-WebSocket-Protocol: ");
            for (i of 0.._.protocols.len) {
                if (i > 0) try out.appendSlice(alloc, ", ");
                try out.appendSlice(alloc, _.protocols[i]);
            }
            try out.appendSlice(alloc, "\r\n");
        }
        if (d := _.deflate) {
            try out.appendSlice(alloc, "Sec-WebSocket-Extensions: ");
            try d.formatHeader(out, alloc);
            try out.appendSlice(alloc, "\r\n");
        }
        try out.appendSlice(alloc, "\r\n");
    }

    /// Validates an HTTP/1.1 response from the server against RFC 6455 Section 4.1.
    pub fn validateResponse(*_, buf: []const u8): HandshakeError!ServerResponse {
        const resp = try parseHttpResponse(buf);
        const hdrs = resp.headerSlice();

        if (resp.status == 101) {
            try expectHeaderToken(hdrs, "Upgrade", "websocket");
            try expectHeaderToken(hdrs, "Connection", "upgrade");
            const accept_hdr = findHeader(hdrs, SEC_WEBSOCKET_ACCEPT) orelse return HandshakeError.HeaderNotFound;
            const expected = generateAcceptKey(&_.key);
            if (!std.mem.eql(u8, accept_hdr, &expected)) {
                return HandshakeError.InvalidAcceptKey;
            }

            let chosen_proto: ([]const u8)? = null;
            if (p := findHeader(hdrs, SEC_WEBSOCKET_PROTOCOL)) {
                let matched = false;
                for (i of 0.._.protocols.len) {
                    if (std.mem.eql(u8, _.protocols[i], p)) {
                        matched = true;
                        break;
                    }
                }
                if (!matched) return HandshakeError.ProtocolNotAccepted;
                chosen_proto = p;
            }

            if (ext_hdr := findHeader(hdrs, SEC_WEBSOCKET_EXTENSIONS)) {
                if (_.deflate != null) {
                    const parsed = parseExtensionEntry(ext_hdr) catch return HandshakeError.ExtensionNegotiationFailed;
                    if (std.ascii.eqlIgnoreCase(parsed.name, "permessage-deflate")) {
                        _.deflate.?.configure(parsed.paramSlice()) catch return HandshakeError.ExtensionNegotiationFailed;
                    }
                }
            }

            return ServerResponse {
                kind: .Accepted,
                status_code: 101,
                protocol: chosen_proto,
                location: null,
                bytes_consumed: resp.bytes_consumed,
            };
        }

        if (resp.status == 301 || resp.status == 302 || resp.status == 303 || resp.status == 307 || resp.status == 308) {
            return ServerResponse {
                kind: .Redirect,
                status_code: resp.status,
                protocol: null,
                location: findHeader(hdrs, "Location"),
                bytes_consumed: resp.bytes_consumed,
            };
        }

        return ServerResponse {
            kind: .Rejected,
            status_code: resp.status,
            protocol: null,
            location: null,
            bytes_consumed: resp.bytes_consumed,
        };
    }
}

/// Validated WebSocket client upgrade request parsed by `ServerHandshake`.
pub struct ClientRequest {
    pub path: []const u8,
    pub key: [24]u8,
    pub origin: ([]const u8)?,
    pub host: ([]const u8)?,
    pub protocols_header: ([]const u8)?,
    pub extensions_header: ([]const u8)?,
    pub bytes_consumed: usize,

    pub fn acceptKey(): [28]u8 {
        const k = _.key;
        return generateAcceptKey(&k);
    }
}

/// Returns true if a parsed HTTP request has valid RFC 6455 WebSocket upgrade headers.
pub fn isUpgradeRequest(req: *const ParsedHttpRequest): bool {
    if (!std.mem.eql(u8, req.method, "GET")) return false;
    const hdrs = req.headerSlice();
    expectHeaderToken(hdrs, "Upgrade", "websocket") catch return false;
    expectHeaderToken(hdrs, "Connection", "upgrade") catch return false;
    const ver = findHeader(hdrs, SEC_WEBSOCKET_VERSION) orelse return false;
    if (!std.mem.eql(u8, ver, "13")) return false;
    const key = findHeader(hdrs, SEC_WEBSOCKET_KEY) orelse return false;
    return key.len == 24;
}

/// WebSocket Server handshake parser & response generator.
pub struct ServerHandshake {
    pub deflate: Deflate?,

    pub static fn init(): ServerHandshake {
        return ServerHandshake { deflate: null };
    }

    pub fn enableDeflate(*_, cfg: Deflate) {
        _.deflate = cfg;
    }

    /// Parses and validates an incoming HTTP/1.1 WebSocket upgrade request.
    pub fn parseClientRequest(*_, buf: []const u8): HandshakeError!ClientRequest {
        const req = try parseHttpRequest(buf);
        if (!std.mem.eql(u8, req.method, "GET")) return HandshakeError.UnsupportedMethod;
        if (!std.mem.eql(u8, req.version, "HTTP/1.1")) return HandshakeError.UnsupportedHttpVersion;

        const hdrs = req.headerSlice();
        try expectHeaderToken(hdrs, "Upgrade", "websocket");
        try expectHeaderToken(hdrs, "Connection", "upgrade");
        const ver = findHeader(hdrs, SEC_WEBSOCKET_VERSION) orelse return HandshakeError.HeaderNotFound;
        if (!std.mem.eql(u8, ver, "13")) return HandshakeError.UnexpectedHeaderValue;

        const key_slice = findHeader(hdrs, SEC_WEBSOCKET_KEY) orelse return HandshakeError.HeaderNotFound;
        if (key_slice.len != 24) return HandshakeError.InvalidWebSocketKey;
        let key_arr: [24]u8 = undefined;
        @memcpy(&key_arr, key_slice);

        const ext_hdr = findHeader(hdrs, SEC_WEBSOCKET_EXTENSIONS);
        if (eh := ext_hdr) {
            if (_.deflate != null) {
                const parsed = parseExtensionEntry(eh) catch return HandshakeError.ExtensionNegotiationFailed;
                if (std.ascii.eqlIgnoreCase(parsed.name, "permessage-deflate")) {
                    _.deflate.?.configure(parsed.paramSlice()) catch return HandshakeError.ExtensionNegotiationFailed;
                }
            }
        }

        return ClientRequest {
            path: req.path,
            key: key_arr,
            origin: findHeader(hdrs, "Origin"),
            host: findHeader(hdrs, "Host"),
            protocols_header: findHeader(hdrs, SEC_WEBSOCKET_PROTOCOL),
            extensions_header: ext_hdr,
            bytes_consumed: req.bytes_consumed,
        };
    }

    /// Builds an HTTP/1.1 `101 Switching Protocols` acceptance response into `out`.
    pub fn buildAcceptResponse(
        req: *const ClientRequest,
        protocol: ([]const u8)?,
        out: *std.ArrayListUnmanaged(u8),
        alloc: std.mem.Allocator,
    ): !void {
        const accept = req.acceptKey();
        try out.appendSlice(alloc, "HTTP/1.1 101 Switching Protocols\r\nUpgrade: websocket\r\nConnection: upgrade\r\nSec-WebSocket-Accept: ");
        try out.appendSlice(alloc, &accept);
        try out.appendSlice(alloc, "\r\n");
        if (p := protocol) {
            try out.appendSlice(alloc, "Sec-WebSocket-Protocol: ");
            try out.appendSlice(alloc, p);
            try out.appendSlice(alloc, "\r\n");
        }
        if (d := _.deflate) {
            if (d.isEnabled()) {
                try out.appendSlice(alloc, "Sec-WebSocket-Extensions: ");
                try d.formatHeader(out, alloc);
                try out.appendSlice(alloc, "\r\n");
            }
        }
        try out.appendSlice(alloc, "\r\n");
    }

    /// Builds an HTTP/1.1 rejection response with `status_code` into `out`.
    pub static fn buildRejectResponse(
        status_code: u16,
        out: *std.ArrayListUnmanaged(u8),
        alloc: std.mem.Allocator,
    ): !void {
        let line_buf: [64]u8 = undefined;
        const phrase = statusReasonPhrase(status_code);
        const line = std.fmt.bufPrint(&line_buf, "HTTP/1.1 {d} {s}\r\n\r\n", .{ status_code, phrase }) catch unreachable;
        try out.appendSlice(alloc, line);
    }
}
