const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

import { isLoggerKey } from "./constants.cp";
import { colorizeLevel, colorizeMessage, colorizeGreyMessage, colorizeProperty, resolveLevelLabelData } from "./colors.cp";
import {
    stripUnsafeControlChars,
    joinLinesWithIndentation,
    getPropertyValue,
    jsonScalarToString,
    interpretConditionals,
    formatTime
} from "./utils.cp";
import { PrettyContext } from "./options.cp";

pub fn prettifyTime(allocator: std.mem.Allocator, logObj: *const std.json.ObjectMap, ctx: *const PrettyContext): !string? {
    const val = (try getPropertyValue(logObj, ctx.timestampKey, allocator)) orelse return null;
    let formatted: string = "";
    switch (val) {
        .integer => |ms| {
            if (ctx.translateTime) {
                formatted = try formatTime(allocator, ms, ctx.translateTimeFormat);
            } else {
                formatted = try std.fmt.allocPrint(allocator, "{d}", .{ms});
            }
        },
        .string => |s| {
            if (ctx.translateTime) {
                if (ms := (std.fmt.parseInt(i64, s, 10) catch null)) {
                    formatted = try formatTime(allocator, ms, ctx.translateTimeFormat);
                } else {
                    formatted = try stripUnsafeControlChars(allocator, s);
                }
            } else {
                formatted = try stripUnsafeControlChars(allocator, s);
            }
        },
        else => return null,
    }
    defer { unsafe { allocator.free(formatted); } }
    return try std.fmt.allocPrint(allocator, "[{s}]", .{formatted});
}

pub fn prettifyLevel(allocator: std.mem.Allocator, logObj: *const std.json.ObjectMap, ctx: *const PrettyContext): !string? {
    const val = (try getPropertyValue(logObj, ctx.levelKey, allocator)) orelse return null;
    return switch (val) {
        .integer => |n| try colorizeLevel(allocator, ctx.colorizer, n, null, ctx.customLevels),
        .string => |s| try colorizeLevel(allocator, ctx.colorizer, null, s, ctx.customLevels),
        else => null,
    };
}

pub fn prettifyMetadata(allocator: std.mem.Allocator, logObj: *const std.json.ObjectMap, ctx: *const PrettyContext): !string? {
    let out = OwnedBytes.init(allocator);

    if (nameVal := logObj.get("name")) {
        if (nameStr := try jsonScalarToString(allocator, nameVal)) {
            defer { unsafe { allocator.free(nameStr); } }
            const safe = try stripUnsafeControlChars(allocator, nameStr);
            defer { unsafe { allocator.free(safe); } }
            try out.appendByte('(');
            try out.appendSlice(safe);
        }
    }

    if (pidVal := logObj.get("pid")) {
        if (pidStr := try jsonScalarToString(allocator, pidVal)) {
            defer { unsafe { allocator.free(pidStr); } }
            if (out.items.len == 0) try out.appendByte('(') else try out.appendByte('/');
            try out.appendSlice(pidStr);
        }
    }

    if (hostVal := logObj.get("hostname")) {
        if (hostStr := try jsonScalarToString(allocator, hostVal)) {
            defer { unsafe { allocator.free(hostStr); } }
            const safe = try stripUnsafeControlChars(allocator, hostStr);
            defer { unsafe { allocator.free(safe); } }
            if (out.items.len == 0) {
                try out.appendByte('(');
            } else {
                try out.appendSlice(" on ");
            }
            try out.appendSlice(safe);
        }
    }

    if (out.items.len > 0) {
        try out.appendByte(')');
    }

    if (callerVal := logObj.get("caller")) {
        if (callerStr := try jsonScalarToString(allocator, callerVal)) {
            defer { unsafe { allocator.free(callerStr); } }
            const safe = try stripUnsafeControlChars(allocator, callerStr);
            defer { unsafe { allocator.free(safe); } }
            if (out.items.len > 0) try out.appendByte(' ');
            try out.appendByte('<');
            try out.appendSlice(safe);
            try out.appendByte('>');
        }
    }

    if (out.items.len == 0) {
        out.deinit();
        return null;
    }
    * = ctx;
    return try out.toOwnedSlice();
}

pub fn prettifyMessage(allocator: std.mem.Allocator, logObj: *const std.json.ObjectMap, ctx: *const PrettyContext): !string? {
    if (tpl := ctx.messageFormat) {
        const condParsed = try interpretConditionals(allocator, tpl, logObj);
        defer { unsafe { allocator.free(condParsed); } }

        let rendered = OwnedBytes.init(allocator);
        let i: usize = 0;
        while (i < condParsed.len) {
            if (condParsed[i] == '{') {
                if (endIdx := std.mem.indexOfScalarPos(u8, condParsed, i + 1, '}')) {
                    const token = condParsed[i + 1 .. endIdx];
                    if (std.mem.eql(u8, token, ctx.levelLabel)) {
                        if (lvlVal := try getPropertyValue(logObj, ctx.levelKey, allocator)) {
                            const data = switch (lvlVal) {
                                .integer => |n| resolveLevelLabelData(n, null, ctx.useOnlyCustomProps, ctx.customLevels),
                                .string => |s| resolveLevelLabelData(null, s, ctx.useOnlyCustomProps, ctx.customLevels),
                                else => resolveLevelLabelData(null, null, ctx.useOnlyCustomProps, ctx.customLevels),
                            };
                            try rendered.appendSlice(data.label);
                        }
                    } else if (propVal := try getPropertyValue(logObj, token, allocator)) {
                        if (propStr := try jsonScalarToString(allocator, propVal)) {
                            defer { unsafe { allocator.free(propStr); } }
                            try rendered.appendSlice(propStr);
                        }
                    }
                    i = endIdx + 1;
                    continue;
                }
            }
            try rendered.appendByte(condParsed[i]);
            i += 1;
        }
        const safe = try stripUnsafeControlChars(allocator, rendered.items);
        rendered.deinit();
        defer { unsafe { allocator.free(safe); } }
        return try colorizeMessage(allocator, ctx.colorizer, safe);
    }

    const msgVal = (try getPropertyValue(logObj, ctx.messageKey, allocator)) orelse return null;
    const rawMsg = (try jsonScalarToString(allocator, msgVal)) orelse return null;
    defer { unsafe { allocator.free(rawMsg); } }
    const safe = try stripUnsafeControlChars(allocator, rawMsg);
    defer { unsafe { allocator.free(safe); } }
    return try colorizeMessage(allocator, ctx.colorizer, safe);
}

fn appendJsonEscaped(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), s: string): !void {
    try out.append(allocator, '"');
    for (b of s) {
        switch (b) {
            '"' => try out.appendSlice(allocator, "\\\""),
            '\\' => try out.appendSlice(allocator, "\\"),
            '\n' => try out.appendSlice(allocator, "\\n"),
            '\r' => try out.appendSlice(allocator, "\\r"),
            '\t' => try out.appendSlice(allocator, "\\t"),
            else => try out.append(allocator, b),
        }
    }
    try out.append(allocator, '"');
}

pub fn stringifyJsonValue(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), val: std.json.Value, indentSpaces: usize, depth: usize): !void {
    switch (val) {
        .null => try out.appendSlice(allocator, "null"),
        .bool => |b| try out.appendSlice(allocator, if (b) "true" else "false"),
        .integer => |n| {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{n});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .float => |f| {
            const s = try std.fmt.allocPrint(allocator, "{d}", .{f});
            defer { unsafe { allocator.free(s); } }
            try out.appendSlice(allocator, s);
        },
        .number_string => |s| try out.appendSlice(allocator, s),
        .string => |s| try appendJsonEscaped(allocator, out, s),
        .array => |arr| {
            if (arr.items.len == 0) {
                try out.appendSlice(allocator, "[]");
                return;
            }
            try out.append(allocator, '[');
            let idx: usize = 0;
            while (idx < arr.items.len) {
                if (idx > 0) try out.append(allocator, ',');
                if (indentSpaces > 0) {
                    try out.append(allocator, '\n');
                    let sp: usize = 0;
                    while (sp < (depth + 1) * indentSpaces) { try out.append(allocator, ' '); sp += 1; }
                }
                try stringifyJsonValue(allocator, out, arr.items[idx], indentSpaces, depth + 1);
                idx += 1;
            }
            if (indentSpaces > 0) {
                try out.append(allocator, '\n');
                let sp: usize = 0;
                while (sp < depth * indentSpaces) { try out.append(allocator, ' '); sp += 1; }
            }
            try out.append(allocator, ']');
        },
        .object => |map| {
            if (map.count() == 0) {
                try out.appendSlice(allocator, "{}");
                return;
            }
            try out.append(allocator, '{');
            let it = map.iterator();
            let first = true;
            while (entry := it.next()) {
                if (!first) try out.append(allocator, ',');
                first = false;
                if (indentSpaces > 0) {
                    try out.append(allocator, '\n');
                    let sp: usize = 0;
                    while (sp < (depth + 1) * indentSpaces) { try out.append(allocator, ' '); sp += 1; }
                }
                try appendJsonEscaped(allocator, out, entry.key_ptr.*);
                try out.appendSlice(allocator, if (indentSpaces > 0) ": " else ":");
                try stringifyJsonValue(allocator, out, entry.value_ptr.*, indentSpaces, depth + 1);
            }
            if (indentSpaces > 0) {
                try out.append(allocator, '\n');
                let sp: usize = 0;
                while (sp < depth * indentSpaces) { try out.append(allocator, ' '); sp += 1; }
            }
            try out.append(allocator, '}');
        },
    }
}

fn listContains(items: []const string, target: string): bool {
    for (item of items) {
        if (std.mem.eql(u8, item, target)) return true;
    }
    return false;
}

pub fn prettifyError(allocator: std.mem.Allocator, keyName: string, errVal: std.json.Value, ident: string, eol: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    const safeKey = try stripUnsafeControlChars(allocator, keyName);
    defer { unsafe { allocator.free(safeKey); } }
    try out.appendSlice(allocator, ident);
    try out.appendSlice(allocator, safeKey);
    try out.appendSlice(allocator, ": ");

    if (errVal == .object) {
        try out.append(allocator, '{');
        try out.appendSlice(allocator, eol);
        let it = errVal.object.iterator();
        while (entry := it.next()) {
            const k = try stripUnsafeControlChars(allocator, entry.key_ptr.*);
            defer { unsafe { allocator.free(k); } }
            try out.appendSlice(allocator, ident);
            try out.appendSlice(allocator, ident);
            try out.appendSlice(allocator, k);
            try out.appendSlice(allocator, ": ");
            if (entry.value_ptr.* == .string) {
                const safeVal = try stripUnsafeControlChars(allocator, entry.value_ptr.string);
                defer { unsafe { allocator.free(safeVal); } }
                const joined = try joinLinesWithIndentation(allocator, safeVal, ident, eol);
                defer { unsafe { allocator.free(joined); } }
                try out.appendSlice(allocator, joined);
            } else {
                try stringifyJsonValue(allocator, &out, entry.value_ptr.*, 0, 0);
            }
            try out.appendSlice(allocator, eol);
        }
        try out.appendSlice(allocator, ident);
        try out.append(allocator, '}');
        try out.appendSlice(allocator, eol);
        return try out.toOwnedSlice(allocator);
    }

    let raw = std.ArrayListUnmanaged(u8).empty;
    defer raw.deinit(allocator);
    try stringifyJsonValue(allocator, &raw, errVal, 2, 0);
    const joined = try joinLinesWithIndentation(allocator, raw.items, ident, eol);
    defer { unsafe { allocator.free(joined); } }
    try out.appendSlice(allocator, joined);
    try out.appendSlice(allocator, eol);
    return try out.toOwnedSlice(allocator);
}

pub fn prettifyErrorLog(allocator: std.mem.Allocator, logObj: *const std.json.ObjectMap, ctx: *const PrettyContext): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    if (stackVal := logObj.get("stack")) {
        if (stackVal == .string) {
            const safeStack = try stripUnsafeControlChars(allocator, stackVal.string);
            defer { unsafe { allocator.free(safeStack); } }
            const joined = try joinLinesWithIndentation(allocator, safeStack, ctx.ident, ctx.eol);
            defer { unsafe { allocator.free(joined); } }
            try out.appendSlice(allocator, ctx.ident);
            try out.appendSlice(allocator, joined);
            try out.appendSlice(allocator, ctx.eol);
        }
    }
    if (ctx.errorProps.len > 0) {
        const printAll = std.mem.eql(u8, ctx.errorProps[0], "*");
        let it = logObj.iterator();
        while (entry := it.next()) {
            const k = entry.key_ptr.*;
            if (isLoggerKey(k) || std.mem.eql(u8, k, ctx.messageKey) || std.mem.eql(u8, k, "type") || std.mem.eql(u8, k, "stack")) {
                continue;
            }
            if (!printAll && !listContains(ctx.errorProps, k)) continue;
            const safeKey = try stripUnsafeControlChars(allocator, k);
            defer { unsafe { allocator.free(safeKey); } }
            try out.appendSlice(allocator, ctx.ident);
            try out.appendSlice(allocator, safeKey);
            try out.appendSlice(allocator, ": ");
            if (s := try jsonScalarToString(allocator, entry.value_ptr.*)) {
                defer { unsafe { allocator.free(s); } }
                const safeVal = try stripUnsafeControlChars(allocator, s);
                defer { unsafe { allocator.free(safeVal); } }
                try out.appendSlice(allocator, safeVal);
            } else {
                try stringifyJsonValue(allocator, &out, entry.value_ptr.*, 0, 0);
            }
            try out.appendSlice(allocator, ctx.eol);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn prettifyObject(
    allocator: std.mem.Allocator,
    logObj: *const std.json.ObjectMap,
    excludeLoggerKeys: bool,
    skipKeys: []const string,
    ctx: *const PrettyContext
): !string {
    let out = OwnedBytes.init(allocator);

    let plainKeys = ManagedVec<string>.init(allocator);
    let errKeys = ManagedVec<string>.init(allocator);

    let it = logObj.iterator();
    while (entry := it.next()) {
        const k = entry.key_ptr.*;
        if (listContains(skipKeys, k)) continue;
        if (excludeLoggerKeys && isLoggerKey(k)) continue;
        if (listContains(ctx.errorLikeObjectKeys, k)) {
            try errKeys.push(k);
        } else {
            try plainKeys.push(k);
        }
    }

    if (ctx.singleLine) {
        if (plainKeys.items.len > 0) {
            let lineBuf = std.ArrayListUnmanaged(u8).empty;
            defer lineBuf.deinit(allocator);
            try lineBuf.append(allocator, '{');
            let idx: usize = 0;
            while (idx < plainKeys.items.len) {
                if (idx > 0) try lineBuf.append(allocator, ',');
                const k = plainKeys.items[idx];
                try appendJsonEscaped(allocator, &lineBuf, k);
                try lineBuf.append(allocator, ':');
                try stringifyJsonValue(allocator, &lineBuf, logObj.get(k).?, 0, 0);
                idx += 1;
            }
            try lineBuf.append(allocator, '}');
            const colored = try colorizeGreyMessage(allocator, ctx.objectColorizer, lineBuf.items);
            defer { unsafe { allocator.free(colored); } }
            try out.appendSlice(colored);
        }
        try out.appendSlice(ctx.eol);
    } else {
        for (k of plainKeys.items) {
            let valBuf = std.ArrayListUnmanaged(u8).empty;
            defer valBuf.deinit(allocator);
            try stringifyJsonValue(allocator, &valBuf, logObj.get(k).?, 2, 0);
            const joined = try joinLinesWithIndentation(allocator, valBuf.items, ctx.ident, ctx.eol);
            defer { unsafe { allocator.free(joined); } }
            const safeKey = try stripUnsafeControlChars(allocator, k);
            defer { unsafe { allocator.free(safeKey); } }
            const coloredKey = try colorizeProperty(allocator, ctx.objectColorizer, safeKey);
            defer { unsafe { allocator.free(coloredKey); } }
            try out.appendSlice(ctx.ident);
            try out.appendSlice(coloredKey);
            try out.appendSlice(": ");
            try out.appendSlice(joined);
            try out.appendSlice(ctx.eol);
        }
    }

    for (ek of errKeys.items) {
        const errOut = try prettifyError(allocator, ek, logObj.get(ek).?, ctx.ident, ctx.eol);
        defer { unsafe { allocator.free(errOut); } }
        try out.appendSlice(errOut);
    }

    return try out.toOwnedSlice();
}
