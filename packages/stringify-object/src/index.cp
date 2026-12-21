// Source: npm/stringify-object@7.0.0 (https://github.com/sindresorhus/stringify-object, BSD-2-Clause) | Upstream LOC: 197 -> CP LOC: 228 (115.7%)
// Pretty-print structured JSON/object values into readable JS-like literal strings.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { JsonValue, JsonField, JsonParser } from "cap:json";
import { isAlpha, isAlnum, hexCharLower } from "cap:ascii";
import { isRegexp } from "is-regexp";

pub struct StringifyOptions {
    indent: []const u8 = "\t",
    single_quotes: bool = true,
    inline_character_limit: usize? = null,
    filter: (*const fn (key: []const u8, value: *const JsonValue): bool)? = null,
}

const TOKEN_NEWLINE: []const u8 = "@@__SO_NL__@@";
const TOKEN_NL_OR_SPACE: []const u8 = "@@__SO_NLS__@@";
const TOKEN_PAD: []const u8 = "@@__SO_PAD__@@";
const TOKEN_INDENT: []const u8 = "@@__SO_IND__@@";

pub fn isIdentifier(name: []const u8): bool {
    if (name.len == 0) return false;
    const c0 = name[0];
    if (!(isAlpha(c0) || c0 == '_' || c0 == '$')) return false;
    for (i of 1..name.len) {
        const c = name[i];
        if (!(isAlnum(c) || c == '_' || c == '$')) return false;
    }
    return true;
}

pub fn isRegexpTag(to_string_tag: []const u8): bool {
    return isRegexp(to_string_tag);
}

pub fn quoteJsString(alloc: std.mem.Allocator, input: []const u8, single_quotes: bool): ![]u8 {
    let out = OwnedBytes.init(alloc);
    const quote: u8 = if (single_quotes) '\'' else '"';
    try out.appendByte(quote);
    for (i of 0..input.len) {
        const c = input[i];
        if (c == '\\') { try out.appendSlice("\\\\"); }
        else if (c == quote) { try out.append(alloc, '\\'); try out.append(alloc, quote); }
        else if (c == '\n') { try out.appendSlice(alloc, "\\n"); }
        else if (c == '\r') { try out.appendSlice(alloc, "\\r"); }
        else if (c == '\t') { try out.appendSlice(alloc, "\\t"); }
        else if (c == 0x08) { try out.appendSlice(alloc, "\\b"); }
        else if (c == 0x0C) { try out.appendSlice(alloc, "\\f"); }
        else if (c < 0x20) {
            try out.appendSlice(alloc, "\\x");
            try out.append(alloc, hexCharLower(c >> 4));
            try out.append(alloc, hexCharLower(c & 0x0F));
        } else {
            try out.append(alloc, c);
        }
    }
    try out.append(alloc, quote);
    return try out.toOwnedSlice(alloc);
}

fn replaceAllAlloc(alloc: std.mem.Allocator, src: []const u8, needle: []const u8, repl: []const u8): ![]u8 {
    let out = OwnedBytes.init(alloc);
    let pos: usize = 0;
    while (pos < src.len) {
        if (pos + needle.len <= src.len && std.mem.eql(u8, src[pos .. pos + needle.len], needle)) {
            try out.appendSlice(repl);
            pos += needle.len;
        } else {
            try out.appendByte(src[pos]);
            pos += 1;
        }
    }
    return try out.toOwnedSlice();
}

fn expandWhitespace(
    alloc: std.mem.Allocator,
    raw: []const u8,
    opts: StringifyOptions,
    pad: []const u8,
    next_pad: []const u8,
): ![]u8 {
    const limit = opts.inline_character_limit orelse return try unsafe { alloc.dupe(u8, raw) };
    const s1 = try replaceAllAlloc(alloc, raw, TOKEN_NEWLINE, "");
    defer { unsafe { alloc.free(s1); } }
    const s2 = try replaceAllAlloc(alloc, s1, TOKEN_NL_OR_SPACE, " ");
    defer { unsafe { alloc.free(s2); } }
    const s3 = try replaceAllAlloc(alloc, s2, TOKEN_PAD, "");
    defer { unsafe { alloc.free(s3); } }
    const one_lined = try replaceAllAlloc(alloc, s3, TOKEN_INDENT, "");
    if (one_lined.len <= limit) return one_lined;
    unsafe { alloc.free(one_lined); }

    const m1 = try replaceAllAlloc(alloc, raw, TOKEN_NEWLINE, "\n");
    defer { unsafe { alloc.free(m1); } }
    const m2 = try replaceAllAlloc(alloc, m1, TOKEN_NL_OR_SPACE, "\n");
    defer { unsafe { alloc.free(m2); } }
    const m3 = try replaceAllAlloc(alloc, m2, TOKEN_PAD, pad);
    defer { unsafe { alloc.free(m3); } }
    return try replaceAllAlloc(alloc, m3, TOKEN_INDENT, next_pad);
}

fn formatNumber(alloc: std.mem.Allocator, v: f64): ![]u8 {
    if (std.math.isNan(v)) return try unsafe { alloc.dupe(u8, "NaN") };
    if (std.math.isInf(v)) return try unsafe { alloc.dupe(u8, if (v < 0) "-Infinity" else "Infinity") };
    const truncated = @trunc(v);
    if (truncated == v && v >= -9007199254740991.0 && v <= 9007199254740991.0) {
        const iv: i64 = @intFromFloat(v);
        return try std.fmt.allocPrint(alloc, "{d}", .{iv});
    }
    return try std.fmt.allocPrint(alloc, "{d}", .{v});
}

fn hasSeen(seen: []const usize, addr: usize): bool {
    for (i of 0..seen.len) {
        if (seen[i] == addr) return true;
    }
    return false;
}

fn stringifyRec(
    alloc: std.mem.Allocator,
    input: *const JsonValue,
    opts: StringifyOptions,
    pad: []const u8,
    seen: *std.ArrayList(usize),
): anyerror![]u8 {
    const addr = unsafe { @intFromPtr(input) };
    if (hasSeen(seen.items, addr)) return try unsafe { alloc.dupe(u8, "\"[Circular]\"") };

    const use_tokens = opts.inline_character_limit != null;
    const next_pad = try std.fmt.allocPrint(alloc, "{s}{s}", .{ pad, opts.indent });
    defer { unsafe { alloc.free(next_pad); } }

    const tok_nl: []const u8 = if (use_tokens) TOKEN_NEWLINE else "\n";
    const tok_nls: []const u8 = if (use_tokens) TOKEN_NL_OR_SPACE else "\n";
    const tok_pad: []const u8 = if (use_tokens) TOKEN_PAD else pad;
    const tok_ind: []const u8 = if (use_tokens) TOKEN_INDENT else next_pad;

    switch (input.tag) {
        .Null => return try unsafe { alloc.dupe(u8, "null") },
        .Bool => return try unsafe { alloc.dupe(u8, if (input.bool_val) "true" else "false") },
        .Number => return try formatNumber(alloc, input.num_val),
        .String => return try quoteJsString(alloc, input.str_val, opts.single_quotes),
        .Array => {
            if (input.arr_val.len == 0) return try unsafe { alloc.dupe(u8, "[]") };
            try seen.append(alloc, addr);
            defer * = seen.pop();

            let buf = std.ArrayList(u8).empty;
            errdefer buf.deinit(alloc);
            try buf.append(alloc, '[');
            try buf.appendSlice(alloc, tok_nl);
            for (i of 0..input.arr_val.len) {
                if (i > 0) { try buf.append(alloc, ','); try buf.appendSlice(alloc, tok_nls); }
                const elem_s = try stringifyRec(alloc, &input.arr_val[i], opts, next_pad, seen);
                defer { unsafe { alloc.free(elem_s); } }
                try buf.appendSlice(alloc, tok_ind);
                try buf.appendSlice(alloc, elem_s);
            }
            try buf.appendSlice(alloc, tok_nl);
            try buf.appendSlice(alloc, tok_pad);
            try buf.append(alloc, ']');
            const raw = try buf.toOwnedSlice(alloc);
            defer { unsafe { alloc.free(raw); } }
            return try expandWhitespace(alloc, raw, opts, pad, next_pad);
        },
        .Object => {
            let keys = std.ArrayList(usize).empty;
            defer keys.deinit(alloc);
            for (i of 0..input.obj_val.len) {
                const field = &input.obj_val[i];
                if (std.mem.eql(u8, field.key, "__proto__")) continue;
                if (flt := opts.filter) {
                    if (!flt(field.key, &field.value)) continue;
                }
                try keys.append(alloc, i);
            }
            if (keys.items.len == 0) return try unsafe { alloc.dupe(u8, "{}") };

            try seen.append(alloc, addr);
            defer * = seen.pop();

            let buf = std.ArrayList(u8).empty;
            errdefer buf.deinit(alloc);
            try buf.append(alloc, '{');
            try buf.appendSlice(alloc, tok_nl);
            for (idx of 0..keys.items.len) {
                if (idx > 0) { try buf.append(alloc, ','); try buf.appendSlice(alloc, tok_nls); }
                const field = &input.obj_val[keys.items[idx]];
                try buf.appendSlice(alloc, tok_ind);
                if (isIdentifier(field.key)) {
                    try buf.appendSlice(alloc, field.key);
                } else {
                    const qk = try quoteJsString(alloc, field.key, opts.single_quotes);
                    defer { unsafe { alloc.free(qk); } }
                    try buf.appendSlice(alloc, qk);
                }
                try buf.appendSlice(alloc, ": ");
                const val_s = try stringifyRec(alloc, &field.value, opts, next_pad, seen);
                defer { unsafe { alloc.free(val_s); } }
                try buf.appendSlice(alloc, val_s);
            }
            try buf.appendSlice(alloc, tok_nl);
            try buf.appendSlice(alloc, tok_pad);
            try buf.append(alloc, '}');
            const raw = try buf.toOwnedSlice(alloc);
            defer { unsafe { alloc.free(raw); } }
            return try expandWhitespace(alloc, raw, opts, pad, next_pad);
        },
    }
}

pub fn stringifyObject(alloc: std.mem.Allocator, input: *const JsonValue, opts: StringifyOptions): ![]u8 {
    let seen = std.ArrayList(usize).empty;
    defer seen.deinit(alloc);
    return try stringifyRec(alloc, input, opts, "", &seen);
}

pub fn stringifyJson(alloc: std.mem.Allocator, json_src: []const u8, opts: StringifyOptions): ![]u8 {
    let arena = std.heap.ArenaAllocator.init(alloc);
    defer arena.deinit();
    let parser = JsonParser.init(arena.allocator(), json_src);
    const val = try parser.parseValue();
    return try stringifyObject(alloc, &val, opts);
}
