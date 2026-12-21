// jju/src/stringify.cp — JSON5 / CJSON / JSON formatter & stringifier
const std = @import("std");
import { ManagedVec } from "cap:col";

import { isDigit, hexCharLower } from "cap:ascii";
import { isLineTerminator, isIdentifierStart, isIdentifierPart, decodeAt } from "./unicode.cp";
import { ParseMode } from "./parse.cp";

pub type KeyCompareFn = *const fn (a: string, b: string) i32;

pub struct StringifyOptions {
    indent: string? = "\t";
    quote: u8 = '\'';
    quote_keys: bool = false;
    no_trailing_comma: bool = false;
    ascii: bool = false;
    mode: ParseMode = .json5;
    sort_keys: bool = false;
    sort_keys_fn: KeyCompareFn? = null;
    replacer_keys: []const string = &.{};
    prefix: string = "";
    stringify_key_only: bool = false;
    split_min: usize = 50;
    split_max: usize = 70;
}

fn isEscapable(cp: u32): bool {
    if (cp <= 0x1F || (cp >= 0x7F && cp <= 0x9F)) return true;
    if (cp == 0x00AD || (cp >= 0x0600 && cp <= 0x0604) || cp == 0x070F) return true;
    if (cp == 0x17B4 || cp == 0x17B5 || (cp >= 0x200C && cp <= 0x200F)) return true;
    if ((cp >= 0x2028 && cp <= 0x202F) || (cp >= 0x2060 && cp <= 0x206F)) return true;
    return cp == 0xFEFF || (cp >= 0xFFF0 && cp <= 0xFFFF);
}

fn appendHex2(allocator: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): !void {
    try out.append(allocator, hexCharLower(@intCast((v >> 4) & 0xF)));
    try out.append(allocator, hexCharLower(@intCast(v & 0xF)));
}

fn appendHex4(allocator: std.mem.Allocator, out: *std.ArrayList(u8), v: u32): !void {
    try out.append(allocator, hexCharLower(@intCast((v >> 12) & 0xF)));
    try out.append(allocator, hexCharLower(@intCast((v >> 8) & 0xF)));
    try out.append(allocator, hexCharLower(@intCast((v >> 4) & 0xF)));
    try out.append(allocator, hexCharLower(@intCast(v & 0xF)));
}

fn isNonNegativeNumericKey(key: string): bool {
    if (key.len == 0) return false;
    if (key.len == 1 && key[0] == '0') return true;
    if (key[0] < '1' || key[0] > '9') return false;
    for (i of 1..key.len) {
        if (!isDigit(key[i])) return false;
    }
    return true;
}

pub fn stringifyString(allocator: std.mem.Allocator, s: string, options: StringifyOptions): ![]u8 {
    const json5 = options.mode == .json5;
    const quote = options.quote;
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, quote);

    let i: usize = 0;
    while (i < s.len) {
        const ch = decodeAt(s, i);
        const cp = ch.cp;
        if (cp < 0x10) {
            if (cp == 0 && json5) {
                try out.appendSlice(allocator, "\\0");
            } else if (cp == 8) {
                try out.appendSlice(allocator, "\\b");
            } else if (cp == 9) {
                try out.appendSlice(allocator, "\\t");
            } else if (cp == 10) {
                try out.appendSlice(allocator, "\\n");
            } else if (cp == 11 && json5) {
                try out.appendSlice(allocator, "\\v");
            } else if (cp == 12) {
                try out.appendSlice(allocator, "\\f");
            } else if (cp == 13) {
                try out.appendSlice(allocator, "\\r");
            } else if (json5) {
                try out.appendSlice(allocator, "\\x");
                try appendHex2(allocator, &out, cp);
            } else {
                try out.appendSlice(allocator, "\\u");
                try appendHex4(allocator, &out, cp);
            }
        } else if (cp < 0x20) {
            if (json5) {
                try out.appendSlice(allocator, "\\x");
                try appendHex2(allocator, &out, cp);
            } else {
                try out.appendSlice(allocator, "\\u");
                try appendHex4(allocator, &out, cp);
            }
        } else if (cp < 0x80) {
            const b: u8 = @intCast(cp);
            if (b == '/' && i > 0 && s[i - 1] == '<') {
                try out.appendSlice(allocator, "\\/");
            } else if (b == '\\') {
                try out.appendSlice(allocator, "\\\\");
            } else if (b == quote) {
                try out.append(allocator, '\\');
                try out.append(allocator, quote);
            } else {
                try out.append(allocator, b);
            }
        } else if (options.ascii || isLineTerminator(cp) || isEscapable(cp)) {
            if (cp < 0x100 && json5) {
                try out.appendSlice(allocator, "\\x");
                try appendHex2(allocator, &out, cp);
            } else if (cp < 0x10000) {
                try out.appendSlice(allocator, "\\u");
                try appendHex4(allocator, &out, cp);
            } else {
                const adj = cp - 0x10000;
                const hi = 0xD800 + (adj >> 10);
                const lo = 0xDC00 + (adj & 0x3FF);
                try out.appendSlice(allocator, "\\u");
                try appendHex4(allocator, &out, hi);
                try out.appendSlice(allocator, "\\u");
                try appendHex4(allocator, &out, lo);
            }
        } else {
            try out.appendSlice(allocator, s[i .. i + ch.len]);
        }
        i += ch.len;
    }

    try out.append(allocator, quote);
    return try out.toOwnedSlice(allocator);
}

pub fn stringifyKey(allocator: std.mem.Allocator, key: string, options: StringifyOptions): ![]u8 {
    if (options.quote_keys || key.len == 0) {
        return try stringifyString(allocator, key, options);
    }
    if (isNonNegativeNumericKey(key)) {
        return try unsafe { allocator.dupe(u8, key) };
    }

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    let first = true;
    while (i < key.len) {
        const ch = decodeAt(key, i);
        const valid = if (first) isIdentifierStart(ch.cp) else isIdentifierPart(ch.cp);
        first = false;
        if (!valid) {
            out.deinit(allocator);
            return try stringifyString(allocator, key, options);
        }
        if ((options.ascii && ch.cp >= 0x80) || (!options.ascii && isEscapable(ch.cp))) {
            try out.appendSlice(allocator, "\\u");
            try appendHex4(allocator, &out, ch.cp);
        } else {
            try out.appendSlice(allocator, key[i .. i + ch.len]);
        }
        i += ch.len;
    }
    return try out.toOwnedSlice(allocator);
}

fn appendIndent(allocator: std.mem.Allocator, out: *std.ArrayList(u8), options: StringifyOptions, lvl: usize, add: usize, line: string): !void {
    if (options.prefix.len > 0) try out.appendSlice(allocator, options.prefix);
    if (ind := options.indent) {
        if (ind.len > 0) {
            const count = lvl + add;
            for (k of 0..count) {
                * = k;
                try out.appendSlice(allocator, ind);
            }
        }
    }
    try out.appendSlice(allocator, line);
    if (add > 0) {
        if (ind := options.indent) {
            if (ind.len > 0) try out.append(allocator, '\n');
        }
    }
}

const KeySortHelper = struct {
    cmp: KeyCompareFn?,

    pub static fn lessThan(ctx: KeySortHelper, a: string, b: string): bool {
        if (f := ctx.cmp) return f(a, b) < 0;
        return std.mem.order(u8, a, b) == .lt;
    }
};

fn stringifyNumber(allocator: std.mem.Allocator, f: f64, json5: bool): ![]u8 {
    if (std.math.isNan(f)) {
        return try unsafe { allocator.dupe(u8, if (json5) "NaN" else "null") };
    }
    if (std.math.isInf(f)) {
        if (!json5) return try unsafe { allocator.dupe(u8, "null") };
        return try unsafe { allocator.dupe(u8, if (f < 0) "-Infinity" else "Infinity") };
    }
    if (f == 0.0 && std.math.signbit(f)) {
        return try unsafe { allocator.dupe(u8, "-0") };
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{f});
}

fn stringifyNode(allocator: std.mem.Allocator, val: std.json.Value, options: StringifyOptions, lvl: usize): anyerror![]u8 {
    const json5 = options.mode == .json5;
    switch (val) {
        .null => return try unsafe { allocator.dupe(u8, "null") },
        .bool => |b| return try unsafe { allocator.dupe(u8, if (b) "true" else "false") },
        .integer => |n| return try std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| return try stringifyNumber(allocator, f, json5),
        .number_string => |s| return try unsafe { allocator.dupe(u8, s) },
        .string => |s| return try stringifyString(allocator, s, options),
        .array => |arr| return try stringifyArray(allocator, arr, options, lvl),
        .object => |obj| return try stringifyObject(allocator, obj, options, lvl),
    }
}

fn joinContainer(
    allocator: std.mem.Allocator,
    open_ch: u8,
    close_ch: u8,
    parts: *std.ArrayList([]u8),
    total_len: usize,
    options: StringifyOptions,
    lvl: usize,
): anyerror![]u8 {
    const has_indent = if (ind := options.indent) ind.len > 0 else false;
    const ind_len: usize = if (ind := options.indent) ind.len else 0;
    const eff_len: usize = if (total_len >= 2) total_len - 2 else 0;
    const budget: usize = if (options.split_max > lvl * ind_len) options.split_max - lvl * ind_len else 0;
    const multiline = has_indent && parts.items.len > 0 && (eff_len > budget || eff_len > options.split_min);

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);
    try out.append(allocator, open_ch);

    if (multiline) {
        if (options.no_trailing_comma && parts.items.len > 0) {
            let last = parts.items[parts.items.len - 1];
            if (last.len > 0 && last[last.len - 1] == ',') {
                parts.items[parts.items.len - 1] = last[0 .. last.len - 1];
            }
        }
        try out.append(allocator, '\n');
        for (item of parts.items) {
            try appendIndent(allocator, &out, options, lvl, 1, item);
        }
        let close_buf: [1]u8 = [close_ch];
        try appendIndent(allocator, &out, options, lvl, 0, &close_buf);
    } else {
        for (idx of 0..parts.items.len) {
            let item = parts.items[idx];
            if (idx + 1 == parts.items.len && item.len > 0 && item[item.len - 1] == ',') {
                item = item[0 .. item.len - 1];
            }
            if (idx > 0 && has_indent) try out.append(allocator, ' ');
            try out.appendSlice(allocator, item);
        }
        try out.append(allocator, close_ch);
    }
    return try out.toOwnedSlice(allocator);
}

fn stringifyArray(allocator: std.mem.Allocator, arr: std.json.Array, options: StringifyOptions, lvl: usize): anyerror![]u8 {
    let parts = std.ArrayList([]u8).empty;
    defer {
        for (p of parts.items) unsafe { allocator.free(p); }
        parts.deinit(allocator);
    }
    let total_len: usize = 0;
    for (elem of arr.items) {
        const s = try stringifyNode(allocator, elem, options, lvl + 1);
        defer { unsafe { allocator.free(s); } }
        let with_comma = try unsafe { allocator.alloc(u8, s.len + 1) };
        @memcpy(with_comma[0..s.len], s);
        with_comma[s.len] = ',';
        total_len += s.len + 2;
        try parts.append(allocator, with_comma);
    }
    return try joinContainer(allocator, '[', ']', &parts, total_len, options, lvl);
}

fn stringifyObject(allocator: std.mem.Allocator, obj: std.json.ObjectMap, options: StringifyOptions, lvl: usize): anyerror![]u8 {
    let keys = ManagedVec<string>.init(allocator);

    if (options.replacer_keys.len > 0) {
        for (rk of options.replacer_keys) {
            if (obj.contains(rk)) try keys.push(rk);
        }
    } else {
        for (k of obj.keys()) {
            try keys.push(k);
        }
        if (options.sort_keys || options.sort_keys_fn != null) {
            const helper = KeySortHelper{ cmp: options.sort_keys_fn };
            std.mem.sort(string, keys.items, helper, KeySortHelper.lessThan);
        }
    }

    const has_indent = if (ind := options.indent) ind.len > 0 else false;
    let parts = std.ArrayList([]u8).empty;
    defer {
        for (p of parts.items) unsafe { allocator.free(p); }
        parts.deinit(allocator);
    }
    let total_len: usize = 0;

    for (key of keys.items) {
        const v = obj.get(key) orelse continue;
        const k_str = try stringifyKey(allocator, key, options);
        defer { unsafe { allocator.free(k_str); } }
        const v_str = try stringifyNode(allocator, v, options, lvl + 1);
        defer { unsafe { allocator.free(v_str); } }

        const sep: string = if (has_indent) ": " else ":";
        let entry = try unsafe { allocator.alloc(u8, k_str.len + sep.len + v_str.len + 1) };
        @memcpy(entry[0..k_str.len], k_str);
        @memcpy(entry[k_str.len .. k_str.len + sep.len], sep);
        @memcpy(entry[k_str.len + sep.len .. k_str.len + sep.len + v_str.len], v_str);
        entry[entry.len - 1] = ',';
        total_len += entry.len + 1;
        try parts.append(allocator, entry);
    }
    return try joinContainer(allocator, '{', '}', &parts, total_len, options, lvl);
}

pub fn normalizeOptions(raw: StringifyOptions): StringifyOptions {
    const is_strict = raw.mode == .json || raw.mode == .cjson;
    let ind = raw.indent;
    if (s := ind) {
        if (s.len > 10) ind = s[0..10];
    }
    return StringifyOptions{
        indent: ind,
        quote: if (is_strict) '"' else raw.quote,
        quote_keys: if (is_strict) true else raw.quote_keys,
        no_trailing_comma: if (is_strict) true else raw.no_trailing_comma,
        ascii: raw.ascii,
        mode: raw.mode,
        sort_keys: raw.sort_keys,
        sort_keys_fn: raw.sort_keys_fn,
        replacer_keys: raw.replacer_keys,
        prefix: raw.prefix,
        stringify_key_only: raw.stringify_key_only,
        split_min: raw.split_min,
        split_max: raw.split_max,
    };
}

pub fn stringify(allocator: std.mem.Allocator, value: std.json.Value, raw_options: StringifyOptions): ![]u8 {
    const opts = normalizeOptions(raw_options);
    if (opts.stringify_key_only && value == .string) {
        return try stringifyKey(allocator, value.string, opts);
    }
    return try stringifyNode(allocator, value, opts, 0);
}
