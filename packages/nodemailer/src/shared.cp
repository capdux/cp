// packages/nodemailer/src/shared.cp
// Shared Nodemailer utilities: SMTP URL parser (`smtp://`, `smtps://`),
// structured Logger, data: URI parser, and RFC 2822 Date formatter
// migrated from nodemailer@10.6.4 (`shared/`).

import { trim } from "cap:ascii";
import { base64Decode } from "./encoding_codecs.cp";

const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const LogLevel = enum(u8) {
    trace = 10,
    debug = 20,
    info = 30,
    warn = 40,
    err = 50,
    fatal = 60,
    silent = 100,
};

pub struct NodemailerLogger {
    level: LogLevel = .info,
    entries_logged: u64 = 0,
    last_level: LogLevel = .info,

    pub static fn init(level: LogLevel): NodemailerLogger {
        return .{ level: level, entries_logged: 0, last_level: level };
    }

    pub fn log(*_, lvl: LogLevel, msg: []const u8): bool {
        * = msg;
        if (@intFromEnum(lvl) < @intFromEnum(_.level)) return false;
        _.entries_logged += 1;
        _.last_level = lvl;
        return true;
    }
}

pub const ParsedSmtpUrl = struct {
    protocol: []u8,
    host: []u8,
    port: u16,
    secure: bool,
    user: ([]u8)? = null,
    pass: ([]u8)? = null,
    pool: bool = false,
    ignore_tls: bool = false,
    require_tls: bool = false,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.protocol); }
        unsafe { alloc.free(_.host); }
        if (u := _.user) unsafe { alloc.free(u); }
        if (p := _.pass) unsafe { alloc.free(p); }
    }
};

/// Parse `smtp://user:pass@host:port/?pool=true&requireTLS=true` or `smtps://...`
pub fn parseConnectionUrl(alloc: std.mem.Allocator, url: []const u8): !ParsedSmtpUrl {
    const scheme_end = std.mem.indexOf(u8, url, "://") orelse return error.InvalidSmtpUrl;
    const scheme = url[0..scheme_end];
    const is_secure = std.ascii.eqlIgnoreCase(scheme, "smtps");
    let rest = url[scheme_end + 3 ..];

    let query: []const u8 = "";
    if (q := std.mem.indexOfScalar(u8, rest, '?')) {
        query = rest[q + 1 ..];
        rest = rest[0..q];
    }
    if (sl := std.mem.indexOfScalar(u8, rest, '/')) {
        rest = rest[0..sl];
    }

    let user: ([]u8)? = null;
    errdefer if (u := user) unsafe { alloc.free(u); }
    let pass: ([]u8)? = null;
    errdefer if (p := pass) unsafe { alloc.free(p); }

    let host_port = rest;
    if (at := std.mem.lastIndexOfScalar(u8, rest, '@')) {
        const creds = rest[0..at];
        host_port = rest[at + 1 ..];
        if (col := std.mem.indexOfScalar(u8, creds, ':')) {
            user = try percentDecodeUrl(alloc, creds[0..col]);
            pass = try percentDecodeUrl(alloc, creds[col + 1 ..]);
        } else {
            user = try percentDecodeUrl(alloc, creds);
        }
    }

    let host_slice = host_port;
    let port: u16 = if (is_secure) 465 else 587;
    if (col := std.mem.lastIndexOfScalar(u8, host_port, ':')) {
        host_slice = host_port[0..col];
        port = std.fmt.parseInt(u16, host_port[col + 1 ..], 10) catch port;
    }

    let pool = false;
    let ignore_tls = false;
    let require_tls = false;
    if (query.len > 0) {
        let it = std.mem.splitScalar(u8, query, '&');
        while (pair := it.next()) {
            if (eq := std.mem.indexOfScalar(u8, pair, '=')) {
                const k = pair[0..eq];
                const v = pair[eq + 1 ..];
                if (std.ascii.eqlIgnoreCase(k, "pool")) pool = std.ascii.eqlIgnoreCase(v, "true") or std.mem.eql(u8, v, "1");
                if (std.ascii.eqlIgnoreCase(k, "ignoreTLS")) ignore_tls = std.ascii.eqlIgnoreCase(v, "true");
                if (std.ascii.eqlIgnoreCase(k, "requireTLS")) require_tls = std.ascii.eqlIgnoreCase(v, "true");
            }
        }
    }

    const dup_proto = try unsafe { alloc.dupe(u8, scheme) };
    errdefer { unsafe { alloc.free(dup_proto); } }
    const dup_host = try unsafe { alloc.dupe(u8, host_slice) };

    return .{
        protocol: dup_proto,
        host: dup_host,
        port: port,
        secure: is_secure,
        user: user,
        pass: pass,
        pool: pool,
        ignore_tls: ignore_tls,
        require_tls: require_tls,
    };
}

pub const ParsedDataUri = struct {
    mime_type: []u8,
    is_base64: bool,
    data: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.mime_type); }
        unsafe { alloc.free(_.data); }
    }
};

/// Parse `data:[<mediatype>][;base64],<data>` URI (shared/index.js).
pub fn parseDataUri(alloc: std.mem.Allocator, uri: []const u8): !ParsedDataUri {
    if (!std.mem.startsWith(u8, uri, "data:")) return error.InvalidDataUri;
    const comma = std.mem.indexOfScalar(u8, uri, ',') orelse return error.InvalidDataUri;
    const meta = uri[5..comma];
    const payload = uri[comma + 1 ..];

    let is_b64 = false;
    let mime_raw = meta;
    if (std.mem.endsWith(u8, meta, ";base64")) {
        is_b64 = true;
        mime_raw = meta[0 .. meta.len - ";base64".len];
    }
    const mime_final = if (mime_raw.len > 0) mime_raw else "text/plain;charset=US-ASCII";

    const data = if (is_b64) try base64Decode(alloc, payload) else try percentDecodeUrl(alloc, payload);
    errdefer { unsafe { alloc.free(data); } }
    const dup_mime = try unsafe { alloc.dupe(u8, mime_final) };

    return .{
        mime_type: dup_mime,
        is_base64: is_b64,
        data: data,
    };
}

fn percentDecodeUrl(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '%' and i + 2 < s.len) {
            const hi = hexNibble(s[i + 1]);
            const lo = hexNibble(s[i + 2]);
            if (hi != null and lo != null) {
                try out.appendByte((hi.? << 4) | lo.?);
                i += 3;
                continue;
            }
        }
        try out.appendByte(s[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

fn hexNibble(c: u8): u8? {
    if (c >= '0' and c <= '9') return c - '0';
    if (c >= 'a' and c <= 'f') return c - 'a' + 10;
    if (c >= 'A' and c <= 'F') return c - 'A' + 10;
    return null;
}

/// Format a UTC Unix timestamp (seconds) as an RFC 2822 / RFC 5322 Date header.
pub fn formatRfc2822Date(alloc: std.mem.Allocator, epoch_sec: u64): ![]u8 {
    const days_total = epoch_sec / 86400;
    const rem_sec = epoch_sec % 86400;
    const hour = rem_sec / 3600;
    const minute = (rem_sec % 3600) / 60;
    const second = rem_sec % 60;

    // 1970-01-01 was Thursday (index 4)
    const dow_names: [7][]const u8 = [ "Sun", "Mon", "Tue", "Wed", "Thu", "Fri", "Sat" ];
    const mon_names: [12][]const u8 = [ "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" ];
    const dow = dow_names[usize((days_total + 4) % 7)];

    // Civil date from days since 1970-01-01 (Howard Hinnant algorithm)
    const z: i64 = @as(i64, @intCast(days_total)) + 719468;
    const era: i64 = @divFloor(if (z >= 0) z else z - 146096, 146097);
    const doe: u64 = @intCast(z - era * 146097);
    const yoe: u64 = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    let y: i64 = @as(i64, @intCast(yoe)) + era * 400;
    const doy: u64 = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const mp: u64 = (5 * doy + 2) / 153;
    const day: u64 = doy - (153 * mp + 2) / 5 + 1;
    const month: u64 = if (mp < 10) mp + 3 else mp - 9;
    if (month <= 2) y += 1;

    let buf: [64]u8 = undefined;
    const s = std.fmt.bufPrint(
        &buf,
        "{s}, {d:0>2} {s} {d} {d:0>2}:{d:0>2}:{d:0>2} +0000",
        .{ dow, day, mon_names[usize(month - 1)], y, hour, minute, second },
    ) catch "Thu, 01 Jan 1970 00:00:00 +0000";
    return try unsafe { alloc.dupe(u8, s) };
}

pub fn trimAscii(s: []const u8): []const u8 {
    return trim(s);
}
