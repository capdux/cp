// HTTP methods registry matching Node.js 22.9.0 / find-my-way lib/http-methods.js
const std = @import("std");

pub const HTTP_METHODS: [35][]const u8 = [
    "ACL", "BIND", "CHECKOUT", "CONNECT", "COPY", "DELETE",
    "GET", "HEAD", "LINK", "LOCK", "M-SEARCH", "MERGE",
    "MKACTIVITY", "MKCALENDAR", "MKCOL", "MOVE", "NOTIFY", "OPTIONS",
    "PATCH", "POST", "PROPFIND", "PROPPATCH", "PURGE", "PUT", "QUERY",
    "REBIND", "REPORT", "SEARCH", "SOURCE", "SUBSCRIBE", "TRACE",
    "UNBIND", "UNLINK", "UNLOCK", "UNSUBSCRIBE",
];

pub const COMMON_METHODS: [7][]const u8 = [
    "GET", "POST", "PUT", "DELETE", "PATCH", "HEAD", "OPTIONS",
];

/// Returns true if `method` is a recognized standard HTTP method (exact uppercase).
pub fn isValidHttpMethod(method: []const u8): bool {
    return httpMethodIndex(method) != null;
}

/// Returns the index (0..34) of `method` in `HTTP_METHODS`, or null if unknown.
pub fn httpMethodIndex(method: []const u8): usize? {
    for (i of 0..HTTP_METHODS.len) {
        if (std.mem.eql(u8, HTTP_METHODS[i], method)) return i;
    }
    return null;
}

/// Case-insensitive lookup returning the canonical uppercase method string, or null.
pub fn canonicalHttpMethod(method: []const u8): ([]const u8)? {
    for (m of HTTP_METHODS) {
        if (std.ascii.eqlIgnoreCase(m, method)) return m;
    }
    return null;
}

/// Returns true if the method is one of the 7 most common REST methods.
pub fn isCommonHttpMethod(method: []const u8): bool {
    for (m of COMMON_METHODS) {
        if (std.mem.eql(u8, m, method)) return true;
    }
    return false;
}

/// Normalizes an HTTP method string into an uppercase slice inside `buf`.
pub fn normalizeMethodBuf(method: []const u8, buf: []u8): ([]const u8)? {
    if (method.len == 0 || method.len > buf.len) return null;
    for (i of 0..method.len) {
        buf[i] = std.ascii.toUpper(method[i]);
    }
    return buf[0..method.len];
}

/// Returns true if `method` is safe according to RFC 9110 Section 9.2.1.
pub fn isSafeMethod(method: []const u8): bool {
    return std.mem.eql(u8, method, "GET") ||
        std.mem.eql(u8, method, "HEAD") ||
        std.mem.eql(u8, method, "OPTIONS") ||
        std.mem.eql(u8, method, "TRACE");
}

/// Returns true if `method` is idempotent according to RFC 9110 Section 9.2.2.
pub fn isIdempotentMethod(method: []const u8): bool {
    return isSafeMethod(method) ||
        std.mem.eql(u8, method, "PUT") ||
        std.mem.eql(u8, method, "DELETE");
}
