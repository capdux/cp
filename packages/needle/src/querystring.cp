// Querystring builder and URI component encoder for needle.
const std = @import("std");

pub struct QueryPair {
    key: []const u8,
    value: ([]const u8)? = null,
}

/// RFC 3986 / JS-compatible encodeURIComponent.
pub fn encodeURIComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (ch of input) {
        const unreserved = std.ascii.isAlphanumeric(ch) or
            ch == '-' or ch == '_' or ch == '.' or ch == '!' or ch == '~' or
            ch == '*' or ch == '\'' or ch == '(' or ch == ')';
        if (unreserved) {
            try out.append(allocator, ch);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[ch >> 4]);
            try out.append(allocator, hex[ch & 0x0f]);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Build an `application/x-www-form-urlencoded` querystring from key-value pairs.
/// Null values produce `key=` (matching needle's null-safe qs behavior).
pub fn buildQueryString(allocator: std.mem.Allocator, pairs: []const QueryPair): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (i of 0..pairs.len) {
        if (i > 0) try out.append(allocator, '&');
        const ek = try encodeURIComponent(allocator, pairs[i].key);
        defer allocator.free(ek);
        try out.appendSlice(allocator, ek);
        try out.append(allocator, '=');
        if (v := pairs[i].value) {
            const ev = try encodeURIComponent(allocator, v);
            defer allocator.free(ev);
            try out.appendSlice(allocator, ev);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Build a nested-key querystring prefix like `prefix[subkey]=val`.
pub fn appendNestedParam(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    prefix: []const u8,
    subkey: []const u8,
    value: ([]const u8)?,
): !void {
    if (out.items.len > 0) try out.append(allocator, '&');
    const ep = try encodeURIComponent(allocator, prefix);
    defer allocator.free(ep);
    const ek = try encodeURIComponent(allocator, subkey);
    defer allocator.free(ek);
    try out.appendSlice(allocator, ep);
    try out.append(allocator, '[');
    try out.appendSlice(allocator, ek);
    try out.appendSlice(allocator, "]=");
    if (v := value) {
        const ev = try encodeURIComponent(allocator, v);
        defer allocator.free(ev);
        try out.appendSlice(allocator, ev);
    }
}

/// Build an array-key querystring entry like `prefix[]=val`.
pub fn appendArrayParam(
    allocator: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    prefix: []const u8,
    values: []const []const u8,
): !void {
    const ep = try encodeURIComponent(allocator, prefix);
    defer allocator.free(ep);
    for (v of values) {
        if (out.items.len > 0) try out.append(allocator, '&');
        try out.appendSlice(allocator, ep);
        try out.appendSlice(allocator, "[]=");
        const ev = try encodeURIComponent(allocator, v);
        defer allocator.free(ev);
        try out.appendSlice(allocator, ev);
    }
}
