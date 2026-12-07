// Structured HTTP header map, subprotocol negotiation, and multi-extension parser.
// Mirrors soketto/src/handshake/http.rs and header utilities in handshake.rs.
const std = @import("std");
import {
    HttpHeader,
    HandshakeError,
    MAX_NUM_HEADERS,
    SEC_WEBSOCKET_EXTENSIONS,
    SEC_WEBSOCKET_PROTOCOL,
    SEC_WEBSOCKET_KEY,
    SEC_WEBSOCKET_ACCEPT,
    SEC_WEBSOCKET_VERSION,
    generateAcceptKey,
    headerValueContainsToken,
    statusReasonPhrase,
} from "./handshake.cp";
import { ParsedExtension, parseExtensionEntry, ExtensionError } from "./extension.cp";

/// Owned/borrowed HTTP header collection supporting multi-valued headers and case-insensitive lookup.
pub struct HeaderMap {
    pub entries: std.ArrayListUnmanaged(HttpHeader),
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): HeaderMap {
        return HeaderMap {
            entries: .empty,
            alloc: alloc,
        };
    }

    pub fn deinit(*_) {
        _.entries.deinit(_.alloc);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn append(*_, name: []const u8, value: []const u8): !void {
        try _.entries.append(_.alloc, HttpHeader { name: name, value: value });
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (i of 0.._.entries.items.len) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[i].name, name)) {
                return _.entries.items[i].value;
            }
        }
        return null;
    }

    pub fn containsToken(name: []const u8, token: []const u8): bool {
        for (i of 0.._.entries.items.len) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[i].name, name)) {
                if (headerValueContainsToken(_.entries.items[i].value, token)) {
                    return true;
                }
            }
        }
        return false;
    }

    pub fn clear(*_) {
        _.entries.clearRetainingCapacity();
    }

    pub fn slice(): []const HttpHeader {
        return _.entries.items;
    }
}

/// Negotiates a WebSocket subprotocol from a client's `Sec-WebSocket-Protocol` header value
/// against the server's ordered list of `supported` subprotocols.
/// Returns the first client-offered subprotocol that is supported by the server.
pub fn negotiateSubprotocol(client_header: []const u8, supported: []const []const u8): ([]const u8)? {
    let it = std.mem.splitScalar(u8, client_header, ',');
    while (part := it.next()) {
        const offered = std.mem.trim(u8, part, " \t");
        if (offered.len == 0) continue;
        for (i of 0..supported.len) {
            if (std.mem.eql(u8, offered, supported[i])) {
                return supported[i];
            }
        }
    }
    return null;
}

/// Result of parsing a comma-separated `Sec-WebSocket-Extensions` header list.
pub struct ExtensionList {
    pub items: [8]ParsedExtension,
    pub count: usize,

    pub fn slice(): []const ParsedExtension {
        return _.items[0.._.count];
    }

    pub fn findByName(name: []const u8): ParsedExtension? {
        for (i of 0.._.count) {
            if (std.ascii.eqlIgnoreCase(_.items[i].name, name)) {
                return _.items[i];
            }
        }
        return null;
    }
}

/// Parses a full comma-separated `Sec-WebSocket-Extensions` header into up to 8 `ParsedExtension`s.
pub fn parseExtensionList(header_value: []const u8): ExtensionError!ExtensionList {
    let list = ExtensionList {
        items: undefined,
        count: 0,
    };
    let it = std.mem.splitScalar(u8, header_value, ',');
    while (entry := it.next()) {
        const trimmed = std.mem.trim(u8, entry, " \t");
        if (trimmed.len == 0) continue;
        if (list.count >= list.items.len) return ExtensionError.TooManyParams;
        list.items[list.count] = try parseExtensionEntry(trimmed);
        list.count += 1;
    }
    return list;
}

/// Structured HTTP WebSocket upgrade request descriptor (mirrors `soketto::handshake::http::Server`).
pub struct HttpUpgradeRequest {
    pub method: []const u8,
    pub uri: []const u8,
    pub headers: *const HeaderMap,

    pub fn isValidUpgrade(): bool {
        if (!std.mem.eql(u8, _.method, "GET")) return false;
        if (!_.headers.containsToken("Upgrade", "websocket")) return false;
        if (!_.headers.containsToken("Connection", "upgrade")) return false;
        const ver = _.headers.get(SEC_WEBSOCKET_VERSION) orelse return false;
        if (!std.mem.eql(u8, ver, "13")) return false;
        const key = _.headers.get(SEC_WEBSOCKET_KEY) orelse return false;
        return key.len == 24;
    }

    pub fn extractKey(): HandshakeError![24]u8 {
        const key_s = _.headers.get(SEC_WEBSOCKET_KEY) orelse return HandshakeError.HeaderNotFound;
        if (key_s.len != 24) return HandshakeError.InvalidWebSocketKey;
        let out: [24]u8 = undefined;
        @memcpy(&out, key_s);
        return out;
    }
}

/// Structured HTTP WebSocket upgrade response builder.
pub struct HttpUpgradeResponse {
    pub status: u16,
    pub accept_key: [28]u8,
    pub has_accept: bool,
    pub protocol: ([]const u8)?,
    pub extensions: ([]const u8)?,

    pub static fn accept(client_key: *const [24]u8): HttpUpgradeResponse {
        return HttpUpgradeResponse {
            status: 101,
            accept_key: generateAcceptKey(client_key),
            has_accept: true,
            protocol: null,
            extensions: null,
        };
    }

    pub static fn reject(status_code: u16): HttpUpgradeResponse {
        return HttpUpgradeResponse {
            status: status_code,
            accept_key: undefined,
            has_accept: false,
            protocol: null,
            extensions: null,
        };
    }

    pub fn withProtocol(*_, proto: []const u8) {
        _.protocol = proto;
    }

    pub fn withExtensions(*_, ext: []const u8) {
        _.extensions = ext;
    }

    /// Writes the HTTP/1.1 response wire bytes into `out`.
    pub fn writeTo(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator): !void {
        let status_buf: [64]u8 = undefined;
        const phrase = statusReasonPhrase(_.status);
        const line = std.fmt.bufPrint(&status_buf, "HTTP/1.1 {d} {s}\r\n", .{ _.status, phrase }) catch unreachable;
        try out.appendSlice(alloc, line);
        if (_.status == 101 && _.has_accept) {
            try out.appendSlice(alloc, "Upgrade: websocket\r\nConnection: upgrade\r\nSec-WebSocket-Accept: ");
            try out.appendSlice(alloc, &_.accept_key);
            try out.appendSlice(alloc, "\r\n");
            if (p := _.protocol) {
                try out.appendSlice(alloc, "Sec-WebSocket-Protocol: ");
                try out.appendSlice(alloc, p);
                try out.appendSlice(alloc, "\r\n");
            }
            if (e := _.extensions) {
                try out.appendSlice(alloc, "Sec-WebSocket-Extensions: ");
                try out.appendSlice(alloc, e);
                try out.appendSlice(alloc, "\r\n");
            }
        }
        try out.appendSlice(alloc, "\r\n");
    }
}

/// High-level `http::Server` handshake processor mirroring `soketto::handshake::http::Server`.
pub struct HttpHandshakeServer {
    pub supported_protocols: []const []const u8,

    pub static fn init(protocols: []const []const u8): HttpHandshakeServer {
        return HttpHandshakeServer { supported_protocols: protocols };
    }

    pub fn receiveRequest(req: HttpUpgradeRequest): HandshakeError!HttpUpgradeResponse {
        if (!std.mem.eql(u8, req.method, "GET")) return HandshakeError.UnsupportedMethod;
        if (!req.headers.containsToken("Upgrade", "websocket")) return HandshakeError.UnexpectedHeaderValue;
        if (!req.headers.containsToken("Connection", "upgrade")) return HandshakeError.UnexpectedHeaderValue;
        const ver = req.headers.get(SEC_WEBSOCKET_VERSION) orelse return HandshakeError.HeaderNotFound;
        if (!std.mem.eql(u8, ver, "13")) return HandshakeError.UnexpectedHeaderValue;
        const key = try req.extractKey();

        let resp = HttpUpgradeResponse.accept(&key);
        if (proto_hdr := req.headers.get(SEC_WEBSOCKET_PROTOCOL)) {
            if (chosen := negotiateSubprotocol(proto_hdr, _.supported_protocols)) {
                resp.withProtocol(chosen);
            }
        }
        return resp;
    }
}
