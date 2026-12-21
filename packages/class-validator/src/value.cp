// Dynamic value representation, date helpers, and object utilities for class-validator.
import { isDigit, strEq, trim } from "cap:ascii";
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub enum ValueKind {
    Undefined,
    Null,
    Boolean,
    Number,
    String,
    Date,
    Array,
    Object,
}

pub struct DateValue {
    timestamp_ms: i64 = 0,
    valid: bool = false,

    static fn invalid(): DateValue { return DateValue{ timestamp_ms: 0, valid: false }; }
    static fn fromMs(ms: i64): DateValue { return DateValue{ timestamp_ms: ms, valid: true }; }
    static fn fromYmd(year: i64, month: i64, day: i64): DateValue {
        if (month < 1 || month > 12 || day < 1 || day > 31) return DateValue.invalid();
        if (day > daysInMonth(year, month)) return DateValue.invalid();
        return DateValue{ timestamp_ms: civilToDays(year, month, day) * 86400000, valid: true };
    }
    fn isValid(): bool { return _.valid; }
    fn getTime(): i64 { return _.timestamp_ms; }

    fn toIsoString(allocator: std.mem.Allocator): string! {
        if (!_.valid) return try unsafe { allocator.dupe(u8, "Invalid Date") };
        let total_ms: i64 = _.timestamp_ms;
        let rem_ms: i64 = @mod(total_ms, 1000);
        let total_sec: i64 = @divFloor(total_ms, 1000);
        let sec: i64 = @mod(total_sec, 60);
        let total_min: i64 = @divFloor(total_sec, 60);
        let min: i64 = @mod(total_min, 60);
        let total_hr: i64 = @divFloor(total_min, 60);
        let hr: i64 = @mod(total_hr, 24);
        let days: i64 = @divFloor(total_hr, 24);

        let z: i64 = days + 719468;
        let era: i64 = @divFloor(z, 146097);
        let doe: i64 = z - era * 146097;
        let yoe: i64 = @divFloor(doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096), 365);
        let y: i64 = yoe + era * 400;
        let doy: i64 = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
        let mp: i64 = @divFloor(5 * doy + 2, 153);
        let d: i64 = doy - @divFloor(153 * mp + 2, 5) + 1;
        let m: i64 = if (mp < 10) mp + 3 else mp - 9;
        let year: i64 = if (m <= 2) y + 1 else y;

        return try std.fmt.allocPrint(
            allocator,
            "{d:0>4}-{d:0>2}-{d:0>2}T{d:0>2}:{d:0>2}:{d:0>2}.{d:0>3}Z",
            .{
                @as(u64, @intCast(if (year < 0) 0 else year)),
                @as(u64, @intCast(m)),
                @as(u64, @intCast(d)),
                @as(u64, @intCast(hr)),
                @as(u64, @intCast(min)),
                @as(u64, @intCast(sec)),
                @as(u64, @intCast(rem_ms)),
            },
        );
    }
}

pub fn isLeapYear(year: i64): bool {
    return (@mod(year, 4) == 0 && @mod(year, 100) != 0) || (@mod(year, 400) == 0);
}

pub fn daysInMonth(year: i64, month: i64): i64 {
    switch (month) {
        1, 3, 5, 7, 8, 10, 12 => return 31,
        4, 6, 9, 11 => return 30,
        2 => return if (isLeapYear(year)) 29 else 28,
        else => return 0,
    }
}

pub fn civilToDays(year: i64, month: i64, day: i64): i64 {
    let y: i64 = if (month <= 2) year - 1 else year;
    let era: i64 = @divFloor(y, 400);
    let yoe: i64 = y - era * 400;
    let m_adj: i64 = if (month > 2) month - 3 else month + 9;
    let doy: i64 = @divFloor(153 * m_adj + 2, 5) + day - 1;
    let doe: i64 = yoe * 365 + @divFloor(yoe, 4) - @divFloor(yoe, 100) + doy;
    return era * 146097 + doe - 719468;
}

pub struct ObjectEntry {
    key: string,
    value: Value,
}

pub struct Value {
    kind: ValueKind = .Undefined,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    str_val: string = "",
    date_val: DateValue = DateValue.invalid(),
    arr_val: []const Value = [],
    obj_val: []const ObjectEntry = [],
    type_name: string = "",

    static fn undef(): Value { return Value{ kind: .Undefined }; }
    static fn nil(): Value { return Value{ kind: .Null }; }
    static fn fromBool(b: bool): Value { return Value{ kind: .Boolean, bool_val: b }; }
    static fn fromNumber(n: f64): Value { return Value{ kind: .Number, num_val: n }; }
    static fn fromInt(n: i64): Value { return Value{ kind: .Number, num_val: @floatFromInt(n) }; }
    static fn fromString(s: string): Value { return Value{ kind: .String, str_val: s }; }
    static fn fromDate(d: DateValue): Value { return Value{ kind: .Date, date_val: d, type_name: "Date" }; }
    static fn fromArray(items: []const Value): Value { return Value{ kind: .Array, arr_val: items, type_name: "Array" }; }
    static fn fromObject(entries: []const ObjectEntry): Value { return Value{ kind: .Object, obj_val: entries, type_name: "Object" }; }
    static fn fromInstance(class_name: string, entries: []const ObjectEntry): Value { return Value{ kind: .Object, obj_val: entries, type_name: class_name }; }

    fn isUndefined(): bool { return _.kind == .Undefined; }
    fn isNull(): bool { return _.kind == .Null; }
    fn isNullOrUndefined(): bool { return _.kind == .Undefined || _.kind == .Null; }
    fn isBool(): bool { return _.kind == .Boolean; }
    fn isNumber(): bool { return _.kind == .Number && !std.math.isNan(_.num_val); }
    fn isRawNumber(): bool { return _.kind == .Number; }
    fn isString(): bool { return _.kind == .String; }
    fn isDate(): bool { return _.kind == .Date; }
    fn isValidDate(): bool { return _.kind == .Date && _.date_val.valid; }
    fn isArray(): bool { return _.kind == .Array; }
    fn isObject(): bool { return _.kind == .Object; }

    fn getTypeName(): string {
        if (_.type_name.len > 0) return _.type_name;
        switch (_.kind) {
            .Undefined => return "undefined",
            .Null => return "null",
            .Boolean => return "Boolean",
            .Number => return "Number",
            .String => return "String",
            .Date => return "Date",
            .Array => return "Array",
            .Object => return "Object",
        }
    }

    fn getField(key: string): Value? {
        if (_.kind != .Object) return null;
        for (entry of _.obj_val) {
            if (strEq(entry.key, key)) return entry.value;
        }
        return null;
    }

    fn getFieldOrUndefined(key: string): Value {
        if (found := _.getField(key)) return found;
        return Value.undef();
    }

    fn hasField(key: string): bool {
        return _.getField(key) != null;
    }

    fn getIndex(idx: usize): Value? {
        if (_.kind != .Array || idx >= _.arr_val.len) return null;
        return _.arr_val[idx];
    }

    fn equals(other: Value): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Undefined, .Null => return true,
            .Boolean => return _.bool_val == other.bool_val,
            .Number => return !std.math.isNan(_.num_val) && !std.math.isNan(other.num_val) && _.num_val == other.num_val,
            .String => return strEq(_.str_val, other.str_val),
            .Date => return _.date_val.valid == other.date_val.valid && _.date_val.timestamp_ms == other.date_val.timestamp_ms,
            .Array => {
                if (_.arr_val.len != other.arr_val.len) return false;
                let i: usize = 0;
                while (i < _.arr_val.len) : (i += 1) {
                    if (!_.arr_val[i].equals(other.arr_val[i])) return false;
                }
                return true;
            },
            .Object => {
                if (_.obj_val.len != other.obj_val.len) return false;
                for (entry of _.obj_val) {
                    if (ov := other.getField(entry.key)) {
                        if (!entry.value.equals(ov)) return false;
                    } else {
                        return false;
                    }
                }
                return true;
            },
        }
    }

    fn toString(allocator: std.mem.Allocator): string! {
        switch (_.kind) {
            .Undefined => return try unsafe { allocator.dupe(u8, "undefined") },
            .Null => return try unsafe { allocator.dupe(u8, "null") },
            .Boolean => return try unsafe { allocator.dupe(u8, if (_.bool_val) "true" else "false") },
            .Number => {
                if (std.math.isNan(_.num_val)) return try unsafe { allocator.dupe(u8, "NaN") };
                if (std.math.isPositiveInf(_.num_val)) return try unsafe { allocator.dupe(u8, "Infinity") };
                if (std.math.isNegativeInf(_.num_val)) return try unsafe { allocator.dupe(u8, "-Infinity") };
                let floored = @floor(_.num_val);
                if (floored == _.num_val && _.num_val >= -9007199254740991.0 && _.num_val <= 9007199254740991.0) {
                    let iv: i64 = @intFromFloat(_.num_val);
                    return try std.fmt.allocPrint(allocator, "{d}", .{iv});
                }
                return try std.fmt.allocPrint(allocator, "{d}", .{_.num_val});
            },
            .String => return try unsafe { allocator.dupe(u8, _.str_val) },
            .Date => return try _.date_val.toIsoString(allocator),
            .Array => {
                let buf = OwnedBytes.init(allocator);
                let i: usize = 0;
                while (i < _.arr_val.len) : (i += 1) {
                    if (i > 0) try buf.appendSlice(", ");
                    let s = try _.arr_val[i].toString(allocator);
                    try buf.appendSlice(s);
                }
                return try buf.toOwnedSlice();
            },
            .Object => {
                if (_.type_name.len > 0) {
                    return try std.fmt.allocPrint(allocator, "[object {s}]", .{_.type_name});
                }
                return try unsafe { allocator.dupe(u8, "[object Object]") };
            },
        }
    }
}

pub fn convertToArray(allocator: std.mem.Allocator, val: Value): ([]const Value)! {
    if (val.kind == .Array) {
        return val.arr_val;
    }
    if (val.kind == .Object) {
        let out = try unsafe { allocator.alloc(Value, val.obj_val.len) };
        let i: usize = 0;
        while (i < val.obj_val.len) : (i += 1) {
            out[i] = val.obj_val[i].value;
        }
        return out;
    }
    return [];
}

pub fn stripObjectFields(allocator: std.mem.Allocator, obj: Value, keep_keys: []const string): Value! {
    if (obj.kind != .Object) return obj;
    let out = std.ArrayList(ObjectEntry).empty;
    for (entry of obj.obj_val) {
        let keep = false;
        for (k of keep_keys) {
            if (strEq(entry.key, k)) {
                keep = true;
                break;
            }
        }
        if (keep) {
            try out.append(allocator, entry);
        }
    }
    return Value{
        kind: .Object,
        obj_val: try out.toOwnedSlice(allocator),
        type_name: obj.type_name,
    };
}

pub fn parseUintRange(s: string, start: usize, end: usize): i64? {
    if (start >= end || end > s.len) return null;
    let acc: i64 = 0;
    let i: usize = start;
    while (i < end) : (i += 1) {
        let c = s[i];
        if (!isDigit(c)) return null;
        acc = acc * 10 + @as(i64, c - '0');
        if (acc > 999999999999) return null;
    }
    return acc;
}

pub fn parseFloatStrict(s: string): f64? {
    let t = trim(s);
    if (t.len == 0) return null;
    return std.fmt.parseFloat(f64, t) catch null;
}
