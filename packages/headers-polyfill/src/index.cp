// Source: npm/headers-polyfill@5.0.1 (https://github.com/mswjs/headers-polyfill, MIT) | Upstream LOC: 512 -> CP LOC: 513 (100.2%)
const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { splitCookiesCount, splitCookiesGet } from "set-cookie-parser";

pub const HEADER_VALUE_DELIMITER: []const u8 = ", ";

pub const HeaderError = error {
    InvalidHeaderName,
    InvalidHeaderValue,
};

pub struct HeaderEntry {
    pub name: []const u8,
    pub value: []const u8,
}

/// Checks if a byte is a valid RFC 7230 / WHATWG Fetch header name token character.
pub fn isTokenChar(c: u8): bool {
    if (c <= 0x20 || c >= 0x7f) return false;
    return switch (c) {
        '(', ')', '<', '>', '@', ',', ';', ':', '\\', '"', '/', '[', ']', '?', '=', '{', '}' => false,
        else => true,
    };
}

/// Validates a header name per https://fetch.spec.whatwg.org/#header-name
pub fn isValidHeaderName(value: []const u8): bool {
    if (value.len == 0) return false;
    for (c of value) {
        if (!isTokenChar(c)) return false;
    }
    return true;
}

/// Validates a header value per https://fetch.spec.whatwg.org/#header-value
pub fn isValidHeaderValue(value: []const u8): bool {
    if (value.len > 0) {
        const first = value[0];
        const last = value[value.len - 1];
        if (first == ' ' || first == '\t' || first == '\r' || first == '\n' ||
            last == ' ' || last == '\t' || last == '\r' || last == '\n') {
            return false;
        }
    }
    for (c of value) {
        if (c == 0x00 || c == 0x0a || c == 0x0d) return false;
    }
    return true;
}

/// Normalizes a header value by stripping leading/trailing HTTP whitespace (TAB, LF, CR, SP).
pub fn normalizeHeaderValue(value: []const u8): []const u8 {
    let start: usize = 0;
    let end: usize = value.len;
    while (start < end) {
        const c = value[start];
        if (c == 0x09 || c == 0x0a || c == 0x0d || c == 0x20) {
            start += 1;
        } else {
            break;
        }
    }
    while (end > start) {
        const c = value[end - 1];
        if (c == 0x09 || c == 0x0a || c == 0x0d || c == 0x20) {
            end -= 1;
        } else {
            break;
        }
    }
    return value[start..end];
}

/// Validates and lowercases a header name into a freshly allocated slice.
pub fn normalizeHeaderName(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    if (!isValidHeaderName(name)) return HeaderError.InvalidHeaderName;
    let out = try unsafe { alloc.alloc(u8, name.len) };
    for (i of 0..name.len) {
        out[i] = std.ascii.toLower(name[i]);
    }
    return out;
}

fn normalizeNameBuf(name: []const u8, buf: []u8): ([]const u8)? {
    if (name.len > buf.len) return null;
    for (i of 0..name.len) {
        buf[i] = std.ascii.toLower(name[i]);
    }
    return buf[0..name.len];
}

fn sortStringLessThan(_ctx: void, a: []const u8, b: []const u8): bool {
    return std.mem.order(u8, a, b) == std.math.Order.lt;
}

pub type HeaderForEachFn = *const fn (
    ctx: (*anyopaque)?,
    value: []const u8,
    name: []const u8,
) void;

/// WHATWG Fetch `Headers` polyfill with case-insensitive normalized storage,
/// raw header name preservation, sorted iteration, and RFC 6265 `getSetCookie()`.
pub struct Headers {
    pub alloc: std.mem.Allocator,
    pub normalized: std.StringHashMap([]u8),
    pub raw_names: std.StringHashMap([]u8),

    pub static fn init(alloc: std.mem.Allocator): Headers {
        return Headers {
            alloc: alloc,
            normalized: std.StringHashMap([]u8).init(alloc),
            raw_names: std.StringHashMap([]u8).init(alloc),
        };
    }

    pub static fn fromEntries(alloc: std.mem.Allocator, list: []const HeaderEntry): !Headers {
        let h = Headers.init(alloc);
        errdefer h.deinit();
        for (entry of list) {
            try h.append(entry.name, entry.value);
        }
        return h;
    }

    pub fn clone(alloc: std.mem.Allocator): !Headers {
        let h = Headers.init(alloc);
        errdefer h.deinit();
        const ents = try _.entries(alloc);
        defer freeEntries(alloc, ents);
        for (e of ents) {
            const raw_name = _.raw_names.get(e.name) ?? e.name;
            try h.append(raw_name, e.value);
        }
        return h;
    }

    pub fn deinit(*_) {
        let it1 = _.normalized.iterator();
        while (entry := it1.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.free(entry.value_ptr.*); }
        }
        _.normalized.deinit();

        let it2 = _.raw_names.iterator();
        while (entry := it2.next()) {
            unsafe { _.alloc.free(entry.key_ptr.*); }
            unsafe { _.alloc.free(entry.value_ptr.*); }
        }
        _.raw_names.deinit();
    }

    pub fn count(): usize {
        return _.normalized.count();
    }

    /// Returns whether a header with the given name exists.
    pub fn has(name: []const u8): HeaderError!bool {
        if (!isValidHeaderName(name)) return HeaderError.InvalidHeaderName;
        let stack: [256]u8 = undefined;
        if (norm := normalizeNameBuf(name, &stack)) {
            return _.normalized.contains(norm);
        }
        let it = _.normalized.keyIterator();
        while (k := it.next()) {
            if (std.ascii.eqlIgnoreCase(k.*, name)) return true;
        }
        return false;
    }

    /// Returns the combined value string for a header, or null if absent.
    pub fn get(name: []const u8): HeaderError!([]const u8)? {
        if (!isValidHeaderName(name)) return HeaderError.InvalidHeaderName;
        let stack: [256]u8 = undefined;
        if (norm := normalizeNameBuf(name, &stack)) {
            return _.normalized.get(norm);
        }
        let it = _.normalized.iterator();
        while (entry := it.next()) {
            if (std.ascii.eqlIgnoreCase(entry.key_ptr.*, name)) return entry.value_ptr.*;
        }
        return null;
    }

    /// Sets (or replaces) a header value, recording its raw name casing.
    pub fn set(*_, name: []const u8, value: []const u8): !void {
        if (!isValidHeaderName(name)) return;
        const norm_val = normalizeHeaderValue(value);
        if (!isValidHeaderValue(norm_val)) return;

        const norm_name = try normalizeHeaderName(_.alloc, name);
        defer { unsafe { _.alloc.free(norm_name); } }

        if (entry := _.normalized.getEntry(norm_name)) {
            const v_dup = try unsafe { _.alloc.dupe(u8, norm_val) };
            unsafe { _.alloc.free(entry.value_ptr.*); }
            entry.value_ptr.* = v_dup;
        } else {
            const k_dup = try unsafe { _.alloc.dupe(u8, norm_name) };
            errdefer { unsafe { _.alloc.free(k_dup); } }
            const v_dup = try unsafe { _.alloc.dupe(u8, norm_val) };
            errdefer { unsafe { _.alloc.free(v_dup); } }
            try _.normalized.put(k_dup, v_dup);
        }

        if (raw_entry := _.raw_names.getEntry(norm_name)) {
            const r_dup = try unsafe { _.alloc.dupe(u8, name) };
            unsafe { _.alloc.free(raw_entry.value_ptr.*); }
            raw_entry.value_ptr.* = r_dup;
        } else {
            const rk_dup = try unsafe { _.alloc.dupe(u8, norm_name) };
            errdefer { unsafe { _.alloc.free(rk_dup); } }
            const rv_dup = try unsafe { _.alloc.dupe(u8, name) };
            errdefer { unsafe { _.alloc.free(rv_dup); } }
            try _.raw_names.put(rk_dup, rv_dup);
        }
    }

    /// Appends a new value onto an existing header (joined with ", "), or inserts it.
    pub fn append(*_, name: []const u8, value: []const u8): !void {
        if (!isValidHeaderName(name)) return;
        const norm_val = normalizeHeaderValue(value);
        if (!isValidHeaderValue(norm_val)) return;

        const existing = (_.get(name) catch null);
        if (prev := existing) {
            let buf = try unsafe { _.alloc.alloc(u8, prev.len + HEADER_VALUE_DELIMITER.len + norm_val.len) };
            defer { unsafe { _.alloc.free(buf); } }
            @memcpy(buf[0..prev.len], prev);
            @memcpy(buf[prev.len .. prev.len + HEADER_VALUE_DELIMITER.len], HEADER_VALUE_DELIMITER);
            @memcpy(buf[prev.len + HEADER_VALUE_DELIMITER.len ..], norm_val);
            try _.set(name, buf);
        } else {
            try _.set(name, norm_val);
        }
    }

    /// Deletes a header if present.
    pub fn delete(*_, name: []const u8) {
        if (!isValidHeaderName(name)) return;
        let stack: [256]u8 = undefined;
        const norm = normalizeNameBuf(name, &stack) ?? return;
        if (kv := _.normalized.fetchRemove(norm)) {
            unsafe { _.alloc.free(kv.key); }
            unsafe { _.alloc.free(kv.value); }
        }
        if (rkv := _.raw_names.fetchRemove(norm)) {
            unsafe { _.alloc.free(rkv.key); }
            unsafe { _.alloc.free(rkv.value); }
        }
    }

    /// Returns all individual Set-Cookie header values (splitting combined cookies safely).
    pub fn getSetCookie(alloc: std.mem.Allocator): ![][]const u8 {
        const raw_cookie = (_.get("set-cookie") catch null) ?? return try unsafe { alloc.alloc([]const u8, 0) };
        if (raw_cookie.len == 0) {
            let single = try unsafe { alloc.alloc([]const u8, 1) };
            single[0] = try unsafe { alloc.dupe(u8, "") };
            return single;
        }
        const n = splitCookiesCount(raw_cookie);
        let out = try unsafe { alloc.alloc([]const u8, n) };
        let filled: usize = 0;
        errdefer {
            for (i of 0..filled) unsafe { alloc.free(out[i]); }
            unsafe { alloc.free(out); }
        }
        for (i of 0..n) {
            const part = splitCookiesGet(raw_cookie, i) ?? "";
            out[i] = try unsafe { alloc.dupe(u8, part) };
            filled += 1;
        }
        return out;
    }

    /// Returns sorted `[name, value]` entries per WHATWG Fetch sort-and-combine,
    /// expanding `set-cookie` into separate entries.
    pub fn entries(alloc: std.mem.Allocator): ![]HeaderEntry {
        let sorted_keys = ManagedVec<[]const u8>.init(alloc);
        let it = _.normalized.keyIterator();
        while (k := it.next()) {
            try sorted_keys.push(k.*);
        }
        std.mem.sort([]const u8, sorted_keys.items, {}, sortStringLessThan);

        let out = std.ArrayList(HeaderEntry).empty;
        errdefer {
            for (e of out.items) {
                unsafe { alloc.free(e.name); }
                unsafe { alloc.free(e.value); }
            }
            out.deinit(alloc);
        }

        for (name of sorted_keys.items) {
            if (std.mem.eql(u8, name, "set-cookie")) {
                const cookies = try _.getSetCookie(alloc);
                defer freeStringSlice(alloc, cookies);
                for (c of cookies) {
                    const n_dup = try unsafe { alloc.dupe(u8, name) };
                    errdefer { unsafe { alloc.free(n_dup); } }
                    const v_dup = try unsafe { alloc.dupe(u8, c) };
                    errdefer { unsafe { alloc.free(v_dup); } }
                    try out.append(alloc, HeaderEntry { name: n_dup, value: v_dup });
                }
            } else {
                const val = _.normalized.get(name) ?? "";
                const n_dup = try unsafe { alloc.dupe(u8, name) };
                errdefer { unsafe { alloc.free(n_dup); } }
                const v_dup = try unsafe { alloc.dupe(u8, val) };
                errdefer { unsafe { alloc.free(v_dup); } }
                try out.append(alloc, HeaderEntry { name: n_dup, value: v_dup });
            }
        }
        return try out.toOwnedSlice(alloc);
    }

    /// Returns sorted header names (matching `entries()`).
    pub fn keys(alloc: std.mem.Allocator): ![][]const u8 {
        const ents = try _.entries(alloc);
        defer freeEntries(alloc, ents);
        let out = try unsafe { alloc.alloc([]const u8, ents.len) };
        let filled: usize = 0;
        errdefer {
            for (i of 0..filled) unsafe { alloc.free(out[i]); }
            unsafe { alloc.free(out); }
        }
        for (i of 0..ents.len) {
            out[i] = try unsafe { alloc.dupe(u8, ents[i].name) };
            filled += 1;
        }
        return out;
    }

    /// Returns header values in sorted-key order (matching `entries()`).
    pub fn values(alloc: std.mem.Allocator): ![][]const u8 {
        const ents = try _.entries(alloc);
        defer freeEntries(alloc, ents);
        let out = try unsafe { alloc.alloc([]const u8, ents.len) };
        let filled: usize = 0;
        errdefer {
            for (i of 0..filled) unsafe { alloc.free(out[i]); }
            unsafe { alloc.free(out); }
        }
        for (i of 0..ents.len) {
            out[i] = try unsafe { alloc.dupe(u8, ents[i].value) };
            filled += 1;
        }
        return out;
    }

    /// Returns entries with their original raw (un-lowercased) header names.
    pub fn raw(alloc: std.mem.Allocator): ![]HeaderEntry {
        const ents = try _.entries(alloc);
        defer freeEntries(alloc, ents);
        let out = try unsafe { alloc.alloc(HeaderEntry, ents.len) };
        let filled: usize = 0;
        errdefer {
            for (i of 0..filled) {
                unsafe { alloc.free(out[i].name); }
                unsafe { alloc.free(out[i].value); }
            }
            unsafe { alloc.free(out); }
        }
        for (i of 0..ents.len) {
            const raw_name = _.raw_names.get(ents[i].name) ?? ents[i].name;
            const n_dup = try unsafe { alloc.dupe(u8, raw_name) };
            errdefer { unsafe { alloc.free(n_dup); } }
            const v_dup = try unsafe { alloc.dupe(u8, ents[i].value) };
            out[i] = HeaderEntry { name: n_dup, value: v_dup };
            filled += 1;
        }
        return out;
    }

    /// Invokes callback for every sorted `(value, name)` pair.
    pub fn forEach(alloc: std.mem.Allocator, ctx: (*anyopaque)?, cb: HeaderForEachFn): !void {
        const ents = try _.entries(alloc);
        defer freeEntries(alloc, ents);
        for (e of ents) {
            cb(ctx, e.value, e.name);
        }
    }
}

/// Frees a slice of `HeaderEntry` returned by `entries()`, `raw()`, or `headersToList()`.
pub fn freeEntries(alloc: std.mem.Allocator, list: []HeaderEntry) {
    for (e of list) {
        unsafe { alloc.free(e.name); }
        unsafe { alloc.free(e.value); }
    }
    unsafe { alloc.free(list); }
}

/// Frees a slice of owned strings returned by `keys()`, `values()`, or `getSetCookie()`.
pub fn freeStringSlice(alloc: std.mem.Allocator, list: [][]const u8) {
    for (s of list) {
        unsafe { alloc.free(s); }
    }
    unsafe { alloc.free(list); }
}

/// Returns all raw headers preserving original header name casing.
pub fn getRawHeaders(alloc: std.mem.Allocator, headers: *const Headers): ![]HeaderEntry {
    return try headers.raw(alloc);
}

/// Converts a `Headers` instance to a sorted list of `[name, value]` entries.
pub fn headersToList(alloc: std.mem.Allocator, headers: *const Headers): ![]HeaderEntry {
    return try headers.entries(alloc);
}

/// Converts a list of `[name, value]` entries into a new `Headers` instance.
pub fn listToHeaders(alloc: std.mem.Allocator, list: []const HeaderEntry): !Headers {
    return try Headers.fromEntries(alloc, list);
}

/// Converts a `Headers` instance to a CRLF-delimited HTTP header block string.
pub fn headersToString(alloc: std.mem.Allocator, headers: *const Headers): ![]u8 {
    const list = try headers.entries(alloc);
    defer freeEntries(alloc, list);
    let buf = OwnedBytes.init(alloc);
    for (i of 0..list.len) {
        if (i > 0) try buf.appendSlice("\r\n");
        try buf.appendSlice(list[i].name);
        try buf.appendSlice(": ");
        try buf.appendSlice(list[i].value);
    }
    return try buf.toOwnedSlice();
}

/// Parses a raw HTTP / XMLHttpRequest header string into a new `Headers` instance.
pub fn stringToHeaders(alloc: std.mem.Allocator, str: []const u8): !Headers {
    let h = Headers.init(alloc);
    errdefer h.deinit();
    const trimmed = std.mem.trim(u8, str, " \t\r\n");
    if (trimmed.len == 0) return h;

    let lines = std.mem.tokenizeAny(u8, trimmed, "\r\n");
    while (line := lines.next()) {
        const clean_line = std.mem.trim(u8, line, " \t");
        if (clean_line.len == 0) continue;
        if (colon := std.mem.indexOfScalar(u8, clean_line, ':')) {
            const name = std.mem.trim(u8, clean_line[0..colon], " \t");
            const val = std.mem.trim(u8, clean_line[colon + 1 ..], " \t");
            try h.append(name, val);
        }
    }
    return h;
}

/// Converts a `Headers` instance into a plain `StringHashMap([]u8)` object.
pub fn headersToObject(alloc: std.mem.Allocator, headers: *const Headers): !std.StringHashMap([]u8) {
    let map = std.StringHashMap([]u8).init(alloc);
    errdefer {
        let it = map.iterator();
        while (e := it.next()) {
            unsafe { alloc.free(e.key_ptr.*); }
            unsafe { alloc.free(e.value_ptr.*); }
        }
        map.deinit();
    }
    const ents = try headers.entries(alloc);
    defer freeEntries(alloc, ents);
    for (e of ents) {
        if (existing := map.getEntry(e.name)) {
            let joined = try unsafe { alloc.alloc(u8, existing.value_ptr.*.len + 2 + e.value.len) };
            @memcpy(joined[0..existing.value_ptr.*.len], existing.value_ptr.*);
            @memcpy(joined[existing.value_ptr.*.len .. existing.value_ptr.*.len + 2], ", ");
            @memcpy(joined[existing.value_ptr.*.len + 2 ..], e.value);
            unsafe { alloc.free(existing.value_ptr.*); }
            existing.value_ptr.* = joined;
        } else {
            const k = try unsafe { alloc.dupe(u8, e.name) };
            errdefer { unsafe { alloc.free(k); } }
            const v = try unsafe { alloc.dupe(u8, e.value) };
            errdefer { unsafe { alloc.free(v); } }
            try map.put(k, v);
        }
    }
    return map;
}

/// Converts a `StringHashMap([]u8)` object into a `Headers` instance.
pub fn objectToHeaders(alloc: std.mem.Allocator, obj: *const std.StringHashMap([]u8)): !Headers {
    let h = Headers.init(alloc);
    errdefer h.deinit();
    let it = obj.iterator();
    while (entry := it.next()) {
        try h.append(entry.key_ptr.*, entry.value_ptr.*);
    }
    return h;
}

/// Flattens a list of header entries into deduplicated `(name, joined_values)` pairs.
pub fn flattenHeadersList(alloc: std.mem.Allocator, list: []const HeaderEntry): ![]HeaderEntry {
    let h = try Headers.fromEntries(alloc, list);
    defer h.deinit();
    return try h.entries(alloc);
}

/// Frees a `StringHashMap([]u8)` returned by `headersToObject()`.
pub fn freeHeadersObject(alloc: std.mem.Allocator, map: *std.StringHashMap([]u8)) {
    let it = map.iterator();
    while (e := it.next()) {
        unsafe { alloc.free(e.key_ptr.*); }
        unsafe { alloc.free(e.value_ptr.*); }
    }
    map.deinit();
}
