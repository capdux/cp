// Source: npm/jsonify@0.0.1 (https://github.com/ljharb/jsonify, Public Domain) | Upstream LOC: 416 -> CP LOC: 445 (107.0%)
const std = @import("std");
import {
    JsonTag,
    JsonField,
    JsonValue,
    JsonParser,
    JsonParseOptions,
    JsonSerializer,
    JsonSerializeOptions,
    validateJsonStrict,
    quoteJsonString,
} from "cap:json";

pub const Value = JsonValue;
pub const Field = JsonField;
pub const Tag = JsonTag;

pub const ReviverFn = *const fn (std.mem.Allocator, []const u8, JsonValue) anyerror!JsonValue?;
pub const ReplacerFn = *const fn (std.mem.Allocator, []const u8, JsonValue) anyerror!JsonValue?;

pub struct SyntaxErrorInfo {
    message: []const u8 = "Invalid JSON",
    at: usize = 0,
    line: usize = 1,
    col: usize = 1,
}

pub struct ParseResult {
    value: JsonValue? = null,
    err_info: SyntaxErrorInfo? = null,

    pub fn isOk(): bool {
        return _.value != null;
    }
}

pub struct StringifyOptions {
    space_count: usize = 0,
    space_str: ([]const u8)? = null,
    replacer_keys: ([]const []const u8)? = null,
    replacer_fn: (*const fn (std.mem.Allocator, []const u8, JsonValue) anyerror!JsonValue?)? = null,
    escape_unicode_controls: bool = false,
    sort_keys: bool = false,
}

/// Validates whether `text` is strictly valid RFC 8259 JSON via `cap:json`.
pub fn isValid(text: []const u8): bool {
    return validateJsonStrict(text);
}

/// Parses `text` into a `JsonValue` DOM via `cap:json`.
pub fn parse(alloc: std.mem.Allocator, text: []const u8): anyerror!JsonValue {
    return JsonParser.parse(alloc, text);
}

/// Parses `text` with explicit `JsonParseOptions` (such as `max_depth`).
pub fn parseWithOptions(
    alloc: std.mem.Allocator,
    text: []const u8,
    opts: JsonParseOptions,
): anyerror!JsonValue {
    return JsonParser.parseWithOptions(alloc, text, opts);
}

/// Frees a `JsonValue` tree's container slices allocated with `alloc`.
pub fn deinitValue(alloc: std.mem.Allocator, val: JsonValue) {
    if (val.tag == .Array) {
        for (item of val.arr_val) {
            deinitValue(alloc, item);
        }
        if (val.arr_val.len > 0) unsafe { alloc.free(val.arr_val); }
    } else if (val.tag == .Object) {
        for (field of val.obj_val) {
            deinitValue(alloc, field.value);
        }
        if (val.obj_val.len > 0) unsafe { alloc.free(val.obj_val); }
    }
}

fn locateSyntaxError(text: []const u8): SyntaxErrorInfo {
    let i: usize = 0;
    let line: usize = 1;
    let col: usize = 1;
    while (i < text.len) {
        const c = text[i];
        if (c == '\n') {
            line += 1;
            col = 1;
        } else {
            col += 1;
        }
        i += 1;
    }
    return SyntaxErrorInfo {
        message: "SyntaxError: unexpected token or end of JSON input",
        at: text.len,
        line: line,
        col: col,
    };
}

/// Parses `text` and returns either the parsed `JsonValue` or rich `SyntaxErrorInfo`.
pub fn parseSafe(alloc: std.mem.Allocator, text: []const u8): ParseResult {
    const parsed = JsonParser.parse(alloc, text) catch {
        return ParseResult {
            value: null,
            err_info: locateSyntaxError(text),
        };
    };
    return ParseResult {
        value: parsed,
        err_info: null,
    };
}

fn walkRevive(
    alloc: std.mem.Allocator,
    key: []const u8,
    val: JsonValue,
    reviver: *const fn (std.mem.Allocator, []const u8, JsonValue) anyerror!JsonValue?,
): anyerror!JsonValue? {
    let current = val;
    if (current.tag == .Object) {
        let kept: std.ArrayListUnmanaged(JsonField) = .empty;
        errdefer kept.deinit(alloc);
        for (field of current.obj_val) {
            const revived = try walkRevive(alloc, field.key, field.value, reviver);
            if (rv := revived) {
                try kept.append(alloc, JsonField {
                    key: field.key,
                    value: rv,
                });
            }
        }
        current = JsonValue {
            tag: .Object,
            obj_val: try kept.toOwnedSlice(alloc),
        };
    } else if (current.tag == .Array) {
        let items = try unsafe { alloc.alloc(JsonValue, current.arr_val.len) };
        errdefer { unsafe { alloc.free(items); } }
        let key_buf: [32]u8 = undefined;
        for (idx of 0..current.arr_val.len) {
            const k = std.fmt.bufPrint(&key_buf, "{d}", .{idx}) catch "";
            const revived = try walkRevive(alloc, k, current.arr_val[idx], reviver);
            items[idx] = revived ?? JsonValue { tag: .Null };
        }
        current = JsonValue {
            tag: .Array,
            arr_val: items,
        };
    }
    return reviver(alloc, key, current);
}

/// Parses `text` and applies a bottom-up `reviver(alloc, key, value)` transformation.
/// Returning `null` from `reviver` deletes the property from its parent object.
pub fn parseWithReviver(
    alloc: std.mem.Allocator,
    text: []const u8,
    reviver: *const fn (std.mem.Allocator, []const u8, JsonValue) anyerror!JsonValue?,
): anyerror!JsonValue? {
    const root = try JsonParser.parse(alloc, text);
    return walkRevive(alloc, "", root, reviver);
}

/// Serializes `value` into compact JSON using `cap:json`.
pub fn stringify(alloc: std.mem.Allocator, value: JsonValue): anyerror![]u8 {
    return JsonSerializer.stringify(alloc, value);
}

/// Serializes `value` into pretty-printed JSON with `indent` spaces using `cap:json`.
pub fn stringifyPretty(alloc: std.mem.Allocator, value: JsonValue, indent: usize): anyerror![]u8 {
    return JsonSerializer.stringifyPretty(alloc, value, indent);
}

fn isCrockfordEscapableCodepoint(cp: u21): bool {
    if (cp <= 0x1F || cp == '"' || cp == '\\') return true;
    if (cp >= 0x7F && cp <= 0x9F) return true;
    if (cp == 0x00AD) return true;
    if (cp >= 0x0600 && cp <= 0x0604) return true;
    if (cp == 0x070F || cp == 0x17B4 || cp == 0x17B5) return true;
    if (cp >= 0x200C && cp <= 0x200F) return true;
    if (cp >= 0x2028 && cp <= 0x202F) return true;
    if (cp >= 0x2060 && cp <= 0x206F) return true;
    if (cp == 0xFEFF || (cp >= 0xFFF0 && cp <= 0xFFFF)) return true;
    return false;
}

fn appendHex4(out: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, code: u16): anyerror!void {
    const hex = "0123456789abcdef";
    const buf: [6]u8 = [
        '\\',
        'u',
        hex[(code >> 12) & 0xF],
        hex[(code >> 8) & 0xF],
        hex[(code >> 4) & 0xF],
        hex[code & 0xF],
    ];
    try out.appendSlice(alloc, buf[0..6]);
}

/// Quotes and escapes a UTF-8 string, matching `jsonify/lib/stringify.js` (`quote`).
pub fn quoteString(alloc: std.mem.Allocator, s: []const u8, escape_unicode_controls: bool): anyerror![]u8 {
    if (!escape_unicode_controls) {
        let buf = try unsafe { alloc.alloc(u8, s.len * 6 + 2) };
        defer { unsafe { alloc.free(buf); } }
        if (q := quoteJsonString(s, buf)) {
            return unsafe { alloc.dupe(u8, q) };
        }
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    try out.append(alloc, '"');
    let i: usize = 0;
    while (i < s.len) {
        const seq_len = std.unicode.utf8ByteSequenceLength(s[i]) catch 1;
        if (i + seq_len > s.len) {
            try appendHex4(&out, alloc, s[i]);
            i += 1;
            continue;
        }
        const cp = std.unicode.utf8Decode(s[i..(i + seq_len)]) catch @as(u21, s[i]);
        if (!isCrockfordEscapableCodepoint(cp)) {
            try out.appendSlice(alloc, s[i..(i + seq_len)]);
        } else {
            switch (cp) {
                0x08 => try out.appendSlice(alloc, "\\b"),
                0x09 => try out.appendSlice(alloc, "\\t"),
                0x0A => try out.appendSlice(alloc, "\\n"),
                0x0C => try out.appendSlice(alloc, "\\f"),
                0x0D => try out.appendSlice(alloc, "\\r"),
                '"' => try out.appendSlice(alloc, "\\\""),
                '\\' => try out.appendSlice(alloc, "\\\\"),
                else => try appendHex4(&out, alloc, @intCast(cp)),
            }
        }
        i += seq_len;
    }
    try out.append(alloc, '"');
    return out.toOwnedSlice(alloc);
}

fn appendIndent(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    unit: []const u8,
    depth: usize,
): anyerror!void {
    for (d of 0..depth) {
        * = d;
        try out.appendSlice(alloc, unit);
    }
}

fn formatNumber(
    out: *std.ArrayListUnmanaged(u8),
    alloc: std.mem.Allocator,
    num: f64,
): anyerror!void {
    if (!std.math.isFinite(num)) {
        try out.appendSlice(alloc, "null");
        return;
    }
    if (num == 0.0) {
        try out.append(alloc, '0');
        return;
    }
    const truncated = @trunc(num);
    if (truncated == num && num >= -9007199254740991.0 && num <= 9007199254740991.0) {
        const iv: i64 = @intFromFloat(num);
        let buf: [32]u8 = undefined;
        const s = std.fmt.bufPrint(&buf, "{d}", .{iv}) catch "0";
        try out.appendSlice(alloc, s);
        return;
    }
    let buf: [64]u8 = undefined;
    const s = std.fmt.bufPrint(&buf, "{d}", .{num}) catch "null";
    try out.appendSlice(alloc, s);
}

fn stringifyNode(
    alloc: std.mem.Allocator,
    out: *std.ArrayListUnmanaged(u8),
    key: []const u8,
    raw_val: JsonValue,
    opts: StringifyOptions,
    indent_unit: []const u8,
    depth: usize,
): anyerror!bool {
    let val = raw_val;
    if (rep_fn := opts.replacer_fn) {
        const replaced = try rep_fn(alloc, key, val);
        if (rv := replaced) {
            val = rv;
        } else {
            return false;
        }
    }

    switch (val.tag) {
        .Null => {
            try out.appendSlice(alloc, "null");
            return true;
        },
        .Bool => {
            try out.appendSlice(alloc, if (val.bool_val) "true" else "false");
            return true;
        },
        .Number => {
            try formatNumber(out, alloc, val.num_val);
            return true;
        },
        .String => {
            const quoted = try quoteString(alloc, val.str_val, opts.escape_unicode_controls);
            defer { unsafe { alloc.free(quoted); } }
            try out.appendSlice(alloc, quoted);
            return true;
        },
        .Array => {
            if (val.arr_val.len == 0) {
                try out.appendSlice(alloc, "[]");
                return true;
            }
            const pretty = indent_unit.len > 0;
            try out.append(alloc, '[');
            if (pretty) {
                try out.append(alloc, '\n');
            }
            let key_buf: [32]u8 = undefined;
            for (idx of 0..val.arr_val.len) {
                if (idx > 0) {
                    try out.append(alloc, ',');
                    if (pretty) try out.append(alloc, '\n');
                }
                if (pretty) try appendIndent(out, alloc, indent_unit, depth + 1);
                const k = std.fmt.bufPrint(&key_buf, "{d}", .{idx}) catch "";
                const emitted = try stringifyNode(alloc, out, k, val.arr_val[idx], opts, indent_unit, depth + 1);
                if (!emitted) {
                    try out.appendSlice(alloc, "null");
                }
            }
            if (pretty) {
                try out.append(alloc, '\n');
                try appendIndent(out, alloc, indent_unit, depth);
            }
            try out.append(alloc, ']');
            return true;
        },
        .Object => {
            const pretty = indent_unit.len > 0;
            let entries: std.ArrayListUnmanaged([]u8) = .empty;
            defer {
                for (item of entries.items) unsafe { alloc.free(item); }
                entries.deinit(alloc);
            }

            if (allowed_keys := opts.replacer_keys) {
                for (ak of allowed_keys) {
                    if (fv := val.get(ak)) {
                        let tmp: std.ArrayListUnmanaged(u8) = .empty;
                        errdefer tmp.deinit(alloc);
                        const ok = try stringifyNode(alloc, &tmp, ak, fv, opts, indent_unit, depth + 1);
                        if (ok) {
                            const qk = try quoteString(alloc, ak, opts.escape_unicode_controls);
                            defer { unsafe { alloc.free(qk); } }
                            let pair: std.ArrayListUnmanaged(u8) = .empty;
                            errdefer pair.deinit(alloc);
                            try pair.appendSlice(alloc, qk);
                            try pair.appendSlice(alloc, if (pretty) ": " else ":");
                            try pair.appendSlice(alloc, tmp.items);
                            try entries.append(alloc, try pair.toOwnedSlice(alloc));
                        }
                        tmp.deinit(alloc);
                    }
                }
            } else {
                for (field of val.obj_val) {
                    let tmp: std.ArrayListUnmanaged(u8) = .empty;
                    errdefer tmp.deinit(alloc);
                    const ok = try stringifyNode(alloc, &tmp, field.key, field.value, opts, indent_unit, depth + 1);
                    if (ok) {
                        const qk = try quoteString(alloc, field.key, opts.escape_unicode_controls);
                        defer { unsafe { alloc.free(qk); } }
                        let pair: std.ArrayListUnmanaged(u8) = .empty;
                        errdefer pair.deinit(alloc);
                        try pair.appendSlice(alloc, qk);
                        try pair.appendSlice(alloc, if (pretty) ": " else ":");
                        try pair.appendSlice(alloc, tmp.items);
                        try entries.append(alloc, try pair.toOwnedSlice(alloc));
                    }
                    tmp.deinit(alloc);
                }
            }

            if (entries.items.len == 0) {
                try out.appendSlice(alloc, "{}");
                return true;
            }
            try out.append(alloc, '{');
            if (pretty) try out.append(alloc, '\n');
            for (idx of 0..entries.items.len) {
                if (idx > 0) {
                    try out.append(alloc, ',');
                    if (pretty) try out.append(alloc, '\n');
                }
                if (pretty) try appendIndent(out, alloc, indent_unit, depth + 1);
                try out.appendSlice(alloc, entries.items[idx]);
            }
            if (pretty) {
                try out.append(alloc, '\n');
                try appendIndent(out, alloc, indent_unit, depth);
            }
            try out.append(alloc, '}');
            return true;
        },
    }
}

/// Serializes `value` with full `jsonify` options (custom indent string/count, replacer keys/fn, Crockford escaping).
pub fn stringifyWithOptions(
    alloc: std.mem.Allocator,
    value: JsonValue,
    opts: StringifyOptions,
): anyerror![]u8 {
    if (opts.replacer_keys == null && opts.replacer_fn == null && opts.space_str == null && !opts.escape_unicode_controls) {
        const cap_opts = JsonSerializeOptions {
            indent_spaces: @intCast(if (opts.space_count > 10) 10 else opts.space_count),
            sort_keys: opts.sort_keys,
        };
        return JsonSerializer.stringifyWithOptions(alloc, value, cap_opts);
    }
    let spaces_buf: [10]u8 = [' '; 10];
    let indent_unit: []const u8 = "";
    if (custom := opts.space_str) {
        indent_unit = if (custom.len > 10) custom[0..10] else custom;
    } else if (opts.space_count > 0) {
        const n = if (opts.space_count > 10) 10 else opts.space_count;
        indent_unit = spaces_buf[0..n];
    }
    let out: std.ArrayListUnmanaged(u8) = .empty;
    errdefer out.deinit(alloc);
    const emitted = try stringifyNode(alloc, &out, "", value, opts, indent_unit, 0);
    if (!emitted) {
        return out.toOwnedSlice(alloc);
    }
    return out.toOwnedSlice(alloc);
}
