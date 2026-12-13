// nan::new_factory — Nan::New<T> value constructors & Nan::Undefined / Nan::Null / Nan::True / Nan::False
const std = @import("std");
import { NanMaybeLocal, NanValue } from "./value.cp";

/// `Nan::Undefined()`
pub fn nanUndefined(): NanValue {
    return NanValue.undefinedVal();
}

/// `Nan::Null()`
pub fn nanNull(): NanValue {
    return NanValue.nullVal();
}

/// `Nan::True()`
pub fn nanTrue(): NanValue {
    return NanValue.fromBool(true);
}

/// `Nan::False()`
pub fn nanFalse(): NanValue {
    return NanValue.fromBool(false);
}

/// `Nan::EmptyString()`
pub fn nanEmptyString(): NanValue {
    return NanValue.fromString("");
}

/// `Nan::New<v8::Boolean>(bool)`
pub fn nanNewBool(v: bool): NanValue {
    return NanValue.fromBool(v);
}

/// `Nan::New<v8::Int32>(int32_t)`
pub fn nanNewInt32(v: i32): NanValue {
    return NanValue.fromInt32(v);
}

/// `Nan::New<v8::Uint32>(uint32_t)`
pub fn nanNewUint32(v: u32): NanValue {
    return NanValue.fromUint32(v);
}

/// `Nan::New<v8::Number>(double)`
pub fn nanNewNumber(v: f64): NanValue {
    return NanValue.fromNumber(v);
}

/// `Nan::New<v8::String>(const char*)`
pub fn nanNewString(s: []const u8): NanMaybeLocal {
    return NanMaybeLocal.of(NanValue.fromString(s));
}

/// `Nan::New<v8::String>(const char*, int length)`
pub fn nanNewStringN(s: []const u8, length: usize): NanMaybeLocal {
    let n = if (length < s.len) length else s.len;
    return NanMaybeLocal.of(NanValue.fromString(s[0..n]));
}

/// `Nan::NewOneByteString(const uint8_t*, int length)`
pub fn nanNewOneByteString(bytes: []const u8): NanMaybeLocal {
    return NanMaybeLocal.of(NanValue.fromString(bytes));
}

/// `Nan::New<v8::External>(void*)`
pub fn nanNewExternal(ptr: usize): NanValue {
    return NanValue.fromExternal(ptr);
}

/// `Nan::New<v8::Date>(double time)`
pub fn nanNewDate(epoch_ms: f64): NanMaybeLocal {
    return NanMaybeLocal.of(NanValue.fromDate(epoch_ms));
}

/// `Nan::New<v8::RegExp>(pattern, flags)`
pub fn nanNewRegExp(pattern: []const u8): NanMaybeLocal {
    return NanMaybeLocal.of(NanValue{
        kind: .regexp_val,
        bool_val: true,
        i32_val: 0,
        u32_val: 0,
        f64_val: 0.0,
        str_val: pattern,
        obj_id: 0,
        ext_ptr: 0,
    });
}

/// `Nan::New<v8::Symbol>(description)`
pub fn nanNewSymbol(desc: []const u8, sym_id: u64): NanValue {
    return NanValue.fromSymbol(desc, sym_id);
}

/// `Nan::New<v8::Object>()` backed by an allocated object ID.
pub fn nanNewObject(obj_id: u64): NanValue {
    return NanValue.fromObjectId(obj_id, .object_val);
}

/// `Nan::New<v8::Array>(length)` backed by an allocated array ID.
pub fn nanNewArray(obj_id: u64, length: u32): NanValue {
    return NanValue{
        kind: .array_val,
        bool_val: true,
        i32_val: @intCast(length),
        u32_val: length,
        f64_val: @floatFromInt(length),
        str_val: "",
        obj_id: obj_id,
        ext_ptr: 0,
    };
}

/// `Nan::New<v8::Function>(cb)` backed by a function ID.
pub fn nanNewFunction(fn_id: u64, name: []const u8): NanValue {
    return NanValue{
        kind: .function_val,
        bool_val: true,
        i32_val: 0,
        u32_val: 0,
        f64_val: 0.0,
        str_val: name,
        obj_id: fn_id,
        ext_ptr: 0,
    };
}
