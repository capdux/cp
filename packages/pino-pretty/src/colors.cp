const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { CustomColorEntry, CustomLevelEntry, LevelLabelData, defaultLevelLabel, defaultLevelNumber } from "./constants.cp";

pub struct AnsiCodes {
    open: string,
    close: string,
}

pub fn lookupAnsiColor(name: string): AnsiCodes {
    if (eqIgnoreCase(name, "black")) return AnsiCodes { open: "\x1b[30m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "red")) return AnsiCodes { open: "\x1b[31m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "green")) return AnsiCodes { open: "\x1b[32m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "yellow")) return AnsiCodes { open: "\x1b[33m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "blue")) return AnsiCodes { open: "\x1b[34m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "magenta")) return AnsiCodes { open: "\x1b[35m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "cyan")) return AnsiCodes { open: "\x1b[36m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "white")) return AnsiCodes { open: "\x1b[37m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "gray") || eqIgnoreCase(name, "grey") || eqIgnoreCase(name, "blackBright")) {
        return AnsiCodes { open: "\x1b[90m", close: "\x1b[39m" };
    }
    if (eqIgnoreCase(name, "redBright")) return AnsiCodes { open: "\x1b[91m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "greenBright")) return AnsiCodes { open: "\x1b[92m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "yellowBright")) return AnsiCodes { open: "\x1b[93m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "blueBright")) return AnsiCodes { open: "\x1b[94m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "magentaBright")) return AnsiCodes { open: "\x1b[95m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "cyanBright")) return AnsiCodes { open: "\x1b[96m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "whiteBright")) return AnsiCodes { open: "\x1b[97m", close: "\x1b[39m" };
    if (eqIgnoreCase(name, "bgBlack")) return AnsiCodes { open: "\x1b[40m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgRed")) return AnsiCodes { open: "\x1b[41m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgGreen")) return AnsiCodes { open: "\x1b[42m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgYellow")) return AnsiCodes { open: "\x1b[43m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgBlue")) return AnsiCodes { open: "\x1b[44m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgMagenta")) return AnsiCodes { open: "\x1b[45m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgCyan")) return AnsiCodes { open: "\x1b[46m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bgWhite")) return AnsiCodes { open: "\x1b[47m", close: "\x1b[49m" };
    if (eqIgnoreCase(name, "bold")) return AnsiCodes { open: "\x1b[1m", close: "\x1b[22m" };
    if (eqIgnoreCase(name, "dim")) return AnsiCodes { open: "\x1b[2m", close: "\x1b[22m" };
    if (eqIgnoreCase(name, "italic")) return AnsiCodes { open: "\x1b[3m", close: "\x1b[23m" };
    if (eqIgnoreCase(name, "underline")) return AnsiCodes { open: "\x1b[4m", close: "\x1b[24m" };
    if (eqIgnoreCase(name, "inverse")) return AnsiCodes { open: "\x1b[7m", close: "\x1b[27m" };
    return AnsiCodes { open: "\x1b[37m", close: "\x1b[39m" };
}

pub fn wrapAnsi(allocator: std.mem.Allocator, enabled: bool, colorName: string, text: string): !string {
    if (!enabled) return try allocator.dupe(u8, text);
    const codes = lookupAnsiColor(colorName);
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    try out.appendSlice(allocator, codes.open);
    try out.appendSlice(allocator, text);
    try out.appendSlice(allocator, codes.close);
    return try out.toOwnedSlice(allocator);
}

pub struct Colorizer {
    useColors: bool = false,
    useOnlyCustomProps: bool = false,
    customColors: []const CustomColorEntry = &.{},
    messageColor: string = "cyan",
    greyMessageColor: string = "gray",
    propertyColor: string = "magenta",
    defaultColor: string = "white",
}

pub fn getColorizer(useColors: bool, customColors: []const CustomColorEntry, useOnlyCustomProps: bool): Colorizer {
    let c = Colorizer {
        useColors: useColors,
        useOnlyCustomProps: useOnlyCustomProps,
        customColors: customColors,
    };
    if (useColors) {
        for (entry of customColors) {
            if (std.mem.eql(u8, entry.levelKey, "message")) c.messageColor = entry.colorName;
            else if (std.mem.eql(u8, entry.levelKey, "greyMessage")) c.greyMessageColor = entry.colorName;
            else if (std.mem.eql(u8, entry.levelKey, "property")) c.propertyColor = entry.colorName;
            else if (std.mem.eql(u8, entry.levelKey, "default")) c.defaultColor = entry.colorName;
        }
    }
    return c;
}

pub fn defaultLevelColorName(level: i64): string {
    return switch (level) {
        60 => "bgRed",
        50 => "red",
        40 => "yellow",
        30 => "green",
        20 => "blue",
        10 => "gray",
        else => "white",
    };
}

pub fn resolveLevelLabelData(
    levelNum: i64?,
    levelStr: string?,
    useOnlyCustomProps: bool,
    customLevels: []const CustomLevelEntry
): LevelLabelData {
    if (num := levelNum) {
        for (entry of customLevels) {
            if (entry.num == num) {
                return LevelLabelData { label: entry.name, num: num };
            }
        }
        if (useOnlyCustomProps) {
            return LevelLabelData { label: "USERLVL", num: num };
        }
        return LevelLabelData { label: defaultLevelLabel(num), num: num };
    }
    if (raw := levelStr) {
        for (entry of customLevels) {
            if (eqIgnoreCase(entry.name, raw)) {
                return LevelLabelData { label: entry.name, num: entry.num };
            }
        }
        if (!useOnlyCustomProps) {
            if (stdNum := defaultLevelNumber(raw)) {
                return LevelLabelData { label: defaultLevelLabel(stdNum), num: stdNum };
            }
        }
        return LevelLabelData { label: "USERLVL", num: null };
    }
    return LevelLabelData { label: "USERLVL", num: null };
}

pub fn colorizeLevel(
    allocator: std.mem.Allocator,
    colorizer: Colorizer,
    levelNum: i64?,
    levelStr: string?,
    customLevels: []const CustomLevelEntry
): !string {
    const data = resolveLevelLabelData(levelNum, levelStr, colorizer.useOnlyCustomProps, customLevels);
    if (!colorizer.useColors) {
        return try allocator.dupe(u8, data.label);
    }
    if (num := data.num) {
        for (entry of colorizer.customColors) {
            if (entryNum := entry.levelNum) {
                if (entryNum == num) {
                    return wrapAnsi(allocator, true, entry.colorName, data.label);
                }
            }
        }
        if (!colorizer.useOnlyCustomProps) {
            return wrapAnsi(allocator, true, defaultLevelColorName(num), data.label);
        }
    }
    return wrapAnsi(allocator, true, colorizer.defaultColor, data.label);
}

pub fn colorizeMessage(allocator: std.mem.Allocator, colorizer: Colorizer, text: string): !string {
    return wrapAnsi(allocator, colorizer.useColors, colorizer.messageColor, text);
}

pub fn colorizeGreyMessage(allocator: std.mem.Allocator, colorizer: Colorizer, text: string): !string {
    return wrapAnsi(allocator, colorizer.useColors, colorizer.greyMessageColor, text);
}

pub fn colorizeProperty(allocator: std.mem.Allocator, colorizer: Colorizer, text: string): !string {
    return wrapAnsi(allocator, colorizer.useColors, colorizer.propertyColor, text);
}

pub fn stripAnsi(allocator: std.mem.Allocator, input: string): !string {
    let out = std.ArrayListUnmanaged(u8).empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < input.len) {
        if (input[i] == 0x1b && i + 1 < input.len && input[i + 1] == '[') {
            i += 2;
            while (i < input.len && input[i] != 'm') {
                i += 1;
            }
            if (i < input.len) i += 1;
            continue;
        }
        try out.append(allocator, input[i]);
        i += 1;
    }
    return try out.toOwnedSlice(allocator);
}
