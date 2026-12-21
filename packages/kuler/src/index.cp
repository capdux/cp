// Source: npm/kuler@2.0.0 (https://github.com/3rd-Eden/kuler, MIT) | Upstream LOC: 118 -> CP LOC: 112 (94.9%)
const std = @import("std");

pub const PREFIX: []const u8 = "\x1b[";
pub const SUFFIX: []const u8 = "m";
pub const RESET: []const u8 = "\x1b[39;49m";

pub struct Kuler {
    text: []const u8,
    prefix: []const u8,
    suffix: []const u8,

    pub static fn init(text: []const u8): Kuler {
        return Kuler{ text: text, prefix: PREFIX, suffix: SUFFIX };
    }

    pub fn hex(color: []const u8): [3]u8 {
        return parseHex(color);
    }

    pub fn rgb(r: u8, g: u8, b: u8): u8 {
        return _.ansi(
            (@as(f64, @floatFromInt(r)) / 255.0) * 5.0,
            (@as(f64, @floatFromInt(g)) / 255.0) * 5.0,
            (@as(f64, @floatFromInt(b)) / 255.0) * 5.0,
        );
    }

    pub fn ansi(r: f64, g: f64, b: f64): u8 {
        return ansiCode(r, g, b);
    }

    pub fn reset(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}39;49{s}", .{ _.prefix, _.suffix });
    }

    pub fn style(allocator: std.mem.Allocator, color: []const u8): ![]u8 {
        const ch = _.hex(color);
        const code = _.rgb(ch[0], ch[1], ch[2]);
        const reset_seq = try _.reset(allocator);
        defer { unsafe { allocator.free(reset_seq); } }
        return try std.fmt.allocPrint(
            allocator,
            "{s}38;5;{d}{s}{s}{s}",
            .{ _.prefix, code, _.suffix, _.text, reset_seq },
        );
    }
}

fn hexDigit(ch: u8): u8 {
    if (ch >= '0' and ch <= '9') return ch - '0';
    if (ch >= 'a' and ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' and ch <= 'F') return ch - 'A' + 10;
    return 0;
}

fn parseHexByte(hi: u8, lo: u8): u8 {
    return (hexDigit(hi) * 16) + hexDigit(lo);
}

pub fn parseHex(color: []const u8): [3]u8 {
    let raw = color;
    if (raw.len > 0 and raw[0] == '#') raw = raw[1..];
    if (raw.len == 3) {
        return [
            parseHexByte(raw[0], raw[0]),
            parseHexByte(raw[1], raw[1]),
            parseHexByte(raw[2], raw[2]),
        ];
    }
    if (raw.len >= 6) {
        return [
            parseHexByte(raw[0], raw[1]),
            parseHexByte(raw[2], raw[3]),
            parseHexByte(raw[4], raw[5]),
        ];
    }
    let r: u8 = 0;
    let g: u8 = 0;
    let b: u8 = 0;
    if (raw.len >= 2) {
        r = parseHexByte(raw[0], raw[1]);
    } else if (raw.len == 1) {
        r = hexDigit(raw[0]);
    }
    if (raw.len >= 4) g = parseHexByte(raw[2], raw[3]);
    if (raw.len == 5) b = hexDigit(raw[4]);
    return [r, g, b];
}

pub fn ansiCode(r: f64, g: f64, b: f64): u8 {
    const red = @as(u8, @intFromFloat(@round(r)));
    const green = @as(u8, @intFromFloat(@round(g)));
    const blue = @as(u8, @intFromFloat(@round(b)));
    return 16 + (red * 36) + (green * 6) + blue;
}

pub fn rgbToAnsi(r: u8, g: u8, b: u8): u8 {
    return ansiCode(
        (@as(f64, @floatFromInt(r)) / 255.0) * 5.0,
        (@as(f64, @floatFromInt(g)) / 255.0) * 5.0,
        (@as(f64, @floatFromInt(b)) / 255.0) * 5.0,
    );
}

pub fn kuler(text: []const u8): Kuler {
    return Kuler.init(text);
}

pub fn kulerStyle(allocator: std.mem.Allocator, text: []const u8, color: []const u8): ![]u8 {
    return try Kuler.init(text).style(allocator, color);
}
