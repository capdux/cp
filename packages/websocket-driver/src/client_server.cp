const std = @import("std");
import { eqIgnoreCase, trim } from "cap:ascii";
import { Headers } from "./headers.cp";
import { HttpParser, HttpParserMode, headerContainsToken } from "./http_parser.cp";
import { generateAccept, generateKey } from "./frame.cp";
import { DriverState, DriverEvent, DriverEventKind, DriverOptions, HybiDriver } from "./hybi.cp";

pub const WsUrlError = error {
    InvalidScheme,
    MissingHost,
};

pub struct ParsedWsUrl {
    pub is_secure: bool,
    pub host: []const u8,
    pub port: u16,
    pub path: []const u8,
}

pub fn parseWsUrl(url: []const u8): !ParsedWsUrl {
    let is_secure = false;
    let rest: []const u8 = "";
    if (std.mem.startsWith(u8, url, "wss://")) {
        is_secure = true;
        rest = url[6..url.len];
    } else if (std.mem.startsWith(u8, url, "ws://")) {
        is_secure = false;
        rest = url[5..url.len];
    } else {
        return WsUrlError.InvalidScheme;
    }

    const slash = std.mem.indexOfScalar(u8, rest, '/');
    const authority = if (slash != null) rest[0..slash.?] else rest;
    const path = if (slash != null) rest[slash.?..rest.len] else "/";
    if (authority.len == 0) return WsUrlError.MissingHost;

    const default_port: u16 = if (is_secure) 443 else 80;
    const colon = std.mem.lastIndexOfScalar(u8, authority, ':');
    if (colon != null) {
        const host = authority[0..colon.?];
        const port_str = authority[colon.? + 1..authority.len];
        const port = std.fmt.parseInt(u16, port_str, 10) catch default_port;
        return ParsedWsUrl { is_secure: is_secure, host: host, port: port, path: path };
    }
    return ParsedWsUrl { is_secure: is_secure, host: authority, port: default_port, path: path };
}

pub fn isWebSocket(parser: *const HttpParser): bool {
    return parser.isWebSocketUpgrade();
}

pub fn isSecureRequest(headers: *const Headers): bool {
    if (proto := headers.get("x-forwarded-proto")) {
        if (eqIgnoreCase(trim(proto), "https")) return true;
    }
    if (ssl := headers.get("x-forwarded-ssl")) {
        if (eqIgnoreCase(trim(ssl), "on")) return true;
    }
    return false;
}

pub struct ClientDriver {
    pub allocator: std.mem.Allocator,
    pub url: []u8,
    pub host_header: []u8,
    pub path: []u8,
    pub key: []u8,
    pub expected_accept: []u8,
    pub protocols: []const []const u8,
    pub http_parser: HttpParser,
    pub hybi: HybiDriver,
    pub handshake_sent: bool = false,
    pub handshake_done: bool = false,
    pub status_code: u16 = 0,

    pub static fn init(allocator: std.mem.Allocator, url: []const u8, opts: DriverOptions, key_seed: u64): !ClientDriver {
        const parsed = try parseWsUrl(url);
        const url_dup = try unsafe { allocator.dupe(u8, url) };
        errdefer { unsafe { allocator.free(url_dup); } }
        const path_dup = try unsafe { allocator.dupe(u8, parsed.path) };
        errdefer { unsafe { allocator.free(path_dup); } }

        const is_default = (parsed.is_secure && parsed.port == 443) || (!parsed.is_secure && parsed.port == 80);
        const host_hdr = if (is_default)
            try unsafe { allocator.dupe(u8, parsed.host) }
        else
            try std.fmt.allocPrint(allocator, "{s}:{d}", .{ parsed.host, parsed.port });
        errdefer { unsafe { allocator.free(host_hdr); } }

        const key = try generateKey(allocator, key_seed);
        errdefer { unsafe { allocator.free(key); } }
        const accept = try generateAccept(allocator, key);
        errdefer { unsafe { allocator.free(accept); } }

        const hybi_opts = DriverOptions {
            max_length: opts.max_length,
            masking: true,
            require_masking: false,
            protocols: opts.protocols,
        };
        let hybi = HybiDriver.init(allocator, hybi_opts);

        return ClientDriver {
            allocator: allocator,
            url: url_dup,
            host_header: host_hdr,
            path: path_dup,
            key: key,
            expected_accept: accept,
            protocols: opts.protocols,
            http_parser: HttpParser.init(HttpParserMode.response),
            hybi: hybi,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.url); }
        unsafe { _.allocator.free(_.host_header); }
        unsafe { _.allocator.free(_.path); }
        unsafe { _.allocator.free(_.key); }
        unsafe { _.allocator.free(_.expected_accept); }
        _.http_parser.deinit(_.allocator);
        _.hybi.deinit();
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !bool {
        return try _.hybi.setHeader(name, value);
    }

    pub fn start(*_): !bool {
        if (_.handshake_sent) return false;
        _.handshake_sent = true;

        try _.hybi.out_buf.appendSlice(_.allocator, "GET ");
        try _.hybi.out_buf.appendSlice(_.allocator, _.path);
        try _.hybi.out_buf.appendSlice(_.allocator, " HTTP/1.1\r\n");
        try _.hybi.out_buf.appendSlice(_.allocator, "Host: ");
        try _.hybi.out_buf.appendSlice(_.allocator, _.host_header);
        try _.hybi.out_buf.appendSlice(_.allocator, "\r\nUpgrade: websocket\r\n");
        try _.hybi.out_buf.appendSlice(_.allocator, "Connection: Upgrade\r\n");
        try _.hybi.out_buf.appendSlice(_.allocator, "Sec-WebSocket-Key: ");
        try _.hybi.out_buf.appendSlice(_.allocator, _.key);
        try _.hybi.out_buf.appendSlice(_.allocator, "\r\nSec-WebSocket-Version: 13\r\n");
        if (_.protocols.len > 0) {
            try _.hybi.out_buf.appendSlice(_.allocator, "Sec-WebSocket-Protocol: ");
            for (i of 0.._.protocols.len) {
                if (i > 0) try _.hybi.out_buf.appendSlice(_.allocator, ", ");
                try _.hybi.out_buf.appendSlice(_.allocator, _.protocols[i]);
            }
            try _.hybi.out_buf.appendSlice(_.allocator, "\r\n");
        }
        const custom = try _.hybi.headers.toWireString(_.allocator);
        defer { unsafe { _.allocator.free(custom); } }
        if (custom.len > 0) try _.hybi.out_buf.appendSlice(_.allocator, custom);
        try _.hybi.out_buf.appendSlice(_.allocator, "\r\n");
        return true;
    }

    pub fn parse(*_, chunk: []const u8): !void {
        if (!_.handshake_done) {
            try _.http_parser.parse(_.allocator, chunk);
            if (_.http_parser.hasError()) {
                try _.failHandshake("Malformed HTTP response");
                return;
            }
            if (!_.http_parser.isComplete()) return;
            _.status_code = _.http_parser.status_code;
            if (!try _.validateHandshakeResponse()) return;
            _.handshake_done = true;
            try _.hybi.openConnection();
            if (_.http_parser.body.items.len > 0) {
                try _.hybi.parse(_.http_parser.body.items);
            }
            return;
        }
        try _.hybi.parse(chunk);
    }

    fn validateHandshakeResponse(*_): !bool {
        if (_.http_parser.status_code != 101) {
            try _.failHandshake("Unexpected HTTP status code");
            return false;
        }
        const upg = _.http_parser.headers.get("upgrade") orelse {
            try _.failHandshake("Missing Upgrade header");
            return false;
        };
        if (!eqIgnoreCase(upg, "websocket")) {
            try _.failHandshake("Invalid Upgrade header");
            return false;
        }
        const conn = _.http_parser.headers.get("connection") orelse {
            try _.failHandshake("Missing Connection header");
            return false;
        };
        if (!headerContainsToken(conn, "upgrade")) {
            try _.failHandshake("Invalid Connection header");
            return false;
        }
        const accept = _.http_parser.headers.get("sec-websocket-accept") orelse {
            try _.failHandshake("Missing Sec-WebSocket-Accept header");
            return false;
        };
        if (!std.mem.eql(u8, accept, _.expected_accept)) {
            try _.failHandshake("Sec-WebSocket-Accept mismatch");
            return false;
        }
        if (proto := _.http_parser.headers.get("sec-websocket-protocol")) {
            if (_.hybi.protocol != null) unsafe { _.allocator.free(_.hybi.protocol.?); }
            _.hybi.protocol = try unsafe { _.allocator.dupe(u8, trim(proto)) };
        }
        return true;
    }

    fn failHandshake(*_, reason: []const u8): !void {
        _.hybi.state = DriverState.closed;
        const r1 = try unsafe { _.allocator.dupe(u8, reason) };
        try _.hybi.events.append(_.allocator, DriverEvent { kind: DriverEventKind.protocol_err, code: 1002, reason: r1 });
        const r2 = try unsafe { _.allocator.dupe(u8, reason) };
        try _.hybi.events.append(_.allocator, DriverEvent { kind: DriverEventKind.close, code: 1002, reason: r2 });
    }

    pub fn text(*_, msg: []const u8): !bool { return try _.hybi.text(msg); }
    pub fn binary(*_, msg: []const u8): !bool { return try _.hybi.binary(msg); }
    pub fn ping(*_, msg: []const u8): !bool { return try _.hybi.ping(msg); }
    pub fn pong(*_, msg: []const u8): !bool { return try _.hybi.pong(msg); }
    pub fn close(*_, reason: []const u8, code: u16): !bool { return try _.hybi.close(reason, code); }
    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 { return try _.hybi.takeOutput(alloc); }
}

pub struct ServerDriver {
    pub allocator: std.mem.Allocator,
    pub opts: DriverOptions,
    pub http_parser: HttpParser,
    pub hybi: HybiDriver,
    pub handshake_ready: bool = false,
    pub started: bool = false,

    pub static fn init(allocator: std.mem.Allocator, opts: DriverOptions): ServerDriver {
        const h_opts = DriverOptions {
            max_length: opts.max_length,
            masking: false,
            require_masking: true,
            protocols: opts.protocols,
        };
        return ServerDriver {
            allocator: allocator,
            opts: opts,
            http_parser: HttpParser.init(HttpParserMode.request),
            hybi: HybiDriver.init(allocator, h_opts),
        };
    }

    pub fn deinit(*_) {
        _.http_parser.deinit(_.allocator);
        _.hybi.deinit();
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !bool {
        return try _.hybi.setHeader(name, value);
    }

    pub fn parse(*_, chunk: []const u8): !void {
        if (!_.handshake_ready) {
            try _.http_parser.parse(_.allocator, chunk);
            if (_.http_parser.hasError()) {
                _.hybi.state = DriverState.closed;
                return;
            }
            if (!_.http_parser.isComplete()) return;
            if (!_.http_parser.isWebSocketUpgrade()) {
                _.hybi.state = DriverState.closed;
                return;
            }
            const key = _.http_parser.headers.get("sec-websocket-key") orelse {
                _.hybi.state = DriverState.closed;
                return;
            };
            try _.hybi.setRequestKey(key);
            try _.hybi.selectProtocol(_.http_parser.headers.get("sec-websocket-protocol"), _.opts.protocols);
            _.handshake_ready = true;
            if (_.started) {
                * = try _.hybi.start();
                if (_.http_parser.body.items.len > 0) {
                    try _.hybi.parse(_.http_parser.body.items);
                }
            }
            return;
        }
        try _.hybi.parse(chunk);
    }

    pub fn start(*_): !bool {
        if (_.started) return false;
        _.started = true;
        if (_.handshake_ready) {
            const ok = try _.hybi.start();
            if (_.http_parser.body.items.len > 0) {
                try _.hybi.parse(_.http_parser.body.items);
            }
            return ok;
        }
        return true;
    }

    pub fn text(*_, msg: []const u8): !bool { return try _.hybi.text(msg); }
    pub fn binary(*_, msg: []const u8): !bool { return try _.hybi.binary(msg); }
    pub fn ping(*_, msg: []const u8): !bool { return try _.hybi.ping(msg); }
    pub fn pong(*_, msg: []const u8): !bool { return try _.hybi.pong(msg); }
    pub fn close(*_, reason: []const u8, code: u16): !bool { return try _.hybi.close(reason, code); }
    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 { return try _.hybi.takeOutput(alloc); }
}

pub struct ProxyDriver {
    pub allocator: std.mem.Allocator,
    pub target_host: []u8,
    pub target_port: u16,
    pub headers: Headers = .{},
    pub http_parser: HttpParser,
    pub out_buf: std.ArrayListUnmanaged(u8) = .empty,
    pub connected: bool = false,
    pub failed: bool = false,
    pub status_code: u16 = 0,

    pub static fn init(allocator: std.mem.Allocator, target_url: []const u8): !ProxyDriver {
        const parsed = try parseWsUrl(target_url);
        return ProxyDriver {
            allocator: allocator,
            target_host: try unsafe { allocator.dupe(u8, parsed.host) },
            target_port: parsed.port,
            http_parser: HttpParser.init(HttpParserMode.response),
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.target_host); }
        _.headers.deinit(_.allocator);
        _.http_parser.deinit(_.allocator);
        _.out_buf.deinit(_.allocator);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        try _.headers.set(_.allocator, name, value);
    }

    pub fn start(*_): !void {
        const line = try std.fmt.allocPrint(_.allocator, "CONNECT {s}:{d} HTTP/1.1\r\nHost: {s}:{d}\r\n", .{ _.target_host, _.target_port, _.target_host, _.target_port });
        defer { unsafe { _.allocator.free(line); } }
        try _.out_buf.appendSlice(_.allocator, line);
        const custom = try _.headers.toWireString(_.allocator);
        defer { unsafe { _.allocator.free(custom); } }
        if (custom.len > 0) try _.out_buf.appendSlice(_.allocator, custom);
        try _.out_buf.appendSlice(_.allocator, "\r\n");
    }

    pub fn parse(*_, chunk: []const u8): !void {
        if (_.connected || _.failed) return;
        try _.http_parser.parse(_.allocator, chunk);
        if (_.http_parser.hasError()) {
            _.failed = true;
            return;
        }
        if (!_.http_parser.isComplete()) return;
        _.status_code = _.http_parser.status_code;
        if (_.status_code == 200) {
            _.connected = true;
        } else {
            _.failed = true;
        }
    }

    pub fn takeOutput(*_, alloc: std.mem.Allocator): ![]u8 {
        const out = try unsafe { alloc.dupe(u8, _.out_buf.items) };
        _.out_buf.clearRetainingCapacity();
        return out;
    }
}
