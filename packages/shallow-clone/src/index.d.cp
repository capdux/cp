// Type definitions for CP

import { JsonTag, JsonField, JsonValue } from "cap:json";
export class DateValue {
    timestamp_ms: i64,
}

export class RegExpValue {
    source: &[]u8,
    flags: &[]u8,
    last_index: usize,
}

export class TypedArraySlice {
    data: &[]u8,
    byte_offset: usize,
    length: usize,
    elem_size: usize,
}

export fn kindOf(val: JsonValue): &[]u8;
export fn shallowClone(alloc: std.mem.Allocator, val: JsonValue): !JsonValue;
export fn freeShallowClone(alloc: std.mem.Allocator, val: JsonValue);
export fn cloneDate(val: DateValue): DateValue;
export fn cloneRegExp(val: RegExpValue): RegExpValue;
export fn cloneBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;
export fn cloneArrayBuffer(alloc: std.mem.Allocator, buf: &[]u8): ![]u8;
export fn cloneTypedArray(val: TypedArraySlice): TypedArraySlice;
