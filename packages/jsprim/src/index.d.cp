// Type definitions for CP

import { randomInt } from "cap:crypto";
export class Entry {
    key: &[]u8,
    value: Value,
}

export enum ValueKind {
    null_val,
    bool_val,
    int_val,
    float_val,
    str_val,
    array_val,
    object_val
}

export class Value {
    kind: ValueKind,
    bool_v: bool,
    int_v: i64,
    float_v: f64,
    str_v: &[]u8,
    arr_v: []Value,
    obj_v: []Entry,
    fn makeNull(): Value;
    fn makeBool(v: bool): Value;
    fn makeInt(v: i64): Value;
    fn makeFloat(v: f64): Value;
    fn makeStr(v: &[]u8): Value;
    fn makeArray(items: []Value): Value;
    fn makeObject(entries: []Entry): Value;
}

export fn freeValue(allocator: std.mem.Allocator, val: Value);
export fn deepCopy(allocator: std.mem.Allocator, val: Value): !Value;
export fn findEntry(entries: &[]Entry, key: &[]u8): Entry?;
export fn deepEqual(a: Value, b: Value): bool;
export fn isEmpty(val: Value): bool;
export fn hasKey(val: Value, key: &[]u8): bool;
export fn forEachKey(val: Value, ctx: &mut anyopaque, callback: &(&mut anyopaque, &[]u8, Value) => void);
export fn pluck(val: Value, key: &[]u8): Value?;
export class FlatRow {
    items: []Value,
}

export fn doFlattenCollect(allocator: std.mem.Allocator, data: Value, depth: usize, prefix: &mut std.ArrayListUnmanaged(Value), rows: &mut std.ArrayListUnmanaged(FlatRow)): !void;
export fn flattenObject(allocator: std.mem.Allocator, data: Value, depth: usize): ![]FlatRow;
export fn freeFlattenedRows(allocator: std.mem.Allocator, rows: []FlatRow);
export fn doFlattenIter(allocator: std.mem.Allocator, data: Value, depth: usize, prefix: &mut std.ArrayListUnmanaged(Value), ctx: &mut anyopaque, callback: &(&mut anyopaque, &[]Value) => void): !void;
export fn flattenIter(allocator: std.mem.Allocator, data: Value, depth: usize, ctx: &mut anyopaque, callback: &(&mut anyopaque, &[]Value) => void): !void;
export fn extraProperties(allocator: std.mem.Allocator, obj: Value, allowed: &[]&[]u8): ![]&[]u8;
export fn mergeObjects(allocator: std.mem.Allocator, provided: Value?, overrides: Value?, defaults: Value?): !Value;
export fn startsWith(str: &[]u8, prefix: &[]u8): bool;
export fn endsWith(str: &[]u8, suffix: &[]u8): bool;
export class ParseIntegerOptions {
    base: u8,
    base_override: bool,
    allow_sign: bool,
    allow_prefix: bool,
    allow_trailing: bool,
    allow_imprecise: bool,
    trim_whitespace: bool,
    leading_zero_is_octal: bool,
}

export fn translateDigit(d: u8): i16;
export fn isAsciiSpace(c: u8): bool;
export fn prefixToBase(c: u8): i16;
export fn parseInteger(str: &[]u8, opts: ParseIntegerOptions): i64 ! JsprimError;
export class DateTime {
    year: i32,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millisecond: u16,
    weekday: u8,
}

export fn epochMillisToDateTime(epoch_ms: i64): DateTime;
export fn dateTimeToEpochMillis(dt: DateTime): i64;
export fn iso8601(allocator: std.mem.Allocator, epoch_ms: i64): ![]u8;
export fn rfc1123(allocator: std.mem.Allocator, epoch_ms: i64): ![]u8;
export fn parseUintSlice(s: &[]u8): i64?;
export fn parseMonthName(mon: &[]u8): u8?;
export fn parseDateTime(str: &[]u8): i64 ! JsprimError;
export fn randElt(comptime T: type, items: &[]T): T ! JsprimError;
export class Hrtime {
    sec: i64,
    nsec: i64,
}

export fn assertHrtime(a: Hrtime): void ! JsprimError;
export fn hrtimeDiff(a: Hrtime, b: Hrtime): Hrtime ! JsprimError;
export fn hrtimeNanosec(a: Hrtime): i64 ! JsprimError;
export fn hrtimeMicrosec(a: Hrtime): i64 ! JsprimError;
export fn hrtimeMillisec(a: Hrtime): i64 ! JsprimError;
export fn hrtimeAccum(a: &mut Hrtime, b: Hrtime): Hrtime ! JsprimError;
export fn hrtimeAdd(a: Hrtime, b: Hrtime): Hrtime ! JsprimError;
