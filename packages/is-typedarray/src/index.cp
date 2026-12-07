// Source: npm/is-typedarray@1.0.0 (https://github.com/hughsk/is-typedarray, MIT) | Upstream LOC: 41 -> CP LOC: 40 (97.6%)
const std = @import("std");

pub const TYPED_ARRAY_NAMES: [9][]const u8 = .{
    "[object Int8Array]", "[object Int16Array]", "[object Int32Array]",
    "[object Uint8Array]", "[object Uint8ClampedArray]", "[object Uint16Array]",
    "[object Uint32Array]", "[object Float32Array]", "[object Float64Array]",
};

pub enum TypedArrayKind {
    Int8Array, Int16Array, Int32Array, Uint8Array, Uint8ClampedArray,
    Uint16Array, Uint32Array, Float32Array, Float64Array, Other,
}

pub struct JsValue {
    pub kind: TypedArrayKind,
    pub to_string_tag: ([]const u8)? = null,
    pub static fn ofKind(kind: TypedArrayKind) -> JsValue { return .{ .kind = kind }; }
    pub static fn fromTag(tag: []const u8) -> JsValue { return .{ .kind = .Other, .to_string_tag = tag }; }
    pub static fn other() -> JsValue { return .{ .kind = .Other, .to_string_tag = "[object Object]" }; }
    pub fn objectToString() -> []const u8 {
        if (t := _.to_string_tag) return t;
        return switch (_.kind) {
            .Other => "[object Object]",
            else => TYPED_ARRAY_NAMES[@intFromEnum(_.kind)],
        };
    }
}

pub fn isTypedArrayTag(tag: []const u8) -> bool {
    for (name of TYPED_ARRAY_NAMES) {
        if (std.mem.eql(u8, tag, name)) return true;
    }
    return false;
}
pub fn isStrictTypedArray(arr: JsValue) -> bool { return arr.kind != .Other; }
pub fn isLooseTypedArray(arr: JsValue) -> bool { return isTypedArrayTag(arr.objectToString()); }
pub fn isTypedArray(arr: JsValue) -> bool { return isStrictTypedArray(arr) or isLooseTypedArray(arr); }
pub fn strict(arr: JsValue) -> bool { return isStrictTypedArray(arr); }
pub fn loose(arr: JsValue) -> bool { return isLooseTypedArray(arr); }
