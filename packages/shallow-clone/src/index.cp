// Source: npm/shallow-clone@3.0.1 (https://github.com/jonschlinkert/shallow-clone, MIT) | Upstream LOC: 83 -> CP LOC: 82 (98.8%)
const std = @import("std");
import { JsonTag, JsonField, JsonValue } from "cap:json";

pub struct DateValue {
    pub timestamp_ms: i64 = 0,
}

pub struct RegExpValue {
    pub source: []const u8 = "",
    pub flags: []const u8 = "",
    pub last_index: usize = 0,
}

pub struct TypedArraySlice {
    pub data: []const u8 = "",
    pub byte_offset: usize = 0,
    pub length: usize = 0,
    pub elem_size: usize = 1,
}

pub fn kindOf(val: JsonValue): []const u8 {
    return switch (val.tag) {
        .Null => "null",
        .Bool => "boolean",
        .Number => "number",
        .String => "string",
        .Array => "array",
        .Object => "object",
    };
}

pub fn shallowClone(alloc: std.mem.Allocator, val: JsonValue): !JsonValue {
    return switch (val.tag) {
        .Array => JsonValue {
            tag: .Array,
            arr_val: try unsafe { alloc.dupe(JsonValue, val.arr_val) },
        },
        .Object => JsonValue {
            tag: .Object,
            obj_val: try unsafe { alloc.dupe(JsonField, val.obj_val) },
        },
        .Null, .Bool, .Number, .String => val,
    };
}

pub fn freeShallowClone(alloc: std.mem.Allocator, val: JsonValue) {
    switch (val.tag) {
        .Array => unsafe { alloc.free(val.arr_val) },
        .Object => unsafe { alloc.free(val.obj_val) },
        else => {},
    }
}

pub fn cloneDate(val: DateValue): DateValue {
    return DateValue { timestamp_ms: val.timestamp_ms };
}

pub fn cloneRegExp(val: RegExpValue): RegExpValue {
    return RegExpValue {
        source: val.source,
        flags: val.flags,
        last_index: val.last_index,
    };
}

pub fn cloneBuffer(alloc: std.mem.Allocator, buf: []const u8): ![]u8 {
    return try unsafe { alloc.dupe(u8, buf) };
}

pub fn cloneArrayBuffer(alloc: std.mem.Allocator, buf: []const u8): ![]u8 {
    return try unsafe { alloc.dupe(u8, buf) };
}

pub fn cloneTypedArray(val: TypedArraySlice): TypedArraySlice {
    return TypedArraySlice {
        data: val.data,
        byte_offset: val.byte_offset,
        length: val.length,
        elem_size: val.elem_size,
    };
}
