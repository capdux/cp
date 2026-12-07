// Node.js internal/util/comparisons.js port for npm/assert@2.1.0
const std = @import("std");

pub const ValueKind = enum {
    undef,
    nil,
    boolean,
    int_val,
    float_val,
    str_val,
    bytes_val,
    array_val,
    object_val,
    set_val,
    map_val,
    date_val,
    regexp_val,
    err_val,
};

pub struct Entry {
    key: []const u8,
    value: Value,
}

pub struct MapEntry {
    key: Value,
    value: Value,
}

pub struct RegExpVal {
    source: []const u8,
    flags: []const u8 = "",
}

pub struct ErrVal {
    name: []const u8 = "Error",
    msg: []const u8 = "",
    code: ([]const u8)? = null,
}

pub struct Value {
    kind: ValueKind = .undef,
    bool_v: bool = false,
    int_v: i64 = 0,
    float_v: f64 = 0.0,
    str_v: []const u8 = "",
    bytes_v: []const u8 = "",
    array_v: []const Value = &.{},
    object_v: []const Entry = &.{},
    set_v: []const Value = &.{},
    map_v: []const MapEntry = &.{},
    date_ms: i64 = 0,
    regexp_v: RegExpVal = RegExpVal { source: "" },
    err_v: ErrVal = ErrVal {},

    pub static fn undef(): Value {
        return Value { kind: .undef };
    }

    pub static fn nil(): Value {
        return Value { kind: .nil };
    }

    pub static fn boolean(v: bool): Value {
        return Value { kind: .boolean, bool_v: v };
    }

    pub static fn int(v: i64): Value {
        return Value { kind: .int_val, int_v: v };
    }

    pub static fn float(v: f64): Value {
        return Value { kind: .float_val, float_v: v };
    }

    pub static fn nan(): Value {
        return Value { kind: .float_val, float_v: std.math.nan(f64) };
    }

    pub static fn str(v: []const u8): Value {
        return Value { kind: .str_val, str_v: v };
    }

    pub static fn bytes(v: []const u8): Value {
        return Value { kind: .bytes_val, bytes_v: v };
    }

    pub static fn array(items: []const Value): Value {
        return Value { kind: .array_val, array_v: items };
    }

    pub static fn object(entries: []const Entry): Value {
        return Value { kind: .object_val, object_v: entries };
    }

    pub static fn set(items: []const Value): Value {
        return Value { kind: .set_val, set_v: items };
    }

    pub static fn map(entries: []const MapEntry): Value {
        return Value { kind: .map_val, map_v: entries };
    }

    pub static fn date(ms: i64): Value {
        return Value { kind: .date_val, date_ms: ms };
    }

    pub static fn regexp(source: []const u8, flags: []const u8): Value {
        return Value { kind: .regexp_val, regexp_v: RegExpVal { source: source, flags: flags } };
    }

    pub static fn err(name: []const u8, msg: []const u8): Value {
        return Value { kind: .err_val, err_v: ErrVal { name: name, msg: msg } };
    }

    pub static fn errWithCode(name: []const u8, msg: []const u8, code: []const u8): Value {
        return Value { kind: .err_val, err_v: ErrVal { name: name, msg: msg, code: code } };
    }

    pub fn isTruthy(): bool {
        return switch (_.kind) {
            .undef => false,
            .nil => false,
            .boolean => _.bool_v,
            .int_val => _.int_v != 0,
            .float_val => !std.math.isNan(_.float_v) && _.float_v != 0.0,
            .str_val => _.str_v.len > 0,
            else => true,
        };
    }

    pub fn isPrimitive(): bool {
        return switch (_.kind) {
            .undef, .nil, .boolean, .int_val, .float_val, .str_val => true,
            else => false,
        };
    }

    pub fn isNullish(): bool {
        return _.kind == .undef || _.kind == .nil;
    }

    pub fn typeName(): []const u8 {
        return switch (_.kind) {
            .undef => "undefined",
            .nil => "null",
            .boolean => "boolean",
            .int_val, .float_val => "number",
            .str_val => "string",
            .bytes_val => "Uint8Array",
            .array_val => "Array",
            .object_val => "Object",
            .set_val => "Set",
            .map_val => "Map",
            .date_val => "Date",
            .regexp_val => "RegExp",
            .err_val => "Error",
        };
    }

    pub fn toNumber(): f64? {
        return switch (_.kind) {
            .int_val => @floatFromInt(_.int_v),
            .float_val => _.float_v,
            .boolean => if (_.bool_v) 1.0 else 0.0,
            .nil => 0.0,
            .str_val => parseJsNumber(_.str_v),
            else => null,
        };
    }
}

fn parseJsNumber(s: []const u8): f64? {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len == 0) return 0.0;
    const parsed = std.fmt.parseFloat(f64, trimmed) catch return null;
    return parsed;
}

fn isNegativeZero(v: f64): bool {
    if (v != 0.0) return false;
    const bits: u64 = @bitCast(v);
    return (bits >> 63) == 1;
}

pub fn numberObjectIs(a: f64, b: f64): bool {
    if (std.math.isNan(a) && std.math.isNan(b)) return true;
    if (a == 0.0 && b == 0.0) {
        return isNegativeZero(a) == isNegativeZero(b);
    }
    return a == b;
}

pub fn objectIs(a: Value, b: Value): bool {
    if (a.kind == .int_val && b.kind == .int_val) return a.int_v == b.int_v;
    if (a.kind == .float_val && b.kind == .float_val) return numberObjectIs(a.float_v, b.float_v);
    if (a.kind == .int_val && b.kind == .float_val) {
        const af: f64 = @floatFromInt(a.int_v);
        return numberObjectIs(af, b.float_v);
    }
    if (a.kind == .float_val && b.kind == .int_val) {
        const bf: f64 = @floatFromInt(b.int_v);
        return numberObjectIs(a.float_v, bf);
    }
    if (a.kind != b.kind) return false;
    return switch (a.kind) {
        .undef, .nil => true,
        .boolean => a.bool_v == b.bool_v,
        .str_val => std.mem.eql(u8, a.str_v, b.str_v),
        .bytes_val => a.bytes_v.ptr == b.bytes_v.ptr && a.bytes_v.len == b.bytes_v.len,
        .date_val => a.date_ms == b.date_ms,
        .regexp_val => std.mem.eql(u8, a.regexp_v.source, b.regexp_v.source) &&
            std.mem.eql(u8, a.regexp_v.flags, b.regexp_v.flags),
        .err_val => std.mem.eql(u8, a.err_v.name, b.err_v.name) &&
            std.mem.eql(u8, a.err_v.msg, b.err_v.msg),
        .array_val => a.array_v.ptr == b.array_v.ptr && a.array_v.len == b.array_v.len,
        .object_val => a.object_v.ptr == b.object_v.ptr && a.object_v.len == b.object_v.len,
        .set_val => a.set_v.ptr == b.set_v.ptr && a.set_v.len == b.set_v.len,
        .map_val => a.map_v.ptr == b.map_v.ptr && a.map_v.len == b.map_v.len,
        else => false,
    };
}

pub fn strictEqualVal(a: Value, b: Value): bool {
    if (a.kind == .int_val && b.kind == .int_val) return a.int_v == b.int_v;
    if (a.kind == .float_val && b.kind == .float_val) {
        if (std.math.isNan(a.float_v) || std.math.isNan(b.float_v)) return false;
        return a.float_v == b.float_v;
    }
    if (a.kind == .int_val && b.kind == .float_val) {
        if (std.math.isNan(b.float_v)) return false;
        const af: f64 = @floatFromInt(a.int_v);
        return af == b.float_v;
    }
    if (a.kind == .float_val && b.kind == .int_val) {
        if (std.math.isNan(a.float_v)) return false;
        const bf: f64 = @floatFromInt(b.int_v);
        return a.float_v == bf;
    }
    if (a.kind != b.kind) return false;
    return switch (a.kind) {
        .undef, .nil => true,
        .boolean => a.bool_v == b.bool_v,
        .str_val => std.mem.eql(u8, a.str_v, b.str_v),
        else => objectIs(a, b),
    };
}

pub fn looseEqual(a: Value, b: Value): bool {
    if (a.kind == b.kind) return strictEqualVal(a, b);
    if (a.isNullish() && b.isNullish()) return true;
    if (a.isNullish() || b.isNullish()) return false;

    const a_num_or_bool_or_str = (a.kind == .int_val || a.kind == .float_val || a.kind == .boolean || a.kind == .str_val);
    const b_num_or_bool_or_str = (b.kind == .int_val || b.kind == .float_val || b.kind == .boolean || b.kind == .str_val);
    if (a_num_or_bool_or_str && b_num_or_bool_or_str) {
        const na = a.toNumber() ?? return false;
        const nb = b.toNumber() ?? return false;
        if (std.math.isNan(na) || std.math.isNan(nb)) return false;
        return na == nb;
    }
    return false;
}

const MAX_COMPARE_DEPTH: usize = 64;

fn findObjectEntry(entries: []const Entry, key: []const u8): Value? {
    for (e of entries) {
        if (std.mem.eql(u8, e.key, key)) return e.value;
    }
    return null;
}

fn compareObjects(a: []const Entry, b: []const Entry, strict: bool, depth: usize): bool {
    if (a.len != b.len) return false;
    for (ea of a) {
        const vb = findObjectEntry(b, ea.key) ?? return false;
        if (!innerDeepEqual(ea.value, vb, strict, depth + 1)) return false;
    }
    return true;
}

fn compareArrays(a: []const Value, b: []const Value, strict: bool, depth: usize): bool {
    if (a.len != b.len) return false;
    for (i of 0..a.len) {
        if (!innerDeepEqual(a[i], b[i], strict, depth + 1)) return false;
    }
    return true;
}

fn setContains(items: []const Value, target: Value, strict: bool, depth: usize): bool {
    for (item of items) {
        if (innerDeepEqual(item, target, strict, depth + 1)) return true;
    }
    return false;
}

fn compareSets(a: []const Value, b: []const Value, strict: bool, depth: usize): bool {
    if (a.len != b.len) return false;
    for (item of a) {
        if (!setContains(b, item, strict, depth)) return false;
    }
    for (item of b) {
        if (!setContains(a, item, strict, depth)) return false;
    }
    return true;
}

fn mapContainsEntry(entries: []const MapEntry, target: MapEntry, strict: bool, depth: usize): bool {
    for (e of entries) {
        if (innerDeepEqual(e.key, target.key, strict, depth + 1) &&
            innerDeepEqual(e.value, target.value, strict, depth + 1))
        {
            return true;
        }
    }
    return false;
}

fn compareMaps(a: []const MapEntry, b: []const MapEntry, strict: bool, depth: usize): bool {
    if (a.len != b.len) return false;
    for (ea of a) {
        if (!mapContainsEntry(b, ea, strict, depth)) return false;
    }
    for (eb of b) {
        if (!mapContainsEntry(a, eb, strict, depth)) return false;
    }
    return true;
}

fn compareErrors(a: ErrVal, b: ErrVal, strict: bool): bool {
    if (!std.mem.eql(u8, a.name, b.name)) return false;
    if (!std.mem.eql(u8, a.msg, b.msg)) return false;
    if (strict) {
        if (a.code == null && b.code == null) return true;
        if (a.code == null || b.code == null) return false;
        return std.mem.eql(u8, a.code.?, b.code.?);
    }
    return true;
}

fn compareRegExps(a: RegExpVal, b: RegExpVal): bool {
    return std.mem.eql(u8, a.source, b.source) && std.mem.eql(u8, a.flags, b.flags);
}

fn innerDeepEqual(val1: Value, val2: Value, strict: bool, depth: usize): bool {
    if (depth > MAX_COMPARE_DEPTH) return false;

    if (val1.isPrimitive() || val2.isPrimitive()) {
        if (strict) return objectIs(val1, val2);
        return looseEqual(val1, val2);
    }

    if (val1.kind != val2.kind) return false;

    return switch (val1.kind) {
        .bytes_val => std.mem.eql(u8, val1.bytes_v, val2.bytes_v),
        .date_val => val1.date_ms == val2.date_ms,
        .regexp_val => compareRegExps(val1.regexp_v, val2.regexp_v),
        .err_val => compareErrors(val1.err_v, val2.err_v, strict),
        .array_val => compareArrays(val1.array_v, val2.array_v, strict, depth),
        .object_val => compareObjects(val1.object_v, val2.object_v, strict, depth),
        .set_val => compareSets(val1.set_v, val2.set_v, strict, depth),
        .map_val => compareMaps(val1.map_v, val2.map_v, strict, depth),
        else => false,
    };
}

pub fn isDeepEqual(val1: Value, val2: Value): bool {
    return innerDeepEqual(val1, val2, false, 0);
}

pub fn isDeepStrictEqual(val1: Value, val2: Value): bool {
    return innerDeepEqual(val1, val2, true, 0);
}
