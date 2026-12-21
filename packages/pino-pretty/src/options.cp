const std = @import("std");
import { trim, eqIgnoreCase } from "cap:ascii";
import {
    MESSAGE_KEY,
    LEVEL_KEY,
    LEVEL_LABEL,
    TIMESTAMP_KEY,
    DEFAULT_IDENT,
    CustomLevelEntry,
    CustomColorEntry,
    defaultLevelNumber
} from "./constants.cp";
import { Colorizer, getColorizer } from "./colors.cp";
import { parseCustomLevels, parseCustomColors } from "./utils.cp";

pub struct PrettyOptions {
    colorize: bool = false,
    colorizeObjects: bool = true,
    crlf: bool = false,
    customColors: string? = null,
    customLevels: string? = null,
    errorLikeObjectKeys: string = "err,error",
    errorProps: string = "",
    hideObject: bool = false,
    ignore: string? = "pid,hostname",
    include: string? = null,
    levelFirst: bool = false,
    levelKey: string = LEVEL_KEY,
    levelLabel: string = LEVEL_LABEL,
    messageFormat: string? = null,
    messageKey: string = MESSAGE_KEY,
    minimumLevel: string? = null,
    singleLine: bool = false,
    timestampKey: string = TIMESTAMP_KEY,
    translateTime: bool = false,
    translateTimeFormat: string? = null,
    useOnlyCustomProps: bool = false,
}

pub struct PrettyContext {
    eol: string,
    ident: string,
    colorizer: Colorizer,
    objectColorizer: Colorizer,
    customLevels: []CustomLevelEntry,
    customColors: []CustomColorEntry,
    errorLikeObjectKeys: []string,
    errorProps: []string,
    ignoreKeys: []string,
    includeKeys: []string,
    hideObject: bool,
    levelFirst: bool,
    levelKey: string,
    levelLabel: string,
    messageFormat: string?,
    messageKey: string,
    minimumLevelNum: i64?,
    singleLine: bool,
    timestampKey: string,
    translateTime: bool,
    translateTimeFormat: string?,
    useOnlyCustomProps: bool,
}

fn splitCsvList(allocator: std.mem.Allocator, raw: string?): ![]string {
    const src = raw orelse return try unsafe { allocator.alloc(string, 0) };
    if (src.len == 0) return try unsafe { allocator.alloc(string, 0) };
    let out = std.ArrayListUnmanaged(string).empty;
    errdefer {
        for (s of out.items) unsafe { allocator.free(s); }
        out.deinit(allocator);
    }
    let it = std.mem.splitScalar(u8, src, ',');
    while (part := it.next()) {
        const cleaned = trim(part);
        if (cleaned.len > 0) {
            try out.append(allocator, try unsafe { allocator.dupe(u8, cleaned) });
        }
    }
    return try out.toOwnedSlice(allocator);
}

fn resolveMinimumLevel(raw: string?, customLevels: []const CustomLevelEntry, useOnlyCustomProps: bool): i64? {
    const spec = raw orelse return null;
    if (spec.len == 0) return null;
    if (parsed := (std.fmt.parseInt(i64, spec, 10) catch null)) {
        return parsed;
    }
    for (cl of customLevels) {
        if (eqIgnoreCase(cl.name, spec)) return cl.num;
    }
    if (!useOnlyCustomProps) {
        return defaultLevelNumber(spec);
    }
    return null;
}

pub fn parseFactoryOptions(allocator: std.mem.Allocator, options: PrettyOptions): !PrettyContext {
    const eol: string = if (options.crlf) "\r\n" else "\n";
    const customLevels = if (cl := options.customLevels) try parseCustomLevels(allocator, cl) else try unsafe { allocator.alloc(CustomLevelEntry, 0) };
    errdefer {
        for (e of customLevels) unsafe { allocator.free(e.name); }
        unsafe { allocator.free(customLevels); }
    }
    const customColors = if (cc := options.customColors)
        try parseCustomColors(allocator, cc, customLevels, options.useOnlyCustomProps)
    else
        try unsafe { allocator.alloc(CustomColorEntry, 0) };
    errdefer { unsafe { allocator.free(customColors); } }

    const errorLikeKeys = try splitCsvList(allocator, options.errorLikeObjectKeys);
    errdefer {
        for (s of errorLikeKeys) unsafe { allocator.free(s); }
        unsafe { allocator.free(errorLikeKeys); }
    }
    const errorProps = try splitCsvList(allocator, options.errorProps);
    errdefer {
        for (s of errorProps) unsafe { allocator.free(s); }
        unsafe { allocator.free(errorProps); }
    }
    const includeKeys = try splitCsvList(allocator, options.include);
    errdefer {
        for (s of includeKeys) unsafe { allocator.free(s); }
        unsafe { allocator.free(includeKeys); }
    }
    const ignoreKeys = if (includeKeys.len == 0)
        try splitCsvList(allocator, options.ignore)
    else
        try unsafe { allocator.alloc(string, 0) };
    errdefer {
        for (s of ignoreKeys) unsafe { allocator.free(s); }
        unsafe { allocator.free(ignoreKeys); }
    }

    const colorizer = getColorizer(options.colorize, customColors, options.useOnlyCustomProps);
    const objectColorizer = if (options.colorizeObjects) colorizer else getColorizer(false, &.{}, false);
    const minLevel = resolveMinimumLevel(options.minimumLevel, customLevels, options.useOnlyCustomProps);

    return PrettyContext {
        eol: eol,
        ident: DEFAULT_IDENT,
        colorizer: colorizer,
        objectColorizer: objectColorizer,
        customLevels: customLevels,
        customColors: customColors,
        errorLikeObjectKeys: errorLikeKeys,
        errorProps: errorProps,
        ignoreKeys: ignoreKeys,
        includeKeys: includeKeys,
        hideObject: options.hideObject,
        levelFirst: options.levelFirst,
        levelKey: options.levelKey,
        levelLabel: options.levelLabel,
        messageFormat: options.messageFormat,
        messageKey: options.messageKey,
        minimumLevelNum: minLevel,
        singleLine: options.singleLine,
        timestampKey: options.timestampKey,
        translateTime: options.translateTime || options.translateTimeFormat != null,
        translateTimeFormat: options.translateTimeFormat,
        useOnlyCustomProps: options.useOnlyCustomProps,
    };
}

pub fn prettyContextDeinit(ctx: *PrettyContext, allocator: std.mem.Allocator) {
    for (e of ctx.customLevels) unsafe { allocator.free(e.name); }
    unsafe { allocator.free(ctx.customLevels); }
    unsafe { allocator.free(ctx.customColors); }
    for (s of ctx.errorLikeObjectKeys) unsafe { allocator.free(s); }
    unsafe { allocator.free(ctx.errorLikeObjectKeys); }
    for (s of ctx.errorProps) unsafe { allocator.free(s); }
    unsafe { allocator.free(ctx.errorProps); }
    for (s of ctx.ignoreKeys) unsafe { allocator.free(s); }
    unsafe { allocator.free(ctx.ignoreKeys); }
    for (s of ctx.includeKeys) unsafe { allocator.free(s); }
    unsafe { allocator.free(ctx.includeKeys); }
}

pub fn parseCliArgs(args: []const string): PrettyOptions {
    let opts = PrettyOptions {};
    let i: usize = 0;
    while (i < args.len) {
        const arg = args[i];
        if (std.mem.eql(u8, arg, "-c") || std.mem.eql(u8, arg, "--colorize")) {
            opts.colorize = true;
        } else if (std.mem.eql(u8, arg, "--no-colorize")) {
            opts.colorize = false;
        } else if (std.mem.eql(u8, arg, "--colorizeObjects")) {
            opts.colorizeObjects = true;
        } else if (std.mem.eql(u8, arg, "--no-colorizeObjects")) {
            opts.colorizeObjects = false;
        } else if (std.mem.eql(u8, arg, "--crlf")) {
            opts.crlf = true;
        } else if (std.mem.eql(u8, arg, "-H") || std.mem.eql(u8, arg, "--hideObject")) {
            opts.hideObject = true;
        } else if (std.mem.eql(u8, arg, "-f") || std.mem.eql(u8, arg, "--levelFirst")) {
            opts.levelFirst = true;
        } else if (std.mem.eql(u8, arg, "-S") || std.mem.eql(u8, arg, "--singleLine")) {
            opts.singleLine = true;
        } else if (std.mem.eql(u8, arg, "-t") || std.mem.eql(u8, arg, "--translateTime")) {
            opts.translateTime = true;
            if (i + 1 < args.len && !std.mem.startsWith(u8, args[i + 1], "-")) {
                opts.translateTimeFormat = args[i + 1];
                i += 1;
            }
        } else if ((std.mem.eql(u8, arg, "-m") || std.mem.eql(u8, arg, "--messageKey")) && i + 1 < args.len) {
            opts.messageKey = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-k") || std.mem.eql(u8, arg, "--levelKey")) && i + 1 < args.len) {
            opts.levelKey = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-a") || std.mem.eql(u8, arg, "--timestampKey")) && i + 1 < args.len) {
            opts.timestampKey = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-i") || std.mem.eql(u8, arg, "--ignore")) && i + 1 < args.len) {
            opts.ignore = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-I") || std.mem.eql(u8, arg, "--include")) && i + 1 < args.len) {
            opts.include = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-L") || std.mem.eql(u8, arg, "--minimumLevel")) && i + 1 < args.len) {
            opts.minimumLevel = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-o") || std.mem.eql(u8, arg, "--messageFormat")) && i + 1 < args.len) {
            opts.messageFormat = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-x") || std.mem.eql(u8, arg, "--customLevels")) && i + 1 < args.len) {
            opts.customLevels = args[i + 1];
            i += 1;
        } else if ((std.mem.eql(u8, arg, "-X") || std.mem.eql(u8, arg, "--customColors")) && i + 1 < args.len) {
            opts.customColors = args[i + 1];
            i += 1;
        } else if (std.mem.eql(u8, arg, "-U") || std.mem.eql(u8, arg, "--useOnlyCustomProps")) {
            opts.useOnlyCustomProps = true;
        }
        i += 1;
    }
    return opts;
}
