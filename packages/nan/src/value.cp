// nan::value — V8/NAN Local, Maybe, MaybeLocal, HandleScope, and Isolate runtime values
const std = @import("std");

/// Runtime V8 value type tag.
pub enum NanValueKind {
    undefined_val,
    null_val,
    boolean_val,
    int32_val,
    uint32_val,
    number_val,
    string_val,
    object_val,
    array_val,
    function_val,
    buffer_val,
    date_val,
    regexp_val,
    symbol_val,
    external_val,
    error_val,
}

/// Owned or handle-referenced V8 value representation.
pub struct NanValue {
    pub kind: NanValueKind,
    pub bool_val: bool,
    pub i32_val: i32,
    pub u32_val: u32,
    pub f64_val: f64,
    pub str_val: []const u8,
    pub obj_id: u64,
    pub ext_ptr: usize,

    pub static fn undefinedVal(): NanValue {
        return NanValue{
            kind: .undefined_val,
            bool_val: false,
            i32_val: 0,
            u32_val: 0,
            f64_val: std.math.nan(f64),
            str_val: "undefined",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn nullVal(): NanValue {
        return NanValue{
            kind: .null_val,
            bool_val: false,
            i32_val: 0,
            u32_val: 0,
            f64_val: 0.0,
            str_val: "null",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromBool(v: bool): NanValue {
        return NanValue{
            kind: .boolean_val,
            bool_val: v,
            i32_val: if (v) 1 else 0,
            u32_val: if (v) 1 else 0,
            f64_val: if (v) 1.0 else 0.0,
            str_val: if (v) "true" else "false",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromInt32(v: i32): NanValue {
        return NanValue{
            kind: .int32_val,
            bool_val: v != 0,
            i32_val: v,
            u32_val: @bitCast(v),
            f64_val: @floatFromInt(v),
            str_val: "",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromUint32(v: u32): NanValue {
        return NanValue{
            kind: .uint32_val,
            bool_val: v != 0,
            i32_val: @bitCast(v),
            u32_val: v,
            f64_val: @floatFromInt(v),
            str_val: "",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromNumber(v: f64): NanValue {
        let is_truthy = !std.math.isNan(v) and v != 0.0;
        return NanValue{
            kind: .number_val,
            bool_val: is_truthy,
            i32_val: if (std.math.isFinite(v) and v >= -2147483648.0 and v <= 2147483647.0) @intFromFloat(v) else 0,
            u32_val: if (std.math.isFinite(v) and v >= 0.0 and v <= 4294967295.0) @intFromFloat(v) else 0,
            f64_val: v,
            str_val: "",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromString(s: []const u8): NanValue {
        return NanValue{
            kind: .string_val,
            bool_val: s.len > 0,
            i32_val: 0,
            u32_val: 0,
            f64_val: 0.0,
            str_val: s,
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromObjectId(id: u64, kind: NanValueKind): NanValue {
        return NanValue{
            kind: kind,
            bool_val: true,
            i32_val: 0,
            u32_val: 0,
            f64_val: 0.0,
            str_val: "",
            obj_id: id,
            ext_ptr: 0,
        };
    }

    pub static fn fromExternal(ptr: usize): NanValue {
        return NanValue{
            kind: .external_val,
            bool_val: ptr != 0,
            i32_val: 0,
            u32_val: 0,
            f64_val: 0.0,
            str_val: "",
            obj_id: 0,
            ext_ptr: ptr,
        };
    }

    pub static fn fromDate(epoch_ms: f64): NanValue {
        return NanValue{
            kind: .date_val,
            bool_val: true,
            i32_val: 0,
            u32_val: 0,
            f64_val: epoch_ms,
            str_val: "",
            obj_id: 0,
            ext_ptr: 0,
        };
    }

    pub static fn fromSymbol(desc: []const u8, sym_id: u64): NanValue {
        return NanValue{
            kind: .symbol_val,
            bool_val: true,
            i32_val: 0,
            u32_val: 0,
            f64_val: 0.0,
            str_val: desc,
            obj_id: sym_id,
            ext_ptr: 0,
        };
    }

    pub fn isUndefined(): bool { return _.kind == .undefined_val; }
    pub fn isNull(): bool { return _.kind == .null_val; }
    pub fn isNullOrUndefined(): bool { return _.kind == .null_val or _.kind == .undefined_val; }
    pub fn isBoolean(): bool { return _.kind == .boolean_val; }
    pub fn isInt32(): bool { return _.kind == .int32_val; }
    pub fn isUint32(): bool { return _.kind == .uint32_val; }
    pub fn isNumber(): bool { return _.kind == .number_val or _.kind == .int32_val or _.kind == .uint32_val; }
    pub fn isString(): bool { return _.kind == .string_val; }
    pub fn isObject(): bool { return _.kind == .object_val or _.kind == .array_val or _.kind == .function_val or _.kind == .buffer_val or _.kind == .date_val or _.kind == .regexp_val or _.kind == .error_val; }
    pub fn isArray(): bool { return _.kind == .array_val; }
    pub fn isFunction(): bool { return _.kind == .function_val; }
    pub fn isBuffer(): bool { return _.kind == .buffer_val; }
    pub fn isDate(): bool { return _.kind == .date_val; }
    pub fn isRegExp(): bool { return _.kind == .regexp_val; }
    pub fn isSymbol(): bool { return _.kind == .symbol_val; }
    pub fn isExternal(): bool { return _.kind == .external_val; }
    pub fn isError(): bool { return _.kind == .error_val; }

    pub fn typeOf(): []const u8 {
        return switch (_.kind) {
            .undefined_val => "undefined",
            .null_val => "object",
            .boolean_val => "boolean",
            .int32_val, .uint32_val, .number_val => "number",
            .string_val => "string",
            .function_val => "function",
            .symbol_val => "symbol",
            else => "object",
        };
    }
}

/// `Nan::MaybeLocal<v8::Value>` wrapper with `IsEmpty`, `ToLocal`, `ToLocalChecked`, `FromMaybe`.
pub struct NanMaybeLocal {
    pub has_value: bool,
    pub value: NanValue,

    pub static fn empty(): NanMaybeLocal {
        return NanMaybeLocal{ has_value: false, value: NanValue.undefinedVal() };
    }

    pub static fn of(val: NanValue): NanMaybeLocal {
        return NanMaybeLocal{ has_value: true, value: val };
    }

    pub fn isEmpty(): bool {
        return !_.has_value;
    }

    pub fn toLocal(): NanValue? {
        if (!_.has_value) return null;
        return _.value;
    }

    pub fn toLocalChecked(): !NanValue {
        if (!_.has_value) return error.EmptyMaybeLocal;
        return _.value;
    }

    pub fn fromMaybe(default_val: NanValue): NanValue {
        if (_.has_value) return _.value;
        return default_val;
    }
}

/// `Nan::Maybe<bool>` result container.
pub struct NanMaybeBool {
    pub has_value: bool,
    pub value: bool,

    pub static fn nothing(): NanMaybeBool { return NanMaybeBool{ has_value: false, value: false }; }
    pub static fn just(v: bool): NanMaybeBool { return NanMaybeBool{ has_value: true, value: v }; }
    pub fn isNothing(): bool { return !_.has_value; }
    pub fn isJust(): bool { return _.has_value; }
    pub fn fromJust(): !bool { if (!_.has_value) return error.EmptyMaybe; return _.value; }
    pub fn fromMaybe(default_val: bool): bool { return if (_.has_value) _.value else default_val; }
}

/// `Nan::Maybe<int32_t>` result container.
pub struct NanMaybeI32 {
    pub has_value: bool,
    pub value: i32,

    pub static fn nothing(): NanMaybeI32 { return NanMaybeI32{ has_value: false, value: 0 }; }
    pub static fn just(v: i32): NanMaybeI32 { return NanMaybeI32{ has_value: true, value: v }; }
    pub fn isNothing(): bool { return !_.has_value; }
    pub fn isJust(): bool { return _.has_value; }
    pub fn fromJust(): !i32 { if (!_.has_value) return error.EmptyMaybe; return _.value; }
    pub fn fromMaybe(default_val: i32): i32 { return if (_.has_value) _.value else default_val; }
}

/// `Nan::Maybe<uint32_t>` result container.
pub struct NanMaybeU32 {
    pub has_value: bool,
    pub value: u32,

    pub static fn nothing(): NanMaybeU32 { return NanMaybeU32{ has_value: false, value: 0 }; }
    pub static fn just(v: u32): NanMaybeU32 { return NanMaybeU32{ has_value: true, value: v }; }
    pub fn isNothing(): bool { return !_.has_value; }
    pub fn isJust(): bool { return _.has_value; }
    pub fn fromJust(): !u32 { if (!_.has_value) return error.EmptyMaybe; return _.value; }
    pub fn fromMaybe(default_val: u32): u32 { return if (_.has_value) _.value else default_val; }
}

/// `Nan::Maybe<int64_t>` result container.
pub struct NanMaybeI64 {
    pub has_value: bool,
    pub value: i64,

    pub static fn nothing(): NanMaybeI64 { return NanMaybeI64{ has_value: false, value: 0 }; }
    pub static fn just(v: i64): NanMaybeI64 { return NanMaybeI64{ has_value: true, value: v }; }
    pub fn isNothing(): bool { return !_.has_value; }
    pub fn isJust(): bool { return _.has_value; }
    pub fn fromJust(): !i64 { if (!_.has_value) return error.EmptyMaybe; return _.value; }
    pub fn fromMaybe(default_val: i64): i64 { return if (_.has_value) _.value else default_val; }
}

/// `Nan::Maybe<double>` result container.
pub struct NanMaybeF64 {
    pub has_value: bool,
    pub value: f64,

    pub static fn nothing(): NanMaybeF64 { return NanMaybeF64{ has_value: false, value: 0.0 }; }
    pub static fn just(v: f64): NanMaybeF64 { return NanMaybeF64{ has_value: true, value: v }; }
    pub fn isNothing(): bool { return !_.has_value; }
    pub fn isJust(): bool { return _.has_value; }
    pub fn fromJust(): !f64 { if (!_.has_value) return error.EmptyMaybe; return _.value; }
    pub fn fromMaybe(default_val: f64): f64 { return if (_.has_value) _.value else default_val; }
}

/// `Nan::HandleScope` tracking local handle allocations within a lexical frame.
pub struct NanHandleScope {
    pub depth: u32,
    pub handle_count: usize,
    pub closed: bool,

    pub static fn enter(parent_depth: u32): NanHandleScope {
        return NanHandleScope{
            depth: parent_depth + 1,
            handle_count: 0,
            closed: false,
        };
    }

    pub fn track(*_, val: NanValue): NanValue {
        _.handle_count += 1;
        return val;
    }

    pub fn close(*_) {
        _.closed = true;
    }
}

/// `Nan::EscapableHandleScope` allowing a single handle to escape to the parent scope.
pub struct NanEscapableHandleScope {
    pub inner: NanHandleScope,
    pub escaped: bool,
    pub escaped_value: NanValue,

    pub static fn enter(parent_depth: u32): NanEscapableHandleScope {
        return NanEscapableHandleScope{
            inner: NanHandleScope.enter(parent_depth),
            escaped: false,
            escaped_value: NanValue.undefinedVal(),
        };
    }

    pub fn escape(*_, val: NanValue): !NanValue {
        if (_.escaped) return error.AlreadyEscaped;
        _.escaped = true;
        _.escaped_value = val;
        return val;
    }

    pub fn escapeMaybe(*_, maybe: NanMaybeLocal): !NanMaybeLocal {
        if (maybe.isEmpty()) return NanMaybeLocal.empty();
        let v = try _.escape(maybe.value);
        return NanMaybeLocal.of(v);
    }
}
