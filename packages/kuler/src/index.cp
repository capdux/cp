// Source: npm/kuler@2.0.0 (https://github.com/3rd-Eden/kuler, MIT) | Upstream LOC: 118 -> CP LOC: 153 (129.7%)
// Pure CP 1:1 port of kuler: color your terminal using CSS/hex color codes.

const std = @import("std");

/// ANSI escape sequence prefix (`\x1b[`).
pub const PREFIX: []const u8 = "\x1b[";

/// ANSI escape sequence suffix (`m`).
pub const SUFFIX: []const u8 = "m";

/// ANSI reset sequence (`\x1b[39;49m`).
pub const RESET: []const u8 = "\x1b[39;49m";

/// Kuler: Color text using CSS/hex colors in the terminal.
pub struct Kuler {
    /// The text that needs to be styled.
    text: []const u8,
    /// ANSI color code prefix.
    prefix: []const u8,
    /// ANSI color code suffix.
    suffix: []const u8,

    /// Construct a new Kuler instance for the given text.
    pub static fn init(text: []const u8): Kuler {
        return Kuler{
            text: text,
            prefix: PREFIX,
            suffix: SUFFIX,
        };
    }

    /// Parse a hex color string (3-digit or 6-digit, with or without leading `#`)
    /// into its `[r, g, b]` equivalent.
    pub fn hex(color: []const u8): [3]u8 {
        return parseHex(color);
    }

    /// Transform a 0-255 RGB triplet into a 256-color ANSI code (16..231).
    pub fn rgb(r: u8, g: u8, b: u8): u8 {
        const red = (@as(f64, @floatFromInt(r)) / 255.0) * 5.0;
        const green = (@as(f64, @floatFromInt(g)) / 255.0) * 5.0;
        const blue = (@as(f64, @floatFromInt(b)) / 255.0) * 5.0;
        return _.ansi(red, green, blue);
    }

    /// Turns RGB 0-5 floating-point channel values into a single ANSI 256-color code.
    pub fn ansi(r: f64, g: f64, b: f64): u8 {
        return ansiCode(r, g, b);
    }

    /// Marks the end of a color sequence (`\x1b[39;49m`).
    pub fn reset(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "{s}39;49{s}", .{ _.prefix, _.suffix });
    }

    /// Colour the terminal text using a CSS HEX color code.
    pub fn style(allocator: std.mem.Allocator, color: []const u8): ![]u8 {
        const channels = _.hex(color);
        const code = _.rgb(channels[0], channels[1], channels[2]);
        const reset_seq = try _.reset(allocator);
        defer allocator.free(reset_seq);
        return try std.fmt.allocPrint(
            allocator,
            "{s}38;5;{d}{s}{s}{s}",
            .{ _.prefix, code, _.suffix, _.text, reset_seq },
        );
    }
}

/// Convert a single ASCII hex character to its numeric value (0..15).
fn hexDigit(ch: u8): u8 {
    if (ch >= '0' and ch <= '9') return ch - '0';
    if (ch >= 'a' and ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' and ch <= 'F') return ch - 'A' + 10;
    return 0;
}

/// Parse two ASCII hex characters into an 8-bit integer.
fn parseHexByte(hi: u8, lo: u8): u8 {
    return (hexDigit(hi) * 16) + hexDigit(lo);
}

/// Parse a CSS hex color string (`#RGB`, `RGB`, `#RRGGBB`, `RRGGBB`) into `[r, g, b]`.
pub fn parseHex(color: []const u8): [3]u8 {
    let raw = color;
    if (raw.len > 0 and raw[0] == '#') {
        raw = raw[1..];
    }

    // Pre-parse for shorthand 3-character hex colors (e.g., F60 -> FF6600).
    if (raw.len == 3) {
        const r = parseHexByte(raw[0], raw[0]);
        const g = parseHexByte(raw[1], raw[1]);
        const b = parseHexByte(raw[2], raw[2]);
        return [r, g, b];
    }

    if (raw.len >= 6) {
        const r = parseHexByte(raw[0], raw[1]);
        const g = parseHexByte(raw[2], raw[3]);
        const b = parseHexByte(raw[4], raw[5]);
        return [r, g, b];
    }

    // Fallback for malformed/short hex strings: parse available pairs.
    let r: u8 = 0;
    let g: u8 = 0;
    let b: u8 = 0;
    if (raw.len >= 2) {
        r = parseHexByte(raw[0], raw[1]);
    } else if (raw.len == 1) {
        r = hexDigit(raw[0]);
    }
    if (raw.len >= 4) {
        g = parseHexByte(raw[2], raw[3]);
    } else if (raw.len == 3) {
        g = hexDigit(raw[2]);
    }
    if (raw.len >= 6) {
        b = parseHexByte(raw[4], raw[5]);
    } else if (raw.len == 5) {
        b = hexDigit(raw[4]);
    }
    return [r, g, b];
}

/// Turns RGB 0-5 channel values into a single ANSI 256-color code.
pub fn ansiCode(r: f64, g: f64, b: f64): u8 {
    const red = @as(u8, @intFromFloat(@round(r)));
    const green = @as(u8, @intFromFloat(@round(g)));
    const blue = @as(u8, @intFromFloat(@round(b)));
    return 16 + (red * 36) + (green * 6) + blue;
}

/// Transform a 0-255 RGB triplet into a 256-color ANSI code.
pub fn rgbToAnsi(r: u8, g: u8, b: u8): u8 {
    const red = (@as(f64, @floatFromInt(r)) / 255.0) * 5.0;
    const green = (@as(f64, @floatFromInt(g)) / 255.0) * 5.0;
    const blue = (@as(f64, @floatFromInt(b)) / 255.0) * 5.0;
    return ansiCode(red, green, blue);
}

/// Factory function matching `kuler(text)`.
pub fn kuler(text: []const u8): Kuler {
    return Kuler.init(text);
}

/// Alternate API matching `kuler(text, color)` — immediately styles `text` with `color`.
pub fn kulerStyle(allocator: std.mem.Allocator, text: []const u8, color: []const u8): ![]u8 {
    const instance = Kuler.init(text);
    return try instance.style(allocator, color);
}
