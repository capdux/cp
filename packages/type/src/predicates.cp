// Type predicates (is) and validators (ensure) for reference/collection/function types (npm/type@2.7.3).
import { isSpace } from "cap:ascii";
import {
    JsKind,
    JsEntry,
    JsValue,
    TypeErrorDetail,
    EnsureOptions,
    EnsureResult,
    INVALID_ITEMS_LIMIT,
    toShortString,
    resolveErrorMessage,
    resolveException,
    containsKey,
} from "./value.cp";
import { isObject, coerceArrayLength } from "./coerce.cp";
const std = @import("std");

pub fn ensureObject(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isObject(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected an object for %n, received %v"
    else
        "%v is not an object";
    return try resolveException(allocator, value, msg, options);
}

pub fn isPrototype(value: JsValue): bool {
    return value.kind == JsKind.Prototype;
}

pub fn isPlainObject(value: JsValue): bool {
    return value.kind == JsKind.PlainObject;
}

pub fn ensurePlainObject(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let main_msg = if (options.name.len > 0)
        "Expected a plain object for %n, received %v"
    else
        "%v is not a plain object";

    if (!isPlainObject(value)) {
        return try resolveException(allocator, value, main_msg, options);
    }

    if (options.has_allowed_keys) {
        let invalid_keys = std.ArrayList(string).empty;
        defer invalid_keys.deinit(allocator);
        for (entry of value.entries) {
            if (!containsKey(options.allowed_keys, entry.key)) {
                try invalid_keys.append(allocator, entry.key);
                if (invalid_keys.items.len == INVALID_ITEMS_LIMIT) break;
            }
        }
        if (invalid_keys.items.len > 0) {
            let base = try resolveErrorMessage(allocator, main_msg, value, options);
            defer allocator.free(base);
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(allocator);
            try buf.appendSlice(allocator, base);
            try buf.appendSlice(allocator, ".\n           Following keys are unexpected:");
            for (k of invalid_keys.items) {
                try buf.appendSlice(allocator, "\n             - ");
                try buf.appendSlice(allocator, k);
            }
            return EnsureResult.failure(TypeErrorDetail{
                message: try buf.toOwnedSlice(allocator),
                code: options.error_code,
                error_name: options.error_name,
            });
        }
    }

    if (ensure_prop_fn := options.ensure_property_value) {
        let coerced_entries = std.ArrayList(JsEntry).empty;
        errdefer coerced_entries.deinit(allocator);
        let invalid_keys = std.ArrayList(string).empty;
        defer invalid_keys.deinit(allocator);

        for (entry of value.entries) {
            let res = try ensure_prop_fn(allocator, entry.value, EnsureOptions{});
            if (!res.ok) {
                allocator.free(res.err_detail.message);
                try invalid_keys.append(allocator, entry.key);
                if (invalid_keys.items.len == INVALID_ITEMS_LIMIT) break;
                continue;
            }
            if (invalid_keys.items.len == 0) {
                try coerced_entries.append(allocator, JsEntry{ key: entry.key, value: res.value });
            }
        }
        if (invalid_keys.items.len > 0) {
            coerced_entries.deinit(allocator);
            let base = try resolveErrorMessage(allocator, main_msg, value, options);
            defer allocator.free(base);
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(allocator);
            try buf.appendSlice(allocator, base);
            try buf.appendSlice(allocator, ".\n           Following properties are invalid:");
            for (k of invalid_keys.items) {
                try buf.appendSlice(allocator, "\n             - ");
                try buf.appendSlice(allocator, k);
            }
            return EnsureResult.failure(TypeErrorDetail{
                message: try buf.toOwnedSlice(allocator),
                code: options.error_code,
                error_name: options.error_name,
            });
        }
        return EnsureResult.success(JsValue.fromPlainObject(try coerced_entries.toOwnedSlice(allocator)));
    }

    return EnsureResult.success(value);
}

pub fn isArray(value: JsValue): bool {
    return value.kind == JsKind.Array;
}

pub fn ensureArray(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let main_msg = if (options.name.len > 0)
        "Expected an array for %n, received %v"
    else
        "%v is not an array";

    if (!isArray(value)) {
        return try resolveException(allocator, value, main_msg, options);
    }

    if (ensure_item_fn := options.ensure_item) {
        let coerced_items = std.ArrayList(JsValue).empty;
        errdefer coerced_items.deinit(allocator);
        let invalid_items = std.ArrayList(JsValue).empty;
        defer invalid_items.deinit(allocator);

        for (item of value.items) {
            let res = try ensure_item_fn(allocator, item, EnsureOptions{});
            if (!res.ok) {
                allocator.free(res.err_detail.message);
                try invalid_items.append(allocator, item);
                if (invalid_items.items.len == INVALID_ITEMS_LIMIT) break;
                continue;
            }
            if (invalid_items.items.len == 0) {
                try coerced_items.append(allocator, res.value);
            }
        }
        if (invalid_items.items.len > 0) {
            coerced_items.deinit(allocator);
            let base = try resolveErrorMessage(allocator, main_msg, value, options);
            defer allocator.free(base);
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(allocator);
            try buf.appendSlice(allocator, base);
            try buf.appendSlice(allocator, ".\n           Following items are invalid:");
            for (inv of invalid_items.items) {
                let s = try toShortString(allocator, inv);
                defer allocator.free(s);
                try buf.appendSlice(allocator, "\n             - ");
                try buf.appendSlice(allocator, s);
            }
            return EnsureResult.failure(TypeErrorDetail{
                message: try buf.toOwnedSlice(allocator),
                code: options.error_code,
                error_name: options.error_name,
            });
        }
        return EnsureResult.success(JsValue.fromArray(try coerced_items.toOwnedSlice(allocator)));
    }

    return EnsureResult.success(value);
}

pub fn isArrayLike(value: JsValue, options: EnsureOptions): bool {
    if (!isObject(value)) {
        if (options.allow_string && value.kind == JsKind.String) return true;
        return false;
    }
    if (isFunction(value)) return false;
    if (!value.has_length) return false;
    return coerceArrayLength(JsValue.fromNumber(value.length_val)) != null;
}

pub fn ensureArrayLike(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isArrayLike(value, options)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected an array like for %n, received %v"
    else
        "%v is not an array like";
    return try resolveException(allocator, value, msg, options);
}

pub fn isIterable(value: JsValue, options: EnsureOptions): bool {
    if (!isObject(value)) {
        if (!options.allow_string || value.kind != JsKind.String) return false;
    }
    if (!value.is_iterable_flag) return false;
    if (options.deny_empty) {
        if (value.kind == JsKind.String) return value.str_val.len > 0;
        if (value.kind == JsKind.Map) return value.entries.len > 0;
        return value.items.len > 0;
    }
    return true;
}

pub fn ensureIterable(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    let main_msg = if (options.name.len > 0)
        "Expected an iterable for %n, received %v"
    else
        "%v is not expected iterable";

    if (!isIterable(value, options)) {
        return try resolveException(allocator, value, main_msg, options);
    }

    if (ensure_item_fn := options.ensure_item) {
        let coerced_items = std.ArrayList(JsValue).empty;
        errdefer coerced_items.deinit(allocator);
        let invalid_items = std.ArrayList(JsValue).empty;
        defer invalid_items.deinit(allocator);

        if (value.kind == JsKind.String) {
            let idx: usize = 0;
            while (idx < value.str_val.len) {
                let ch = JsValue.fromString(value.str_val[idx..(idx + 1)]);
                let res = try ensure_item_fn(allocator, ch, EnsureOptions{});
                if (!res.ok) {
                    allocator.free(res.err_detail.message);
                    try invalid_items.append(allocator, ch);
                    if (invalid_items.items.len == INVALID_ITEMS_LIMIT) break;
                    idx += 1;
                    continue;
                }
                if (invalid_items.items.len == 0) {
                    try coerced_items.append(allocator, res.value);
                }
                idx += 1;
            }
        } else {
            for (item of value.items) {
                let res = try ensure_item_fn(allocator, item, EnsureOptions{});
                if (!res.ok) {
                    allocator.free(res.err_detail.message);
                    try invalid_items.append(allocator, item);
                    if (invalid_items.items.len == INVALID_ITEMS_LIMIT) break;
                    continue;
                }
                if (invalid_items.items.len == 0) {
                    try coerced_items.append(allocator, res.value);
                }
            }
        }

        if (invalid_items.items.len > 0) {
            coerced_items.deinit(allocator);
            let base = try resolveErrorMessage(allocator, main_msg, value, options);
            defer allocator.free(base);
            let buf = std.ArrayList(u8).empty;
            defer buf.deinit(allocator);
            try buf.appendSlice(allocator, base);
            try buf.appendSlice(allocator, ".\n           Following items are invalid:");
            for (inv of invalid_items.items) {
                let s = try toShortString(allocator, inv);
                defer allocator.free(s);
                try buf.appendSlice(allocator, "\n             - ");
                try buf.appendSlice(allocator, s);
            }
            return EnsureResult.failure(TypeErrorDetail{
                message: try buf.toOwnedSlice(allocator),
                code: options.error_code,
                error_name: options.error_name,
            });
        }
        return EnsureResult.success(JsValue.fromArray(try coerced_items.toOwnedSlice(allocator)));
    }

    return EnsureResult.success(value);
}

pub fn isFunction(value: JsValue): bool {
    return value.kind == JsKind.Function || value.kind == JsKind.PlainFunction || value.kind == JsKind.Constructor;
}

pub fn ensureFunction(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isFunction(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a function for %n, received %v"
    else
        "%v is not a function";
    return try resolveException(allocator, value, msg, options);
}

fn startsWithClassKeyword(src: string): bool {
    let i: usize = 0;
    while (i < src.len && isSpace(src[i])) i += 1;
    let rest = src[i..];
    if (rest.len < 6) return false;
    if (!std.mem.eql(u8, rest[0..5], "class")) return false;
    let next = rest[5];
    return isSpace(next) || next == '{' || next == '/';
}

fn startsWithFunctionKeyword(src: string): bool {
    let i: usize = 0;
    while (i < src.len && isSpace(src[i])) i += 1;
    let rest = src[i..];
    if (rest.len < 9) return false;
    if (!std.mem.eql(u8, rest[0..8], "function")) return false;
    let next = rest[8];
    return isSpace(next) || next == '(';
}

pub fn isPlainFunction(value: JsValue): bool {
    if (!isFunction(value)) return false;
    if (value.kind == JsKind.PlainFunction) return true;
    if (value.kind == JsKind.Constructor && startsWithClassKeyword(value.str_val)) return false;
    if (value.str_val.len > 0 && startsWithClassKeyword(value.str_val)) return false;
    return true;
}

pub fn ensurePlainFunction(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isPlainFunction(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a plain function for %n, received %v"
    else
        "%v is not a plain function";
    return try resolveException(allocator, value, msg, options);
}

pub fn isConstructor(value: JsValue): bool {
    if (!isFunction(value)) return false;
    if (value.kind == JsKind.Constructor) return true;
    if (value.str_val.len == 0) return false;
    return startsWithClassKeyword(value.str_val) || startsWithFunctionKeyword(value.str_val);
}

pub fn ensureConstructor(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isConstructor(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a constructor function for %n, received %v"
    else
        "%v is not a constructor function";
    return try resolveException(allocator, value, msg, options);
}

pub fn isDate(value: JsValue): bool {
    if (value.kind != JsKind.Date) return false;
    return !std.math.isNan(value.date_ms);
}

pub fn ensureDate(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isDate(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a date for %n, received %v"
    else
        "%v is not a date";
    return try resolveException(allocator, value, msg, options);
}

pub fn isError(value: JsValue): bool {
    return value.kind == JsKind.Error;
}

pub fn ensureError(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isError(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected an error for %n, received %v"
    else
        "%v is not an error";
    return try resolveException(allocator, value, msg, options);
}

pub fn isRegExp(value: JsValue): bool {
    return value.kind == JsKind.RegExp;
}

pub fn ensureRegExp(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isRegExp(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a regular expression for %n, received %v"
    else
        "%v is not a regular expression";
    return try resolveException(allocator, value, msg, options);
}

pub fn isMap(value: JsValue): bool {
    return value.kind == JsKind.Map;
}

pub fn ensureMap(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isMap(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a map for %n, received %v"
    else
        "%v is not a map";
    return try resolveException(allocator, value, msg, options);
}

pub fn isSet(value: JsValue): bool {
    return value.kind == JsKind.Set;
}

pub fn ensureSet(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isSet(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a set for %n, received %v"
    else
        "%v is not a set";
    return try resolveException(allocator, value, msg, options);
}

pub fn isPromise(value: JsValue): bool {
    return value.kind == JsKind.Promise;
}

pub fn ensurePromise(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isPromise(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a promise for %n, received %v"
    else
        "%v is not a promise";
    return try resolveException(allocator, value, msg, options);
}

pub fn isThenable(value: JsValue): bool {
    if (!isObject(value)) return false;
    return value.kind == JsKind.Thenable || value.kind == JsKind.Promise || value.is_thenable_flag;
}

pub fn ensureThenable(allocator: std.mem.Allocator, value: JsValue, options: EnsureOptions): EnsureResult ! anyerror {
    if (isThenable(value)) return EnsureResult.success(value);
    let msg = if (options.name.len > 0)
        "Expected a thenable for %n, received %v"
    else
        "%v is not a thenable";
    return try resolveException(allocator, value, msg, options);
}
