// Runtime value representation, short string formatting, and error resolution for npm/type@2.7.3.
import { strEq, isSpace } from "cap:ascii";
const std = @import("std");

pub const MAX_SAFE_INTEGER: i64 = 9007199254740991;
pub const MIN_SAFE_INTEGER: i64 = -9007199254740991;
pub const MAX_TIME_VALUE: i64 = 8640000000000000;
pub const INVALID_ITEMS_LIMIT: usize = 3;

pub enum JsKind {
    Undefined, Null, Boolean, Number, BigInt, String, Symbol,
    Function, PlainFunction, Constructor, Array, ArrayLike, Date, RegExp,
    Error, Map, Set, Promise, Thenable, PlainObject, Object, Prototype, Iterable,
}

pub struct JsEntry {
    key: string;
    value: JsValue;
}

pub struct JsValue {
    kind: JsKind;
    bool_val: bool = false;
    num_val: f64 = 0.0;
    bigint_val: i128 = 0;
    str_val: string = "";
    items: []const JsValue = &.{};
    entries: []const JsEntry = &.{};
    date_ms: f64 = 0.0;
    non_coercible: bool = false;
    has_custom_to_string: bool = false;
    custom_to_string: string = "";
    has_length: bool = false;
    length_val: f64 = 0.0;
    is_iterable_flag: bool = false;
    is_thenable_flag: bool = false;
    error_name: string = "";
    regex_flags: string = "";

    pub static fn undefinedVal(): JsValue { return JsValue{ kind: JsKind.Undefined }; }
    pub static fn nullVal(): JsValue { return JsValue{ kind: JsKind.Null }; }
    pub static fn fromBool(v: bool): JsValue { return JsValue{ kind: JsKind.Boolean, bool_val: v }; }
    pub static fn fromNumber(v: f64): JsValue { return JsValue{ kind: JsKind.Number, num_val: v }; }
    pub static fn fromInt(v: i64): JsValue { return JsValue{ kind: JsKind.Number, num_val: @floatFromInt(v) }; }
    pub static fn fromBigInt(v: i128): JsValue { return JsValue{ kind: JsKind.BigInt, bigint_val: v }; }
    pub static fn fromString(s: string): JsValue {
        return JsValue{ kind: JsKind.String, str_val: s, has_length: true, length_val: @floatFromInt(s.len), is_iterable_flag: true };
    }
    pub static fn fromSymbol(desc: string): JsValue { return JsValue{ kind: JsKind.Symbol, str_val: desc }; }
    pub static fn fromFunction(source: string): JsValue { return JsValue{ kind: JsKind.Function, str_val: source }; }
    pub static fn fromPlainFunction(source: string): JsValue { return JsValue{ kind: JsKind.PlainFunction, str_val: source }; }
    pub static fn fromConstructor(source: string): JsValue { return JsValue{ kind: JsKind.Constructor, str_val: source }; }
    pub static fn fromArray(items: []const JsValue): JsValue {
        return JsValue{ kind: JsKind.Array, items: items, has_length: true, length_val: @floatFromInt(items.len), is_iterable_flag: true };
    }
    pub static fn fromArrayLike(items: []const JsValue, length_val: f64): JsValue {
        return JsValue{ kind: JsKind.ArrayLike, items: items, has_length: true, length_val: length_val };
    }
    pub static fn fromDate(ms: f64): JsValue { return JsValue{ kind: JsKind.Date, date_ms: ms, num_val: ms }; }
    pub static fn fromRegExp(pattern: string, flags: string): JsValue { return JsValue{ kind: JsKind.RegExp, str_val: pattern, regex_flags: flags }; }
    pub static fn fromError(name: string, message: string): JsValue { return JsValue{ kind: JsKind.Error, error_name: name, str_val: message }; }
    pub static fn fromMap(entries: []const JsEntry): JsValue { return JsValue{ kind: JsKind.Map, entries: entries, is_iterable_flag: true }; }
    pub static fn fromSet(items: []const JsValue): JsValue { return JsValue{ kind: JsKind.Set, items: items, is_iterable_flag: true }; }
    pub static fn fromPromise(): JsValue { return JsValue{ kind: JsKind.Promise, is_thenable_flag: true }; }
    pub static fn fromThenable(): JsValue { return JsValue{ kind: JsKind.Thenable, is_thenable_flag: true }; }
    pub static fn fromPlainObject(entries: []const JsEntry): JsValue { return JsValue{ kind: JsKind.PlainObject, entries: entries }; }
    pub static fn fromObject(entries: []const JsEntry): JsValue { return JsValue{ kind: JsKind.Object, entries: entries }; }
    pub static fn fromPrototype(): JsValue { return JsValue{ kind: JsKind.Prototype }; }
    pub static fn fromIterable(items: []const JsValue): JsValue { return JsValue{ kind: JsKind.Iterable, items: items, is_iterable_flag: true }; }
    pub static fn nonCoercibleObject(): JsValue { return JsValue{ kind: JsKind.Object, non_coercible: true }; }
    pub fn withCustomToString(s: string): JsValue {
        let out: JsValue = _.*;
        out.has_custom_to_string = true;
        out.custom_to_string = s;
        return out;
    }
}

pub struct TypeErrorDetail {
    message: string;
    code: string = "";
    error_name: string = "TypeError";
}

pub type EnsureItemFn = *const fn (allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions) anyerror!EnsureResult;

pub struct EnsureOptions {
    name: string = "";
    error_message: string = "";
    error_code: string = "";
    error_name: string = "TypeError";
    is_optional: bool = false;
    has_default: bool = false;
    default_val: JsValue = JsValue.undefinedVal();
    has_min: bool = false;
    min_val: f64 = 0.0;
    has_max: bool = false;
    max_val: f64 = 0.0;
    allow_string: bool = false;
    deny_empty: bool = false;
    allowed_keys: []const string = &.{};
    has_allowed_keys: bool = false;
    ensure_item: EnsureItemFn? = null;
    ensure_property_value: EnsureItemFn? = null;
}

pub struct EnsureResult {
    ok: bool;
    value: JsValue;
    err_detail: TypeErrorDetail;

    pub static fn success(val: JsValue): EnsureResult {
        return EnsureResult{ ok: true, value: val, err_detail: TypeErrorDetail{ message: "" } };
    }
    pub static fn failure(detail: TypeErrorDetail): EnsureResult {
        return EnsureResult{ ok: false, value: JsValue.undefinedVal(), err_detail: detail };
    }
}

pub fn formatNumberString(allocator: std.mem.Allocator, num: f64): string ! anyerror {
    if (std.math.isNan(num)) return try allocator.dupe(u8, "NaN");
    if (std.math.isPositiveInf(num)) return try allocator.dupe(u8, "Infinity");
    if (std.math.isNegativeInf(num)) return try allocator.dupe(u8, "-Infinity");
    if (num == 0.0) return try allocator.dupe(u8, "0");
    let trunc = @trunc(num);
    if (trunc == num && @abs(num) < 1e15) {
        let iv: i64 = @intFromFloat(trunc);
        return try std.fmt.allocPrint(allocator, "{d}", .{iv});
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{num});
}

pub struct OptString {
    has_value: bool;
    value: string;

    pub static fn some(v: string): OptString { return OptString{ has_value: true, value: v }; }
    pub static fn none(): OptString { return OptString{ has_value: false, value: "" }; }
}

pub fn safeToString(allocator: std.mem.Allocator, value: JsValue): OptString ! anyerror {
    if (value.non_coercible) return OptString.none();
    if (value.has_custom_to_string) return OptString.some(try allocator.dupe(u8, value.custom_to_string));
    switch (value.kind) {
        JsKind.Undefined => return OptString.some(try allocator.dupe(u8, "undefined")),
        JsKind.Null => return OptString.some(try allocator.dupe(u8, "null")),
        JsKind.Boolean => return OptString.some(try allocator.dupe(u8, if (value.bool_val) "true" else "false")),
        JsKind.Number => return OptString.some(try formatNumberString(allocator, value.num_val)),
        JsKind.BigInt => return OptString.some(try std.fmt.allocPrint(allocator, "{d}", .{value.bigint_val})),
        JsKind.String => return OptString.some(try allocator.dupe(u8, value.str_val)),
        JsKind.Symbol => return OptString.some(try std.fmt.allocPrint(allocator, "Symbol({s})", .{value.str_val})),
        JsKind.Function, JsKind.PlainFunction, JsKind.Constructor => {
            return OptString.some(try allocator.dupe(u8, if (value.str_val.len > 0) value.str_val else "function () {}"));
        },
        JsKind.Array => {
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(allocator);
            let i: usize = 0;
            while (i < value.items.len) {
                if (i > 0) try buf.append(allocator, ',');
                let s_opt = try safeToString(allocator, value.items[i]);
                if (s_opt.has_value) {
                    defer allocator.free(s_opt.value);
                    try buf.appendSlice(allocator, s_opt.value);
                }
                i += 1;
            }
            return OptString.some(try buf.toOwnedSlice(allocator));
        },
        JsKind.Date => {
            if (std.math.isNan(value.date_ms)) return OptString.some(try allocator.dupe(u8, "Invalid Date"));
            let iv: i64 = @intFromFloat(@trunc(value.date_ms));
            return OptString.some(try std.fmt.allocPrint(allocator, "Date({d})", .{iv}));
        },
        JsKind.RegExp => return OptString.some(try std.fmt.allocPrint(allocator, "/{s}/{s}", .{ value.str_val, value.regex_flags })),
        JsKind.Error => {
            let ename = if (value.error_name.len > 0) value.error_name else "Error";
            if (value.str_val.len == 0) return OptString.some(try allocator.dupe(u8, ename));
            return OptString.some(try std.fmt.allocPrint(allocator, "{s}: {s}", .{ ename, value.str_val }));
        },
        JsKind.Map => return OptString.some(try allocator.dupe(u8, "[object Map]")),
        JsKind.Set => return OptString.some(try allocator.dupe(u8, "[object Set]")),
        JsKind.Promise => return OptString.some(try allocator.dupe(u8, "[object Promise]")),
        else => return OptString.some(try allocator.dupe(u8, "[object Object]")),
    }
}

pub fn toShortString(allocator: std.mem.Allocator, value: JsValue): string ! anyerror {
    let raw_opt = try safeToString(allocator, value);
    if (!raw_opt.has_value) return try allocator.dupe(u8, "<Non-coercible to string value>");
    let raw = raw_opt.value;
    defer allocator.free(raw);

    let trimmed = std.ArrayList(u8).empty;
    defer trimmed.deinit(allocator);
    if (raw.len > 100) {
        try trimmed.appendSlice(allocator, raw[0..99]);
        try trimmed.appendSlice(allocator, "\xe2\x80\xa6");
    } else {
        try trimmed.appendSlice(allocator, raw);
    }

    let out = std.ArrayList(u8).empty;
    defer out.deinit(allocator);
    let src = trimmed.items;
    let i: usize = 0;
    while (i < src.len) {
        if (src[i] == '\n') {
            try out.appendSlice(allocator, "\\n");
            i += 1;
        } else if (src[i] == '\r') {
            try out.appendSlice(allocator, "\\r");
            i += 1;
        } else if (i + 2 < src.len && src[i] == 0xe2 && src[i + 1] == 0x80 && src[i + 2] == 0xa8) {
            try out.appendSlice(allocator, "\\u2028");
            i += 3;
        } else if (i + 2 < src.len && src[i] == 0xe2 && src[i + 1] == 0x80 && src[i + 2] == 0xa9) {
            try out.appendSlice(allocator, "\\u2029");
            i += 3;
        } else {
            try out.append(allocator, src[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn resolveErrorMessage(allocator: std.mem.Allocator, default_message: string, value: JsValue, options: EnsureOptions): string ! anyerror {
    let tmpl = if (options.error_message.len > 0) options.error_message else default_message;
    let val_idx = std.mem.indexOf(u8, tmpl, "%v");
    let name_idx = if (options.name.len > 0) std.mem.indexOf(u8, tmpl, "%n") else null;
    if (val_idx == null && name_idx == null) return try allocator.dupe(u8, tmpl);

    let val_token: string? = if (val_idx != null) try toShortString(allocator, value) else null;
    defer if (vt := val_token) allocator.free(vt);

    let out = std.ArrayList(u8).empty;
    defer out.deinit(allocator);
    if (name_idx != null && val_idx != null) {
        let ni = name_idx.?;
        let vi = val_idx.?;
        if (ni < vi) {
            try out.appendSlice(allocator, tmpl[0..ni]);
            try out.appendSlice(allocator, options.name);
            try out.appendSlice(allocator, tmpl[(ni + 2)..vi]);
            try out.appendSlice(allocator, val_token.?);
            try out.appendSlice(allocator, tmpl[(vi + 2)..]);
        } else {
            try out.appendSlice(allocator, tmpl[0..vi]);
            try out.appendSlice(allocator, val_token.?);
            try out.appendSlice(allocator, tmpl[(vi + 2)..ni]);
            try out.appendSlice(allocator, options.name);
            try out.appendSlice(allocator, tmpl[(ni + 2)..]);
        }
        return try out.toOwnedSlice(allocator);
    }
    if (ni := name_idx) {
        try out.appendSlice(allocator, tmpl[0..ni]);
        try out.appendSlice(allocator, options.name);
        try out.appendSlice(allocator, tmpl[(ni + 2)..]);
        return try out.toOwnedSlice(allocator);
    }
    let vi = val_idx.?;
    try out.appendSlice(allocator, tmpl[0..vi]);
    try out.appendSlice(allocator, val_token.?);
    try out.appendSlice(allocator, tmpl[(vi + 2)..]);
    return try out.toOwnedSlice(allocator);
}

pub fn resolveException(allocator: std.mem.Allocator, value: JsValue, default_message: string, options: EnsureOptions): EnsureResult ! anyerror {
    if (value.kind == JsKind.Undefined || value.kind == JsKind.Null) {
        if (options.has_default) return EnsureResult.success(options.default_val);
        if (options.is_optional) return EnsureResult.success(JsValue.nullVal());
    }
    let msg = try resolveErrorMessage(allocator, default_message, value, options);
    let ename = if (options.error_name.len > 0) options.error_name else "TypeError";
    return EnsureResult.failure(TypeErrorDetail{ message: msg, code: options.error_code, error_name: ename });
}

pub fn ensureMin(allocator: std.mem.Allocator, raw_value: JsValue, coerced: f64, options: EnsureOptions): EnsureResult ! anyerror {
    if (!options.has_min || coerced >= options.min_val) return EnsureResult.success(raw_value);
    let msg = if (options.name.len > 0) "Expected %n to be greater or equal than min, received %v" else "%v is less than min";
    return try resolveException(allocator, raw_value, msg, options);
}

pub fn ensureMax(allocator: std.mem.Allocator, raw_value: JsValue, coerced: f64, options: EnsureOptions): EnsureResult ! anyerror {
    if (!options.has_max || coerced <= options.max_val) return EnsureResult.success(raw_value);
    let msg = if (options.name.len > 0) "Expected %n to be less or equal than max, received %v" else "%v is greater than max";
    return try resolveException(allocator, raw_value, msg, options);
}

pub fn trimWhitespace(s: string): string {
    let start: usize = 0;
    let end: usize = s.len;
    while (start < end && isSpace(s[start])) start += 1;
    while (end > start && isSpace(s[end - 1])) end -= 1;
    return s[start..end];
}

pub fn containsKey(keys: []const string, target: string): bool {
    for (k of keys) {
        if (strEq(k, target)) return true;
    }
    return false;
}
