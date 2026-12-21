const std = @import("std");
import { OwnedBytes } from "cap:col";

import { isAlpha, isAlnum, isDigit } from "cap:ascii";
import {
    JsValueKind, JsProp, JsValue,
    isArray, isBoolean, isNull, isNumber, isString, isUndefined, isSymbol,
    isRegExp, isDate, isError, isFunction, isBuffer,
} from "./types.cp";

pub struct ColorPair {
    pub open: u8,
    pub close: u8,
}

pub struct InspectOptions {
    pub show_hidden: bool = false,
    pub depth: i32? = 2,
    pub colors: bool = false,
    pub custom_inspect: bool = true,
}

pub fn getColorCode(name: []const u8): ColorPair? {
    if (std.mem.eql(u8, name, "bold")) return ColorPair{ open: 1, close: 22 };
    if (std.mem.eql(u8, name, "italic")) return ColorPair{ open: 3, close: 23 };
    if (std.mem.eql(u8, name, "underline")) return ColorPair{ open: 4, close: 24 };
    if (std.mem.eql(u8, name, "inverse")) return ColorPair{ open: 7, close: 27 };
    if (std.mem.eql(u8, name, "white")) return ColorPair{ open: 37, close: 39 };
    if (std.mem.eql(u8, name, "grey")) return ColorPair{ open: 90, close: 39 };
    if (std.mem.eql(u8, name, "black")) return ColorPair{ open: 30, close: 39 };
    if (std.mem.eql(u8, name, "blue")) return ColorPair{ open: 34, close: 39 };
    if (std.mem.eql(u8, name, "cyan")) return ColorPair{ open: 36, close: 39 };
    if (std.mem.eql(u8, name, "green")) return ColorPair{ open: 32, close: 39 };
    if (std.mem.eql(u8, name, "magenta")) return ColorPair{ open: 35, close: 39 };
    if (std.mem.eql(u8, name, "red")) return ColorPair{ open: 31, close: 39 };
    if (std.mem.eql(u8, name, "yellow")) return ColorPair{ open: 33, close: 39 };
    return null;
}

pub fn getStyleColor(style_type: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, style_type, "special")) return "cyan";
    if (std.mem.eql(u8, style_type, "number")) return "yellow";
    if (std.mem.eql(u8, style_type, "boolean")) return "yellow";
    if (std.mem.eql(u8, style_type, "undefined")) return "grey";
    if (std.mem.eql(u8, style_type, "null")) return "bold";
    if (std.mem.eql(u8, style_type, "string")) return "green";
    if (std.mem.eql(u8, style_type, "date")) return "magenta";
    if (std.mem.eql(u8, style_type, "regexp")) return "red";
    return null;
}

pub fn stylize(allocator: std.mem.Allocator, text: []const u8, style_type: []const u8, use_colors: bool): ![]u8 {
    if (!use_colors) return try unsafe { allocator.dupe(u8, text) };
    if (color_name := getStyleColor(style_type)) {
        if (pair := getColorCode(color_name)) {
            return try std.fmt.allocPrint(allocator, "\x1b[{d}m{s}\x1b[{d}m", .{ pair.open, text, pair.close });
        }
    }
    return try unsafe { allocator.dupe(u8, text) };
}

pub fn escapeSingleQuoted(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let buf: std.ArrayList(u8) = .empty;
    errdefer buf.deinit(allocator);
    try buf.append(allocator, '\'');
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '\'') {
            try buf.appendSlice(allocator, "\\'");
        } else if (c == '\\') {
            try buf.appendSlice(allocator, "\\\\");
        } else if (c == '\n') {
            try buf.appendSlice(allocator, "\\n");
        } else if (c == '\r') {
            try buf.appendSlice(allocator, "\\r");
        } else if (c == '\t') {
            try buf.appendSlice(allocator, "\\t");
        } else if (c < 0x20) {
            const esc = try std.fmt.allocPrint(allocator, "\\u{x:0>4}", .{c});
            defer { unsafe { allocator.free(esc); } }
            try buf.appendSlice(allocator, esc);
        } else {
            try buf.append(allocator, c);
        }
    }
    try buf.append(allocator, '\'');
    return try buf.toOwnedSlice(allocator);
}

pub fn formatNumberAlloc(allocator: std.mem.Allocator, n: f64): ![]u8 {
    if (std.math.isNan(n)) return try unsafe { allocator.dupe(u8, "NaN") };
    if (std.math.isPositiveInf(n)) return try unsafe { allocator.dupe(u8, "Infinity") };
    if (std.math.isNegativeInf(n)) return try unsafe { allocator.dupe(u8, "-Infinity") };
    const rounded = @trunc(n);
    if (rounded == n && n >= -9007199254740991.0 && n <= 9007199254740991.0) {
        const iv: i64 = @intFromFloat(n);
        return try std.fmt.allocPrint(allocator, "{d}", .{iv});
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{n});
}

fn isSimpleIdentifier(s: []const u8): bool {
    if (s.len == 0) return false;
    if (!isAlpha(s[0]) && s[0] != '_') return false;
    let i: usize = 1;
    while (i < s.len) : (i += 1) {
        if (!isAlnum(s[i]) && s[i] != '_') return false;
    }
    return true;
}

fn isAllDigits(s: []const u8): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (!isDigit(s[i])) return false;
    }
    return true;
}

fn visibleLengthNoAnsi(s: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == 0x1b && i + 1 < s.len && s[i + 1] == '[') {
            i += 2;
            while (i < s.len && s[i] != 'm') : (i += 1) {}
            if (i < s.len) i += 1;
        } else {
            count += 1;
            i += 1;
        }
    }
    return count;
}

fn indentMultiline(allocator: std.mem.Allocator, s: []const u8, is_array: bool): ![]u8 {
    if (std.mem.indexOfScalar(u8, s, '\n') == null) return try unsafe { allocator.dupe(u8, s) };
    let buf = OwnedBytes.init(allocator);
    const prefix = if (is_array) "  " else "   ";
    if (!is_array) try buf.appendByte('\n');
    let first = true;
    let it = std.mem.splitScalar(u8, s, '\n');
    while (line := it.next()) {
        if (!first) try buf.appendByte('\n');
        if (!(first && is_array)) try buf.appendSlice(prefix);
        try buf.appendSlice(line);
        first = false;
    }
    return try buf.toOwnedSlice();
}

fn reduceToSingleString(allocator: std.mem.Allocator, output: []const []u8, base: []const u8, open_brace: u8, close_brace: u8): ![]u8 {
    let total_len: usize = 0;
    let i: usize = 0;
    while (i < output.len) : (i += 1) {
        total_len += visibleLengthNoAnsi(output[i]) + 1;
    }
    let buf = OwnedBytes.init(allocator);
    try buf.appendByte(open_brace);
    if (total_len > 60) {
        if (base.len > 0) {
            try buf.appendSlice(base);
            try buf.appendSlice("\n ");
        }
        try buf.appendByte(' ');
        i = 0;
        while (i < output.len) : (i += 1) {
            if (i > 0) try buf.appendSlice(",\n  ");
            try buf.appendSlice(output[i]);
        }
        try buf.appendByte(' ');
        try buf.appendByte(close_brace);
    } else {
        try buf.appendSlice(base);
        try buf.appendByte(' ');
        i = 0;
        while (i < output.len) : (i += 1) {
            if (i > 0) try buf.appendSlice(", ");
            try buf.appendSlice(output[i]);
        }
        try buf.appendByte(' ');
        try buf.appendByte(close_brace);
    }
    return try buf.toOwnedSlice();
}

fn containsId(seen: []const usize, id: usize): bool {
    if (id == 0) return false;
    let i: usize = 0;
    while (i < seen.len) : (i += 1) {
        if (seen[i] == id) return true;
    }
    return false;
}

fn formatPrimitive(allocator: std.mem.Allocator, value: JsValue, opts: InspectOptions): !([]u8)? {
    if (isUndefined(value)) return try stylize(allocator, "undefined", "undefined", opts.colors);
    if (isString(value)) {
        const quoted = try escapeSingleQuoted(allocator, value.str_val);
        defer { unsafe { allocator.free(quoted); } }
        return try stylize(allocator, quoted, "string", opts.colors);
    }
    if (isNumber(value)) {
        const ns = try formatNumberAlloc(allocator, value.num_val);
        defer { unsafe { allocator.free(ns); } }
        return try stylize(allocator, ns, "number", opts.colors);
    }
    if (isBoolean(value)) {
        return try stylize(allocator, if (value.bool_val) "true" else "false", "boolean", opts.colors);
    }
    if (isNull(value)) return try stylize(allocator, "null", "null", opts.colors);
    if (isSymbol(value)) {
        const sym = try std.fmt.allocPrint(allocator, "Symbol({s})", .{value.str_val});
        defer { unsafe { allocator.free(sym); } }
        return try stylize(allocator, sym, "special", opts.colors);
    }
    return null;
}

pub fn formatError(allocator: std.mem.Allocator, value: JsValue): ![]u8 {
    const ename = if (value.name_val.len > 0) value.name_val else "Error";
    if (value.str_val.len > 0) {
        return try std.fmt.allocPrint(allocator, "[{s}: {s}]", .{ ename, value.str_val });
    }
    return try std.fmt.allocPrint(allocator, "[{s}]", .{ename});
}

fn formatBuffer(allocator: std.mem.Allocator, bytes: []const u8): ![]u8 {
    let buf = OwnedBytes.init(allocator);
    try buf.appendSlice("<Buffer");
    const limit = if (bytes.len > 50) 50 else bytes.len;
    let i: usize = 0;
    while (i < limit) : (i += 1) {
        const h = try std.fmt.allocPrint(allocator, " {x:0>2}", .{bytes[i]});
        defer { unsafe { allocator.free(h); } }
        try buf.appendSlice(h);
    }
    if (bytes.len > 50) try buf.appendSlice(" ... ");
    try buf.appendByte('>');
    return try buf.toOwnedSlice();
}

fn formatProperty(
    allocator: std.mem.Allocator,
    prop: JsProp,
    recurse_times: i32?,
    is_arr: bool,
    opts: InspectOptions,
    seen: *std.ArrayList(usize),
): ![]u8 {
    let val_str: ([]u8)? = null;
    if (prop.has_getter) {
        if (prop.has_setter) {
            val_str = try stylize(allocator, "[Getter/Setter]", "special", opts.colors);
        } else {
            val_str = try stylize(allocator, "[Getter]", "special", opts.colors);
        }
    } else if (prop.has_setter) {
        val_str = try stylize(allocator, "[Setter]", "special", opts.colors);
    }

    let final_val: []u8 = undefined;
    if (vs := val_str) {
        final_val = vs;
    } else if (containsId(seen.items, prop.value.id)) {
        final_val = try stylize(allocator, "[Circular]", "special", opts.colors);
    } else {
        let next_depth: i32? = null;
        if (rt := recurse_times) { next_depth = rt - 1; }
        const raw = try formatValue(allocator, prop.value, next_depth, opts, seen);
        defer { unsafe { allocator.free(raw); } }
        final_val = try indentMultiline(allocator, raw, is_arr);
    }
    defer { unsafe { allocator.free(final_val); } }

    let key_str: []u8 = undefined;
    if (!prop.enumerable) {
        key_str = try std.fmt.allocPrint(allocator, "[{s}]", .{prop.key});
    } else if (is_arr && isAllDigits(prop.key)) {
        return try unsafe { allocator.dupe(u8, final_val) };
    } else if (isSimpleIdentifier(prop.key)) {
        key_str = try stylize(allocator, prop.key, "name", opts.colors);
    } else {
        const q = try escapeSingleQuoted(allocator, prop.key);
        defer { unsafe { allocator.free(q); } }
        key_str = try stylize(allocator, q, "string", opts.colors);
    }
    defer { unsafe { allocator.free(key_str); } }

    return try std.fmt.allocPrint(allocator, "{s}: {s}", .{ key_str, final_val });
}

fn formatValue(
    allocator: std.mem.Allocator,
    value: JsValue,
    recurse_times: i32?,
    opts: InspectOptions,
    seen: *std.ArrayList(usize),
): ![]u8 {
    if (prim := try formatPrimitive(allocator, value, opts)) return prim;
    if (isBuffer(value)) return try formatBuffer(allocator, value.bytes);

    let visible_count: usize = 0;
    let i: usize = 0;
    while (i < value.props.len) : (i += 1) {
        if (value.props[i].enumerable || opts.show_hidden) visible_count += 1;
    }

    if (visible_count == 0) {
        if (isFunction(value)) {
            const label = if (value.name_val.len > 0)
                try std.fmt.allocPrint(allocator, "[Function: {s}]", .{value.name_val})
            else
                try unsafe { allocator.dupe(u8, "[Function]") };
            defer { unsafe { allocator.free(label); } }
            return try stylize(allocator, label, "special", opts.colors);
        }
        if (isRegExp(value)) return try stylize(allocator, value.str_val, "regexp", opts.colors);
        if (isDate(value)) return try stylize(allocator, value.str_val, "date", opts.colors);
        if (isError(value)) return try formatError(allocator, value);
    }

    const is_arr = isArray(value);
    const open_b: u8 = if (is_arr) '[' else '{';
    const close_b: u8 = if (is_arr) ']' else '}';

    let base_buf: ([]u8)? = null;
    defer if (b := base_buf) unsafe { allocator.free(b); }
    if (isFunction(value)) {
        base_buf = if (value.name_val.len > 0)
            try std.fmt.allocPrint(allocator, " [Function: {s}]", .{value.name_val})
        else
            try unsafe { allocator.dupe(u8, " [Function]") };
    } else if (isRegExp(value)) {
        base_buf = try std.fmt.allocPrint(allocator, " {s}", .{value.str_val});
    } else if (isDate(value)) {
        base_buf = try std.fmt.allocPrint(allocator, " {s}", .{value.str_val});
    } else if (isError(value)) {
        const ef = try formatError(allocator, value);
        defer { unsafe { allocator.free(ef); } }
        base_buf = try std.fmt.allocPrint(allocator, " {s}", .{ef});
    }
    const base = base_buf ?? "";

    if (visible_count == 0 && (!is_arr || value.items.len == 0)) {
        return try std.fmt.allocPrint(allocator, "{c}{s}{c}", .{ open_b, base, close_b });
    }

    if (rt := recurse_times) {
        if (rt < 0) {
            if (isRegExp(value)) return try stylize(allocator, value.str_val, "regexp", opts.colors);
            return try stylize(allocator, "[Object]", "special", opts.colors);
        }
    }

    if (value.id != 0) try seen.append(allocator, value.id);
    let output: std.ArrayList([]u8) = .empty;
    defer {
        let oi: usize = 0;
        while (oi < output.items.len) : (oi += 1) unsafe { allocator.free(output.items[oi]); }
        output.deinit(allocator);
    }

    if (is_arr) {
        let next_depth: i32? = null;
        if (rt := recurse_times) { next_depth = rt - 1; }
        let ai: usize = 0;
        while (ai < value.items.len) : (ai += 1) {
            const elem = value.items[ai];
            if (containsId(seen.items, elem.id)) {
                try output.append(allocator, try stylize(allocator, "[Circular]", "special", opts.colors));
            } else {
                const raw = try formatValue(allocator, elem, next_depth, opts, seen);
                defer { unsafe { allocator.free(raw); } }
                try output.append(allocator, try indentMultiline(allocator, raw, true));
            }
        }
    }

    i = 0;
    while (i < value.props.len) : (i += 1) {
        const prop = value.props[i];
        if (!prop.enumerable && !opts.show_hidden) continue;
        try output.append(allocator, try formatProperty(allocator, prop, recurse_times, is_arr, opts, seen));
    }

    if (value.id != 0) * = seen.pop();
    return try reduceToSingleString(allocator, output.items, base, open_b, close_b);
}

pub fn inspect(allocator: std.mem.Allocator, value: JsValue, opts: InspectOptions): ![]u8 {
    let seen: std.ArrayList(usize) = .empty;
    defer seen.deinit(allocator);
    return try formatValue(allocator, value, opts.depth, opts, &seen);
}
