// Source: npm/object-is@1.1.6 (https://github.com/es-shims/object-is, MIT) | Upstream LOC: 61 -> CP LOC: 54 (88.5%)
const std = @import("std");

pub fn numberIsNaN(value: f64): bool {
    return std.math.isNan(value);
}

pub fn isF64(a: f64, b: f64): bool {
    if (a == 0.0 && b == 0.0) {
        return @as(u64, @bitCast(a)) == @as(u64, @bitCast(b));
    }
    return a == b || (numberIsNaN(a) && numberIsNaN(b));
}

pub const JsValue = union(enum) {
    undefined_val,
    null_val,
    bool_val: bool,
    number_val: f64,
    string_val: []const u8,
    bigint_val: i128,
    symbol_id: u64,
    object_id: u64,

    pub static fn undef(): JsValue { return JsValue{ .undefined_val = {} }; }
    pub static fn nullVal(): JsValue { return JsValue{ .null_val = {} }; }
    pub static fn fromBool(v: bool): JsValue { return JsValue{ .bool_val = v }; }
    pub static fn fromNumber(v: f64): JsValue { return JsValue{ .number_val = v }; }
    pub static fn fromString(v: []const u8): JsValue { return JsValue{ .string_val = v }; }
    pub static fn fromBigInt(v: i128): JsValue { return JsValue{ .bigint_val = v }; }
    pub static fn fromSymbol(id: u64): JsValue { return JsValue{ .symbol_id = id }; }
    pub static fn fromObject(id: u64): JsValue { return JsValue{ .object_id = id }; }
};

pub fn implementation(a: JsValue, b: JsValue): bool {
    if (std.meta.activeTag(a) != std.meta.activeTag(b)) return false;
    return switch (a) {
        .undefined_val, .null_val => true,
        .bool_val => |va| va == b.bool_val,
        .number_val => |va| isF64(va, b.number_val),
        .string_val => |va| std.mem.eql(u8, va, b.string_val),
        .bigint_val => |va| va == b.bigint_val,
        .symbol_id => |va| va == b.symbol_id,
        .object_id => |va| va == b.object_id,
    };
}

pub fn is(a: JsValue, b: JsValue): bool { return implementation(a, b); }

pub const ObjectIsFn = *const fn (JsValue, JsValue) bool;

pub fn getPolyfill(): ObjectIsFn { return &implementation; }
pub fn shim(): ObjectIsFn { return getPolyfill(); }
pub fn autoShim(): ObjectIsFn { return shim(); }
