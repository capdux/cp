const std = @import("std");
import { Http2WrapperError } from "./errors.cp";

pub const HTTP2_HEADER_METHOD: []const u8 = ":method";
pub const HTTP2_HEADER_SCHEME: []const u8 = ":scheme";
pub const HTTP2_HEADER_AUTHORITY: []const u8 = ":authority";
pub const HTTP2_HEADER_PATH: []const u8 = ":path";
pub const HTTP2_HEADER_STATUS: []const u8 = ":status";
pub const HTTP2_METHOD_CONNECT: []const u8 = "CONNECT";
pub const HTTP2_METHOD_GET: []const u8 = "GET";
pub const HTTP2_METHOD_HEAD: []const u8 = "HEAD";
pub const HTTP2_METHOD_DELETE: []const u8 = "DELETE";

pub fn isRequestPseudoHeader(header: []const u8): bool {
    return std.mem.eql(u8, header, ":method") ||
        std.mem.eql(u8, header, ":scheme") ||
        std.mem.eql(u8, header, ":authority") ||
        std.mem.eql(u8, header, ":path");
}

pub fn isValidHttpTokenChar(c: u8): bool {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9')) return true;
    return switch (c) {
        '!', '#', '$', '%', '&', '\'', '*', '+', '-', '.', '^', '_', '`', '|', '~' => true,
        else => false,
    };
}

pub fn validateHeaderName(name: []const u8): Http2WrapperError!void {
    if (name.len == 0) return Http2WrapperError.ErrInvalidHttpToken;
    if (isRequestPseudoHeader(name)) return;
    for (c of name) {
        if (!isValidHttpTokenChar(c)) return Http2WrapperError.ErrInvalidHttpToken;
    }
}

pub fn validateHeaderValue(name: []const u8, value: []const u8): Http2WrapperError!void {
    * = name;
    for (c of value) {
        if (c == '\t') continue;
        if (c >= 0x20 && c <= 0x7E) continue;
        if (c >= 0x80) continue;
        return Http2WrapperError.ErrInvalidChar;
    }
}

pub fn isForbiddenHttp2Header(name_lower: []const u8): bool {
    return std.mem.eql(u8, name_lower, "connection") ||
        std.mem.eql(u8, name_lower, "keep-alive") ||
        std.mem.eql(u8, name_lower, "proxy-connection") ||
        std.mem.eql(u8, name_lower, "transfer-encoding") ||
        std.mem.eql(u8, name_lower, "upgrade");
}

pub fn isIpv4Address(host: []const u8): bool {
    if (host.len < 7 || host.len > 15) return false;
    let dots: usize = 0;
    let octet: u32 = 0;
    let digits: usize = 0;
    for (c of host) {
        if (c == '.') {
            if (digits == 0 || octet > 255) return false;
            dots += 1;
            octet = 0;
            digits = 0;
        } else if (c >= '0' && c <= '9') {
            octet = octet * 10 + (c - '0');
            digits += 1;
            if (digits > 3) return false;
        } else {
            return false;
        }
    }
    return dots == 3 && digits > 0 && octet <= 255;
}

pub fn isIpv6Address(host: []const u8): bool {
    if (host.len < 2) return false;
    let colons: usize = 0;
    for (c of host) {
        if (c == ':') {
            colons += 1;
        } else if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F') || c == '.') {
            continue;
        } else {
            return false;
        }
    }
    return colons >= 2;
}

pub fn isIpAddress(host: []const u8): bool {
    return isIpv4Address(host) || isIpv6Address(host);
}

pub fn calculateServerName(host: []const u8): []const u8 {
    if (host.len == 0) return "";
    let servername = host;
    if (host[0] == '[') {
        const close_idx = std.mem.indexOfScalar(u8, host, ']') ?? return "";
        servername = host[1..close_idx];
    } else if (colon := std.mem.indexOfScalar(u8, host, ':')) {
        // If multiple colons, it's a bare IPv6 literal
        if (std.mem.indexOfScalarPos(u8, host, colon + 1, ':') != null) {
            return "";
        }
        servername = host[0..colon];
    }
    if (isIpAddress(servername)) return "";
    return servername;
}

pub fn toLowerAlloc(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = std.ascii.toLower(s[i]);
    }
    return out;
}

pub struct HeaderEntry {
    pub name: []const u8 = "",
    pub value: []const u8 = "",
}

pub struct HeaderMap {
    pub entries: std.ArrayList(HeaderEntry) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.items) {
            if (e.name.len > 0) unsafe { allocator.free(e.name); }
            if (e.value.len > 0) unsafe { allocator.free(e.value); }
        }
        _.entries.deinit(allocator);
    }

    pub fn set(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        try validateHeaderName(name);
        try validateHeaderValue(name, value);
        const lower = try toLowerAlloc(allocator, name);
        errdefer { unsafe { allocator.free(lower); } }
        const val_dup = try unsafe { allocator.dupe(u8, value) };
        errdefer { unsafe { allocator.free(val_dup); } }

        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.name, lower)) {
                unsafe { allocator.free(lower); }
                if (e.value.len > 0) unsafe { allocator.free(e.value); }
                e.value = val_dup;
                return;
            }
        }
        try _.entries.append(allocator, HeaderEntry{ name: lower, value: val_dup });
    }

    pub fn setRaw(*_, allocator: std.mem.Allocator, name: []const u8, value: []const u8): !void {
        const lower = try toLowerAlloc(allocator, name);
        errdefer { unsafe { allocator.free(lower); } }
        const val_dup = try unsafe { allocator.dupe(u8, value) };
        errdefer { unsafe { allocator.free(val_dup); } }
        for (*e of _.entries.items) {
            if (std.mem.eql(u8, e.name, lower)) {
                unsafe { allocator.free(lower); }
                if (e.value.len > 0) unsafe { allocator.free(e.value); }
                e.value = val_dup;
                return;
            }
        }
        try _.entries.append(allocator, HeaderEntry{ name: lower, value: val_dup });
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.ascii.eqlIgnoreCase(e.name, name)) return e.value;
        }
        return null;
    }

    pub fn has(name: []const u8): bool {
        return _.get(name) != null;
    }

    pub fn remove(*_, allocator: std.mem.Allocator, name: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            if (std.ascii.eqlIgnoreCase(_.entries.items[i].name, name)) {
                if (_.entries.items[i].name.len > 0) unsafe { allocator.free(_.entries.items[i].name); }
                if (_.entries.items[i].value.len > 0) unsafe { allocator.free(_.entries.items[i].value); }
                * = _.entries.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn getHeaderNames(allocator: std.mem.Allocator): ![][]const u8 {
        let names = try unsafe { allocator.alloc([]const u8, _.entries.items.len) };
        let i: usize = 0;
        while (i < _.entries.items.len) : (i += 1) {
            names[i] = _.entries.items[i].name;
        }
        return names;
    }

    pub fn clone(allocator: std.mem.Allocator): !HeaderMap {
        let out = HeaderMap{};
        errdefer out.deinit(allocator);
        for (e of _.entries.items) {
            try out.setRaw(allocator, e.name, e.value);
        }
        return out;
    }
}

pub struct ParsedUrl {
    pub protocol: []const u8 = "https:",
    pub username: []const u8 = "",
    pub password: []const u8 = "",
    pub hostname: []const u8 = "",
    pub port: u16 = 443,
    pub explicit_port: bool = false,
    pub path: []const u8 = "/",
}

pub fn parseHttpUrl(raw: []const u8): Http2WrapperError!ParsedUrl {
    let out = ParsedUrl{};
    let rest = raw;
    if (std.mem.startsWith(u8, raw, "https://")) {
        out.protocol = "https:";
        out.port = 443;
        rest = raw[8..];
    } else if (std.mem.startsWith(u8, raw, "http://")) {
        out.protocol = "http:";
        out.port = 80;
        rest = raw[7..];
    } else {
        return Http2WrapperError.ErrInvalidProtocol;
    }
    if (rest.len == 0) return Http2WrapperError.InvalidUrl;

    let authority = rest;
    if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
        authority = rest[0..slash];
        out.path = rest[slash..];
    } else if (q := std.mem.indexOfScalar(u8, rest, '?')) {
        authority = rest[0..q];
        out.path = rest[q..];
    }

    let hostport = authority;
    if (at := std.mem.lastIndexOfScalar(u8, authority, '@')) {
        const userinfo = authority[0..at];
        hostport = authority[at + 1 ..];
        if (colon := std.mem.indexOfScalar(u8, userinfo, ':')) {
            out.username = userinfo[0..colon];
            out.password = userinfo[colon + 1 ..];
        } else {
            out.username = userinfo;
        }
    }
    if (hostport.len == 0) return Http2WrapperError.InvalidUrl;

    if (hostport[0] == '[') {
        const close_b = std.mem.indexOfScalar(u8, hostport, ']') ?? return Http2WrapperError.InvalidUrl;
        out.hostname = hostport[1..close_b];
        if (close_b + 1 < hostport.len && hostport[close_b + 1] == ':') {
            out.port = std.fmt.parseInt(u16, hostport[close_b + 2 ..], 10) catch return Http2WrapperError.InvalidUrl;
            out.explicit_port = true;
        }
    } else if (colon := std.mem.lastIndexOfScalar(u8, hostport, ':')) {
        out.hostname = hostport[0..colon];
        out.port = std.fmt.parseInt(u16, hostport[colon + 1 ..], 10) catch return Http2WrapperError.InvalidUrl;
        out.explicit_port = true;
    } else {
        out.hostname = hostport;
    }
    if (out.hostname.len == 0) return Http2WrapperError.InvalidUrl;
    return out;
}

pub struct ProxySocketHandle {
    pub encrypted: bool = true,
    pub destroyed: bool = false,
    pub timeout_ms: u64 = 0,
    pub no_delay: bool = false,
    pub keep_alive: bool = false,
    pub remote_address: ([]const u8)? = null,
    pub remote_port: u16? = null,
    pub alpn_protocol: []const u8 = "h2",

    pub fn allowDirectManipulation(): Http2WrapperError!void {
        return Http2WrapperError.ErrHttp2NoSocketManipulation;
    }
}

pub struct Http2Constants {
    pub const NGHTTP2_NO_ERROR: u32 = 0x0;
    pub const NGHTTP2_PROTOCOL_ERROR: u32 = 0x1;
    pub const NGHTTP2_INTERNAL_ERROR: u32 = 0x2;
    pub const NGHTTP2_FLOW_CONTROL_ERROR: u32 = 0x3;
    pub const NGHTTP2_SETTINGS_TIMEOUT: u32 = 0x4;
    pub const NGHTTP2_STREAM_CLOSED: u32 = 0x5;
    pub const NGHTTP2_FRAME_SIZE_ERROR: u32 = 0x6;
    pub const NGHTTP2_REFUSED_STREAM: u32 = 0x7;
    pub const NGHTTP2_CANCEL: u32 = 0x8;
    pub const NGHTTP2_COMPRESSION_ERROR: u32 = 0x9;
    pub const NGHTTP2_CONNECT_ERROR: u32 = 0xa;
    pub const NGHTTP2_ENHANCE_YOUR_CALM: u32 = 0xb;
    pub const NGHTTP2_INADEQUATE_SECURITY: u32 = 0xc;
    pub const NGHTTP2_HTTP_1_1_REQUIRED: u32 = 0xd;
    pub const DEFAULT_SETTINGS_HEADER_TABLE_SIZE: u32 = 4096;
    pub const DEFAULT_SETTINGS_ENABLE_PUSH: u32 = 1;
    pub const DEFAULT_SETTINGS_INITIAL_WINDOW_SIZE: u32 = 65535;
    pub const DEFAULT_SETTINGS_MAX_FRAME_SIZE: u32 = 16384;
    pub const DEFAULT_SETTINGS_MAX_CONCURRENT_STREAMS: u32 = 4294967295;
    pub const DEFAULT_SETTINGS_MAX_HEADER_LIST_SIZE: u32 = 65535;
    pub const DEFAULT_SETTINGS_ENABLE_CONNECT_PROTOCOL: u32 = 0;

    pub static fn errorCodeName(code: u32): []const u8 {
        return switch (code) {
            0x0 => "NGHTTP2_NO_ERROR",
            0x1 => "NGHTTP2_PROTOCOL_ERROR",
            0x2 => "NGHTTP2_INTERNAL_ERROR",
            0x3 => "NGHTTP2_FLOW_CONTROL_ERROR",
            0x4 => "NGHTTP2_SETTINGS_TIMEOUT",
            0x5 => "NGHTTP2_STREAM_CLOSED",
            0x6 => "NGHTTP2_FRAME_SIZE_ERROR",
            0x7 => "NGHTTP2_REFUSED_STREAM",
            0x8 => "NGHTTP2_CANCEL",
            0x9 => "NGHTTP2_COMPRESSION_ERROR",
            0xa => "NGHTTP2_CONNECT_ERROR",
            0xb => "NGHTTP2_ENHANCE_YOUR_CALM",
            0xc => "NGHTTP2_INADEQUATE_SECURITY",
            0xd => "NGHTTP2_HTTP_1_1_REQUIRED",
            else => "NGHTTP2_UNKNOWN_ERROR",
        };
    }
}

pub struct EventForwarder {
    pub forwarded_events: std.ArrayList([]const u8) = .empty,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (ev of _.forwarded_events.items) unsafe { allocator.free(ev); }
        _.forwarded_events.deinit(allocator);
    }

    pub fn record(*_, allocator: std.mem.Allocator, event_name: []const u8): !void {
        try _.forwarded_events.append(allocator, try unsafe { allocator.dupe(u8, event_name) });
    }

    pub fn hasEvent(event_name: []const u8): bool {
        for (ev of _.forwarded_events.items) {
            if (std.mem.eql(u8, ev, event_name)) return true;
        }
        return false;
    }

    pub fn count(): usize {
        return _.forwarded_events.items.len;
    }
}
