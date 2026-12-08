// Source: npm/pino-pretty@13.2.0 (https://github.com/pinojs/pino-pretty, MIT) | Upstream LOC: 1990 -> CP LOC: 1712 (86.0%)
const std = @import("std");
import { DATE_FORMAT, DATE_FORMAT_SIMPLE, MESSAGE_KEY, LEVEL_KEY, LEVEL_LABEL, TIMESTAMP_KEY, ERROR_LIKE_KEYS, LOGGER_KEYS, LEVEL_TRACE, LEVEL_DEBUG, LEVEL_INFO, LEVEL_WARN, LEVEL_ERROR, LEVEL_FATAL, CustomLevelEntry, CustomColorEntry, LevelLabelData, defaultLevelLabel, defaultLevelNumber, isLoggerKey } from "./constants.cp";
import { AnsiCodes, Colorizer, lookupAnsiColor, wrapAnsi, getColorizer, colorizeLevel, colorizeMessage, colorizeGreyMessage, colorizeProperty, stripAnsi } from "./colors.cp";
import { stripUnsafeControlChars, splitPropertyKey, freeSplitKeys, joinLinesWithIndentation, getPropertyValue, hasLogProperty, deleteLogProperty, setLogProperty, filterLog, parseCustomLevels, parseCustomColors, interpretConditionals, formatTime, epochMsToUtcParts, isValidEpochMs } from "./utils.cp";
import { PrettyOptions, PrettyContext, parseFactoryOptions, prettyContextDeinit, parseCliArgs } from "./options.cp";
import { prettifyTime, prettifyLevel, prettifyMetadata, prettifyMessage, prettifyError, prettifyErrorLog, prettifyObject } from "./formatters.cp";
import { DestinationConfig, CliConfig, buildSafeSonicBoom, parseDestinationSpec, applyJsonConfig, parseFullCli, defaultRcFileNames, isBooleanOptionFlag, cliHelpText } from "./cli.cp";

pub {
    DATE_FORMAT, DATE_FORMAT_SIMPLE, MESSAGE_KEY, LEVEL_KEY, LEVEL_LABEL, TIMESTAMP_KEY,
    ERROR_LIKE_KEYS, LOGGER_KEYS, LEVEL_TRACE, LEVEL_DEBUG, LEVEL_INFO, LEVEL_WARN, LEVEL_ERROR, LEVEL_FATAL,
    CustomLevelEntry, CustomColorEntry, LevelLabelData, defaultLevelLabel, defaultLevelNumber, isLoggerKey,
    AnsiCodes, Colorizer, lookupAnsiColor, wrapAnsi, getColorizer, colorizeLevel, colorizeMessage, colorizeGreyMessage, colorizeProperty, stripAnsi,
    stripUnsafeControlChars, splitPropertyKey, freeSplitKeys, joinLinesWithIndentation, getPropertyValue, hasLogProperty, deleteLogProperty, setLogProperty, filterLog, parseCustomLevels, parseCustomColors, interpretConditionals, formatTime, epochMsToUtcParts, isValidEpochMs,
    PrettyOptions, PrettyContext, parseFactoryOptions, prettyContextDeinit, parseCliArgs,
    prettifyTime, prettifyLevel, prettifyMetadata, prettifyMessage, prettifyError, prettifyErrorLog, prettifyObject,
    DestinationConfig, CliConfig, buildSafeSonicBoom, parseDestinationSpec, applyJsonConfig, parseFullCli, defaultRcFileNames, isBooleanOptionFlag, cliHelpText
};

pub struct PrettyFactory {
    ctx: PrettyContext,
}

pub fn prettyFactory(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory {
    return PrettyFactory {
        ctx: try parseFactoryOptions(allocator, options),
    };
}

pub fn prettyFactoryDeinit(factory: *PrettyFactory, allocator: std.mem.Allocator) {
    prettyContextDeinit(&factory.ctx, allocator);
}

fn extractNumericLevel(logObj: *const std.json.ObjectMap, ctx: *const PrettyContext, allocator: std.mem.Allocator): !i64? {
    const val = (try getPropertyValue(logObj, ctx.levelKey, allocator)) orelse return null;
    return switch (val) {
        .integer => |n| n,
        .string => |s| {
            for (cl of ctx.customLevels) {
                if (std.ascii.eqlIgnoreCase(cl.name, s)) return cl.num;
            }
            if (!ctx.useOnlyCustomProps) return defaultLevelNumber(s);
            return null;
        },
        else => null,
    };
}

fn isScalarJson(val: std.json.Value): bool {
    return val == .string || val == .integer || val == .float || val == .bool || val == .number_string;
}

pub fn prettyLine(allocator: std.mem.Allocator, factory: *const PrettyFactory, inputLine: string): !string? {
    let arena = std.heap.ArenaAllocator.init(allocator);
    defer arena.deinit();
    const aa = arena.allocator();
    const ctx = &factory.ctx;

    const parsed = std.json.parseFromSlice(std.json.Value, aa, inputLine, .{}) catch {
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ inputLine, ctx.eol });
    };
    if (parsed.value != .object) {
        return try std.fmt.allocPrint(allocator, "{s}{s}", .{ inputLine, ctx.eol });
    }

    let logObj = parsed.value.object;
    if (minLvl := ctx.minimumLevelNum) {
        if (curLvl := try extractNumericLevel(&logObj, ctx, aa)) {
            if (curLvl < minLvl) return null;
        }
    }

    const pMsg = try prettifyMessage(aa, &logObj, ctx);
    if (ctx.includeKeys.len > 0 || ctx.ignoreKeys.len > 0) {
        logObj = try filterLog(aa, &logObj, ctx.includeKeys, ctx.ignoreKeys);
    }

    const pLevel = try prettifyLevel(aa, &logObj, ctx);
    const pMeta = try prettifyMetadata(aa, &logObj, ctx);
    const pTime = try prettifyTime(aa, &logObj, ctx);

    let line = std.ArrayListUnmanaged(u8).empty;
    errdefer line.deinit(aa);

    if (ctx.levelFirst) {
        if (lvl := pLevel) try line.appendSlice(aa, lvl);
    }
    if (tm := pTime) {
        if (line.items.len > 0) try line.append(aa, ' ');
        try line.appendSlice(aa, tm);
    }
    if (!ctx.levelFirst) {
        if (lvl := pLevel) {
            if (line.items.len > 0) try line.append(aa, ' ');
            try line.appendSlice(aa, lvl);
        }
    }
    if (metaStr := pMeta) {
        if (line.items.len > 0) {
            try line.append(aa, ' ');
            try line.appendSlice(aa, metaStr);
            try line.append(aa, ':');
        } else {
            try line.appendSlice(aa, metaStr);
        }
    }
    if (line.items.len > 0 && line.items[line.items.len - 1] != ':') {
        try line.append(aa, ':');
    }
    if (msg := pMsg) {
        if (line.items.len > 0) try line.append(aa, ' ');
        try line.appendSlice(aa, msg);
    }
    if (line.items.len > 0 && !ctx.singleLine) {
        try line.appendSlice(aa, ctx.eol);
    }

    let isErrorLog = false;
    if (typeVal := logObj.get("type")) {
        if (typeVal == .string && std.mem.eql(u8, typeVal.string, "Error")) {
            if (stackVal := logObj.get("stack")) {
                if (stackVal == .string) isErrorLog = true;
            }
        }
    }

    if (isErrorLog) {
        const errBlock = try prettifyErrorLog(aa, &logObj, ctx);
        if (ctx.singleLine) try line.appendSlice(aa, ctx.eol);
        try line.appendSlice(aa, errBlock);
    } else if (!ctx.hideObject) {
        let skipList = std.ArrayListUnmanaged(string).empty;
        if (mv := logObj.get(ctx.messageKey)) {
            if (isScalarJson(mv)) try skipList.append(aa, ctx.messageKey);
        }
        if (lv := logObj.get(ctx.levelKey)) {
            if (isScalarJson(lv)) try skipList.append(aa, ctx.levelKey);
        }
        if (tv := logObj.get(ctx.timestampKey)) {
            if (isScalarJson(tv)) try skipList.append(aa, ctx.timestampKey);
        }
        const objOut = try prettifyObject(aa, &logObj, true, skipList.items, ctx);
        if (ctx.singleLine && objOut.len > ctx.eol.len) {
            try line.append(aa, ' ');
        }
        try line.appendSlice(aa, objOut);
    }

    return try allocator.dupe(u8, line.items);
}

pub fn prettyStream(allocator: std.mem.Allocator, factory: *const PrettyFactory, ndjsonInput: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let it = std.mem.splitScalar(u8, ndjsonInput, '\n');
    while (rawLine := it.next()) {
        const line = if (rawLine.len > 0 && rawLine[rawLine.len - 1] == '\r') rawLine[0 .. rawLine.len - 1] else rawLine;
        if (line.len == 0) continue;
        if (formatted := try prettyLine(allocator, factory, line)) {
            defer allocator.free(formatted);
            try out.appendSlice(allocator, formatted);
        }
    }
    return try out.toOwnedSlice(allocator);
}

pub fn build(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyFactory {
    return prettyFactory(allocator, options);
}
