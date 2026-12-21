// Cytoscape utility functions, dynamic Value representation, string/slice helpers, and sorting
// Ported from cytoscape/src/util/index.mjs, is.mjs, sort.mjs, regex.mjs
const std = @import("std");

import { OwnedBytes } from "cap:col";

pub const VERSION: []const u8 = "3.35.0";

/// Dynamic value type for element data, scratchpad, style values, and JSON export/import.
pub enum ValueTag {
    Null,
    Bool,
    Int,
    Float,
    Str,
    List,
    Map,
}

pub struct MapEntry {
    pub key: []u8,
    pub value: Value,
}

pub struct Value {
    pub tag: ValueTag = ValueTag.Null,
    pub boolVal: bool = false,
    pub intVal: i64 = 0,
    pub floatVal: f64 = 0.0,
    pub strVal: []u8 = "",
    pub listVal: std.ArrayListUnmanaged(Value) = std.ArrayListUnmanaged(Value).empty,
    pub mapVal: std.ArrayListUnmanaged(MapEntry) = std.ArrayListUnmanaged(MapEntry).empty,

    pub static fn makeNull(): Value {
        return Value{ tag: ValueTag.Null };
    }

    pub static fn makeBool(b: bool): Value {
        return Value{ tag: ValueTag.Bool, boolVal: b };
    }

    pub static fn makeInt(n: i64): Value {
        return Value{ tag: ValueTag.Int, intVal: n, floatVal: @as(f64, @floatFromInt(n)) };
    }

    pub static fn makeFloat(f: f64): Value {
        return Value{ tag: ValueTag.Float, floatVal: f };
    }

    pub static fn makeStr(allocator: std.mem.Allocator, s: []const u8): !Value {
        const copy = try unsafe { allocator.dupe(u8, s) };
        return Value{ tag: ValueTag.Str, strVal: copy };
    }

    pub static fn makeList(): Value {
        return Value{ tag: ValueTag.List };
    }

    pub static fn makeMap(): Value {
        return Value{ tag: ValueTag.Map };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        switch (_.tag) {
            ValueTag.Str => {
                if (_.strVal.len > 0) unsafe { allocator.free(_.strVal); }
                _.strVal = "";
            },
            ValueTag.List => {
                let i: usize = 0;
                while (i < _.listVal.items.len) {
                    _.listVal.items[i].deinit(allocator);
                    i += 1;
                }
                _.listVal.deinit(allocator);
            },
            ValueTag.Map => {
                let i: usize = 0;
                while (i < _.mapVal.items.len) {
                    if (_.mapVal.items[i].key.len > 0) unsafe { allocator.free(_.mapVal.items[i].key); }
                    _.mapVal.items[i].value.deinit(allocator);
                    i += 1;
                }
                _.mapVal.deinit(allocator);
            },
            else => {},
        }
        _.tag = ValueTag.Null;
    }

    pub fn clone(allocator: std.mem.Allocator): !Value {
        switch (_.tag) {
            ValueTag.Null => return Value.makeNull(),
            ValueTag.Bool => return Value.makeBool(_.boolVal),
            ValueTag.Int => return Value.makeInt(_.intVal),
            ValueTag.Float => return Value.makeFloat(_.floatVal),
            ValueTag.Str => return try Value.makeStr(allocator, _.strVal),
            ValueTag.List => {
                let out = Value.makeList();
                errdefer out.deinit(allocator);
                for (item of _.listVal.items) {
                    const cloned = try item.clone(allocator);
                    try out.listVal.append(allocator, cloned);
                }
                return out;
            },
            ValueTag.Map => {
                let out = Value.makeMap();
                errdefer out.deinit(allocator);
                for (entry of _.mapVal.items) {
                    const k = try unsafe { allocator.dupe(u8, entry.key) };
                    errdefer { unsafe { allocator.free(k); } }
                    const v = try entry.value.clone(allocator);
                    try out.mapVal.append(allocator, MapEntry{ key: k, value: v });
                }
                return out;
            },
        }
    }

    pub fn isNull(): bool {
        return _.tag == ValueTag.Null;
    }

    pub fn isNumber(): bool {
        return _.tag == ValueTag.Int || _.tag == ValueTag.Float;
    }

    pub fn isString(): bool {
        return _.tag == ValueTag.Str;
    }

    pub fn isBool(): bool {
        return _.tag == ValueTag.Bool;
    }

    pub fn isList(): bool {
        return _.tag == ValueTag.List;
    }

    pub fn isMap(): bool {
        return _.tag == ValueTag.Map;
    }

    pub fn isTruthy(): bool {
        switch (_.tag) {
            ValueTag.Null => return false,
            ValueTag.Bool => return _.boolVal,
            ValueTag.Int => return _.intVal != 0,
            ValueTag.Float => return _.floatVal != 0.0 && !std.math.isNan(_.floatVal),
            ValueTag.Str => return _.strVal.len > 0,
            ValueTag.List => return _.listVal.items.len > 0,
            ValueTag.Map => return _.mapVal.items.len > 0,
        }
    }

    pub fn asFloat(): f64? {
        switch (_.tag) {
            ValueTag.Int => return @as(f64, @floatFromInt(_.intVal)),
            ValueTag.Float => return _.floatVal,
            ValueTag.Str => return parseFloatLoose(_.strVal),
            ValueTag.Bool => return if (_.boolVal) 1.0 else 0.0,
            else => return null,
        }
    }

    pub fn asInt(): i64? {
        switch (_.tag) {
            ValueTag.Int => return _.intVal,
            ValueTag.Float => return @as(i64, @intFromFloat(_.floatVal)),
            ValueTag.Str => return parseIntLoose(_.strVal),
            ValueTag.Bool => return if (_.boolVal) 1 else 0,
            else => return null,
        }
    }

    pub fn asStr(): ([]const u8)? {
        if (_.tag == ValueTag.Str) return _.strVal;
        return null;
    }

    pub fn listPush(*_, allocator: std.mem.Allocator, val: Value): !void {
        if (_.tag != ValueTag.List) return error.NotAList;
        try _.listVal.append(allocator, val);
    }

    pub fn listLen(): usize {
        if (_.tag != ValueTag.List) return 0;
        return _.listVal.items.len;
    }

    pub fn mapGet(key: []const u8): Value? {
        if (_.tag != ValueTag.Map) return null;
        for (entry of _.mapVal.items) {
            if (std.mem.eql(u8, entry.key, key)) return entry.value;
        }
        return null;
    }

    pub fn mapGetPtr(*_, key: []const u8): (*Value)? {
        if (_.tag != ValueTag.Map) return null;
        let i: usize = 0;
        while (i < _.mapVal.items.len) {
            if (std.mem.eql(u8, _.mapVal.items[i].key, key)) return &_.mapVal.items[i].value;
            i += 1;
        }
        return null;
    }

    pub fn mapHas(key: []const u8): bool {
        if (_.tag != ValueTag.Map) return false;
        for (entry of _.mapVal.items) {
            if (std.mem.eql(u8, entry.key, key)) return true;
        }
        return false;
    }

    pub fn mapSet(*_, allocator: std.mem.Allocator, key: []const u8, val: Value): !void {
        if (_.tag != ValueTag.Map) return error.NotAMap;
        let i: usize = 0;
        while (i < _.mapVal.items.len) {
            if (std.mem.eql(u8, _.mapVal.items[i].key, key)) {
                _.mapVal.items[i].value.deinit(allocator);
                _.mapVal.items[i].value = val;
                return;
            }
            i += 1;
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        try _.mapVal.append(allocator, MapEntry{ key: k, value: val });
    }

    pub fn mapRemove(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        if (_.tag != ValueTag.Map) return false;
        let i: usize = 0;
        while (i < _.mapVal.items.len) {
            if (std.mem.eql(u8, _.mapVal.items[i].key, key)) {
                unsafe { allocator.free(_.mapVal.items[i].key); }
                _.mapVal.items[i].value.deinit(allocator);
                * = _.mapVal.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn eql(other: Value): bool {
        if (_.tag != other.tag) {
            if (_.isNumber() && other.isNumber()) {
                const a = _.asFloat() orelse return false;
                const b = other.asFloat() orelse return false;
                return a == b;
            }
            return false;
        }
        switch (_.tag) {
            ValueTag.Null => return true,
            ValueTag.Bool => return _.boolVal == other.boolVal,
            ValueTag.Int => return _.intVal == other.intVal,
            ValueTag.Float => return _.floatVal == other.floatVal,
            ValueTag.Str => return std.mem.eql(u8, _.strVal, other.strVal),
            ValueTag.List => {
                if (_.listVal.items.len != other.listVal.items.len) return false;
                let i: usize = 0;
                while (i < _.listVal.items.len) {
                    if (!_.listVal.items[i].eql(other.listVal.items[i])) return false;
                    i += 1;
                }
                return true;
            },
            ValueTag.Map => {
                if (_.mapVal.items.len != other.mapVal.items.len) return false;
                for (entry of _.mapVal.items) {
                    if (ov := other.mapGet(entry.key)) {
                        if (!entry.value.eql(ov)) return false;
                    } else {
                        return false;
                    }
                }
                return true;
            },
        }
    }

    pub fn toString(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        try _.writeString(allocator, &out);
        return try out.toOwnedSlice(allocator);
    }

    pub fn writeString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_.tag) {
            ValueTag.Null => try out.appendSlice(allocator, "null"),
            ValueTag.Bool => try out.appendSlice(allocator, if (_.boolVal) "true" else "false"),
            ValueTag.Int => {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.intVal}) catch "0";
                try out.appendSlice(allocator, s);
            },
            ValueTag.Float => {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.floatVal}) catch "0";
                try out.appendSlice(allocator, s);
            },
            ValueTag.Str => try out.appendSlice(allocator, _.strVal),
            ValueTag.List => {
                try out.append(allocator, '[');
                let i: usize = 0;
                while (i < _.listVal.items.len) {
                    if (i > 0) try out.appendSlice(allocator, ", ");
                    try _.listVal.items[i].writeString(allocator, out);
                    i += 1;
                }
                try out.append(allocator, ']');
            },
            ValueTag.Map => {
                try out.append(allocator, '{');
                let i: usize = 0;
                while (i < _.mapVal.items.len) {
                    if (i > 0) try out.appendSlice(allocator, ", ");
                    try out.appendSlice(allocator, _.mapVal.items[i].key);
                    try out.appendSlice(allocator, ": ");
                    try _.mapVal.items[i].value.writeString(allocator, out);
                    i += 1;
                }
                try out.append(allocator, '}');
            },
        }
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        switch (_.tag) {
            ValueTag.Null => try out.appendSlice(allocator, "null"),
            ValueTag.Bool => try out.appendSlice(allocator, if (_.boolVal) "true" else "false"),
            ValueTag.Int => {
                let buf: [64]u8 = undefined;
                const s = std.fmt.bufPrint(&buf, "{d}", .{_.intVal}) catch "0";
                try out.appendSlice(allocator, s);
            },
            ValueTag.Float => {
                if (std.math.isNan(_.floatVal) || std.math.isInf(_.floatVal)) {
                    try out.appendSlice(allocator, "null");
                } else {
                    let buf: [64]u8 = undefined;
                    const s = std.fmt.bufPrint(&buf, "{d:.6}", .{_.floatVal}) catch "0";
                    try out.appendSlice(allocator, trimTrailingZeros(s));
                }
            },
            ValueTag.Str => {
                try appendJsonEscapedString(allocator, out, _.strVal);
            },
            ValueTag.List => {
                try out.append(allocator, '[');
                let i: usize = 0;
                while (i < _.listVal.items.len) {
                    if (i > 0) try out.append(allocator, ',');
                    try _.listVal.items[i].writeJson(allocator, out);
                    i += 1;
                }
                try out.append(allocator, ']');
            },
            ValueTag.Map => {
                try out.append(allocator, '{');
                let i: usize = 0;
                while (i < _.mapVal.items.len) {
                    if (i > 0) try out.append(allocator, ',');
                    try appendJsonEscapedString(allocator, out, _.mapVal.items[i].key);
                    try out.append(allocator, ':');
                    try _.mapVal.items[i].value.writeJson(allocator, out);
                    i += 1;
                }
                try out.append(allocator, '}');
            },
        }
    }
}

/// Key-value property bag backed by Value::Map, used by elements, core, and scratchpad.
pub struct PropertyMap {
    pub entries: std.ArrayListUnmanaged(MapEntry) = std.ArrayListUnmanaged(MapEntry).empty,

    pub static fn init(): PropertyMap {
        return PropertyMap{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.len > 0) unsafe { allocator.free(_.entries.items[i].key); }
            _.entries.items[i].value.deinit(allocator);
            i += 1;
        }
        _.entries.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !PropertyMap {
        let out = PropertyMap.init();
        errdefer out.deinit(allocator);
        for (entry of _.entries.items) {
            const k = try unsafe { allocator.dupe(u8, entry.key) };
            errdefer { unsafe { allocator.free(k); } }
            const v = try entry.value.clone(allocator);
            try out.entries.append(allocator, MapEntry{ key: k, value: v });
        }
        return out;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn isEmpty(): bool {
        return _.entries.items.len == 0;
    }

    pub fn has(key: []const u8): bool {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) return true;
        }
        return false;
    }

    pub fn get(key: []const u8): Value? {
        for (entry of _.entries.items) {
            if (std.mem.eql(u8, entry.key, key)) return entry.value;
        }
        return null;
    }

    pub fn getStr(key: []const u8): ([]const u8)? {
        if (v := _.get(key)) {
            return v.asStr();
        }
        return null;
    }

    pub fn getFloat(key: []const u8): f64? {
        if (v := _.get(key)) {
            return v.asFloat();
        }
        return null;
    }

    pub fn getInt(key: []const u8): i64? {
        if (v := _.get(key)) {
            return v.asInt();
        }
        return null;
    }

    pub fn getBool(key: []const u8): bool? {
        if (v := _.get(key)) {
            if (v.tag == ValueTag.Bool) return v.boolVal;
        }
        return null;
    }

    pub fn set(*_, allocator: std.mem.Allocator, key: []const u8, val: Value): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                _.entries.items[i].value.deinit(allocator);
                _.entries.items[i].value = val;
                return;
            }
            i += 1;
        }
        const k = try unsafe { allocator.dupe(u8, key) };
        errdefer { unsafe { allocator.free(k); } }
        try _.entries.append(allocator, MapEntry{ key: k, value: val });
    }

    pub fn setStr(*_, allocator: std.mem.Allocator, key: []const u8, s: []const u8): !void {
        const v = try Value.makeStr(allocator, s);
        try _.set(allocator, key, v);
    }

    pub fn setFloat(*_, allocator: std.mem.Allocator, key: []const u8, f: f64): !void {
        try _.set(allocator, key, Value.makeFloat(f));
    }

    pub fn setInt(*_, allocator: std.mem.Allocator, key: []const u8, n: i64): !void {
        try _.set(allocator, key, Value.makeInt(n));
    }

    pub fn setBool(*_, allocator: std.mem.Allocator, key: []const u8, b: bool): !void {
        try _.set(allocator, key, Value.makeBool(b));
    }

    pub fn remove(*_, allocator: std.mem.Allocator, key: []const u8): bool {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].key, key)) {
                unsafe { allocator.free(_.entries.items[i].key); }
                _.entries.items[i].value.deinit(allocator);
                * = _.entries.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].key.len > 0) unsafe { allocator.free(_.entries.items[i].key); }
            _.entries.items[i].value.deinit(allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn mergeFrom(*_, allocator: std.mem.Allocator, other: PropertyMap): !void {
        for (entry of other.entries.items) {
            const cloned = try entry.value.clone(allocator);
            try _.set(allocator, entry.key, cloned);
        }
    }

    pub fn writeJson(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        try out.append(allocator, '{');
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (i > 0) try out.append(allocator, ',');
            try appendJsonEscapedString(allocator, out, _.entries.items[i].key);
            try out.append(allocator, ':');
            try _.entries.items[i].value.writeJson(allocator, out);
            i += 1;
        }
        try out.append(allocator, '}');
    }
}

// ---------------------------------------------------------------------------
// String & Character Utilities
// ---------------------------------------------------------------------------

pub fn isAsciiSpace(ch: u8): bool {
    return ch == ' ' || ch == '\t' || ch == '\n' || ch == '\r' || ch == 0x0b || ch == 0x0c;
}

pub fn isAsciiDigit(ch: u8): bool {
    return ch >= '0' && ch <= '9';
}

pub fn isAsciiAlpha(ch: u8): bool {
    return (ch >= 'a' && ch <= 'z') || (ch >= 'A' && ch <= 'Z');
}

pub fn isAsciiAlnum(ch: u8): bool {
    return isAsciiAlpha(ch) || isAsciiDigit(ch);
}

pub fn isHexDigit(ch: u8): bool {
    return isAsciiDigit(ch) || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
}

pub fn hexVal(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn toLowerAscii(ch: u8): u8 {
    if (ch >= 'A' && ch <= 'Z') return ch + 32;
    return ch;
}

pub fn toUpperAscii(ch: u8): u8 {
    if (ch >= 'a' && ch <= 'z') return ch - 32;
    return ch;
}

pub fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && isAsciiSpace(s[start])) {
        start += 1;
    }
    let end: usize = s.len;
    while (end > start && isAsciiSpace(s[end - 1])) {
        end -= 1;
    }
    return s[start..end];
}

pub fn trimTrailingZeros(s: []const u8): []const u8 {
    if (std.mem.indexOfScalar(u8, s, '.') == null) return s;
    let end: usize = s.len;
    while (end > 0 && s[end - 1] == '0') {
        end -= 1;
    }
    if (end > 0 && s[end - 1] == '.') {
        end -= 1;
    }
    return s[0..end];
}

pub fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
        i += 1;
    }
    return true;
}

pub fn startsWith(haystack: []const u8, prefix: []const u8): bool {
    return std.mem.startsWith(u8, haystack, prefix);
}

pub fn endsWith(haystack: []const u8, suffix: []const u8): bool {
    return std.mem.endsWith(u8, haystack, suffix);
}

pub fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

pub fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return eqlIgnoreCase(haystack[haystack.len - suffix.len..], suffix);
}

pub fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) {
        if (eqlIgnoreCase(haystack[i..i + needle.len], needle)) return true;
        i += 1;
    }
    return false;
}

pub fn toLowerString(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = try unsafe { allocator.alloc(u8, s.len) };
    let i: usize = 0;
    while (i < s.len) {
        out[i] = toLowerAscii(s[i]);
        i += 1;
    }
    return out;
}

/// Convert camelCase to dash-case (e.g. "backgroundColor" -> "background-color").
pub fn camelToDash(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    for (ch of s) {
        if (ch >= 'A' && ch <= 'Z') {
            try out.appendByte('-');
            try out.appendByte(ch + 32);
        } else {
            try out.appendByte(ch);
        }
    }
    return try out.toOwnedSlice();
}

/// Convert dash-case to camelCase (e.g. "background-color" -> "backgroundColor").
pub fn dashToCamel(allocator: std.mem.Allocator, s: []const u8): ![]u8 {
    let out = OwnedBytes.init(allocator);
    let upperNext = false;
    for (ch of s) {
        if (ch == '-') {
            upperNext = true;
        } else if (upperNext) {
            try out.appendByte(toUpperAscii(ch));
            upperNext = false;
        } else {
            try out.appendByte(ch);
        }
    }
    return try out.toOwnedSlice();
}

pub fn appendJsonEscapedString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    try out.append(allocator, '"');
    for (ch of s) {
        if (ch == '"') {
            try out.appendSlice(allocator, "\\\"");
        } else if (ch == '\\') {
            try out.appendSlice(allocator, "\\\\");
        } else if (ch == '\n') {
            try out.appendSlice(allocator, "\\n");
        } else if (ch == '\r') {
            try out.appendSlice(allocator, "\\r");
        } else if (ch == '\t') {
            try out.appendSlice(allocator, "\\t");
        } else if (ch < 0x20) {
            let buf: [8]u8 = undefined;
            const esc = std.fmt.bufPrint(&buf, "\\u{x:0>4}", .{ch}) catch "\\u0000";
            try out.appendSlice(allocator, esc);
        } else {
            try out.append(allocator, ch);
        }
    }
    try out.append(allocator, '"');
}

pub fn appendXmlEscapedString(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: []const u8): !void {
    for (ch of s) {
        if (ch == '&') {
            try out.appendSlice(allocator, "&amp;");
        } else if (ch == '<') {
            try out.appendSlice(allocator, "&lt;");
        } else if (ch == '>') {
            try out.appendSlice(allocator, "&gt;");
        } else if (ch == '"') {
            try out.appendSlice(allocator, "&quot;");
        } else if (ch == '\'') {
            try out.appendSlice(allocator, "&apos;");
        } else {
            try out.append(allocator, ch);
        }
    }
}

pub fn parseFloatLoose(raw: []const u8): f64? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;
    return std.fmt.parseFloat(f64, s) catch null;
}

pub fn parseIntLoose(raw: []const u8): i64? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;
    return std.fmt.parseInt(i64, s, 10) catch null;
}

pub fn parseFloatPrefix(raw: []const u8): struct { value: f64, rest: []const u8 }? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;
    let i: usize = 0;
    if (s[i] == '+' || s[i] == '-') i += 1;
    let hasDigits = false;
    while (i < s.len && isAsciiDigit(s[i])) {
        hasDigits = true;
        i += 1;
    }
    if (i < s.len && s[i] == '.') {
        i += 1;
        while (i < s.len && isAsciiDigit(s[i])) {
            hasDigits = true;
            i += 1;
        }
    }
    if (!hasDigits) return null;
    if (i < s.len && (s[i] == 'e' || s[i] == 'E')) {
        let j = i + 1;
        if (j < s.len && (s[j] == '+' || s[j] == '-')) j += 1;
        let expDigits = false;
        while (j < s.len && isAsciiDigit(s[j])) {
            expDigits = true;
            j += 1;
        }
        if (expDigits) i = j;
    }
    const v = std.fmt.parseFloat(f64, s[0..i]) catch return null;
    return .{ value: v, rest: trimAscii(s[i..]) };
}

pub fn splitWhitespace(allocator: std.mem.Allocator, s: []const u8): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < s.len) {
        while (i < s.len && isAsciiSpace(s[i])) i += 1;
        const start = i;
        while (i < s.len && !isAsciiSpace(s[i])) i += 1;
        if (i > start) {
            try out.append(allocator, s[start..i]);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn splitComma(allocator: std.mem.Allocator, s: []const u8): ![][]const u8 {
    let out = std.ArrayListUnmanaged([]const u8).empty;
    errdefer out.deinit(allocator);
    let start: usize = 0;
    let depth: usize = 0;
    let inQuote: u8 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const ch = s[i];
        if (inQuote != 0) {
            if (ch == '\\' && i + 1 < s.len) {
                i += 2;
                continue;
            }
            if (ch == inQuote) inQuote = 0;
        } else {
            if (ch == '"' || ch == '\'') {
                inQuote = ch;
            } else if (ch == '(' || ch == '[' || ch == '{') {
                depth += 1;
            } else if ((ch == ')' || ch == ']' || ch == '}') && depth > 0) {
                depth -= 1;
            } else if (ch == ',' && depth == 0) {
                try out.append(allocator, trimAscii(s[start..i]));
                start = i + 1;
            }
        }
        i += 1;
    }
    if (start <= s.len) {
        const tail = trimAscii(s[start..]);
        if (tail.len > 0 || out.items.len > 0) {
            try out.append(allocator, tail);
        }
    }
    return try out.toOwnedSlice(allocator);
}

/// Compare two values for Cytoscape selector/data ordering (numbers numerically, strings lexicographically).
pub fn compareValues(a: Value, b: Value): i32 {
    if (a.isNumber() && b.isNumber()) {
        const af = a.asFloat() orelse 0.0;
        const bf = b.asFloat() orelse 0.0;
        if (af < bf) return -1;
        if (af > bf) return 1;
        return 0;
    }
    if (a.tag == ValueTag.Str && b.tag == ValueTag.Str) {
        const ord = std.mem.order(u8, a.strVal, b.strVal);
        if (ord == std.math.Order.lt) return -1;
        if (ord == std.math.Order.gt) return 1;
        return 0;
    }
    if (a.tag == ValueTag.Bool && b.tag == ValueTag.Bool) {
        if (a.boolVal == b.boolVal) return 0;
        return if (a.boolVal) 1 else -1;
    }
    const ta = @intFromEnum(a.tag);
    const tb = @intFromEnum(b.tag);
    if (ta < tb) return -1;
    if (ta > tb) return 1;
    return 0;
}

pub fn clampF64(val: f64, lo: f64, hi: f64): f64 {
    if (val < lo) return lo;
    if (val > hi) return hi;
    return val;
}

pub fn lerpF64(a: f64, b: f64, t: f64): f64 {
    return a + (b - a) * t;
}

pub fn maxF64(a: f64, b: f64): f64 {
    return if (a > b) a else b;
}

pub fn minF64(a: f64, b: f64): f64 {
    return if (a < b) a else b;
}

pub fn absF64(x: f64): f64 {
    return if (x < 0.0) -x else x;
}

pub fn isFiniteF64(x: f64): bool {
    return !std.math.isNan(x) && !std.math.isInf(x);
}

pub fn approxEqF64(a: f64, b: f64, eps: f64): bool {
    return absF64(a - b) <= eps;
}

/// Deterministic Xorshift64* PRNG for reproducible layouts and randomized algorithms (e.g. Karger-Stein, K-Means++).
pub struct Rng {
    pub state: u64 = 0x9e3779b97f4a7c15,

    pub static fn init(seed: u64): Rng {
        const s = if (seed == 0) @as(u64, 0x9e3779b97f4a7c15) else seed;
        return Rng{ state: s };
    }

    pub fn nextU64(*_): u64 {
        let x = _.state;
        x ^= x >> 12;
        x ^= x << 25;
        x ^= x >> 27;
        _.state = x;
        return x *% 0x2545F4914F6CDD1D;
    }

    /// Uniform float in [0.0, 1.0)
    pub fn nextF64(*_): f64 {
        const v = _.nextU64() >> 11;
        return @as(f64, @floatFromInt(v)) * (1.0 / 9007199254740992.0);
    }

    /// Uniform float in [lo, hi)
    pub fn nextRangeF64(*_, lo: f64, hi: f64): f64 {
        return lo + _.nextF64() * (hi - lo);
    }

    /// Uniform usize in [0, bound)
    pub fn nextUsize(*_, bound: usize): usize {
        if (bound <= 1) return 0;
        return @as(usize, @intCast(_.nextU64() % @as(u64, @intCast(bound))));
    }

    /// Fisher-Yates shuffle of a usize slice
    pub fn shuffleUsize(*_, items: []usize) {
        if (items.len <= 1) return;
        let i: usize = items.len - 1;
        while (i > 0) {
            const j = _.nextUsize(i + 1);
            const tmp = items[i];
            items[i] = items[j];
            items[j] = tmp;
            i -= 1;
        }
    }
}

/// Monotonic ID generator for auto-generated element IDs (like Cytoscape's uuid/counter).
pub struct IdGenerator {
    pub counter: u64 = 1,

    pub static fn init(): IdGenerator {
        return IdGenerator{ counter: 1 };
    }

    pub fn next(*_, allocator: std.mem.Allocator, prefix: []const u8): ![]u8 {
        const id = _.counter;
        _.counter += 1;
        return try std.fmt.allocPrint(allocator, "{s}{d}", .{ prefix, id });
    }
}

/// Sort an array of (index, key) pairs ascending by f64 key (in-place introsort/quicksort + insertion sort).
pub struct IndexedKey {
    pub index: usize,
    pub key: f64,
}

pub fn sortIndexedKeysAsc(items: []IndexedKey) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].key > cur.key) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = cur;
        i += 1;
    }
}

pub fn sortIndexedKeysDesc(items: []IndexedKey) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].key < cur.key) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = cur;
        i += 1;
    }
}

pub fn sortUsizeAsc(items: []usize) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1] > cur) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = cur;
        i += 1;
    }
}

pub fn sortF64Asc(items: []f64) {
    if (items.len <= 1) return;
    let i: usize = 1;
    while (i < items.len) {
        const cur = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1] > cur) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = cur;
        i += 1;
    }
}

pub fn medianF64(allocator: std.mem.Allocator, values: []const f64): !f64 {
    if (values.len == 0) return 0.0;
    const copy = try unsafe { allocator.dupe(f64, values) };
    defer { unsafe { allocator.free(copy); } }
    sortF64Asc(copy);
    const mid = copy.len / 2;
    if (copy.len % 2 == 1) return copy[mid];
    return 0.5 * (copy[mid - 1] + copy[mid]);
}

/// Union-Find (Disjoint Set Union) with path compression and union by rank.
pub struct DisjointSet {
    pub parent: []usize,
    pub rank: []u32,

    pub static fn init(allocator: std.mem.Allocator, n: usize): !DisjointSet {
        let parent = try unsafe { allocator.alloc(usize, n) };
        errdefer { unsafe { allocator.free(parent); } }
        let rank = try unsafe { allocator.alloc(u32, n) };
        let i: usize = 0;
        while (i < n) {
            parent[i] = i;
            rank[i] = 0;
            i += 1;
        }
        return DisjointSet{ parent: parent, rank: rank };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.parent); }
        unsafe { allocator.free(_.rank); }
    }

    pub fn find(*_, x: usize): usize {
        let cur = x;
        while (_.parent[cur] != cur) {
            _.parent[cur] = _.parent[_.parent[cur]];
            cur = _.parent[cur];
        }
        return cur;
    }

    pub fn unite(*_, a: usize, b: usize): bool {
        const ra = _.find(a);
        const rb = _.find(b);
        if (ra == rb) return false;
        if (_.rank[ra] < _.rank[rb]) {
            _.parent[ra] = rb;
        } else if (_.rank[ra] > _.rank[rb]) {
            _.parent[rb] = ra;
        } else {
            _.parent[rb] = ra;
            _.rank[ra] += 1;
        }
        return true;
    }

    pub fn connected(*_, a: usize, b: usize): bool {
        return _.find(a) == _.find(b);
    }
}

/// Simple string set backed by ArrayListUnmanaged([]u8) for element CSS classes.
pub struct StringSet {
    pub items: std.ArrayListUnmanaged([]u8) = std.ArrayListUnmanaged([]u8).empty,

    pub static fn init(): StringSet {
        return StringSet{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (s of _.items.items) {
            unsafe { allocator.free(s); }
        }
        _.items.deinit(allocator);
    }

    pub fn clone(allocator: std.mem.Allocator): !StringSet {
        let out = StringSet.init();
        errdefer out.deinit(allocator);
        for (s of _.items.items) {
            const copy = try unsafe { allocator.dupe(u8, s) };
            try out.items.append(allocator, copy);
        }
        return out;
    }

    pub fn has(s: []const u8): bool {
        for (item of _.items.items) {
            if (std.mem.eql(u8, item, s)) return true;
        }
        return false;
    }

    pub fn add(*_, allocator: std.mem.Allocator, s: []const u8): !bool {
        const trimmed = trimAscii(s);
        if (trimmed.len == 0) return false;
        if (_.has(trimmed)) return false;
        const copy = try unsafe { allocator.dupe(u8, trimmed) };
        try _.items.append(allocator, copy);
        return true;
    }

    pub fn remove(*_, allocator: std.mem.Allocator, s: []const u8): bool {
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (std.mem.eql(u8, _.items.items[i], s)) {
                unsafe { allocator.free(_.items.items[i]); }
                * = _.items.orderedRemove(i);
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn toggle(*_, allocator: std.mem.Allocator, s: []const u8): !bool {
        if (_.has(s)) {
            * = _.remove(allocator, s);
            return false;
        }
        * = try _.add(allocator, s);
        return true;
    }

    pub fn clear(*_, allocator: std.mem.Allocator) {
        for (s of _.items.items) {
            unsafe { allocator.free(s); }
        }
        _.items.clearRetainingCapacity();
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn join(allocator: std.mem.Allocator, sep: []const u8): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < _.items.items.len) {
            if (i > 0) try out.appendSlice(sep);
            try out.appendSlice(_.items.items[i]);
            i += 1;
        }
        return try out.toOwnedSlice();
    }
}
