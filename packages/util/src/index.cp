// Source: npm/util@0.12.5 (https://github.com/browserify/node-util, MIT) | Upstream LOC: 1057 -> CP LOC: 927 (87.7%)
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { eqIgnoreCase } from "cap:ascii";
import {
    JsValueKind, JsProp, JsValue,
    isArray, isBoolean, isNull, isNullOrUndefined, isNumber, isString, isSymbol,
    isUndefined, isRegExp, isDate, isError, isNativeError, isBuffer, isFunction,
    isPrimitive, isObject, isArgumentsObject, isGeneratorFunction, isAsyncFunction,
    isGeneratorObject, isPromise, isMap, isSet, isWeakMap, isWeakSet, isMapIterator,
    isSetIterator, isArrayBuffer, isSharedArrayBuffer, isDataView,
    isWebAssemblyCompiledModule, isInt8Array, isUint8Array, isUint8ClampedArray,
    isInt16Array, isUint16Array, isInt32Array, isUint32Array, isFloat32Array,
    isFloat64Array, isBigInt64Array, isBigUint64Array, whichTypedArray, isTypedArray,
    isArrayBufferView, isAnyArrayBuffer, isNumberObject, isStringObject,
    isBooleanObject, isBigIntObject, isSymbolObject, isBoxedPrimitive, objectToStringTag,
} from "./types.cp";
import {
    ColorPair, InspectOptions, getColorCode, getStyleColor, stylize,
    escapeSingleQuoted, formatNumberAlloc, formatError, inspect,
} from "./inspect.cp";

export {
    JsValueKind, JsProp, JsValue,
    isArray, isBoolean, isNull, isNullOrUndefined, isNumber, isString, isSymbol,
    isUndefined, isRegExp, isDate, isError, isNativeError, isBuffer, isFunction,
    isPrimitive, isObject, isArgumentsObject, isGeneratorFunction, isAsyncFunction,
    isGeneratorObject, isPromise, isMap, isSet, isWeakMap, isWeakSet, isMapIterator,
    isSetIterator, isArrayBuffer, isSharedArrayBuffer, isDataView,
    isWebAssemblyCompiledModule, isInt8Array, isUint8Array, isUint8ClampedArray,
    isInt16Array, isUint16Array, isInt32Array, isUint32Array, isFloat32Array,
    isFloat64Array, isBigInt64Array, isBigUint64Array, whichTypedArray, isTypedArray,
    isArrayBufferView, isAnyArrayBuffer, isNumberObject, isStringObject,
    isBooleanObject, isBigIntObject, isSymbolObject, isBoxedPrimitive, objectToStringTag,
} from "./types.cp";
export {
    ColorPair, InspectOptions, getColorCode, getStyleColor, stylize,
    escapeSingleQuoted, formatNumberAlloc, formatError, inspect,
} from "./inspect.cp";

pub const MONTHS: [12][]const u8 = [
    "Jan", "Feb", "Mar", "Apr", "May", "Jun",
    "Jul", "Aug", "Sep", "Oct", "Nov", "Dec",
];

fn valueToString(allocator: std.mem.Allocator, v: JsValue): ![]u8 {
    if (isString(v)) return try unsafe { allocator.dupe(u8, v.str_val) };
    if (isNumber(v)) return try formatNumberAlloc(allocator, v.num_val);
    if (isBoolean(v)) return try unsafe { allocator.dupe(u8, if (v.bool_val) "true" else "false") };
    if (isNull(v)) return try unsafe { allocator.dupe(u8, "null") };
    if (isUndefined(v)) return try unsafe { allocator.dupe(u8, "undefined") };
    return try inspect(allocator, v, InspectOptions{});
}

fn valueToJson(allocator: std.mem.Allocator, v: JsValue, seen: *std.ArrayList(usize)): ![]u8 {
    if (v.id != 0) {
        let si: usize = 0;
        while (si < seen.items.len) : (si += 1) {
            if (seen.items[si] == v.id) return try unsafe { allocator.dupe(u8, "[Circular]") };
        }
    }
    if (isNull(v)) return try unsafe { allocator.dupe(u8, "null") };
    if (isUndefined(v)) return try unsafe { allocator.dupe(u8, "undefined") };
    if (isBoolean(v)) return try unsafe { allocator.dupe(u8, if (v.bool_val) "true" else "false") };
    if (isNumber(v)) {
        if (std.math.isNan(v.num_val) || std.math.isInf(v.num_val)) return try unsafe { allocator.dupe(u8, "null") };
        return try formatNumberAlloc(allocator, v.num_val);
    }
    if (isString(v)) {
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try buf.append(allocator, '"');
        let i: usize = 0;
        while (i < v.str_val.len) : (i += 1) {
            const c = v.str_val[i];
            if (c == '"') try buf.appendSlice(allocator, "\\\"")
            else if (c == '\\') try buf.appendSlice(allocator, "\\\\")
            else if (c == '\n') try buf.appendSlice(allocator, "\\n")
            else if (c == '\r') try buf.appendSlice(allocator, "\\r")
            else if (c == '\t') try buf.appendSlice(allocator, "\\t")
            else try buf.append(allocator, c);
        }
        try buf.append(allocator, '"');
        return try buf.toOwnedSlice(allocator);
    }
    if (isArray(v)) {
        if (v.id != 0) try seen.append(allocator, v.id);
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try buf.append(allocator, '[');
        let i: usize = 0;
        while (i < v.items.len) : (i += 1) {
            if (i > 0) try buf.append(allocator, ',');
            const part = try valueToJson(allocator, v.items[i], seen);
            defer { unsafe { allocator.free(part); } }
            try buf.appendSlice(allocator, part);
        }
        try buf.append(allocator, ']');
        if (v.id != 0) * = seen.pop();
        return try buf.toOwnedSlice(allocator);
    }
    if (isObject(v)) {
        if (v.id != 0) try seen.append(allocator, v.id);
        let buf: std.ArrayList(u8) = .empty;
        errdefer buf.deinit(allocator);
        try buf.append(allocator, '{');
        let first = true;
        let i: usize = 0;
        while (i < v.props.len) : (i += 1) {
            const p = v.props[i];
            if (!p.enumerable || isUndefined(p.value)) continue;
            if (!first) try buf.append(allocator, ',');
            first = false;
            try buf.append(allocator, '"');
            try buf.appendSlice(allocator, p.key);
            try buf.appendSlice(allocator, "\":");
            const pv = try valueToJson(allocator, p.value, seen);
            defer { unsafe { allocator.free(pv); } }
            try buf.appendSlice(allocator, pv);
        }
        try buf.append(allocator, '}');
        if (v.id != 0) * = seen.pop();
        return try buf.toOwnedSlice(allocator);
    }
    return try unsafe { allocator.dupe(u8, "null") };
}

pub fn format(allocator: std.mem.Allocator, args: []const JsValue): ![]u8 {
    if (args.len == 0) return try unsafe { allocator.dupe(u8, "") };
    let buf = OwnedBytes.init(allocator);

    if (!isString(args[0])) {
        let i: usize = 0;
        while (i < args.len) : (i += 1) {
            if (i > 0) try buf.appendByte(' ');
            const s = try inspect(allocator, args[i], InspectOptions{});
            defer { unsafe { allocator.free(s); } }
            try buf.appendSlice(s);
        }
        return try buf.toOwnedSlice();
    }

    const fmt_str = args[0].str_val;
    let arg_idx: usize = 1;
    let i: usize = 0;
    while (i < fmt_str.len) {
        if (fmt_str[i] == '%' && i + 1 < fmt_str.len) {
            const spec = fmt_str[i + 1];
            if (spec == '%') {
                try buf.appendByte('%');
                i += 2;
                continue;
            }
            if ((spec == 's' || spec == 'd' || spec == 'j') && arg_idx < args.len) {
                const arg = args[arg_idx];
                arg_idx += 1;
                if (spec == 's') {
                    const s = try valueToString(allocator, arg);
                    defer { unsafe { allocator.free(s); } }
                    try buf.appendSlice(s);
                } else if (spec == 'd') {
                    const ns = if (isNumber(arg))
                        try formatNumberAlloc(allocator, arg.num_val)
                    else if (isBoolean(arg))
                        try unsafe { allocator.dupe(u8, if (arg.bool_val) "1" else "0") }
                    else
                        try unsafe { allocator.dupe(u8, "NaN") };
                    defer { unsafe { allocator.free(ns); } }
                    try buf.appendSlice(ns);
                } else {
                    let seen: std.ArrayList(usize) = .empty;
                    defer seen.deinit(allocator);
                    const js = try valueToJson(allocator, arg, &seen);
                    defer { unsafe { allocator.free(js); } }
                    try buf.appendSlice(js);
                }
                i += 2;
                continue;
            }
        }
        try buf.appendByte(fmt_str[i]);
        i += 1;
    }

    while (arg_idx < args.len) : (arg_idx += 1) {
        const extra = args[arg_idx];
        try buf.appendByte(' ');
        if (isNull(extra) || !isObject(extra)) {
            const s = try valueToString(allocator, extra);
            defer { unsafe { allocator.free(s); } }
            try buf.appendSlice(s);
        } else {
            const s = try inspect(allocator, extra, InspectOptions{});
            defer { unsafe { allocator.free(s); } }
            try buf.appendSlice(s);
        }
    }
    return try buf.toOwnedSlice();
}

fn matchWildcardCI(pattern: []const u8, text: []const u8): bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;
    while (ti < text.len) {
        if (pi < pattern.len && pattern[pi] == '*') {
            star_pi = pi; star_ti = ti; pi += 1;
        } else if (pi < pattern.len && ((pattern[pi] | 0x20) == (text[ti] | 0x20) &&
            ((pattern[pi] >= 'a' && pattern[pi] <= 'z') || (pattern[pi] >= 'A' && pattern[pi] <= 'Z')) || pattern[pi] == text[ti])) {
            pi += 1; ti += 1;
        } else if (sp := star_pi) {
            pi = sp + 1; star_ti += 1; ti = star_ti;
        } else return false;
    }
    while (pi < pattern.len && pattern[pi] == '*') : (pi += 1) {}
    return pi == pattern.len;
}

pub fn debuglogEnabled(node_debug_env: []const u8, section: []const u8): bool {
    if (node_debug_env.len == 0 || section.len == 0) return false;
    let it = std.mem.splitScalar(u8, node_debug_env, ',');
    while (pat := it.next()) {
        const trimmed = std.mem.trim(u8, pat, " \t");
        if (trimmed.len > 0 && matchWildcardCI(trimmed, section)) return true;
    }
    return false;
}

pub fn formatDebuglog(allocator: std.mem.Allocator, node_debug_env: []const u8, section: []const u8, pid: u32, args: []const JsValue): !([]u8)? {
    if (!debuglogEnabled(node_debug_env, section)) return null;
    let upper = try unsafe { allocator.alloc(u8, section.len) };
    defer { unsafe { allocator.free(upper); } }
    let i: usize = 0;
    while (i < section.len) : (i += 1) {
        const c = section[i];
        upper[i] = if (c >= 'a' && c <= 'z') c - 32 else c;
    }
    const msg = try format(allocator, args);
    defer { unsafe { allocator.free(msg); } }
    return try std.fmt.allocPrint(allocator, "{s} {d}: {s}", .{ upper, pid, msg });
}

pub struct DeprecateGuard {
    pub msg: []const u8,
    pub warned: bool = false,
    pub no_deprecation: bool = false,
    pub throw_deprecation: bool = false,

    pub fn invoke(*_): !([]const u8)? {
        if (_.no_deprecation || _.warned) return null;
        _.warned = true;
        if (_.throw_deprecation) return error.Deprecated;
        return _.msg;
    }
}

pub fn timestamp(allocator: std.mem.Allocator, day: u8, month_zero_indexed: u8, hour: u8, minute: u8, second: u8): ![]u8 {
    const mon = if (month_zero_indexed < 12) MONTHS[month_zero_indexed] else "Jan";
    return try std.fmt.allocPrint(allocator, "{d} {s} {d:0>2}:{d:0>2}:{d:0>2}", .{ day, mon, hour, minute, second });
}

pub fn extendProps(allocator: std.mem.Allocator, origin: []const JsProp, add: []const JsProp): ![]JsProp {
    let out: std.ArrayList(JsProp) = .empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, origin);
    let i: usize = 0;
    while (i < add.len) : (i += 1) {
        const p = add[i];
        if (!p.enumerable) continue;
        let replaced = false;
        let j: usize = 0;
        while (j < out.items.len) : (j += 1) {
            if (std.mem.eql(u8, out.items[j].key, p.key)) {
                out.items[j] = p;
                replaced = true;
                break;
            }
        }
        if (!replaced) try out.append(allocator, p);
    }
    return try out.toOwnedSlice(allocator);
}

pub fn callbackifyWrapReason(reason: ([]const u8)?): []const u8 {
    if (r := reason) {
        if (r.len > 0) return r;
    }
    return "Promise was rejected with a falsy value";
}
