const std = @import("std");
import { OwnedBytes } from "cap:col";

import { endsWith, startsWith, strEq, trim } from "cap:ascii";

pub const ACCEPTABLE_CONSOLE_COLORS: [5][]const u8 = .{
    "cyan",
    "magenta",
    "green",
    "yellow",
    "blue",
};

fn stripBrightSuffix(color: []const u8): []const u8 {
    if (endsWith(color, "Bright")) {
        return color[0 .. color.len - 6];
    }
    return color;
}

fn listContains(items: []const []const u8, needle: []const u8): bool {
    for (it of items) {
        if (strEq(it, needle)) return true;
    }
    return false;
}

pub struct PrefixColorSelector {
    custom_colors: std.ArrayList([]const u8) = .empty,
    next_auto_colors: std.ArrayList([]const u8) = .empty,
    custom_idx: usize = 0,
    auto_idx: usize = 0,
    cycle_idx: usize = 0,
    last_color: []const u8 = "",
    in_tail: bool = false,
    repeat_last_forever: bool = false,

    pub static fn init(allocator: std.mem.Allocator, custom_colors: []const []const u8): !PrefixColorSelector {
        let sel = PrefixColorSelector{};
        errdefer sel.deinit(allocator);
        for (c of custom_colors) {
            try sel.custom_colors.append(allocator, trim(c));
        }
        for (c of ACCEPTABLE_CONSOLE_COLORS) {
            const base = stripBrightSuffix(c);
            if (!listContains(sel.custom_colors.items, base)) {
                try sel.next_auto_colors.append(allocator, c);
            }
        }
        return sel;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.custom_colors.deinit(allocator);
        _.next_auto_colors.deinit(allocator);
    }

    fn shiftNextAuto(*_, allocator: std.mem.Allocator): ![]const u8 {
        if (_.auto_idx >= _.next_auto_colors.items.len) {
            _.next_auto_colors.clearRetainingCapacity();
            _.auto_idx = 0;
            for (c of ACCEPTABLE_CONSOLE_COLORS) {
                try _.next_auto_colors.append(allocator, c);
            }
        }
        const chosen = _.next_auto_colors.items[_.auto_idx];
        _.auto_idx += 1;
        return chosen;
    }

    pub fn getNextColor(*_, allocator: std.mem.Allocator): ![]const u8 {
        if (_.custom_idx < _.custom_colors.items.len) {
            let current = _.custom_colors.items[_.custom_idx];
            _.custom_idx += 1;
            if (strEq(current, "auto")) {
                current = try _.shiftNextAuto(allocator);
                while (strEq(current, "auto") || strEq(current, _.last_color)) {
                    current = try _.shiftNextAuto(allocator);
                }
            }
            _.last_color = current;
            return current;
        }

        if (!_.in_tail) {
            _.in_tail = true;
            const last_custom: []const u8 = if (_.custom_colors.items.len > 0)
                _.custom_colors.items[_.custom_colors.items.len - 1]
            else
                "";
            if (!strEq(last_custom, "auto")) {
                _.repeat_last_forever = true;
                _.last_color = last_custom;
            }
        }

        if (_.repeat_last_forever) {
            return _.last_color;
        }

        if (_.auto_idx < _.next_auto_colors.items.len) {
            const chosen = _.next_auto_colors.items[_.auto_idx];
            _.auto_idx += 1;
            _.last_color = chosen;
            return chosen;
        }

        const chosen = ACCEPTABLE_CONSOLE_COLORS[_.cycle_idx % ACCEPTABLE_CONSOLE_COLORS.len];
        _.cycle_idx += 1;
        _.last_color = chosen;
        return chosen;
    }
}

pub fn ansiCodeForToken(token: []const u8): ([]const u8)? {
    if (strEq(token, "reset")) return "0";
    if (strEq(token, "bold")) return "1";
    if (strEq(token, "dim")) return "2";
    if (strEq(token, "italic")) return "3";
    if (strEq(token, "underline")) return "4";
    if (strEq(token, "inverse")) return "7";
    if (strEq(token, "hidden")) return "8";
    if (strEq(token, "strikethrough")) return "9";
    if (strEq(token, "black")) return "30";
    if (strEq(token, "red")) return "31";
    if (strEq(token, "green")) return "32";
    if (strEq(token, "yellow")) return "33";
    if (strEq(token, "blue")) return "34";
    if (strEq(token, "magenta")) return "35";
    if (strEq(token, "cyan")) return "36";
    if (strEq(token, "white")) return "37";
    if (strEq(token, "gray") || strEq(token, "grey") || strEq(token, "blackBright")) return "90";
    if (strEq(token, "redBright")) return "91";
    if (strEq(token, "greenBright")) return "92";
    if (strEq(token, "yellowBright")) return "93";
    if (strEq(token, "blueBright")) return "94";
    if (strEq(token, "magentaBright")) return "95";
    if (strEq(token, "cyanBright")) return "96";
    if (strEq(token, "whiteBright")) return "97";
    if (strEq(token, "bgBlack")) return "40";
    if (strEq(token, "bgRed")) return "41";
    if (strEq(token, "bgGreen")) return "42";
    if (strEq(token, "bgYellow")) return "43";
    if (strEq(token, "bgBlue")) return "44";
    if (strEq(token, "bgMagenta")) return "45";
    if (strEq(token, "bgCyan")) return "46";
    if (strEq(token, "bgWhite")) return "47";
    return null;
}

// Wrap text in ANSI SGR codes for a dot-chained color spec (e.g. "bgBlue.bold.white" or "cyan").
pub fn applyAnsiColor(allocator: std.mem.Allocator, text: []const u8, color_spec: []const u8): ![]u8 {
    const spec = trim(color_spec);
    if (spec.len == 0) return try unsafe { allocator.dupe(u8, text) };

    let codes = OwnedBytes.init(allocator);

    let pos: usize = 0;
    let code_count: usize = 0;
    while (pos < spec.len) {
        let end = pos;
        while (end < spec.len && spec[end] != '.') end += 1;
        const tok = spec[pos..end];
        if (code := ansiCodeForToken(tok)) {
            if (code_count > 0) try codes.appendByte(';');
            try codes.appendSlice(code);
            code_count += 1;
        }
        if (end >= spec.len) break;
        pos = end + 1;
    }

    if (code_count == 0) return try unsafe { allocator.dupe(u8, text) };
    return try std.fmt.allocPrint(allocator, "\x1b[{s}m{s}\x1b[0m", .{ codes.items, text });
}
