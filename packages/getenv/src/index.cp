// Source: npm/getenv@2.0.0 (https://github.com/ctavan/node-getenv, MIT) | Upstream LOC: 151 -> CP LOC: 174 (115.2%)
const std = @import("std");
import { eqIgnoreCase, isDigit, trim } from "cap:ascii";
import { URL } from "cap:url";

pub const GetEnvError = error{
    Nonexistent,
    DisabledFallbacks,
    NoInteger,
    Infinity,
    NoFloat,
    NoBoolean,
    ArrayUndefinedType,
    InvalidSpec,
    OutOfMemory,
};

pub const ValueType = enum {
    str,
    int,
    float,
    boolean,
    boolish,
    url,
};

pub const TypedValue = union(enum) {
    str: string,
    int: i64,
    float: f64,
    boolean: bool,
    url: URL,
    none: void,
};

pub struct MultiSpec {
    key: string;
    var_name: string;
    fallback: string? = null;
    value_type: ValueType = .str;
}

pub struct MultiEntry {
    key: string;
    value: TypedValue;
}

pub struct GetEnv {
    fallbacks_disabled: bool = false;
    throw_error: bool = true;

    pub static fn init(): GetEnv {
        return GetEnv{};
    }

    pub fn disableFallbacks(*_) { _.fallbacks_disabled = true; }
    pub fn enableFallbacks(*_) { _.fallbacks_disabled = false; }
    pub fn disableErrors(*_) { _.throw_error = false; }
    pub fn enableErrors(*_) { _.throw_error = true; }

    pub fn rawValue(var_name: string, fallback: string?): GetEnvError!(string?) {
        if (val := readProcessEnv(var_name)) return val;
        if (fallback == null && !_.throw_error) return null;
        if (fallback == null) return error.Nonexistent;
        if (_.fallbacks_disabled) return error.DisabledFallbacks;
        return fallback.?;
    }

    pub fn str(var_name: string, fallback: string?): GetEnvError!(string?) {
        return try _.rawValue(var_name, fallback);
    }

    pub fn int(var_name: string, fallback: string?): GetEnvError!(i64?) {
        const val = (try _.rawValue(var_name, fallback)) orelse return null;
        return try parseInt(val);
    }

    pub fn float(var_name: string, fallback: string?): GetEnvError!(f64?) {
        const val = (try _.rawValue(var_name, fallback)) orelse return null;
        return try parseFloat(val);
    }

    pub fn boolean(var_name: string, fallback: string?): GetEnvError!(bool?) {
        const val = (try _.rawValue(var_name, fallback)) orelse return null;
        return try parseBool(val);
    }

    pub fn boolish(var_name: string, fallback: string?): GetEnvError!(bool?) {
        const val = (try _.rawValue(var_name, fallback)) orelse return null;
        return try parseBoolish(val);
    }

    pub fn url(var_name: string, fallback: string?): GetEnvError!(URL?) {
        const val = (try _.rawValue(var_name, fallback)) orelse return null;
        return URL.parseSlice(val);
    }

    pub fn array(alloc: std.mem.Allocator, var_name: string, value_type: ValueType, fallback: string?, separator: u8): GetEnvError![]TypedValue {
        const val = (try _.rawValue(var_name, fallback)) orelse return try unsafe { alloc.alloc(TypedValue, 0) };
        let list: std.ArrayListUnmanaged(TypedValue) = .empty;
        errdefer list.deinit(alloc);
        let it = std.mem.splitScalar(u8, val, separator);
        while (part := it.next()) {
            const item = if (separator == ',') trim(part) else part;
            try list.append(alloc, try convertValue(value_type, item));
        }
        return list.toOwnedSlice(alloc);
    }

    pub fn multi(alloc: std.mem.Allocator, specs: []const MultiSpec): GetEnvError![]MultiEntry {
        let out = try unsafe { alloc.alloc(MultiEntry, specs.len) };
        errdefer { unsafe { alloc.free(out); } }
        for (i of 0..specs.len) {
            const s = specs[i];
            const raw = try _.rawValue(s.var_name, s.fallback);
            const tv: TypedValue = if (v := raw) try convertValue(s.value_type, v) else .none;
            out[i] = MultiEntry{ key: s.key, value: tv };
        }
        return out;
    }
}

pub fn readProcessEnv(var_name: string): string? {
    if (var_name.len == 0 || var_name.len >= 512) return null;
    let buf: [512]u8 = undefined;
    @memcpy(buf[0..var_name.len], var_name);
    buf[var_name.len] = 0;
    const raw = unsafe { std.c.getenv(@ptrCast(&buf)) };
    if (raw == null) return null;
    return std.mem.span(raw.?);
}

pub fn parseInt(value: string): GetEnvError!i64 {
    if (value.len == 0) return error.NoInteger;
    const start: usize = if (value[0] == '-') 1 else 0;
    if (start == value.len) return error.NoInteger;
    for (i of start..value.len) {
        if (!isDigit(value[i])) return error.NoInteger;
    }
    return std.fmt.parseInt(i64, value, 10) catch return error.NoInteger;
}

pub fn parseFloat(value: string): GetEnvError!f64 {
    if (value.len == 0) return error.NoFloat;
    const f = std.fmt.parseFloat(f64, value) catch return error.NoFloat;
    if (std.math.isInf(f)) return error.Infinity;
    if (std.math.isNan(f)) return error.NoFloat;
    return f;
}

pub fn parseBool(value: string): GetEnvError!bool {
    if (eqIgnoreCase(value, "true")) return true;
    if (eqIgnoreCase(value, "false")) return false;
    return error.NoBoolean;
}

pub fn parseBoolish(value: string): GetEnvError!bool {
    if (eqIgnoreCase(value, "true")) return true;
    if (eqIgnoreCase(value, "false")) return false;
    if (value.len == 1 && value[0] == '1') return true;
    if (value.len == 1 && value[0] == '0') return false;
    return error.NoBoolean;
}

pub fn convertValue(value_type: ValueType, value: string): GetEnvError!TypedValue {
    return switch (value_type) {
        .str => TypedValue{ str: value },
        .int => TypedValue{ int: try parseInt(value) },
        .float => TypedValue{ float: try parseFloat(value) },
        .boolean => TypedValue{ boolean: try parseBool(value) },
        .boolish => TypedValue{ boolean: try parseBoolish(value) },
        .url => TypedValue{ url: URL.parseSlice(value) },
    };
}
