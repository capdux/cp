// packages/engine.io/src/contrib.cp
// Base64Id generator, RFC 6265 cookie serializer, server error codes,
// query parser, protocol revision helper, and HTTP request/response types.

import { Base64 } from "cap:encoding";
import { trim } from "cap:ascii";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const ServerErrorCode = enum(u8) {
    UNKNOWN_TRANSPORT = 0,
    UNKNOWN_SID = 1,
    BAD_HANDSHAKE_METHOD = 2,
    BAD_REQUEST = 3,
    FORBIDDEN = 4,
    UNSUPPORTED_PROTOCOL_VERSION = 5,

    pub fn message(): []const u8 {
        return switch (_) {
            .UNKNOWN_TRANSPORT => "Transport unknown",
            .UNKNOWN_SID => "Session ID unknown",
            .BAD_HANDSHAKE_METHOD => "Bad handshake method",
            .BAD_REQUEST => "Bad request",
            .FORBIDDEN => "Forbidden",
            .UNSUPPORTED_PROTOCOL_VERSION => "Unsupported protocol version",
        };
    }

    pub fn code(): u8 {
        return @intFromEnum(_);
    }
};

pub const SameSite = enum(u8) {
    none = 0,
    lax = 1,
    strict = 2,

    pub fn toString(): []const u8 {
        return switch (_) {
            .none => "None",
            .lax => "Lax",
            .strict => "Strict",
        };
    }
};

pub const CookieOptions = struct {
    name: []const u8 = "io",
    path: ([]const u8)? = "/",
    httpOnly: bool = true,
    secure: bool = false,
    sameSite: SameSite? = .lax,
    maxAge: i64? = null,
    domain: ([]const u8)? = null,
};

pub fn serializeCookie(alloc: std.mem.Allocator, name: []const u8, value: []const u8, opts: CookieOptions): ![]u8 {
    let out = OwnedBytes.init(alloc);

    try out.appendSlice(name);
    try out.appendByte('=');
    try out.appendSlice(value);

    if (ma := opts.maxAge) {
        let buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "; Max-Age={d}", .{ma}) catch "";
        try out.appendSlice(s);
    }
    if (dom := opts.domain) {
        try out.appendSlice("; Domain=");
        try out.appendSlice(dom);
    }
    if (p := opts.path) {
        try out.appendSlice("; Path=");
        try out.appendSlice(p);
    }
    if (opts.httpOnly) {
        try out.appendSlice("; HttpOnly");
    }
    if (opts.secure) {
        try out.appendSlice("; Secure");
    }
    if (ss := opts.sameSite) {
        try out.appendSlice("; SameSite=");
        try out.appendSlice(ss.toString());
    }
    return try out.toOwnedSlice();
}

pub struct Base64Id {
    sequenceNumber: u32 = 0,
    state: u64 = 0x517CC1B727220A95,

    pub static fn init(seed: u64): Base64Id {
        return .{
            sequenceNumber: 0,
            state: if (seed == 0) 0x517CC1B727220A95 else seed,
        };
    }

    pub fn nextByte(*_): u8 {
        _.state ^= _.state << 13;
        _.state ^= _.state >> 7;
        _.state ^= _.state << 17;
        return @truncate(_.state);
    }

    /// Generate a 20-character URL-safe Base64 session ID (15 random+seq bytes -> 20 b64url chars)
    pub fn generateId(*_, alloc: std.mem.Allocator): ![]u8 {
        let raw: [15]u8 = undefined;
        for (i of 0..12) {
            raw[i] = _.nextByte();
        }
        _.sequenceNumber +%= 1;
        raw[12] = @truncate(_.sequenceNumber >> 16);
        raw[13] = @truncate(_.sequenceNumber >> 8);
        raw[14] = @truncate(_.sequenceNumber);

        let out = try unsafe { alloc.alloc(u8, 20) };
        errdefer { unsafe { alloc.free(out); } }
        const n = Base64.encode(out, raw[0..]);
        for (i of 0..n) {
            if (out[i] == '+') {
                out[i] = '-';
            } else if (out[i] == '/') {
                out[i] = '_';
            }
        }
        return out;
    }
}

pub const HeaderKV = struct {
    name: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.name); }
        unsafe { alloc.free(_.value); }
    }
};

pub const QueryKV = struct {
    key: []u8,
    value: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.key); }
        unsafe { alloc.free(_.value); }
    }
};

pub struct ServerRequest {
    alloc: std.mem.Allocator,
    method: []u8,
    url: []u8,
    path: []u8,
    remoteAddress: []u8,
    headers: std.ArrayList(HeaderKV),
    query: std.ArrayList(QueryKV),
    body: []u8,
    is_upgrade: bool = false,

    pub static fn init(alloc: std.mem.Allocator, method: []const u8, url: []const u8, remote: []const u8): !ServerRequest {
        let path_part = url;
        let query_part: []const u8 = "";
        if (q := std.mem.indexOfScalar(u8, url, '?')) {
            path_part = url[0..q];
            query_part = url[q + 1 ..];
        }

        let req = ServerRequest{
            alloc: alloc,
            method: try unsafe { alloc.dupe(u8, method) },
            url: try unsafe { alloc.dupe(u8, url) },
            path: try unsafe { alloc.dupe(u8, path_part) },
            remoteAddress: try unsafe { alloc.dupe(u8, remote) },
            headers: .empty,
            query: .empty,
            body: try unsafe { alloc.dupe(u8, "") },
            is_upgrade: false,
        };
        errdefer req.deinit();

        if (query_part.len > 0) {
            let it = std.mem.splitScalar(u8, query_part, '&');
            while (pair := it.next()) {
                if (pair.len == 0) continue;
                if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                    const k = try unsafe { alloc.dupe(u8, pair[0..eq]) };
                    errdefer { unsafe { alloc.free(k); } }
                    const v = try unsafe { alloc.dupe(u8, pair[eq + 1 ..]) };
                    try req.query.append(alloc, .{ key: k, value: v });
                } else {
                    const k = try unsafe { alloc.dupe(u8, pair) };
                    errdefer { unsafe { alloc.free(k); } }
                    const v = try unsafe { alloc.dupe(u8, "") };
                    try req.query.append(alloc, .{ key: k, value: v });
                }
            }
        }
        return req;
    }

    pub fn deinit(*_) {
        unsafe { _.alloc.free(_.method); }
        unsafe { _.alloc.free(_.url); }
        unsafe { _.alloc.free(_.path); }
        unsafe { _.alloc.free(_.remoteAddress); }
        unsafe { _.alloc.free(_.body); }
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        for (*q of _.query.items) q.deinit(_.alloc);
        _.query.deinit(_.alloc);
    }

    pub fn setHeader(*_, name: []const u8, value: []const u8): !void {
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

    pub fn getQuery(key: []const u8): ([]const u8)? {
        for (q of _.query.items) {
            if (std.mem.eql(u8, q.key, key)) return q.value;
        }
        return null;
    }

    pub fn setBody(*_, data: []const u8): !void {
        unsafe { _.alloc.free(_.body); }
        _.body = try unsafe { _.alloc.dupe(u8, data) };
    }

    pub fn protocolRevision(): u8 {
        if (eio := _.getQuery("EIO")) {
            if (std.mem.eql(u8, eio, "4")) return 4;
            if (std.mem.eql(u8, eio, "3")) return 3;
            return std.fmt.parseInt(u8, eio, 10) catch 0;
        }
        return 0;
    }
}

pub struct ServerResponse {
    alloc: std.mem.Allocator,
    statusCode: u16 = 200,
    headers: std.ArrayList(HeaderKV),
    body: std.ArrayList(u8),
    ended: bool = false,
    headersSent: bool = false,

    pub static fn init(alloc: std.mem.Allocator): ServerResponse {
        return .{
            alloc: alloc,
            statusCode: 200,
            headers: .empty,
            body: .empty,
            ended: false,
            headersSent: false,
        };
    }

    pub fn deinit(*_) {
        for (*h of _.headers.items) h.deinit(_.alloc);
        _.headers.deinit(_.alloc);
        _.body.deinit(_.alloc);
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

    pub fn writeHead(*_, status: u16) {
        _.statusCode = status;
        _.headersSent = true;
    }

    pub fn write(*_, data: []const u8): !void {
        try _.body.appendSlice(_.alloc, data);
    }

    pub fn end(*_, data: []const u8): !void {
        if (data.len > 0) {
            try _.body.appendSlice(_.alloc, data);
        }
        _.headersSent = true;
        _.ended = true;
    }
}

pub fn trimWhitespace(s: []const u8): []const u8 {
    return trim(s);
}
