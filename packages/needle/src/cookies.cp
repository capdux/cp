// RFC 6265 cookie parsing and serialization for needle.
import { trim } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub struct CookiePair {
    name: []u8,
    value: []u8,
}

pub struct CookieMap {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(CookiePair) = .empty,

    pub static fn init(allocator: std.mem.Allocator): CookieMap {
        return CookieMap{
            .allocator = allocator,
            .entries = .empty,
        };
    }

    pub fn deinit(*_) {
        for (e of _.entries.items) {
            unsafe { _.allocator.free(e.name); }
            unsafe { _.allocator.free(e.value); }
        }
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn set(*_, name: []const u8, value: []const u8): !void {
        for (i of 0.._.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].name, name)) {
                unsafe { _.allocator.free(_.entries.items[i].value); }
                _.entries.items[i].value = try unsafe { _.allocator.dupe(u8, value) };
                return;
            }
        }
        try _.entries.append(_.allocator, CookiePair{
            .name = try unsafe { _.allocator.dupe(u8, name) },
            .value = try unsafe { _.allocator.dupe(u8, value) },
        });
    }

    pub fn get(name: []const u8): ([]const u8)? {
        for (e of _.entries.items) {
            if (std.mem.eql(u8, e.name, name)) return e.value;
        }
        return null;
    }

    pub fn mergeFrom(*_, other: *const CookieMap): !void {
        for (e of other.entries.items) {
            try _.set(e.name, e.value);
        }
    }
}

fn hexVal(ch: u8): u8? {
    if (ch >= '0' and ch <= '9') return ch - '0';
    if (ch >= 'a' and ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' and ch <= 'F') return ch - 'A' + 10;
    return null;
}

/// Percent-decode a cookie or query component (also converting '+' to space if `plus_as_space`).
pub fn percentDecode(allocator: std.mem.Allocator, input: []const u8, plus_as_space: bool): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (plus_as_space and input[i] == '+') {
            try out.appendByte(' ');
            i += 1;
        } else if (input[i] == '%' and i + 2 < input.len) {
            if (hi := hexVal(input[i + 1])) {
                if (lo := hexVal(input[i + 2])) {
                    try out.appendByte((hi << 4) | lo);
                    i += 3;
                    continue;
                }
            }
            try out.appendByte(input[i]);
            i += 1;
        } else {
            try out.appendByte(input[i]);
            i += 1;
        }
    }
    return out.toOwnedSlice();
}

/// Encode cookie component per RFC 6265 S4.1.1 (percent-encoding excluded chars).
pub fn encodeCookieComponent(allocator: std.mem.Allocator, input: []const u8): ![]u8 {
    const hex = "0123456789ABCDEF";
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(allocator);
    for (ch of input) {
        const excluded = (ch <= 0x20 or ch >= 0x7f or ch == ';' or ch == '"' or ch == ',' or ch == '\\' or ch == '%');
        if (excluded) {
            try out.append(allocator, '%');
            try out.append(allocator, hex[ch >> 4]);
            try out.append(allocator, hex[ch & 0x0f]);
        } else {
            try out.append(allocator, ch);
        }
    }
    return out.toOwnedSlice(allocator);
}

/// Parse one or more `Set-Cookie` header strings into a CookieMap (attributes ignored per needle).
pub fn readCookies(allocator: std.mem.Allocator, headers: []const []const u8): !CookieMap {
    let map = CookieMap.init(allocator);
    errdefer map.deinit();

    for (hdr of headers) {
        let s = trim(hdr);
        if (semi := std.mem.indexOfScalar(u8, s, ';')) {
            s = trim(s[0..semi]);
        }
        const eq = std.mem.indexOfScalar(u8, s, '=') orelse continue;
        const raw_key = trim(s[0..eq]);
        let raw_val = trim(s[eq + 1 ..]);
        if (raw_val.len >= 2 and raw_val[0] == '"' and raw_val[raw_val.len - 1] == '"') {
            raw_val = trim(raw_val[1 .. raw_val.len - 1]);
        }
        if (raw_key.len == 0 or raw_val.len == 0) continue;

        const key = try percentDecode(allocator, raw_key, false);
        defer { unsafe { allocator.free(key); } }
        const val = try percentDecode(allocator, raw_val, false);
        defer { unsafe { allocator.free(val); } }
        try map.set(key, val);
    }

    return map;
}

/// Serialize a CookieMap into a `Cookie` request header string (`k1=v1; k2=v2`).
pub fn writeCookies(allocator: std.mem.Allocator, map: *const CookieMap, encode_values: bool): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (i of 0..map.entries.items.len) {
        if (i > 0) try out.appendSlice("; ");
        const entry = map.entries.items[i];
        if (encode_values) {
            const ek = try encodeCookieComponent(allocator, entry.name);
            defer { unsafe { allocator.free(ek); } }
            const ev = try encodeCookieComponent(allocator, entry.value);
            defer { unsafe { allocator.free(ev); } }
            try out.appendSlice(ek);
            try out.appendByte('=');
            try out.appendSlice(ev);
        } else {
            try out.appendSlice(entry.name);
            try out.appendByte('=');
            try out.appendSlice(entry.value);
        }
    }
    return out.toOwnedSlice();
}

pub fn isValidCookieTokenChar(ch: u8): bool {
    return std.ascii.isAlphanumeric(ch) or ch == '!' or ch == '#' or ch == '$' or ch == '%' or
        ch == '&' or ch == '\'' or ch == '*' or ch == '+' or ch == '-' or ch == '.' or
        ch == '^' or ch == '_' or ch == '`' or ch == '|' or ch == '~';
}
