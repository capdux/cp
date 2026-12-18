// Source: npm/glob-to-regex.js@1.3.1 (https://github.com/streamich/glob-to-regex, Apache-2.0) | Upstream LOC: 455 -> CP LOC: 501 (110.1%)
const std = @import("std");
import { strEq, isAlpha, isDigit } from "cap:ascii";
import { indexOfBytes, findByteInBytes } from "cap:bin";

const NODOT = "(?!\\.)";
const STAR = "[^/]*";
const GLOBSTAR_NODOT = "[^/]*(?:/(?!\\.)[^/]*)*";

pub struct ToRegexOptions {
    pub extglob: bool = false,
    pub dot: bool = true,
    pub nocase: bool = false,
}

pub struct RegexPattern {
    pub source: []u8,
    pub flags: []const u8,
    pub fn deinit(*_, alloc: std.mem.Allocator) { alloc.free(_.source); }
}

pub struct RegExpLiteral {
    pub expr: []const u8,
    pub flags: []const u8,
}

fn appendLiteral(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ch: u8): !void {
    switch (ch) {
        '$', '*', '?', '[', '(', ')', '+', '.', '\\', ']', '^', '{', '|', '}' => {
            try out.append(alloc, '\\');
            try out.append(alloc, ch);
        },
        else => try out.append(alloc, ch),
    }
}

pub fn posixClass(name: []const u8): ([]const u8)? {
    if (strEq(name, "alnum")) return "0-9A-Za-z";
    if (strEq(name, "alpha")) return "A-Za-z";
    if (strEq(name, "ascii")) return "\\x00-\\x7f";
    if (strEq(name, "blank")) return " \\t";
    if (strEq(name, "cntrl")) return "\\x00-\\x1f\\x7f";
    if (strEq(name, "digit")) return "0-9";
    if (strEq(name, "graph")) return "\\x21-\\x7e";
    if (strEq(name, "lower")) return "a-z";
    if (strEq(name, "print")) return "\\x20-\\x7e";
    if (strEq(name, "punct")) return "\\x21-\\x2f\\x3a-\\x40\\x5b-\\x60\\x7b-\\x7e";
    if (strEq(name, "space")) return " \\t\\r\\n\\v\\f";
    if (strEq(name, "upper")) return "A-Z";
    if (strEq(name, "word")) return "0-9A-Za-z_";
    if (strEq(name, "xdigit")) return "0-9A-Fa-f";
    return null;
}

fn classEnd(pattern: []const u8, i: usize): usize? {
    let j = i + 1;
    if (j < pattern.len && (pattern[j] == '!' || pattern[j] == '^')) j += 1;
    if (j < pattern.len && pattern[j] == ']') j += 1;
    while (j < pattern.len) {
        if (pattern[j] == ']') return j + 1;
        if (pattern[j] == '[' && j + 1 < pattern.len && pattern[j + 1] == ':') {
            if (close := indexOfBytes(pattern, ":]", j + 2)) { j = close + 2; continue; }
        }
        j += 1;
    }
    return null;
}

fn appendMember(alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), ch: u8): !void {
    if (ch == ']' || ch == '\\' || ch == '[' || ch == '^' || ch == '-') try out.append(alloc, '\\');
    try out.append(alloc, ch);
}

fn classSource(alloc: std.mem.Allocator, pattern: []const u8, i: usize, end: usize): ![]u8 {
    const last = end - 1;
    let j = i + 1;
    let body: std.ArrayListUnmanaged(u8) = .empty;
    defer body.deinit(alloc);
    let members: usize = 0;
    const negate = j < last && (pattern[j] == '!' || pattern[j] == '^');
    if (negate) j += 1;
    while (j < last) {
        if (pattern[j] == '[' && j + 1 < last && pattern[j + 1] == ':') {
            if (close := indexOfBytes(pattern, ":]", j + 2)) {
                if (close < last) {
                    if (cls := posixClass(pattern[j + 2 .. close])) {
                        try body.appendSlice(alloc, cls);
                        members += 2;
                        j = close + 2;
                        continue;
                    }
                }
            }
        }
        if (j + 2 < last && pattern[j + 1] == '-') {
            if (pattern[j + 2] >= pattern[j]) {
                try appendMember(alloc, &body, pattern[j]);
                try body.append(alloc, '-');
                try appendMember(alloc, &body, pattern[j + 2]);
                members += 2;
            }
            j += 3;
            continue;
        }
        try appendMember(alloc, &body, pattern[j]);
        members += 1;
        j += 1;
    }
    if (!negate && members == 1) {
        let single: std.ArrayListUnmanaged(u8) = .empty;
        errdefer single.deinit(alloc);
        try appendLiteral(alloc, &single, pattern[last - 1]);
        return try single.toOwnedSlice(alloc);
    }
    if (members == 0) return try alloc.dupe(u8, if (negate) "[^/]" else "[]");
    let res: std.ArrayListUnmanaged(u8) = .empty;
    errdefer res.deinit(alloc);
    try res.appendSlice(alloc, if (negate) "[^" else "[");
    try res.appendSlice(alloc, body.items);
    try res.append(alloc, ']');
    return try res.toOwnedSlice(alloc);
}

fn groupEnd(pattern: []const u8, start_i: usize): usize? {
    let i = start_i;
    let depth: usize = 1;
    while (i < pattern.len) {
        const code = pattern[i];
        if (code == '[') {
            if (end := classEnd(pattern, i)) { i = end; continue; }
        } else if (code == '(') {
            depth += 1;
        } else if (code == ')') {
            depth -= 1;
            if (depth == 0) return i + 1;
        }
        i += 1;
    }
    return null;
}

fn splitAlts(alloc: std.mem.Allocator, body: []const u8): ![][]const u8 {
    let alts: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer alts.deinit(alloc);
    let depth: usize = 0;
    let start_idx: usize = 0;
    let i: usize = 0;
    while (i < body.len) {
        const code = body[i];
        if (code == '[') {
            if (end := classEnd(body, i)) { i = end; continue; }
        } else if (code == '(') {
            depth += 1;
        } else if (code == ')') {
            if (depth > 0) depth -= 1;
        } else if (code == '|' && depth == 0) {
            try alts.append(alloc, body[start_idx..i]);
            start_idx = i + 1;
        }
        i += 1;
    }
    try alts.append(alloc, body[start_idx..]);
    return try alts.toOwnedSlice(alloc);
}

fn isExtglobPrefix(code: u8): bool {
    return code == '?' || code == '*' || code == '+' || code == '@' || code == '!';
}

fn altsSource(alloc: std.mem.Allocator, alts: []const []const u8, extglob: bool, nodot: bool, tail: []const u8, seg_start: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    for (i of 0..alts.len) {
        if (i > 0) try out.append(alloc, '|');
        const part = try compile(alloc, alts[i], extglob, nodot, tail, seg_start);
        defer alloc.free(part);
        try out.appendSlice(alloc, part);
    }
    return try out.toOwnedSlice(alloc);
}

fn extglobSource(alloc: std.mem.Allocator, kind: u8, alts: []const []const u8, extglob: bool, nodot: bool, tail: []const u8, seg_start: bool): ![]u8 {
    const guard: []const u8 = if (nodot && seg_start) NODOT else "";
    const body = try altsSource(alloc, alts, extglob, nodot, tail, seg_start);
    defer alloc.free(body);
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    if (kind == '?' || kind == '@') {
        try out.appendSlice(alloc, "(?:");
        try out.appendSlice(alloc, body);
        try out.appendSlice(alloc, if (kind == '?') ")?" else ")");
        return try out.toOwnedSlice(alloc);
    }
    if (kind == '!') {
        if (alts.len == 1 && alts[0].len == 0) {
            try out.appendSlice(alloc, guard);
            try out.appendSlice(alloc, "[^/]+");
            return try out.toOwnedSlice(alloc);
        }
        try out.appendSlice(alloc, "(?!(?:");
        try out.appendSlice(alloc, body);
        try out.append(alloc, ')');
        try out.appendSlice(alloc, tail);
        try out.appendSlice(alloc, "$)");
        try out.appendSlice(alloc, guard);
        try out.appendSlice(alloc, STAR);
        return try out.toOwnedSlice(alloc);
    }
    let owned_more: ([]u8)? = null;
    defer if (m := owned_more) { alloc.free(m); }
    const more: []const u8 = if (guard.len > 0) blk: {
        owned_more = try altsSource(alloc, alts, extglob, nodot, tail, false);
        break :blk owned_more.?;
    } else body;
    if (strEq(more, body)) {
        try out.appendSlice(alloc, "(?:");
        try out.appendSlice(alloc, body);
        try out.appendSlice(alloc, if (kind == '*') ")*" else ")+");
        return try out.toOwnedSlice(alloc);
    }
    if (kind == '*') try out.appendSlice(alloc, "(?:");
    try out.appendSlice(alloc, "(?:");
    try out.appendSlice(alloc, body);
    try out.appendSlice(alloc, ")(?:");
    try out.appendSlice(alloc, more);
    try out.appendSlice(alloc, ")*");
    if (kind == '*') try out.appendSlice(alloc, ")?");
    return try out.toOwnedSlice(alloc);
}

fn compile(alloc: std.mem.Allocator, pattern: []const u8, extglob: bool, nodot: bool, tail: []const u8, seg_start: bool): ![]u8 {
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    let i: usize = 0;
    let start = seg_start;
    while (i < pattern.len) {
        const code = pattern[i];
        if (extglob && i + 1 < pattern.len && pattern[i + 1] == '(' && isExtglobPrefix(code)) {
            if (end := groupEnd(pattern, i + 2)) {
                const after = try compile(alloc, pattern[end..], extglob, nodot, tail, false);
                defer alloc.free(after);
                const alts = try splitAlts(alloc, pattern[i + 2 .. end - 1]);
                defer alloc.free(alts);
                let combined_tail: std.ArrayListUnmanaged(u8) = .empty;
                defer combined_tail.deinit(alloc);
                try combined_tail.appendSlice(alloc, after);
                try combined_tail.appendSlice(alloc, tail);
                const eg = try extglobSource(alloc, code, alts, extglob, nodot, combined_tail.items, start);
                defer alloc.free(eg);
                try out.appendSlice(alloc, eg);
                try out.appendSlice(alloc, after);
                return try out.toOwnedSlice(alloc);
            }
        }
        const at_start = start;
        const guard: []const u8 = if (nodot && at_start) NODOT else "";
        start = false;
        switch (code) {
            '*' => {
                let j = i + 1;
                while (j < pattern.len && pattern[j] == '*') j += 1;
                if (j == i + 1) {
                    const whole = at_start && (j == pattern.len || pattern[j] == '/');
                    try out.appendSlice(alloc, guard);
                    try out.appendSlice(alloc, if (whole) "[^/]+" else STAR);
                    i = j;
                    continue;
                }
                let slash = j < pattern.len && pattern[j] == '/';
                while (slash) {
                    let k = j + 1;
                    if (k + 1 >= pattern.len || pattern[k] != '*' || pattern[k + 1] != '*') break;
                    k += 2;
                    while (k < pattern.len && pattern[k] == '*') k += 1;
                    if (k == pattern.len) { j = k; slash = false; }
                    else if (pattern[k] == '/') { j = k; }
                    else break;
                }
                if (slash) {
                    if (nodot) {
                        try out.appendSlice(alloc, "(?:");
                        try out.appendSlice(alloc, guard);
                        try out.appendSlice(alloc, GLOBSTAR_NODOT);
                        try out.appendSlice(alloc, "/)?");
                    } else try out.appendSlice(alloc, "(?:.*/)?");
                    j += 1;
                    start = true;
                } else if (nodot) {
                    try out.appendSlice(alloc, guard);
                    try out.appendSlice(alloc, GLOBSTAR_NODOT);
                } else try out.appendSlice(alloc, ".*");
                i = j;
            },
            '?' => { try out.appendSlice(alloc, guard); try out.appendSlice(alloc, "[^/]"); i += 1; },
            '[' => {
                if (end := classEnd(pattern, i)) {
                    const cls = try classSource(alloc, pattern, i, end);
                    defer alloc.free(cls);
                    if (cls.len > 0 && cls[0] == '[') try out.appendSlice(alloc, guard);
                    try out.appendSlice(alloc, cls);
                    i = end;
                } else { try out.appendSlice(alloc, "\\["); i += 1; }
            },
            '/' => { try out.append(alloc, '/'); i += 1; start = true; },
            else => { try appendLiteral(alloc, &out, code); i += 1; },
        }
    }
    return try out.toOwnedSlice(alloc);
}

fn closingBrace(pattern: []const u8, open: usize): usize? {
    let depth: usize = 0;
    for (i of open..pattern.len) {
        if (pattern[i] == '{') depth += 1
        else if (pattern[i] == '}') { depth -= 1; if (depth == 0) return i; }
    }
    return null;
}

fn commaSplit(alloc: std.mem.Allocator, body: []const u8): !([][]const u8)? {
    let parts: std.ArrayListUnmanaged([]const u8) = .empty;
    errdefer parts.deinit(alloc);
    let depth: usize = 0;
    let start_idx: usize = 0;
    for (i of 0..body.len) {
        if (body[i] == '{') depth += 1
        else if (body[i] == '}') { if (depth > 0) depth -= 1; }
        else if (body[i] == ',' && depth == 0) {
            try parts.append(alloc, body[start_idx..i]);
            start_idx = i + 1;
        }
    }
    if (parts.items.len == 0) { parts.deinit(alloc); return null; }
    try parts.append(alloc, body[start_idx..]);
    return try parts.toOwnedSlice(alloc);
}

fn isPaddedInt(s: []const u8): bool {
    return (s.len >= 2 && s[0] == '0' && isDigit(s[1])) || (s.len >= 3 && s[0] == '-' && s[1] == '0' && isDigit(s[2]));
}

fn rangeOf(alloc: std.mem.Allocator, body: []const u8, max: usize): !([][]u8)? {
    const d1 = indexOfBytes(body, "..", 0) ?? return null;
    const p1 = body[0..d1];
    const rest = body[d1 + 2 ..];
    let p2: []const u8 = rest;
    let p3: ([]const u8)? = null;
    if (d2 := indexOfBytes(rest, "..", 0)) { p2 = rest[0..d2]; p3 = rest[d2 + 2 ..]; }
    if (p1.len == 0 || p2.len == 0) return null;

    let step_val: i64 = 1;
    if (s3 := p3) {
        const parsed = std.fmt.parseInt(i64, s3, 10) catch return null;
        step_val = if (parsed < 0) -parsed else parsed;
        if (step_val == 0) step_val = 1;
    }

    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer { for (item of out.items) alloc.free(item); out.deinit(alloc); }

    if (p1.len == 1 && p2.len == 1 && isAlpha(p1[0]) && isAlpha(p2[0])) {
        const lo: i64 = @intCast(p1[0]);
        const hi: i64 = @intCast(p2[0]);
        const dir: i64 = if (lo <= hi) step_val else -step_val;
        let n = lo;
        while ((if (dir > 0) n <= hi else n >= hi) && out.items.len < max) {
            let ch_buf = try alloc.alloc(u8, 1);
            ch_buf[0] = @intCast(n);
            try out.append(alloc, ch_buf);
            n += dir;
        }
        return try out.toOwnedSlice(alloc);
    }

    const lo = std.fmt.parseInt(i64, p1, 10) catch return null;
    const hi = std.fmt.parseInt(i64, p2, 10) catch return null;
    const width: usize = if (isPaddedInt(p1) || isPaddedInt(p2)) @max(p1.len, p2.len) else 0;
    const dir: i64 = if (lo <= hi) step_val else -step_val;
    let n = lo;
    while ((if (dir > 0) n <= hi else n >= hi) && out.items.len < max) {
        let tmp: [32]u8 = undefined;
        const raw = std.fmt.bufPrint(&tmp, "{d}", .{n}) catch unreachable;
        if (width > raw.len) {
            const need = width - raw.len;
            let buf = try alloc.alloc(u8, width);
            if (n < 0) {
                buf[0] = '-';
                @memset(buf[1 .. 1 + need], '0');
                @memcpy(buf[1 + need ..], raw[1..]);
            } else {
                @memset(buf[0..need], '0');
                @memcpy(buf[need..], raw);
            }
            try out.append(alloc, buf);
        } else try out.append(alloc, try alloc.dupe(u8, raw));
        n += dir;
    }
    return try out.toOwnedSlice(alloc);
}

fn freeStringList(alloc: std.mem.Allocator, list: [][]u8) {
    for (item of list) alloc.free(item);
    alloc.free(list);
}

fn expandInto(alloc: std.mem.Allocator, pattern: []const u8, out: *std.ArrayListUnmanaged([]u8), max: usize): !void {
    let search_pos: usize = 0;
    while (open := findByteInBytes(pattern, '{', search_pos)) {
        search_pos = open + 1;
        const close = closingBrace(pattern, open) ?? continue;
        const body = pattern[open + 1 .. close];
        const comma_alts = try commaSplit(alloc, body);
        let range_alts: ([][]u8)? = null;
        if (comma_alts == null) range_alts = try rangeOf(alloc, body, max);
        if (comma_alts == null && range_alts == null) continue;
        defer if (ca := comma_alts) { alloc.free(ca); }
        defer if (ra := range_alts) { freeStringList(alloc, ra); }

        const prefix = pattern[0..open];
        const suffixes = try expandBraces(alloc, pattern[close + 1 ..], max);
        defer freeStringList(alloc, suffixes);

        const alt_count = if (comma_alts != null) comma_alts.?.len else range_alts.?.len;
        for (i of 0..alt_count) {
            const alt_str: []const u8 = if (comma_alts != null) comma_alts.?[i] else range_alts.?[i];
            const heads = try expandBraces(alloc, alt_str, max);
            defer freeStringList(alloc, heads);
            for (h of heads) {
                for (suf of suffixes) {
                    if (out.items.len >= max) return;
                    const item = try alloc.alloc(u8, prefix.len + h.len + suf.len);
                    @memcpy(item[0..prefix.len], prefix);
                    @memcpy(item[prefix.len .. prefix.len + h.len], h);
                    @memcpy(item[prefix.len + h.len ..], suf);
                    try out.append(alloc, item);
                }
            }
        }
        return;
    }
    if (out.items.len < max) try out.append(alloc, try alloc.dupe(u8, pattern));
}

pub fn expandBraces(alloc: std.mem.Allocator, pattern: []const u8, max: usize): ![][]u8 {
    let out: std.ArrayListUnmanaged([]u8) = .empty;
    errdefer { for (item of out.items) alloc.free(item); out.deinit(alloc); }
    try expandInto(alloc, pattern, &out, max);
    return try out.toOwnedSlice(alloc);
}

pub fn toRegex(alloc: std.mem.Allocator, pattern: []const u8, opts: ToRegexOptions): !RegexPattern {
    const extglob = opts.extglob;
    const nodot = !opts.dot;
    let body: []u8 = undefined;
    if (findByteInBytes(pattern, '{', 0) == null) {
        body = try compile(alloc, pattern, extglob, nodot, "", true);
    } else {
        const expanded = try expandBraces(alloc, pattern, 100000);
        defer freeStringList(alloc, expanded);
        if (expanded.len == 1) {
            body = try compile(alloc, expanded[0], extglob, nodot, "", true);
        } else {
            let buf: std.ArrayListUnmanaged(u8) = .empty;
            errdefer buf.deinit(alloc);
            try buf.appendSlice(alloc, "(?:");
            let seen_count: usize = 0;
            for (i of 0..expanded.len) {
                let dup = false;
                for (j of 0..i) { if (strEq(expanded[j], expanded[i])) { dup = true; break; } }
                if (dup) continue;
                if (seen_count > 0) try buf.append(alloc, '|');
                seen_count += 1;
                const part = try compile(alloc, expanded[i], extglob, nodot, "", true);
                defer alloc.free(part);
                try buf.appendSlice(alloc, part);
            }
            try buf.append(alloc, ')');
            body = try buf.toOwnedSlice(alloc);
        }
    }
    defer alloc.free(body);

    let wrapped = try alloc.alloc(u8, body.len + 2);
    wrapped[0] = '^';
    @memcpy(wrapped[1 .. 1 + body.len], body);
    wrapped[1 + body.len] = '$';
    return RegexPattern { source: wrapped, flags: if (opts.nocase) "i" else "" };
}

pub fn parseRegExpLiteral(pat: []const u8): RegExpLiteral? {
    if (pat.len < 3 || pat[0] != '/') return null;
    let last_slash: usize = 0;
    for (i of 1..pat.len) { if (pat[i] == '/') last_slash = i; }
    if (last_slash <= 1 || last_slash - 1 > 4096) return null;
    const flags = pat[last_slash + 1 ..];
    if (flags.len > 6) return null;
    for (c of flags) {
        if (!(c == 'g' || c == 'i' || c == 'm' || c == 's' || c == 'u' || c == 'y')) return null;
    }
    return RegExpLiteral { expr: pat[1..last_slash], flags: flags };
}
