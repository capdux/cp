const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";

pub struct HeaderEntry {
    name: string,
    values: std.ArrayListUnmanaged(string) = .empty,
}

pub struct HeaderPair {
    name: string,
    value: string,
}

pub struct Headers {
    entries: std.ArrayListUnmanaged(HeaderEntry) = .empty,
}

pub fn isValidHeaderName(name: string): bool {
    if (name.len == 0) return false;
    for (ch of name) {
        const ok = (ch >= 'a' && ch <= 'z') ||
            (ch >= 'A' && ch <= 'Z') ||
            (ch >= '0' && ch <= '9') ||
            ch == '!' || ch == '#' || ch == '$' || ch == '%' || ch == '&' ||
            ch == '\'' || ch == '*' || ch == '+' || ch == '-' || ch == '.' ||
            ch == '^' || ch == '_' || ch == '`' || ch == '|' || ch == '~';
        if (!ok) return false;
    }
    return true;
}

pub fn isValidHeaderValue(value: string): bool {
    for (ch of value) {
        if (ch != '\t' && ch < 0x20) return false;
        if (ch == 0x7f) return false;
    }
    return true;
}

pub fn validateHeaderName(name: string): !void {
    if (!isValidHeaderName(name)) return error.InvalidHeaderName;
}

pub fn validateHeaderValue(value: string): !void {
    if (!isValidHeaderValue(value)) return error.InvalidHeaderValue;
}

pub fn headersNew(): Headers {
    return Headers { entries: .empty };
}

pub fn headersDeinit(h: *Headers, allocator: std.mem.Allocator) {
    for (*entry of h.entries.items) {
        unsafe { allocator.free(entry.name); }
        for (v of entry.values.items) {
            unsafe { allocator.free(v); }
        }
        entry.values.deinit(allocator);
    }
    h.entries.deinit(allocator);
}

fn findHeaderIndex(h: *const Headers, name: string): usize? {
    let i: usize = 0;
    while (i < h.entries.items.len) {
        if (eqIgnoreCase(h.entries.items[i].name, name)) return i;
        i += 1;
    }
    return null;
}

pub fn headersAppend(h: *Headers, allocator: std.mem.Allocator, name: string, value: string): !void {
    try validateHeaderName(name);
    try validateHeaderValue(value);
    const valCopy = try unsafe { allocator.dupe(u8, value) };
    errdefer { unsafe { allocator.free(valCopy); } }
    if (idx := findHeaderIndex(h, name)) {
        try h.entries.items[idx].values.append(allocator, valCopy);
        return;
    }
    const nameCopy = try unsafe { allocator.dupe(u8, name) };
    errdefer { unsafe { allocator.free(nameCopy); } }
    let entry = HeaderEntry { name: nameCopy, values: .empty };
    try entry.values.append(allocator, valCopy);
    try h.entries.append(allocator, entry);
}

pub fn headersSet(h: *Headers, allocator: std.mem.Allocator, name: string, value: string): !void {
    try validateHeaderName(name);
    try validateHeaderValue(value);
    const valCopy = try unsafe { allocator.dupe(u8, value) };
    errdefer { unsafe { allocator.free(valCopy); } }
    if (idx := findHeaderIndex(h, name)) {
        for (v of h.entries.items[idx].values.items) {
            unsafe { allocator.free(v); }
        }
        h.entries.items[idx].values.clearRetainingCapacity();
        try h.entries.items[idx].values.append(allocator, valCopy);
        return;
    }
    const nameCopy = try unsafe { allocator.dupe(u8, name) };
    errdefer { unsafe { allocator.free(nameCopy); } }
    let entry = HeaderEntry { name: nameCopy, values: .empty };
    try entry.values.append(allocator, valCopy);
    try h.entries.append(allocator, entry);
}

pub fn headersHas(h: *const Headers, name: string): !bool {
    try validateHeaderName(name);
    return findHeaderIndex(h, name) != null;
}

pub fn headersDelete(h: *Headers, allocator: std.mem.Allocator, name: string): !void {
    try validateHeaderName(name);
    if (idx := findHeaderIndex(h, name)) {
        let removed = h.entries.orderedRemove(idx);
        unsafe { allocator.free(removed.name); }
        for (v of removed.values.items) {
            unsafe { allocator.free(v); }
        }
        removed.values.deinit(allocator);
    }
}

pub fn headersGet(h: *const Headers, allocator: std.mem.Allocator, name: string): !string? {
    try validateHeaderName(name);
    const idx = findHeaderIndex(h, name) orelse return null;
    const vals = h.entries.items[idx].values.items;
    if (vals.len == 0) return null;
    let out = OwnedBytes.init(allocator);
    let i: usize = 0;
    while (i < vals.len) {
        if (i > 0) try out.appendSlice(", ");
        try out.appendSlice(vals[i]);
        i += 1;
    }
    return try out.toOwnedSlice();
}

pub fn headersGetRaw(h: *const Headers, name: string): []const string {
    const idx = findHeaderIndex(h, name) orelse return &.{};
    return h.entries.items[idx].values.items;
}

pub fn headersClone(h: *const Headers, allocator: std.mem.Allocator): !Headers {
    let copy = headersNew();
    errdefer headersDeinit(&copy, allocator);
    for (entry of h.entries.items) {
        for (val of entry.values.items) {
            try headersAppend(&copy, allocator, entry.name, val);
        }
    }
    return copy;
}

pub fn headersFromPairs(allocator: std.mem.Allocator, pairs: []const HeaderPair): !Headers {
    let h = headersNew();
    errdefer headersDeinit(&h, allocator);
    for (p of pairs) {
        try headersAppend(&h, allocator, p.name, p.value);
    }
    return h;
}

pub fn createHeadersLenient(allocator: std.mem.Allocator, pairs: []const HeaderPair): !Headers {
    let h = headersNew();
    errdefer headersDeinit(&h, allocator);
    for (p of pairs) {
        if (isValidHeaderName(p.name) && isValidHeaderValue(p.value)) {
            try headersAppend(&h, allocator, p.name, p.value);
        }
    }
    return h;
}

pub fn headersCount(h: *const Headers): usize {
    return h.entries.items.len;
}

fn toLowerDup(allocator: std.mem.Allocator, s: string): !string {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        out[i] = if (ch >= 'A' && ch <= 'Z') ch + 32 else ch;
        i += 1;
    }
    return out;
}

pub fn exportNodeCompatibleHeaders(h: *const Headers, allocator: std.mem.Allocator): ![]HeaderPair {
    let out = std.ArrayListUnmanaged(HeaderPair).empty;
    errdefer {
        for (p of out.items) {
            unsafe { allocator.free(p.name); }
            unsafe { allocator.free(p.value); }
        }
        out.deinit(allocator);
    }
    for (entry of h.entries.items) {
        const lname = try toLowerDup(allocator, entry.name);
        errdefer { unsafe { allocator.free(lname); } }
        let joined = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < entry.values.items.len) {
            if (i > 0) try joined.appendSlice(", ");
            try joined.appendSlice(entry.values.items[i]);
            i += 1;
        }
        try out.append(allocator, HeaderPair {
            name: lname,
            value: try joined.toOwnedSlice(),
        });
    }
    return try out.toOwnedSlice(allocator);
}

pub fn freeHeaderPairs(allocator: std.mem.Allocator, pairs: []HeaderPair) {
    for (p of pairs) {
        unsafe { allocator.free(p.name); }
        unsafe { allocator.free(p.value); }
    }
    unsafe { allocator.free(pairs); }
}
