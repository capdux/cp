// Dynamic value representation, printing, deep cloning, JSON parsing, and path helpers for yup.
import { isSpace, isDigit, strEq, trim } from "cap:ascii";
const std = @import("std");

pub enum YupType {
    Undefined,
    Null,
    Boolean,
    Number,
    String,
    Date,
    Array,
    Object,
}

pub struct YupDate {
    timestamp_ms: i64 = 0,
    valid: bool = false,

    static fn invalid(): YupDate { return YupDate{ timestamp_ms: 0, valid: false }; }
    static fn fromMs(ms: i64): YupDate { return YupDate{ timestamp_ms: ms, valid: true }; }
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

pub struct YupEntry {
    key: string,
    value: YupValue,
}

pub struct YupValue {
    kind: YupType = .Undefined,
    bool_val: bool = false,
    num_val: f64 = 0.0,
    str_val: string = "",
    date_val: YupDate = YupDate.invalid(),
    arr_val: []const YupValue = [],
    obj_val: []const YupEntry = [],

    static fn undef(): YupValue { return YupValue{ kind: .Undefined }; }
    static fn nil(): YupValue { return YupValue{ kind: .Null }; }
    static fn fromBool(b: bool): YupValue { return YupValue{ kind: .Boolean, bool_val: b }; }
    static fn fromNumber(n: f64): YupValue { return YupValue{ kind: .Number, num_val: n }; }
    static fn fromInt(n: i64): YupValue { return YupValue{ kind: .Number, num_val: @floatFromInt(n) }; }
    static fn fromString(s: string): YupValue { return YupValue{ kind: .String, str_val: s }; }
    static fn fromDate(d: YupDate): YupValue { return YupValue{ kind: .Date, date_val: d }; }
    static fn fromArray(items: []const YupValue): YupValue { return YupValue{ kind: .Array, arr_val: items }; }
    static fn fromObject(entries: []const YupEntry): YupValue { return YupValue{ kind: .Object, obj_val: entries }; }

    fn isUndefined(): bool { return _.kind == .Undefined; }
    fn isNull(): bool { return _.kind == .Null; }
    fn isAbsent(): bool { return _.kind == .Undefined || _.kind == .Null; }
    fn isBool(): bool { return _.kind == .Boolean; }
    fn isNumber(): bool { return _.kind == .Number && !std.math.isNan(_.num_val); }
    fn isNaN(): bool { return _.kind == .Number && std.math.isNan(_.num_val); }
    fn isString(): bool { return _.kind == .String; }
    fn isDate(): bool { return _.kind == .Date; }
    fn isValidDate(): bool { return _.kind == .Date && _.date_val.valid; }
    fn isArray(): bool { return _.kind == .Array; }
    fn isObject(): bool { return _.kind == .Object; }

    fn isTruthy(): bool {
        switch (_.kind) {
            .Undefined, .Null => return false,
            .Boolean => return _.bool_val,
            .Number => return !std.math.isNan(_.num_val) && _.num_val != 0.0,
            .String => return _.str_val.len > 0,
            .Date => return _.date_val.valid,
            .Array, .Object => return true,
        }
    }

    fn getField(key: string): YupValue? {
        if (_.kind != .Object) return null;
        for (entry of _.obj_val) {
            if (strEq(entry.key, key)) return entry.value;
        }
        return null;
    }

    fn hasField(key: string): bool {
        return _.getField(key) != null;
    }

    fn getIndex(idx: usize): YupValue? {
        if (_.kind != .Array || idx >= _.arr_val.len) return null;
        return _.arr_val[idx];
    }

    fn equals(other: YupValue): bool {
        if (_.kind != other.kind) return false;
        switch (_.kind) {
            .Undefined, .Null => return true,
            .Boolean => return _.bool_val == other.bool_val,
            .Number => return !std.math.isNan(_.num_val) && _.num_val == other.num_val,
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
                    } else return false;
                }
                return true;
            },
        }
    }
}

pub fn printNumber(allocator: std.mem.Allocator, val: f64): string! {
    if (std.math.isNan(val)) return try unsafe { allocator.dupe(u8, "NaN") };
    if (val == 0.0 && std.math.signbit(val)) return try unsafe { allocator.dupe(u8, "-0") };
    if (std.math.isInf(val)) return try unsafe { allocator.dupe(u8, if (val < 0.0) "-Infinity" else "Infinity") };
    if (@trunc(val) == val && val >= -9007199254740991.0 && val <= 9007199254740991.0) {
        let int_v: i64 = @intFromFloat(val);
        return try std.fmt.allocPrint(allocator, "{d}", .{int_v});
    }
    return try std.fmt.allocPrint(allocator, "{d}", .{val});
}

pub fn printSimpleValue(allocator: std.mem.Allocator, val: YupValue, quote_strings: bool): string?! {
    switch (val.kind) {
        .Undefined => return try unsafe { allocator.dupe(u8, "undefined") },
        .Null => return try unsafe { allocator.dupe(u8, "null") },
        .Boolean => return try unsafe { allocator.dupe(u8, if (val.bool_val) "true" else "false") },
        .Number => return try printNumber(allocator, val.num_val),
        .String => return if (quote_strings) try std.fmt.allocPrint(allocator, "\"{s}\"", .{val.str_val}) else try unsafe { allocator.dupe(u8, val.str_val) },
        .Date => return try val.date_val.toIsoString(allocator),
        .Array, .Object => return null,
    }
}

fn appendIndent(out: *std.ArrayList(u8), allocator: std.mem.Allocator, depth: usize)! {
    let i: usize = 0;
    while (i < depth * 2) : (i += 1) try out.append(allocator, ' ');
}

fn writePrintedValue(out: *std.ArrayList(u8), allocator: std.mem.Allocator, val: YupValue, quote_strings: bool, depth: usize)! {
    if (simple := try printSimpleValue(allocator, val, quote_strings)) {
        try out.appendSlice(allocator, simple);
        return;
    }
    if (val.kind == .Array) {
        if (val.arr_val.len == 0) { try out.appendSlice(allocator, "[]"); return; }
        try out.appendSlice(allocator, "[\n");
        let i: usize = 0;
        while (i < val.arr_val.len) : (i += 1) {
            try appendIndent(out, allocator, depth + 1);
            try writePrintedValue(out, allocator, val.arr_val[i], true, depth + 1);
            if (i + 1 < val.arr_val.len) try out.append(allocator, ',');
            try out.append(allocator, '\n');
        }
        try appendIndent(out, allocator, depth);
        try out.append(allocator, ']');
        return;
    }
    if (val.kind == .Object) {
        if (val.obj_val.len == 0) { try out.appendSlice(allocator, "{}"); return; }
        try out.appendSlice(allocator, "{\n");
        let i: usize = 0;
        while (i < val.obj_val.len) : (i += 1) {
            try appendIndent(out, allocator, depth + 1);
            try out.append(allocator, '"');
            try out.appendSlice(allocator, val.obj_val[i].key);
            try out.appendSlice(allocator, "\": ");
            try writePrintedValue(out, allocator, val.obj_val[i].value, true, depth + 1);
            if (i + 1 < val.obj_val.len) try out.append(allocator, ',');
            try out.append(allocator, '\n');
        }
        try appendIndent(out, allocator, depth);
        try out.append(allocator, '}');
    }
}

pub fn printValue(allocator: std.mem.Allocator, val: YupValue, quote_strings: bool): string! {
    let out = std.ArrayList(u8).empty;
    try writePrintedValue(*out, allocator, val, quote_strings, 0);
    return try out.toOwnedSlice(allocator);
}

pub fn cloneValue(allocator: std.mem.Allocator, val: YupValue): YupValue! {
    switch (val.kind) {
        .Undefined => return YupValue.undef(),
        .Null => return YupValue.nil(),
        .Boolean => return YupValue.fromBool(val.bool_val),
        .Number => return YupValue.fromNumber(val.num_val),
        .String => return YupValue.fromString(try unsafe { allocator.dupe(u8, val.str_val) }),
        .Date => return YupValue.fromDate(val.date_val),
        .Array => {
            let items = try unsafe { allocator.alloc(YupValue, val.arr_val.len) };
            let i: usize = 0;
            while (i < val.arr_val.len) : (i += 1) items[i] = try cloneValue(allocator, val.arr_val[i]);
            return YupValue.fromArray(items);
        },
        .Object => {
            let entries = try unsafe { allocator.alloc(YupEntry, val.obj_val.len) };
            let i: usize = 0;
            while (i < val.obj_val.len) : (i += 1) {
                entries[i] = YupEntry{
                    key: try unsafe { allocator.dupe(u8, val.obj_val[i].key) },
                    value: try cloneValue(allocator, val.obj_val[i].value),
                };
            }
            return YupValue.fromObject(entries);
        },
    }
}

fn convertStdJson(allocator: std.mem.Allocator, jv: std.json.Value): YupValue! {
    switch (jv) {
        .null => return YupValue.nil(),
        .bool b => return YupValue.fromBool(b),
        .integer n => return YupValue.fromInt(n),
        .float f => return YupValue.fromNumber(f),
        .number_string ns => {
            let f = std.fmt.parseFloat(f64, ns) catch 0.0;
            return YupValue.fromNumber(f);
        },
        .string s => return YupValue.fromString(try unsafe { allocator.dupe(u8, s) }),
        .array arr => {
            let items = try unsafe { allocator.alloc(YupValue, arr.items.len) };
            let i: usize = 0;
            while (i < arr.items.len) : (i += 1) items[i] = try convertStdJson(allocator, arr.items[i]);
            return YupValue.fromArray(items);
        },
        .object obj => {
            let entries = try unsafe { allocator.alloc(YupEntry, obj.count()) };
            let it = obj.iterator();
            let i: usize = 0;
            while (kv := it.next()) {
                entries[i] = YupEntry{
                    key: try unsafe { allocator.dupe(u8, kv.key_ptr.*) },
                    value: try convertStdJson(allocator, kv.value_ptr.*),
                };
                i += 1;
            }
            return YupValue.fromObject(entries);
        },
    }
}

pub fn parseJsonValue(allocator: std.mem.Allocator, input: string): YupValue? {
    let trimmed = trim(input);
    if (trimmed.len == 0) return null;
    let parsed = std.json.parseFromSlice(std.json.Value, allocator, trimmed, .{}) catch return null;
    return convertStdJson(allocator, parsed.value) catch return null;
}

// ============================================================================
// Property-expression path utilities (replaces npm `property-expr`)
// ============================================================================

pub struct PathPart {
    name: string,
    is_bracket: bool = false,
    is_array: bool = false,
}

fn isAllDigits(s: string): bool {
    if (s.len == 0) return false;
    for (c of s) { if (!isDigit(c)) return false; }
    return true;
}

pub fn splitPath(allocator: std.mem.Allocator, path: string): ([]PathPart)! {
    let parts = std.ArrayList(PathPart).empty;
    if (path.len == 0) return try parts.toOwnedSlice(allocator);
    let i: usize = 0;
    let seg_start: usize = 0;
    while (i < path.len) {
        let c = path[i];
        if (c == '.') {
            if (i > seg_start) try parts.append(allocator, PathPart{ name: path[seg_start..i] });
            i += 1;
            seg_start = i;
        } else if (c == '[') {
            if (i > seg_start) try parts.append(allocator, PathPart{ name: path[seg_start..i] });
            i += 1;
            let b_start = i;
            let in_quote: u8 = 0;
            while (i < path.len) {
                let bc = path[i];
                if (in_quote != 0) {
                    if (bc == in_quote) in_quote = 0;
                } else if (bc == '"' || bc == '\'') {
                    in_quote = bc;
                } else if (bc == ']') break;
                i += 1;
            }
            let inner = path[b_start..i];
            let quoted = false;
            if (inner.len >= 2 && ((inner[0] == '"' && inner[inner.len - 1] == '"') || (inner[0] == '\'' && inner[inner.len - 1] == '\''))) {
                inner = inner[1 .. inner.len - 1];
                quoted = true;
            }
            try parts.append(allocator, PathPart{ name: inner, is_bracket: true, is_array: !quoted && isAllDigits(inner) });
            if (i < path.len && path[i] == ']') i += 1;
            seg_start = i;
        } else {
            i += 1;
        }
    }
    if (seg_start < path.len) try parts.append(allocator, PathPart{ name: path[seg_start..path.len] });
    return try parts.toOwnedSlice(allocator);
}

pub fn getPathValue(allocator: std.mem.Allocator, root: YupValue, path: string): YupValue {
    if (path.len == 0) return root;
    let parts = splitPath(allocator, path) catch return YupValue.undef();
    let cur = root;
    for (p of parts) {
        if (cur.isAbsent()) return YupValue.undef();
        if (cur.isArray()) {
            let idx = std.fmt.parseInt(usize, p.name, 10) catch return YupValue.undef();
            cur = cur.getIndex(idx) ?? return YupValue.undef();
        } else if (cur.isObject()) {
            cur = cur.getField(p.name) ?? return YupValue.undef();
        } else return YupValue.undef();
    }
    return cur;
}

pub fn deepHasPath(allocator: std.mem.Allocator, root: YupValue, path: string): bool {
    if (path.len == 0) return false;
    let parts = splitPath(allocator, path) catch return false;
    if (parts.len == 0) return false;
    let cur = root;
    let i: usize = 0;
    while (i + 1 < parts.len) : (i += 1) {
        let p = parts[i];
        if (cur.isObject()) cur = cur.getField(p.name) ?? return false
        else if (cur.isArray()) {
            let idx = std.fmt.parseInt(usize, p.name, 10) catch return false;
            cur = cur.getIndex(idx) ?? return false;
        } else return false;
    }
    let last = parts[parts.len - 1];
    if (cur.isObject()) return cur.hasField(last.name);
    if (cur.isArray()) {
        let idx = std.fmt.parseInt(usize, last.name, 10) catch return false;
        return idx < cur.arr_val.len;
    }
    return false;
}

pub fn createStandardPath(allocator: std.mem.Allocator, path: string): ([]string)? {
    if (path.len == 0) return null;
    let parts = splitPath(allocator, path) catch return null;
    let out = std.ArrayList(string).empty;
    for (p of parts) {
        if (p.name.len > 0) out.append(allocator, p.name) catch return null;
    }
    return out.toOwnedSlice(allocator) catch return null;
}
