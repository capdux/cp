// Source: npm/console-control-strings@1.1.0 (https://github.com/iarna/console-control-strings, ISC) | Upstream LOC: 125 -> CP LOC: 102 (81.6%)
const std = @import("std");

pub const PREFIX: []const u8 = "\x1b[";
pub const ControlError = error { UnknownColor };

fn formatCsiOpt(alloc: std.mem.Allocator, num: usize?, suffix: []const u8): ![]u8 {
    if (n := num) {
        if (n > 0) return try std.fmt.allocPrint(alloc, "{s}{d}{s}", .{ PREFIX, n, suffix });
    }
    return try std.fmt.allocPrint(alloc, "{s}{s}", .{ PREFIX, suffix });
}

pub fn up(alloc: std.mem.Allocator, num: usize?): ![]u8 { return try formatCsiOpt(alloc, num, "A"); }
pub fn down(alloc: std.mem.Allocator, num: usize?): ![]u8 { return try formatCsiOpt(alloc, num, "B"); }
pub fn forward(alloc: std.mem.Allocator, num: usize?): ![]u8 { return try formatCsiOpt(alloc, num, "C"); }
pub fn back(alloc: std.mem.Allocator, num: usize?): ![]u8 { return try formatCsiOpt(alloc, num, "D"); }
pub fn nextLine(alloc: std.mem.Allocator, num: usize?): ![]u8 { return try formatCsiOpt(alloc, num, "E"); }
pub fn previousLine(alloc: std.mem.Allocator, num: usize?): ![]u8 { return try formatCsiOpt(alloc, num, "F"); }
pub fn horizontalAbsolute(alloc: std.mem.Allocator, num: usize): ![]u8 { return try std.fmt.allocPrint(alloc, "{s}{d}G", .{ PREFIX, num }); }
pub fn eraseData(): []const u8 { return "\x1b[J"; }
pub fn eraseLine(): []const u8 { return "\x1b[K"; }
pub fn goto(alloc: std.mem.Allocator, x: usize, y: usize): ![]u8 { return try std.fmt.allocPrint(alloc, "{s}{d};{d}H", .{ PREFIX, y, x }); }
pub fn gotoSOL(): []const u8 { return "\r"; }
pub fn beep(): []const u8 { return "\x07"; }
pub fn hideCursor(): []const u8 { return "\x1b[?25l"; }
pub fn showCursor(): []const u8 { return "\x1b[?25h"; }

const ColorEntry = struct { name: []const u8, code: u8 };

const COLORS: [43]ColorEntry = [
    ColorEntry { name: "reset", code: 0 },
    ColorEntry { name: "bold", code: 1 },
    ColorEntry { name: "italic", code: 3 },
    ColorEntry { name: "underline", code: 4 },
    ColorEntry { name: "inverse", code: 7 },
    ColorEntry { name: "stopBold", code: 22 },
    ColorEntry { name: "stopItalic", code: 23 },
    ColorEntry { name: "stopUnderline", code: 24 },
    ColorEntry { name: "stopInverse", code: 27 },
    ColorEntry { name: "white", code: 37 },
    ColorEntry { name: "black", code: 30 },
    ColorEntry { name: "blue", code: 34 },
    ColorEntry { name: "cyan", code: 36 },
    ColorEntry { name: "green", code: 32 },
    ColorEntry { name: "magenta", code: 35 },
    ColorEntry { name: "red", code: 31 },
    ColorEntry { name: "yellow", code: 33 },
    ColorEntry { name: "bgWhite", code: 47 },
    ColorEntry { name: "bgBlack", code: 40 },
    ColorEntry { name: "bgBlue", code: 44 },
    ColorEntry { name: "bgCyan", code: 46 },
    ColorEntry { name: "bgGreen", code: 42 },
    ColorEntry { name: "bgMagenta", code: 45 },
    ColorEntry { name: "bgRed", code: 41 },
    ColorEntry { name: "bgYellow", code: 43 },
    ColorEntry { name: "grey", code: 90 },
    ColorEntry { name: "brightBlack", code: 90 },
    ColorEntry { name: "brightRed", code: 91 },
    ColorEntry { name: "brightGreen", code: 92 },
    ColorEntry { name: "brightYellow", code: 93 },
    ColorEntry { name: "brightBlue", code: 94 },
    ColorEntry { name: "brightMagenta", code: 95 },
    ColorEntry { name: "brightCyan", code: 96 },
    ColorEntry { name: "brightWhite", code: 97 },
    ColorEntry { name: "bgGrey", code: 100 },
    ColorEntry { name: "bgBrightBlack", code: 100 },
    ColorEntry { name: "bgBrightRed", code: 101 },
    ColorEntry { name: "bgBrightGreen", code: 102 },
    ColorEntry { name: "bgBrightYellow", code: 103 },
    ColorEntry { name: "bgBrightBlue", code: 104 },
    ColorEntry { name: "bgBrightMagenta", code: 105 },
    ColorEntry { name: "bgBrightCyan", code: 106 },
    ColorEntry { name: "bgBrightWhite", code: 107 },
];

pub fn colorNameToCode(name: []const u8): !u8 {
    for (entry of COLORS) {
        if (std.mem.eql(u8, entry.name, name)) return entry.code;
    }
    return ControlError.UnknownColor;
}

pub fn color(alloc: std.mem.Allocator, names: []const []const u8): ![]u8 {
    let buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer buf.deinit(alloc);
    try buf.appendSlice(alloc, PREFIX);
    for (i of 0..names.len) {
        const code = try colorNameToCode(names[i]);
        if (i > 0) try buf.append(alloc, ';');
        let num_buf: [8]u8 = undefined;
        const num_str = std.fmt.bufPrint(&num_buf, "{d}", .{code}) catch unreachable;
        try buf.appendSlice(alloc, num_str);
    }
    try buf.append(alloc, 'm');
    return try buf.toOwnedSlice(alloc);
}

pub fn colorSingle(alloc: std.mem.Allocator, name: []const u8): ![]u8 {
    const code = try colorNameToCode(name);
    return try std.fmt.allocPrint(alloc, "{s}{d}m", .{ PREFIX, code });
}
