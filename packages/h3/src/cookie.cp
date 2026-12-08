import { trim } from "cap:ascii";
import { H3Event } from "./event.cp";
import { H3Err } from "./error.cp";
const std = @import("std");

pub enum SameSite {
    None,
    Lax,
    Strict,
    Unset,
}

pub struct CookieSerializeOptions {
    pub path: []const u8 = "/",
    pub domain: []const u8 = "",
    pub max_age: i64? = null,
    pub expires: []const u8 = "",
    pub http_only: bool = false,
    pub secure: bool = false,
    pub partitioned: bool = false,
    pub same_site: SameSite = SameSite.Unset,
}

pub struct CookiePair {
    pub name: []u8 = "",
    pub value: []u8 = "",
}

pub fn parseCookieHeader(allocator: std.mem.Allocator, header: []const u8): ![]CookiePair {
    let list = std.ArrayList(CookiePair).empty;
    errdefer {
        for (p of list.items) {
            allocator.free(p.name);
            allocator.free(p.value);
        }
        list.deinit(allocator);
    }
    if (header.len == 0) return try list.toOwnedSlice(allocator);
    let it = std.mem.splitScalar(u8, header, ';');
    while (part := it.next()) {
        const trimmed = trim(part);
        if (trimmed.len == 0) continue;
        const eq = std.mem.indexOfScalar(u8, trimmed, '=') orelse continue;
        const name = trim(trimmed[0..eq]);
        if (name.len == 0) continue;
        let val = trim(trimmed[eq + 1 ..]);
        if (val.len >= 2 && val[0] == '"' && val[val.len - 1] == '"') {
            val = val[1 .. val.len - 1];
        }
        const dec_val = try percentDecodeCookie(allocator, val);
        errdefer allocator.free(dec_val);
        const kdup = try allocator.dupe(u8, name);
        try list.append(allocator, CookiePair{ name: kdup, value: dec_val });
    }
    return try list.toOwnedSlice(allocator);
}

pub fn freeCookiePairs(allocator: std.mem.Allocator, pairs: []CookiePair) {
    for (p of pairs) {
        allocator.free(p.name);
        allocator.free(p.value);
    }
    if (pairs.len > 0) allocator.free(pairs);
}

pub fn parseCookies(allocator: std.mem.Allocator, event: *const H3Event): ![]CookiePair {
    const hdr = event.req.headers.get("cookie") orelse return try allocator.alloc(CookiePair, 0);
    return try parseCookieHeader(allocator, hdr);
}

pub fn getCookie(allocator: std.mem.Allocator, event: *const H3Event, name: []const u8): !([]u8)? {
    const pairs = try parseCookies(allocator, event);
    defer freeCookiePairs(allocator, pairs);
    for (p of pairs) {
        if (std.mem.eql(u8, p.name, name)) {
            return try allocator.dupe(u8, p.value);
        }
    }
    return null;
}

pub fn serializeCookie(
    allocator: std.mem.Allocator,
    name: []const u8,
    value: []const u8,
    opts: CookieSerializeOptions,
): ![]u8 {
    if (name.len == 0) return H3Err.InvalidCookie;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    try out.appendSlice(allocator, name);
    try out.append(allocator, '=');
    const enc = try percentEncodeCookie(allocator, value);
    defer allocator.free(enc);
    try out.appendSlice(allocator, enc);

    if (ma := opts.max_age) {
        const s = try std.fmt.allocPrint(allocator, "; Max-Age={d}", .{ma});
        defer allocator.free(s);
        try out.appendSlice(allocator, s);
    }
    if (opts.domain.len > 0) {
        try out.appendSlice(allocator, "; Domain=");
        try out.appendSlice(allocator, opts.domain);
    }
    if (opts.path.len > 0) {
        try out.appendSlice(allocator, "; Path=");
        try out.appendSlice(allocator, opts.path);
    }
    if (opts.expires.len > 0) {
        try out.appendSlice(allocator, "; Expires=");
        try out.appendSlice(allocator, opts.expires);
    }
    if (opts.http_only) try out.appendSlice(allocator, "; HttpOnly");
    if (opts.secure) try out.appendSlice(allocator, "; Secure");
    if (opts.partitioned) try out.appendSlice(allocator, "; Partitioned");
    switch (opts.same_site) {
        .Lax => { try out.appendSlice(allocator, "; SameSite=Lax"); }
        .Strict => { try out.appendSlice(allocator, "; SameSite=Strict"); }
        .None => { try out.appendSlice(allocator, "; SameSite=None"); }
        .Unset => {}
    }
    return try out.toOwnedSlice(allocator);
}

pub fn setCookie(
    event: *H3Event,
    allocator: std.mem.Allocator,
    name: []const u8,
    value: []const u8,
    opts: CookieSerializeOptions,
): !void {
    const serialized = try serializeCookie(allocator, name, value, opts);
    defer allocator.free(serialized);
    try event.res.headers.append(allocator, "set-cookie", serialized);
}

pub fn deleteCookie(
    event: *H3Event,
    allocator: std.mem.Allocator,
    name: []const u8,
    opts: CookieSerializeOptions,
): !void {
    const del_opts = CookieSerializeOptions{
        path: opts.path,
        domain: opts.domain,
        max_age: 0,
        expires: opts.expires,
        http_only: opts.http_only,
        secure: opts.secure,
        partitioned: opts.partitioned,
        same_site: opts.same_site,
    };
    try setCookie(event, allocator, name, "", del_opts);
}

pub const DEFAULT_CHUNK_SIZE: usize = 3072;

pub fn setChunkedCookie(
    event: *H3Event,
    allocator: std.mem.Allocator,
    name: []const u8,
    value: []const u8,
    chunk_size: usize,
    opts: CookieSerializeOptions,
): !void {
    const csz = if (chunk_size == 0) DEFAULT_CHUNK_SIZE else chunk_size;
    if (value.len <= csz) {
        try setCookie(event, allocator, name, value, opts);
        return;
    }
    let idx: usize = 0;
    let offset: usize = 0;
    while (offset < value.len) {
        const end = if (offset + csz < value.len) offset + csz else value.len;
        const cname = try std.fmt.allocPrint(allocator, "{s}.{d}", .{ name, idx });
        defer allocator.free(cname);
        try setCookie(event, allocator, cname, value[offset..end], opts);
        offset = end;
        idx += 1;
    }
}

pub fn getChunkedCookie(allocator: std.mem.Allocator, event: *const H3Event, name: []const u8): !([]u8)? {
    if (single := try getCookie(allocator, event, name)) {
        return single;
    }
    const pairs = try parseCookies(allocator, event);
    defer freeCookiePairs(allocator, pairs);
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let idx: usize = 0;
    while (true) {
        const cname = try std.fmt.allocPrint(allocator, "{s}.{d}", .{ name, idx });
        defer allocator.free(cname);
        let found = false;
        for (p of pairs) {
            if (std.mem.eql(u8, p.name, cname)) {
                try out.appendSlice(allocator, p.value);
                found = true;
                break;
            }
        }
        if (!found) break;
        idx += 1;
    }
    if (idx == 0) {
        out.deinit(allocator);
        return null;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn deleteChunkedCookie(
    event: *H3Event,
    allocator: std.mem.Allocator,
    name: []const u8,
    max_chunks: usize,
    opts: CookieSerializeOptions,
): !void {
    try deleteCookie(event, allocator, name, opts);
    let i: usize = 0;
    while (i < max_chunks) {
        const cname = try std.fmt.allocPrint(allocator, "{s}.{d}", .{ name, i });
        defer allocator.free(cname);
        try deleteCookie(event, allocator, cname, opts);
        i += 1;
    }
}

fn percentEncodeCookie(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    const hex = "0123456789ABCDEF";
    for (c of s) {
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') ||
            c == '-' || c == '_' || c == '.' || c == '~' || c == '!' || c == ':' || c == '/')
        {
            try out.append(allocator, c);
        } else {
            try out.append(allocator, '%');
            try out.append(allocator, hex[(c >> 4) & 0x0F]);
            try out.append(allocator, hex[c & 0x0F]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn percentDecodeCookie(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == '%' && i + 2 < s.len) {
            if (hi := hexVal(s[i + 1])) {
                if (lo := hexVal(s[i + 2])) {
                    try out.append(allocator, (hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
        }
        try out.append(allocator, s[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
