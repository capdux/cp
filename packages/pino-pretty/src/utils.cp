const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import { CustomLevelEntry, CustomColorEntry, DATE_FORMAT, DATE_FORMAT_SIMPLE, defaultLevelNumber } from "./constants.cp";

pub fn noop() {}

pub fn isObjectValue(val: std.json.Value): bool {
    return val == .object;
}

pub fn stripUnsafeControlChars(allocator: std.mem.Allocator, input: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        const b = input[i];
        if (b == 0x1b) {
            if (i + 1 < input.len && input[i + 1] == '[') {
                let j = i + 2;
                while (j < input.len && ((input[j] >= '0' && input[j] <= '9') || input[j] == ';')) {
                    j += 1;
                }
                if (j < input.len && input[j] == 'm') {
                    try out.appendSlice(allocator, input[i .. j + 1]);
                    i = j + 1;
                    continue;
                }
            }
            i += 1;
            continue;
        }
        if ((b < 0x20 && b != '\t' && b != '\n' && b != '\r') || b == 0x7f) {
            i += 1;
            continue;
        }
        try out.append(allocator, b);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn splitPropertyKey(allocator: std.mem.Allocator, key: string): ![]string {
    let parts = std.ArrayListUnmanaged(string).empty;
    errdefer {
        for (p of parts.items) allocator.free(p);
        parts.deinit(allocator);
    }
    let cur = std.ArrayListUnmanaged(u8).empty;
    errdefer cur.deinit(allocator);

    let i: usize = 0;
    while (i < key.len) {
        if (key[i] == '\\' && i + 1 < key.len && key[i + 1] == '.') {
            try cur.append(allocator, '.');
            i += 2;
            continue;
        }
        if (key[i] == '.') {
            try parts.append(allocator, try cur.toOwnedSlice(allocator));
            i += 1;
            continue;
        }
        try cur.append(allocator, key[i]);
        i += 1;
    }
    if (cur.items.len > 0 || parts.items.len > 0) {
        try parts.append(allocator, try cur.toOwnedSlice(allocator));
    } else {
        cur.deinit(allocator);
    }
    return try parts.toOwnedSlice(allocator);
}

pub fn freeSplitKeys(allocator: std.mem.Allocator, parts: []string) {
    for (p of parts) allocator.free(p);
    allocator.free(parts);
}

pub fn joinLinesWithIndentation(allocator: std.mem.Allocator, input: string, ident: string, eol: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == '\r' && i + 1 < input.len && input[i + 1] == '\n') {
            try out.appendSlice(allocator, eol);
            try out.appendSlice(allocator, ident);
            i += 2;
            continue;
        }
        if (input[i] == '\n') {
            try out.appendSlice(allocator, eol);
            try out.appendSlice(allocator, ident);
            i += 1;
            continue;
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub fn getPropertyValue(obj: *const std.json.ObjectMap, property: string, allocator: std.mem.Allocator): !std.json.Value? {
    const parts = try splitPropertyKey(allocator, property);
    defer freeSplitKeys(allocator, parts);
    if (parts.len == 0) return null;
    let curMap = obj.*;
    let idx: usize = 0;
    while (idx < parts.len) {
        const val = curMap.get(parts[idx]) orelse return null;
        if (idx + 1 == parts.len) return val;
        if (val != .object) return null;
        curMap = val.object;
        idx += 1;
    }
    return null;
}

pub fn hasLogProperty(obj: *const std.json.ObjectMap, property: string, allocator: std.mem.Allocator): !bool {
    const found = try getPropertyValue(obj, property, allocator);
    return found != null;
}

fn deleteLogPropertyParts(obj: *std.json.ObjectMap, parts: []const string) {
    if (parts.len == 0) return;
    if (parts.len == 1) {
        * = obj.orderedRemove(parts[0]);
        return;
    }
    const ptr = obj.getPtr(parts[0]) orelse return;
    if (ptr.* != .object) return;
    deleteLogPropertyParts(&ptr.object, parts[1..]);
}

pub fn deleteLogProperty(obj: *std.json.ObjectMap, property: string, allocator: std.mem.Allocator): !void {
    const parts = try splitPropertyKey(allocator, property);
    defer freeSplitKeys(allocator, parts);
    deleteLogPropertyParts(obj, parts);
}

pub fn cloneJsonValue(allocator: std.mem.Allocator, val: std.json.Value): !std.json.Value {
    return switch (val) {
        .null => std.json.Value.null,
        .bool => |b| std.json.Value { .bool = b },
        .integer => |n| std.json.Value { .integer = n },
        .float => |f| std.json.Value { .float = f },
        .number_string => |s| std.json.Value { .number_string = try allocator.dupe(u8, s) },
        .string => |s| std.json.Value { .string = try allocator.dupe(u8, s) },
        .array => |arr| {
            let next = std.json.Array.init(allocator);
            for (item of arr.items) {
                try next.append(try cloneJsonValue(allocator, item));
            }
            return std.json.Value { .array = next };
        },
        .object => |map| {
            let next = std.json.ObjectMap.empty;
            let it = map.iterator();
            while (entry := it.next()) {
                const k = try allocator.dupe(u8, entry.key_ptr.*);
                const v = try cloneJsonValue(allocator, entry.value_ptr.*);
                try next.put(allocator, k, v);
            }
            return std.json.Value { .object = next };
        },
    };
}

fn setLogPropertyParts(allocator: std.mem.Allocator, obj: *std.json.ObjectMap, parts: []const string, value: std.json.Value): !void {
    if (parts.len == 0) return;
    if (parts.len == 1) {
        const lastKey = try allocator.dupe(u8, parts[0]);
        try obj.put(allocator, lastKey, try cloneJsonValue(allocator, value));
        return;
    }
    const seg = parts[0];
    if (existing := obj.getPtr(seg)) {
        if (existing.* != .object) {
            existing.* = std.json.Value { .object = std.json.ObjectMap.empty };
        }
        try setLogPropertyParts(allocator, &existing.object, parts[1..], value);
    } else {
        const k = try allocator.dupe(u8, seg);
        try obj.put(allocator, k, std.json.Value { .object = std.json.ObjectMap.empty });
        const nextPtr = obj.getPtr(k).?;
        try setLogPropertyParts(allocator, &nextPtr.object, parts[1..], value);
    }
}

pub fn setLogProperty(allocator: std.mem.Allocator, obj: *std.json.ObjectMap, property: string, value: std.json.Value): !void {
    const parts = try splitPropertyKey(allocator, property);
    defer freeSplitKeys(allocator, parts);
    try setLogPropertyParts(allocator, obj, parts, value);
}

pub fn filterLog(
    allocator: std.mem.Allocator,
    logObj: *const std.json.ObjectMap,
    includeKeys: []const string,
    ignoreKeys: []const string
): !std.json.ObjectMap {
    if (includeKeys.len > 0) {
        let included = std.json.ObjectMap.empty;
        for (key of includeKeys) {
            if (val := try getPropertyValue(logObj, key, allocator)) {
                try setLogProperty(allocator, &included, key, val);
            }
        }
        return included;
    }
    const cloned = try cloneJsonValue(allocator, std.json.Value { .object = logObj.* });
    let result = cloned.object;
    for (key of ignoreKeys) {
        try deleteLogProperty(&result, key, allocator);
    }
    return result;
}

pub fn parseCustomLevels(allocator: std.mem.Allocator, spec: string): ![]CustomLevelEntry {
    let list = std.ArrayListUnmanaged(CustomLevelEntry).empty;
    errdefer list.deinit(allocator);
    let it = std.mem.splitScalar(u8, spec, ',');
    while (part := it.next()) {
        const cleaned = trim(part);
        if (cleaned.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, cleaned, ':') orelse continue;
        const rawName = trim(cleaned[0..colon]);
        const rawNum = trim(cleaned[colon + 1 ..]);
        const num = std.fmt.parseInt(i64, rawNum, 10) catch continue;
        let upper = try allocator.alloc(u8, rawName.len);
        let idx: usize = 0;
        while (idx < rawName.len) {
            const ch = rawName[idx];
            upper[idx] = if (ch >= 'a' && ch <= 'z') ch - 32 else ch;
            idx += 1;
        }
        try list.append(allocator, CustomLevelEntry { name: upper, num: num });
    }
    return try list.toOwnedSlice(allocator);
}

pub fn parseCustomColors(
    allocator: std.mem.Allocator,
    spec: string,
    customLevels: []const CustomLevelEntry,
    useOnlyCustomProps: bool
): ![]CustomColorEntry {
    let list = std.ArrayListUnmanaged(CustomColorEntry).empty;
    errdefer list.deinit(allocator);
    let it = std.mem.splitScalar(u8, spec, ',');
    while (part := it.next()) {
        const cleaned = trim(part);
        if (cleaned.len == 0) continue;
        const colon = std.mem.indexOfScalar(u8, cleaned, ':') orelse continue;
        const lvl = trim(cleaned[0..colon]);
        const color = trim(cleaned[colon + 1 ..]);
        let resolvedNum: i64? = std.fmt.parseInt(i64, lvl, 10) catch null;
        if (resolvedNum == null) {
            for (cl of customLevels) {
                if (eqIgnoreCase(cl.name, lvl)) {
                    resolvedNum = cl.num;
                    break;
                }
            }
        }
        if (resolvedNum == null && !useOnlyCustomProps) {
            resolvedNum = defaultLevelNumber(lvl);
        }
        try list.append(allocator, CustomColorEntry {
            levelKey: lvl,
            levelNum: resolvedNum,
            colorName: color,
        });
    }
    return try list.toOwnedSlice(allocator);
}

pub fn jsonScalarToString(allocator: std.mem.Allocator, val: std.json.Value): !string? {
    return switch (val) {
        .string => |s| try allocator.dupe(u8, s),
        .integer => |n| try std.fmt.allocPrint(allocator, "{d}", .{n}),
        .float => |f| try std.fmt.allocPrint(allocator, "{d}", .{f}),
        .bool => |b| try allocator.dupe(u8, if (b) "true" else "false"),
        .number_string => |s| try allocator.dupe(u8, s),
        else => null,
    };
}

pub fn interpretConditionals(allocator: std.mem.Allocator, template: string, logObj: *const std.json.ObjectMap): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < template.len) {
        if (i + 4 < template.len && std.mem.eql(u8, template[i .. i + 4], "{if ")) {
            const closeCond = std.mem.indexOfScalarPos(u8, template, i + 4, '}') orelse {
                try out.append(allocator, template[i]);
                i += 1;
                continue;
            };
            const endTag = std.mem.indexOfPos(u8, template, closeCond + 1, "{end}") orelse {
                try out.append(allocator, template[i]);
                i += 1;
                continue;
            };
            const condKey = trim(template[i + 4 .. closeCond]);
            const inner = template[closeCond + 1 .. endTag];
            const valOpt = try getPropertyValue(logObj, condKey, allocator);
            let truthy = false;
            if (v := valOpt) {
                truthy = switch (v) {
                    .null => false,
                    .bool => |b| b,
                    .integer => |n| n != 0,
                    .float => |f| f != 0.0,
                    .string => |s| s.len > 0,
                    else => true,
                };
            }
            if (truthy) {
                const nested = try interpretConditionals(allocator, inner, logObj);
                defer allocator.free(nested);
                try out.appendSlice(allocator, nested);
            }
            i = endTag + 5;
            continue;
        }
        try out.append(allocator, template[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}

pub struct DateTimeParts {
    year: i64,
    month: u8,
    day: u8,
    hour: u8,
    minute: u8,
    second: u8,
    millis: u16,
}

pub fn isValidEpochMs(ms: i64): bool {
    return ms >= -62135596800000 && ms <= 253402300799999;
}

pub fn epochMsToUtcParts(ms: i64): DateTimeParts {
    const secs = @divFloor(ms, 1000);
    const remMs = @mod(ms, 1000);
    const days = @divFloor(secs, 86400);
    const sod = @mod(secs, 86400);
    const z = days + 719468;
    const era = @divFloor(if (z >= 0) z else z - 146096, 146097);
    const doe = z - era * 146097;
    const yoe = @divFloor(doe - @divFloor(doe, 1460) + @divFloor(doe, 36524) - @divFloor(doe, 146096), 365);
    const y0 = yoe + era * 400;
    const doy = doe - (365 * yoe + @divFloor(yoe, 4) - @divFloor(yoe, 100));
    const mp = @divFloor(5 * doy + 2, 153);
    const d = doy - @divFloor(153 * mp + 2, 5) + 1;
    const m = if (mp < 10) mp + 3 else mp - 9;
    const year = y0 + (if (m <= 2) @as(i64, 1) else @as(i64, 0));
    return DateTimeParts {
        year: year,
        month: m as u8,
        day: d as u8,
        hour: @divFloor(sod, 3600) as u8,
        minute: @divFloor(@mod(sod, 3600), 60) as u8,
        second: @mod(sod, 60) as u8,
        millis: remMs as u16,
    };
}

pub fn formatTime(allocator: std.mem.Allocator, epochMs: i64, formatSpec: string?): !string {
    if (!isValidEpochMs(epochMs)) return try std.fmt.allocPrint(allocator, "{d}", .{epochMs});
    const rawFmt = formatSpec orelse DATE_FORMAT_SIMPLE;
    let fmt = rawFmt;
    if (std.mem.startsWith(u8, rawFmt, "SYS:")) {
        fmt = if (rawFmt.len > 4) rawFmt[4..] else DATE_FORMAT;
    } else if (std.mem.startsWith(u8, rawFmt, "UTC:")) {
        fmt = if (rawFmt.len > 4) rawFmt[4..] else DATE_FORMAT;
    } else if (std.mem.eql(u8, rawFmt, "standard")) {
        fmt = DATE_FORMAT;
    }
    const p = epochMsToUtcParts(epochMs);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < fmt.len) {
        if (i + 4 <= fmt.len && std.mem.eql(u8, fmt[i .. i + 4], "yyyy")) {
            const yAbs: u64 = if (p.year >= 0) (p.year as u64) else ((-p.year) as u64);
            const s = try std.fmt.allocPrint(allocator, "{d:0>4}", .{yAbs});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 4;
        } else if (i + 2 <= fmt.len && std.mem.eql(u8, fmt[i .. i + 2], "mm")) {
            const s = try std.fmt.allocPrint(allocator, "{d:0>2}", .{p.month});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 2;
        } else if (i + 2 <= fmt.len && std.mem.eql(u8, fmt[i .. i + 2], "dd")) {
            const s = try std.fmt.allocPrint(allocator, "{d:0>2}", .{p.day});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 2;
        } else if (i + 2 <= fmt.len && std.mem.eql(u8, fmt[i .. i + 2], "HH")) {
            const s = try std.fmt.allocPrint(allocator, "{d:0>2}", .{p.hour});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 2;
        } else if (i + 2 <= fmt.len && std.mem.eql(u8, fmt[i .. i + 2], "MM")) {
            const s = try std.fmt.allocPrint(allocator, "{d:0>2}", .{p.minute});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 2;
        } else if (i + 2 <= fmt.len && std.mem.eql(u8, fmt[i .. i + 2], "ss")) {
            const s = try std.fmt.allocPrint(allocator, "{d:0>2}", .{p.second});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 2;
        } else if (fmt[i] == 'l') {
            const s = try std.fmt.allocPrint(allocator, "{d:0>3}", .{p.millis});
            defer allocator.free(s);
            try out.appendSlice(allocator, s);
            i += 1;
        } else if (fmt[i] == 'o') {
            try out.appendSlice(allocator, "+0000");
            i += 1;
        } else {
            try out.append(allocator, fmt[i]);
            i += 1;
        }
    }
    return try out.toOwnedSlice(allocator);
}
