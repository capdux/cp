import { isAlpha, isDigit, isSpace } from "cap:ascii";
import { RemedaRng } from "./math.cp";
const std = @import("std");

import { OwnedBytes } from "cap:col";

fn toLowerByte(b: u8): u8 {
    return if (b >= 'A' && b <= 'Z') b + 32 else b;
}

fn toUpperByte(b: u8): u8 {
    return if (b >= 'a' && b <= 'z') b - 32 else b;
}

fn isUpperByte(b: u8): bool {
    return b >= 'A' && b <= 'Z';
}

fn isLowerByte(b: u8): bool {
    return b >= 'a' && b <= 'z';
}

pub fn toLowerCase(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = toLowerByte(s[i]);
    }
    return out;
}

pub fn toUpperCase(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        out[i] = toUpperByte(s[i]);
    }
    return out;
}

pub fn capitalize(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, s) };
    if (out.len > 0) {
        out[0] = toUpperByte(out[0]);
    }
    return out;
}

pub fn uncapitalize(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { alloc.dupe(u8, s) };
    if (out.len > 0) {
        out[0] = toLowerByte(out[0]);
    }
    return out;
}

/// Splits a string into constituent words (camelCase, PascalCase, snake_case, kebab-case, spaces, digits).
pub fn words(alloc: std.mem.Allocator, s: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len && !(isAlpha(s[i]) || isDigit(s[i]))) : (i += 1) {}
        if (i >= s.len) break;
        const start = i;
        if (isDigit(s[i])) {
            while (i < s.len && isDigit(s[i])) : (i += 1) {}
        } else if (isUpperByte(s[i])) {
            i += 1;
            if (i < s.len && isUpperByte(s[i])) {
                // Acronym run: stop before the last uppercase followed by lowercase (e.g. HTTPServer -> HTTP, Server)
                while (i < s.len && isUpperByte(s[i])) : (i += 1) {
                    if (i + 1 < s.len && isLowerByte(s[i + 1])) {
                        break;
                    }
                }
            } else {
                while (i < s.len && isLowerByte(s[i])) : (i += 1) {}
            }
        } else {
            while (i < s.len && isLowerByte(s[i])) : (i += 1) {}
        }
        try out.append(alloc, s[start..i]);
    }
    return out.toOwnedSlice(alloc);
}

pub fn toCamelCase(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    const ws = try words(alloc, s);
    defer { unsafe { alloc.free(ws); } }
    let out = OwnedBytes.init(alloc);
    let idx: usize = 0;
    while (idx < ws.len) : (idx += 1) {
        const w = ws[idx];
        let j: usize = 0;
        while (j < w.len) : (j += 1) {
            if (idx == 0) {
                try out.appendByte(toLowerByte(w[j]));
            } else if (j == 0) {
                try out.appendByte(toUpperByte(w[j]));
            } else {
                try out.appendByte(toLowerByte(w[j]));
            }
        }
    }
    return out.toOwnedSlice();
}

pub fn toKebabCase(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    const ws = try words(alloc, s);
    defer { unsafe { alloc.free(ws); } }
    let out = OwnedBytes.init(alloc);
    let idx: usize = 0;
    while (idx < ws.len) : (idx += 1) {
        if (idx > 0) try out.appendByte('-');
        for (ch of ws[idx]) {
            try out.appendByte(toLowerByte(ch));
        }
    }
    return out.toOwnedSlice();
}

pub fn toSnakeCase(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    const ws = try words(alloc, s);
    defer { unsafe { alloc.free(ws); } }
    let out = OwnedBytes.init(alloc);
    let idx: usize = 0;
    while (idx < ws.len) : (idx += 1) {
        if (idx > 0) try out.appendByte('_');
        for (ch of ws[idx]) {
            try out.appendByte(toLowerByte(ch));
        }
    }
    return out.toOwnedSlice();
}

pub fn toTitleCase(alloc: std.mem.Allocator, s: []const u8): ![]u8 {
    const ws = try words(alloc, s);
    defer { unsafe { alloc.free(ws); } }
    let out = OwnedBytes.init(alloc);
    let idx: usize = 0;
    while (idx < ws.len) : (idx += 1) {
        if (idx > 0) try out.appendByte(' ');
        const w = ws[idx];
        let j: usize = 0;
        while (j < w.len) : (j += 1) {
            try out.appendByte(if (j == 0) toUpperByte(w[j]) else toLowerByte(w[j]));
        }
    }
    return out.toOwnedSlice();
}

pub fn startsWith(s: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, s, prefix);
}

pub fn endsWith(s: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, s, suffix);
}

pub fn sliceString(s: []const u8, start_idx: isize, end_idx: isize?): []const u8 {
    const slen: isize = @intCast(s.len);
    let st = if (start_idx < 0) slen + start_idx else start_idx;
    if (st < 0) st = 0;
    if (st > slen) st = slen;
    let en: isize = slen;
    if (e := end_idx) {
        en = if (e < 0) slen + e else e;
    }
    if (en < st) en = st;
    if (en > slen) en = slen;
    return s[@intCast(st)..@intCast(en)];
}

pub fn split(alloc: std.mem.Allocator, s: []const u8, sep: []const u8, limit: usize?): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    if (lim := limit) {
        if (lim == 0) return out.toOwnedSlice(alloc);
    }
    if (sep.len == 0) {
        let i: usize = 0;
        while (i < s.len) : (i += 1) {
            if (lim := limit) {
                if (out.items.len >= lim) break;
            }
            try out.append(alloc, s[i .. i + 1]);
        }
        return out.toOwnedSlice(alloc);
    }
    let pos: usize = 0;
    while (pos <= s.len) {
        if (lim := limit) {
            if (out.items.len >= lim) break;
        }
        if (found := std.mem.indexOfPos(u8, s, pos, sep)) {
            try out.append(alloc, s[pos..found]);
            pos = found + sep.len;
        } else {
            try out.append(alloc, s[pos..]);
            break;
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn joinStr(alloc: std.mem.Allocator, parts: []const []const u8, glue: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (i > 0) try out.appendSlice(glue);
        try out.appendSlice(parts[i]);
    }
    return out.toOwnedSlice();
}

pub struct TruncateOptions {
    omission: []const u8 = "...",
    separator: []const u8 = "",
}

pub fn truncate(alloc: std.mem.Allocator, s: []const u8, max_len: usize, opts: TruncateOptions): ![]u8 {
    if (s.len <= max_len) return unsafe { alloc.dupe(u8, s) };
    if (max_len <= opts.omission.len) return unsafe { alloc.dupe(u8, opts.omission[0..max_len]) };
    let cut = max_len - opts.omission.len;
    if (opts.separator.len > 0) {
        if (last_sep := std.mem.lastIndexOf(u8, s[0..cut], opts.separator)) {
            cut = last_sep;
        }
    }
    let out = OwnedBytes.init(alloc);
    try out.appendSlice(s[0..cut]);
    try out.appendSlice(opts.omission);
    return out.toOwnedSlice();
}

pub const ALPHANUMERIC_CHARS: []const u8 = "0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz";

pub fn randomString(alloc: std.mem.Allocator, rng: *RemedaRng, len: usize): ![]u8 {
    let out = try unsafe { alloc.alloc(u8, len) };
    let i: usize = 0;
    while (i < len) : (i += 1) {
        const idx: usize = @intCast(rng.nextU64() % ALPHANUMERIC_CHARS.len);
        out[i] = ALPHANUMERIC_CHARS[idx];
    }
    return out;
}

/// Converts a property path string like `"a.b[0].c"` into path segments `["a", "b", "0", "c"]`.
pub fn stringToPath(alloc: std.mem.Allocator, path: []const u8): ![][]const u8 {
    let out: std.ArrayList([]const u8) = .empty;
    let i: usize = 0;
    while (i < path.len) {
        if (path[i] == '.' || path[i] == ']') {
            i += 1;
            continue;
        }
        if (path[i] == '[') {
            i += 1;
            if (i < path.len && (path[i] == '\'' || path[i] == '"')) {
                const q = path[i];
                i += 1;
                const start = i;
                while (i < path.len && path[i] != q) : (i += 1) {}
                try out.append(alloc, path[start..i]);
                if (i < path.len) i += 1;
            } else {
                const start = i;
                while (i < path.len && path[i] != ']') : (i += 1) {}
                try out.append(alloc, path[start..i]);
            }
            continue;
        }
        const start = i;
        while (i < path.len && path[i] != '.' && path[i] != '[') : (i += 1) {}
        if (i > start) {
            try out.append(alloc, path[start..i]);
        }
    }
    return out.toOwnedSlice(alloc);
}

pub fn isEmptyStr(s: []const u8): bool {
    return s.len == 0;
}

pub fn isBlankStr(s: []const u8): bool {
    for (ch of s) {
        if (!isSpace(ch)) return false;
    }
    return true;
}
