// packages/engine.io/src/middleware.cp
// Engine.IO HTTP middleware pipeline, WebSocket RFC 6455 handshake response
// builder, Accept-Encoding negotiation, allowRequest policy, and diagnostics.

import { Base64 } from "cap:encoding";
import { trim } from "cap:ascii";
import { ServerRequest, ServerResponse, ServerErrorCode } from "./contrib.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const WS_GUID: []const u8 = "258EAFA5-E914-47DA-95CA-C5AB0DC85B11";

pub const CompressionEncoding = enum(u8) {
    identity = 0,
    gzip = 1,
    deflate = 2,
    br = 3,

    pub fn headerValue(): []const u8 {
        return switch (_) {
            .identity => "identity",
            .gzip => "gzip",
            .deflate => "deflate",
            .br => "br",
        };
    }
};

pub const HttpCompressionConfig = struct {
    enabled: bool = true,
    threshold: usize = 1024,
    prefer_gzip: bool = true,
};

pub fn negotiateEncoding(accept_encoding: ([]const u8)?, cfg: HttpCompressionConfig, payload_len: usize): CompressionEncoding {
    if (!cfg.enabled or payload_len <= cfg.threshold) return .identity;
    const ae = accept_encoding orelse return .identity;
    if (ae.len == 0) return .identity;

    let has_gzip = false;
    let has_deflate = false;
    let has_br = false;

    let it = std.mem.splitScalar(u8, ae, ',');
    while (part := it.next()) {
        let token = trim(part);
        if (semi := std.mem.indexOfScalar(u8, token, ';')) {
            // Check q=0 rejection
            const qpart = trim(token[semi + 1 ..]);
            if (std.mem.eql(u8, qpart, "q=0") or std.mem.eql(u8, qpart, "q=0.0")) {
                continue;
            }
            token = trim(token[0..semi]);
        }
        if (std.ascii.eqlIgnoreCase(token, "gzip")) {
            has_gzip = true;
        } else if (std.ascii.eqlIgnoreCase(token, "deflate")) {
            has_deflate = true;
        } else if (std.ascii.eqlIgnoreCase(token, "br")) {
            has_br = true;
        }
    }

    if (cfg.prefer_gzip and has_gzip) return .gzip;
    if (has_br) return .br;
    if (has_gzip) return .gzip;
    if (has_deflate) return .deflate;
    return .identity;
}

/// Compute RFC 6455 Sec-WebSocket-Accept from Sec-WebSocket-Key using SHA-1 + Base64.
pub fn computeWebSocketAccept(alloc: std.mem.Allocator, sec_key: []const u8): ![]u8 {
    let hasher = std.crypto.hash.Sha1.init(.{});
    hasher.update(sec_key);
    hasher.update(WS_GUID);
    let digest: [20]u8 = undefined;
    hasher.final(&digest);

    let out = try unsafe { alloc.alloc(u8, 28) };
    errdefer { unsafe { alloc.free(out); } }
    const enc_len = Base64.encode(out, digest[0..]);
    if (enc_len == 28) return out;
    const exact = try unsafe { alloc.dupe(u8, out[0..enc_len]) };
    unsafe { alloc.free(out); }
    return exact;
}

pub struct WebSocketResponse {
    alloc: std.mem.Allocator,
    statusCode: u16 = 101,
    statusMessage: []const u8 = "Switching Protocols",
    headers: std.ArrayList(HeaderEntry),
    aborted: bool = false,
    finished: bool = false,

    pub const HeaderEntry = struct {
        name: []u8,
        value: []u8,

        pub fn deinit(*_, alloc: std.mem.Allocator) {
            unsafe { alloc.free(_.name); }
            unsafe { alloc.free(_.value); }
        }
    };

    pub static fn init(alloc: std.mem.Allocator): WebSocketResponse {
        return .{
            alloc: alloc,
            statusCode: 101,
            statusMessage: "Switching Protocols",
            headers: .empty,
            aborted: false,
            finished: false,
        };
    }

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
        for (*h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) {
                unsafe { _.alloc.free(h.value); }
                h.value = try unsafe { _.alloc.dupe(u8, value) };
                return;
            }
        }
        const k = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(k); } }
        const v = try unsafe { _.alloc.dupe(u8, value) };
        try _.headers.append(_.alloc, .{ name: k, value: v });
    }

    pub fn getHeader(name: []const u8): ([]const u8)? {
        for (h of _.headers.items) {
            if (std.ascii.eqlIgnoreCase(h.name, name)) return h.value;
        }
        return null;
    }

    pub fn writeUpgradeHandshake(*_, sec_ws_key: []const u8, protocol: ([]const u8)?): ![]u8 {
        const accept = try computeWebSocketAccept(_.alloc, sec_ws_key);
        defer { unsafe { _.alloc.free(accept); } }

        try _.setHeader("Upgrade", "websocket");
        try _.setHeader("Connection", "Upgrade");
        try _.setHeader("Sec-WebSocket-Accept", accept);
        if (proto := protocol) {
            try _.setHeader("Sec-WebSocket-Protocol", proto);
        }

        let out = OwnedBytes.init(_.alloc);
        try out.appendSlice("HTTP/1.1 101 Switching Protocols\r\n");
        for (h of _.headers.items) {
            try out.appendSlice(h.name);
            try out.appendSlice(": ");
            try out.appendSlice(h.value);
            try out.appendSlice("\r\n");
        }
        try out.appendSlice("\r\n");
        _.finished = true;
        return try out.toOwnedSlice();
    }

    pub fn writeError(*_, status: u16, msg: []const u8): ![]u8 {
        _.statusCode = status;
        _.aborted = true;
        let out = OwnedBytes.init(_.alloc);
        let head_buf: [64]u8 = undefined;
        const head = std.fmt.bufPrint(&head_buf, "HTTP/1.1 {d} Error\r\nContent-Length: {d}\r\n\r\n", .{ status, msg.len }) catch "HTTP/1.1 400 Error\r\n\r\n";
        try out.appendSlice(head);
        try out.appendSlice(msg);
        return try out.toOwnedSlice();
    }
}

pub const MiddlewareVerdict = enum(u8) {
    allow = 0,
    reject_forbidden = 1,
    reject_bad_request = 2,
    handled = 3,
};

pub const MiddlewareRule = struct {
    name: []u8,
    require_header: ([]u8)? = null,
    expected_prefix: ([]u8)? = null,
    inject_header_name: ([]u8)? = null,
    inject_header_value: ([]u8)? = null,
    block_origin: ([]u8)? = null,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        if (v := _.require_header) unsafe { alloc.free(v); }
        if (v := _.expected_prefix) unsafe { alloc.free(v); }
        if (v := _.inject_header_name) unsafe { alloc.free(v); }
        if (v := _.inject_header_value) unsafe { alloc.free(v); }
        if (v := _.block_origin) unsafe { alloc.free(v); }
    }
};

pub struct MiddlewareChain {
    alloc: std.mem.Allocator,
    rules: std.ArrayList(MiddlewareRule),
    invocations: u64 = 0,
    rejections: u64 = 0,

    pub static fn init(alloc: std.mem.Allocator): MiddlewareChain {
        return .{
            alloc: alloc,
            rules: .empty,
            invocations: 0,
            rejections: 0,
        };
    }

    pub fn deinit(*_) {
        for (*r of _.rules.items) r.deinit(_.alloc);
        _.rules.deinit(_.alloc);
    }

    pub fn addRequireHeader(*_, name: []const u8, header_name: []const u8, prefix: ([]const u8)?): !void {
        const dup_name = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(dup_name); } }
        const dup_hdr = try unsafe { _.alloc.dupe(u8, header_name) };
        errdefer { unsafe { _.alloc.free(dup_hdr); } }
        const dup_pfx: ([]u8)? = if (p := prefix) try unsafe { _.alloc.dupe(u8, p) } else null;
        try _.rules.append(_.alloc, .{
            name: dup_name,
            require_header: dup_hdr,
            expected_prefix: dup_pfx,
        });
    }

    pub fn addResponseHeader(*_, name: []const u8, header_name: []const u8, header_value: []const u8): !void {
        const dup_name = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(dup_name); } }
        const dup_k = try unsafe { _.alloc.dupe(u8, header_name) };
        errdefer { unsafe { _.alloc.free(dup_k); } }
        const dup_v = try unsafe { _.alloc.dupe(u8, header_value) };
        try _.rules.append(_.alloc, .{
            name: dup_name,
            inject_header_name: dup_k,
            inject_header_value: dup_v,
        });
    }

    pub fn addBlockOrigin(*_, name: []const u8, origin: []const u8): !void {
        const dup_name = try unsafe { _.alloc.dupe(u8, name) };
        errdefer { unsafe { _.alloc.free(dup_name); } }
        const dup_o = try unsafe { _.alloc.dupe(u8, origin) };
        try _.rules.append(_.alloc, .{
            name: dup_name,
            block_origin: dup_o,
        });
    }

    pub fn run(*_, req: *const ServerRequest, res: *ServerResponse): !MiddlewareVerdict {
        _.invocations += 1;
        for (rule of _.rules.items) {
            if (bo := rule.block_origin) {
                if (orig := req.getHeader("origin")) {
                    if (std.mem.eql(u8, orig, bo)) {
                        _.rejections += 1;
                        return .reject_forbidden;
                    }
                }
            }
            if (rh := rule.require_header) {
                const val = req.getHeader(rh) orelse {
                    _.rejections += 1;
                    return .reject_forbidden;
                };
                if (pfx := rule.expected_prefix) {
                    if (!std.mem.startsWith(u8, val, pfx)) {
                        _.rejections += 1;
                        return .reject_forbidden;
                    }
                }
            }
            if (ik := rule.inject_header_name) {
                if (iv := rule.inject_header_value) {
                    try res.setHeader(ik, iv);
                }
            }
        }
        return .allow;
    }

    pub fn count(): usize {
        return _.rules.items.len;
    }
}

pub fn parseSessionId(payload: []const u8): ([]const u8)? {
    // Extract "sid":"<id>" from Engine.IO open/connect payload
    const key = "\"sid\":\"";
    const start = std.mem.indexOf(u8, payload, key) orelse return null;
    const id_start = start + key.len;
    const end = std.mem.indexOfScalarPos(u8, payload, id_start, '"') orelse return null;
    return payload[id_start..end];
}

pub const EntryPair = struct {
    key: []const u8,
    value: []const u8,
};

pub fn findEntry(entries: []const EntryPair, key: []const u8): ([]const u8)? {
    for (e of entries) {
        if (std.mem.eql(u8, e.key, key)) return e.value;
    }
    return null;
}

pub const ServerStats = struct {
    total_connections: u64 = 0,
    active_connections: usize = 0,
    total_upgrades: u64 = 0,
    total_errors: u64 = 0,
    bytes_in: u64 = 0,
    bytes_out: u64 = 0,

    pub fn recordConnect(*_) {
        _.total_connections += 1;
        _.active_connections += 1;
    }

    pub fn recordDisconnect(*_) {
        if (_.active_connections > 0) _.active_connections -= 1;
    }

    pub fn recordUpgrade(*_) {
        _.total_upgrades += 1;
    }

    pub fn recordError(*_) {
        _.total_errors += 1;
    }

    pub fn recordTraffic(*_, in_bytes: usize, out_bytes: usize) {
        _.bytes_in += u64(in_bytes);
        _.bytes_out += u64(out_bytes);
    }
};

pub fn errorCodeFromVerdict(v: MiddlewareVerdict): ServerErrorCode? {
    return switch (v) {
        .allow, .handled => null,
        .reject_forbidden => .FORBIDDEN,
        .reject_bad_request => .BAD_REQUEST,
    };
}
