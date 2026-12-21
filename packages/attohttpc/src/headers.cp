// attohttpc/src/headers.cp
// HTTP Method, StatusCode, standard header constants, and case-insensitive HeaderMap
// matching crates.io/attohttpc@0.32.0 (re-exporting http::Method, http::StatusCode, http::header).

const std = @import("std");
import { eqIgnoreCase, toLowerByte } from "cap:ascii";

/// Standard HTTP/1.1 request methods.
pub enum Method: u8 {
    GET = 0,
    POST = 1,
    PUT = 2,
    DELETE = 3,
    HEAD = 4,
    OPTIONS = 5,
    CONNECT = 6,
    PATCH = 7,
    TRACE = 8,

    pub fn asStr(): []const u8 {
        return switch (_) {
            Method.GET => "GET",
            Method.POST => "POST",
            Method.PUT => "PUT",
            Method.DELETE => "DELETE",
            Method.HEAD => "HEAD",
            Method.OPTIONS => "OPTIONS",
            Method.CONNECT => "CONNECT",
            Method.PATCH => "PATCH",
            Method.TRACE => "TRACE",
        };
    }

    pub static fn fromStr(s: []const u8): Method? {
        if (eqIgnoreCase(s, "GET")) return Method.GET;
        if (eqIgnoreCase(s, "POST")) return Method.POST;
        if (eqIgnoreCase(s, "PUT")) return Method.PUT;
        if (eqIgnoreCase(s, "DELETE")) return Method.DELETE;
        if (eqIgnoreCase(s, "HEAD")) return Method.HEAD;
        if (eqIgnoreCase(s, "OPTIONS")) return Method.OPTIONS;
        if (eqIgnoreCase(s, "CONNECT")) return Method.CONNECT;
        if (eqIgnoreCase(s, "PATCH")) return Method.PATCH;
        if (eqIgnoreCase(s, "TRACE")) return Method.TRACE;
        return null;
    }

    pub fn isIdempotent(): bool {
        return switch (_) {
            Method.GET, Method.HEAD, Method.PUT, Method.DELETE, Method.OPTIONS, Method.TRACE => true,
            else => false,
        };
    }
}

/// HTTP status code wrapper with RFC 9110 classification helpers.
pub struct StatusCode {
    pub code: u16,

    pub static fn fromU16(code: u16): StatusCode? {
        if (code < 100 or code > 999) return null;
        return StatusCode { code: code };
    }

    pub fn asU16(): u16 { return _.code; }
    pub fn isInformational(): bool { return _.code >= 100 and _.code < 200; }
    pub fn isSuccess(): bool { return _.code >= 200 and _.code < 300; }
    pub fn isRedirection(): bool { return _.code >= 300 and _.code < 400; }
    pub fn isClientError(): bool { return _.code >= 400 and _.code < 500; }
    pub fn isServerError(): bool { return _.code >= 500 and _.code < 600; }

    pub fn canonicalReason(): []const u8 {
        return switch (_.code) {
            100 => "Continue",
            101 => "Switching Protocols",
            200 => "OK",
            201 => "Created",
            202 => "Accepted",
            204 => "No Content",
            206 => "Partial Content",
            301 => "Moved Permanently",
            302 => "Found",
            303 => "See Other",
            304 => "Not Modified",
            307 => "Temporary Redirect",
            308 => "Permanent Redirect",
            400 => "Bad Request",
            401 => "Unauthorized",
            403 => "Forbidden",
            404 => "Not Found",
            405 => "Method Not Allowed",
            407 => "Proxy Authentication Required",
            408 => "Request Timeout",
            409 => "Conflict",
            410 => "Gone",
            413 => "Payload Too Large",
            415 => "Unsupported Media Type",
            429 => "Too Many Requests",
            500 => "Internal Server Error",
            501 => "Not Implemented",
            502 => "Bad Gateway",
            503 => "Service Unavailable",
            504 => "Gateway Timeout",
            else => "Unknown",
        };
    }
}

/// Standard HTTP header name constants (`attohttpc::header::*`).
pub const HEADER_ACCEPT: []const u8 = "accept";
pub const HEADER_ACCEPT_ENCODING: []const u8 = "accept-encoding";
pub const HEADER_AUTHORIZATION: []const u8 = "authorization";
pub const HEADER_CACHE_CONTROL: []const u8 = "cache-control";
pub const HEADER_CONNECTION: []const u8 = "connection";
pub const HEADER_CONTENT_ENCODING: []const u8 = "content-encoding";
pub const HEADER_CONTENT_LENGTH: []const u8 = "content-length";
pub const HEADER_CONTENT_TYPE: []const u8 = "content-type";
pub const HEADER_COOKIE: []const u8 = "cookie";
pub const HEADER_HOST: []const u8 = "host";
pub const HEADER_LOCATION: []const u8 = "location";
pub const HEADER_PROXY_AUTHORIZATION: []const u8 = "proxy-authorization";
pub const HEADER_REFERER: []const u8 = "referer";
pub const HEADER_SET_COOKIE: []const u8 = "set-cookie";
pub const HEADER_TRANSFER_ENCODING: []const u8 = "transfer-encoding";
pub const HEADER_USER_AGENT: []const u8 = "user-agent";

/// Single owned HTTP header entry (name stored lowercased for fast comparison).
pub struct HeaderEntry {
    pub name: []u8,
    pub value: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.value); }
    }
}

fn lowerDup(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        out[i] = toLowerByte(s[i]);
        i += 1;
    }
    return out;
}

/// Ordered multi-map of HTTP headers with ASCII case-insensitive lookup.
pub struct HeaderMap {
    pub allocator: std.mem.Allocator,
    pub entries: std.ArrayList(HeaderEntry),

    pub static fn init(allocator: std.mem.Allocator): HeaderMap {
        return HeaderMap {
            allocator: allocator,
            entries: .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !HeaderMap {
        let copy = HeaderMap.init(allocator);
        errdefer copy.deinit();
        for (e of _.entries.items) {
            try copy.append(e.name, e.value);
        }
        return copy;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    /// Appends a header without removing existing entries of the same name.
    pub fn append(*_, name: []const u8, value: []const u8): !void {
        const n = try lowerDup(_.allocator, name);
        errdefer { unsafe { _.allocator.free(n); } }
        const v = try unsafe { _.allocator.dupe(u8, value) };
        errdefer { unsafe { _.allocator.free(v); } }
        try _.entries.append(_.allocator, HeaderEntry { name: n, value: v });
    }

    /// Replaces all existing entries for `name` with a single `(name, value)` entry.
    pub fn insert(*_, name: []const u8, value: []const u8): !void {
        _.remove(name);
        try _.append(name, value);
    }

    /// Inserts `(name, value)` only if `name` is not already present.
    pub fn insertIfMissing(*_, name: []const u8, value: []const u8): !void {
        if (!_.containsKey(name)) {
            try _.append(name, value);
        }
    }

    /// Removes all entries matching `name` (ASCII case-insensitive).
    pub fn remove(*_, name: []const u8) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (eqIgnoreCase(_.entries.items[i].name, name)) {
                _.entries.items[i].deinit(_.allocator);
                * = _.entries.orderedRemove(i);
            } else {
                i += 1;
            }
        }
    }

    /// Returns the first value for `name`, or `null` if absent.
    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (eqIgnoreCase(e.name, name)) {
                return e.value;
            }
        }
        return null;
    }

    /// Returns true if at least one header with `name` exists.
    pub fn containsKey(name: []const u8): bool {
        return _.get(name) != null;
    }

    /// Collects all values for `name` into an allocated slice.
    pub fn getAllAlloc(allocator: std.mem.Allocator, name: []const u8): ![][]const u8 {
        let list: std.ArrayList([]const u8) = .empty;
        errdefer list.deinit(allocator);
        for (e of _.entries.items) {
            if (eqIgnoreCase(e.name, name)) {
                try list.append(allocator, e.value);
            }
        }
        return list.toOwnedSlice(allocator);
    }

    /// Parses `Content-Length` if present.
    pub fn contentLength(): usize? {
        const raw = _.get(HEADER_CONTENT_LENGTH) ?? return null;
        const trimmed = std.mem.trim(u8, raw, " \t");
        return std.fmt.parseInt(usize, trimmed, 10) catch null;
    }

    /// Returns true if `Transfer-Encoding` contains `chunked` (case-insensitive).
    pub fn isChunked(): bool {
        for (e of _.entries.items) {
            if (eqIgnoreCase(e.name, HEADER_TRANSFER_ENCODING)) {
                if (containsIgnoreCase(e.value, "chunked")) return true;
            }
        }
        return false;
    }
}

/// ASCII case-insensitive substring check.
pub fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    let i: usize = 0;
    while (i + needle.len <= haystack.len) {
        if (eqIgnoreCase(haystack[i .. i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

export {
    Method,
    StatusCode,
    HEADER_ACCEPT,
    HEADER_ACCEPT_ENCODING,
    HEADER_AUTHORIZATION,
    HEADER_CACHE_CONTROL,
    HEADER_CONNECTION,
    HEADER_CONTENT_ENCODING,
    HEADER_CONTENT_LENGTH,
    HEADER_CONTENT_TYPE,
    HEADER_COOKIE,
    HEADER_HOST,
    HEADER_LOCATION,
    HEADER_PROXY_AUTHORIZATION,
    HEADER_REFERER,
    HEADER_SET_COOKIE,
    HEADER_TRANSFER_ENCODING,
    HEADER_USER_AGENT,
    HeaderEntry,
    HeaderMap,
    containsIgnoreCase,
};
