// Querystring builder and URI component encoder for needle.
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct QueryPair {
    key: []const u8,
    value: ([]const u8)? = null,
}

/// RFC 3986 / JS-compatible encodeURIComponent.
pub fn encodeURIComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out = OwnedBytes.init(allocator);
    for (ch of input) {
        const unreserved = std.ascii.isAlphanumeric(ch) or
            ch == '-' or ch == '_' or ch == '.' or ch == '!' or ch == '~' or
            ch == '*' or ch == '\'' or ch == '(' or ch == ')';
        if (unreserved) {
            try out.appendByte(ch);
        } else {
            try out.appendByte('%');
            try out.appendByte(hex[ch >> 4]);
            try out.appendByte(hex[ch & 0x0f]);
        }
    }
    return out.toOwnedSlice();
}

/// Build an `application/x-www-form-urlencoded` querystring from key-value pairs.
/// Null values produce `key=` (matching needle's null-safe qs behavior).
pub fn buildQueryString(allocator: std.mem.Allocator, pairs: []const QueryPair): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (i of 0..pairs.len) {
        if (i > 0) try out.appendByte('&');
        const ek = try encodeURIComponent(allocator, pairs[i].key);
        defer { unsafe { allocator.free(ek); } }
        try out.appendSlice(ek);
        try out.appendByte('=');
        if (v := pairs[i].value) {
            const ev = try encodeURIComponent(allocator, v);
            defer { unsafe { allocator.free(ev); } }
            try out.appendSlice(ev);
        }
    }
    return out.toOwnedSlice();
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
    defer { unsafe { allocator.free(ep); } }
    const ek = try encodeURIComponent(allocator, subkey);
    defer { unsafe { allocator.free(ek); } }
    try out.appendSlice(allocator, ep);
    try out.append(allocator, '[');
    try out.appendSlice(allocator, ek);
    try out.appendSlice(allocator, "]=");
    if (v := value) {
        const ev = try encodeURIComponent(allocator, v);
        defer { unsafe { allocator.free(ev); } }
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
    defer { unsafe { allocator.free(ep); } }
    for (v of values) {
        if (out.items.len > 0) try out.append(allocator, '&');
        try out.appendSlice(allocator, ep);
        try out.appendSlice(allocator, "[]=");
        const ev = try encodeURIComponent(allocator, v);
        defer { unsafe { allocator.free(ev); } }
        try out.appendSlice(allocator, ev);
    }
}
