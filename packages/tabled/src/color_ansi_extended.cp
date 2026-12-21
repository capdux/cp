// Extended ANSI color utilities: hex/HSL/named-color parsing, 256-color quantization,
// AnsiStyleBuilder, curated terminal color palettes (Solarized, Nord, Dracula, Monokai, Gruvbox),
// and linear RGB gradient colorization.
// Ported and extended from `tabled/src/settings/color/mod.rs` and `tabled/src/settings/themes/colorization.rs`.

const std = @import("std");
import { copyStruct } from "./util.cp";
import { ANSI_RESET, ANSIBuf, Entity, Position, VecRecords } from "../../papergrid/src/index.cp";
import { BorderColor, Color } from "./color.cp";
import { ColoredConfig } from "./grid_config.cp";

/// 24-bit RGB color triplet.
pub struct Rgb {
    pub r: u8,
    pub g: u8,
    pub b: u8,

    pub static fn init(r: u8, g: u8, b: u8): Rgb {
        return Rgb { .r = r, .g = g, .b = b };
    }

    /// Parses `#RRGGBB`, `RRGGBB`, `#RGB`, or `RGB` hex strings.
    pub static fn fromHex(hex: []const u8): Rgb? {
        const s = if (hex.len > 0 && hex[0] == '#') hex[1..] else hex;
        if (s.len == 6) {
            const r = parseHexByte(s[0], s[1]) ?? return null;
            const g = parseHexByte(s[2], s[3]) ?? return null;
            const b = parseHexByte(s[4], s[5]) ?? return null;
            return Rgb.init(r, g, b);
        }
        if (s.len == 3) {
            const rn = parseHexNibble(s[0]) ?? return null;
            const gn = parseHexNibble(s[1]) ?? return null;
            const bn = parseHexNibble(s[2]) ?? return null;
            return Rgb.init(rn * 17, gn * 17, bn * 17);
        }
        return null;
    }

    /// Converts HSL (`h` in 0..360, `s` in 0..1, `l` in 0..1) into an `Rgb` value.
    pub static fn fromHsl(h_deg: f64, s_in: f64, l_in: f64): Rgb {
        const s = clampF64(s_in, 0.0, 1.0);
        const l = clampF64(l_in, 0.0, 1.0);
        let h = @mod(h_deg, 360.0);
        if (h < 0.0) h += 360.0;

        const c = (1.0 - @abs(2.0 * l - 1.0)) * s;
        const x = c * (1.0 - @abs(@mod(h / 60.0, 2.0) - 1.0));
        const m = l - c / 2.0;

        let r1: f64 = 0.0;
        let g1: f64 = 0.0;
        let b1: f64 = 0.0;
        if (h < 60.0) {
            r1 = c; g1 = x; b1 = 0.0;
        } else if (h < 120.0) {
            r1 = x; g1 = c; b1 = 0.0;
        } else if (h < 180.0) {
            r1 = 0.0; g1 = c; b1 = x;
        } else if (h < 240.0) {
            r1 = 0.0; g1 = x; b1 = c;
        } else if (h < 300.0) {
            r1 = x; g1 = 0.0; b1 = c;
        } else {
            r1 = c; g1 = 0.0; b1 = x;
        }

        return Rgb.init(
            f64ToU8((r1 + m) * 255.0),
            f64ToU8((g1 + m) * 255.0),
            f64ToU8((b1 + m) * 255.0),
        );
    }

    /// Linearly interpolates between `self` (`t = 0.0`) and `other` (`t = 1.0`).
    pub fn lerp(other: Rgb, t_in: f64): Rgb {
        const t = clampF64(t_in, 0.0, 1.0);
        const r = @as(f64, @floatFromInt(_.r)) * (1.0 - t) + @as(f64, @floatFromInt(other.r)) * t;
        const g = @as(f64, @floatFromInt(_.g)) * (1.0 - t) + @as(f64, @floatFromInt(other.g)) * t;
        const b = @as(f64, @floatFromInt(_.b)) * (1.0 - t) + @as(f64, @floatFromInt(other.b)) * t;
        return Rgb.init(f64ToU8(r), f64ToU8(g), f64ToU8(b));
    }

    /// Quantizes this 24-bit RGB color to the nearest xterm 256-color palette index (16..255).
    pub fn toAnsi256(): u8 {
        // Check grayscale ramp (232..255) when r == g == b
        if (_.r == _.g && _.g == _.b) {
            if (_.r < 8) return 16;
            if (_.r > 248) return 231;
            const gray_idx: u8 = @intCast(((@as(u16, _.r) - 8) * 24) / 247);
            return 232 + gray_idx;
        }
        // Map to 6x6x6 color cube (16..231)
        const ri: u8 = @intCast((@as(u16, _.r) * 5 + 127) / 255);
        const gi: u8 = @intCast((@as(u16, _.g) * 5 + 127) / 255);
        const bi: u8 = @intCast((@as(u16, _.b) * 5 + 127) / 255);
        return 16 + 36 * ri + 6 * gi + bi;
    }

    /// Computes perceptual luminance (0..255) for contrast checks.
    pub fn luminance(): u8 {
        const y = 0.299 * @as(f64, @floatFromInt(_.r)) +
            0.587 * @as(f64, @floatFromInt(_.g)) +
            0.114 * @as(f64, @floatFromInt(_.b));
        return f64ToU8(y);
    }

    /// Converts to a foreground TrueColor `Color`.
    pub fn toFgColor(alloc: std.mem.Allocator): !Color {
        return try Color.rgbFg(alloc, _.r, _.g, _.b);
    }

    /// Converts to a background TrueColor `Color`.
    pub fn toBgColor(alloc: std.mem.Allocator): !Color {
        return try Color.rgbBg(alloc, _.r, _.g, _.b);
    }

    /// Converts to a foreground 256-color `Color`.
    pub fn toFg256Color(alloc: std.mem.Allocator): !Color {
        return try Color.fg256(alloc, _.toAnsi256());
    }

    /// Converts to a background 256-color `Color`.
    pub fn toBg256Color(alloc: std.mem.Allocator): !Color {
        return try Color.bg256(alloc, _.toAnsi256());
    }
}

fn parseHexNibble(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn parseHexByte(hi: u8, lo: u8): u8? {
    const h = parseHexNibble(hi) ?? return null;
    const l = parseHexNibble(lo) ?? return null;
    return (h << 4) | l;
}

fn clampF64(v: f64, lo: f64, hi: f64): f64 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

fn f64ToU8(v: f64): u8 {
    const c = clampF64(v + 0.5, 0.0, 255.0);
    return @intFromFloat(c);
}

/// Named CSS / terminal color lookup returning an `Rgb` triplet.
pub fn namedRgb(name: []const u8): Rgb? {
    if (std.ascii.eqlIgnoreCase(name, "black")) return Rgb.init(0, 0, 0);
    if (std.ascii.eqlIgnoreCase(name, "white")) return Rgb.init(255, 255, 255);
    if (std.ascii.eqlIgnoreCase(name, "red")) return Rgb.init(255, 0, 0);
    if (std.ascii.eqlIgnoreCase(name, "green")) return Rgb.init(0, 128, 0);
    if (std.ascii.eqlIgnoreCase(name, "lime")) return Rgb.init(0, 255, 0);
    if (std.ascii.eqlIgnoreCase(name, "blue")) return Rgb.init(0, 0, 255);
    if (std.ascii.eqlIgnoreCase(name, "yellow")) return Rgb.init(255, 255, 0);
    if (std.ascii.eqlIgnoreCase(name, "cyan") || std.ascii.eqlIgnoreCase(name, "aqua")) return Rgb.init(0, 255, 255);
    if (std.ascii.eqlIgnoreCase(name, "magenta") || std.ascii.eqlIgnoreCase(name, "fuchsia")) return Rgb.init(255, 0, 255);
    if (std.ascii.eqlIgnoreCase(name, "orange")) return Rgb.init(255, 165, 0);
    if (std.ascii.eqlIgnoreCase(name, "coral")) return Rgb.init(255, 127, 80);
    if (std.ascii.eqlIgnoreCase(name, "crimson")) return Rgb.init(220, 20, 60);
    if (std.ascii.eqlIgnoreCase(name, "gold")) return Rgb.init(255, 215, 0);
    if (std.ascii.eqlIgnoreCase(name, "indigo")) return Rgb.init(75, 0, 130);
    if (std.ascii.eqlIgnoreCase(name, "violet")) return Rgb.init(238, 130, 238);
    if (std.ascii.eqlIgnoreCase(name, "purple")) return Rgb.init(128, 0, 128);
    if (std.ascii.eqlIgnoreCase(name, "pink")) return Rgb.init(255, 192, 203);
    if (std.ascii.eqlIgnoreCase(name, "teal")) return Rgb.init(0, 128, 128);
    if (std.ascii.eqlIgnoreCase(name, "navy")) return Rgb.init(0, 0, 128);
    if (std.ascii.eqlIgnoreCase(name, "olive")) return Rgb.init(128, 128, 0);
    if (std.ascii.eqlIgnoreCase(name, "maroon")) return Rgb.init(128, 0, 0);
    if (std.ascii.eqlIgnoreCase(name, "silver")) return Rgb.init(192, 192, 192);
    if (std.ascii.eqlIgnoreCase(name, "gray") || std.ascii.eqlIgnoreCase(name, "grey")) return Rgb.init(128, 128, 128);
    if (std.ascii.eqlIgnoreCase(name, "slategray")) return Rgb.init(112, 128, 144);
    if (std.ascii.eqlIgnoreCase(name, "skyblue")) return Rgb.init(135, 206, 235);
    if (std.ascii.eqlIgnoreCase(name, "turquoise")) return Rgb.init(64, 224, 208);
    return null;
}

/// Fluent SGR ANSI style builder supporting foreground, background, and multiple text attributes
/// merged into a single compact `\x1b[...m` escape sequence.
pub struct AnsiStyleBuilder {
    pub fg_rgb: Rgb? = null,
    pub bg_rgb: Rgb? = null,
    pub fg_code: u8? = null,
    pub bg_code: u8? = null,
    pub is_bold: bool = false,
    pub is_dim: bool = false,
    pub is_italic: bool = false,
    pub is_underline: bool = false,
    pub is_blink: bool = false,
    pub is_reverse: bool = false,
    pub is_strike: bool = false,

    pub static fn init(): AnsiStyleBuilder {
        return AnsiStyleBuilder {};
    }

    pub fn fgRgb(r: u8, g: u8, b: u8): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.fg_rgb = Rgb.init(r, g, b);
        return copy;
    }

    pub fn bgRgb(r: u8, g: u8, b: u8): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.bg_rgb = Rgb.init(r, g, b);
        return copy;
    }

    pub fn fg256(code: u8): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.fg_code = code;
        return copy;
    }

    pub fn bg256(code: u8): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.bg_code = code;
        return copy;
    }

    pub fn bold(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_bold = true;
        return copy;
    }

    pub fn dim(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_dim = true;
        return copy;
    }

    pub fn italic(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_italic = true;
        return copy;
    }

    pub fn underline(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_underline = true;
        return copy;
    }

    pub fn blink(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_blink = true;
        return copy;
    }

    pub fn reverse(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_reverse = true;
        return copy;
    }

    pub fn strike(): AnsiStyleBuilder {
        let copy = copyStruct(AnsiStyleBuilder, _);
        copy.is_strike = true;
        return copy;
    }

    /// Builds a single compact owned `Color` with combined SGR parameters.
    pub fn build(alloc: std.mem.Allocator): !Color {
        let buf: std.ArrayList(u8) = .empty;
        defer buf.deinit(alloc);

        try buf.appendSlice(alloc, "\x1b[");
        let need_semi = false;

        if (_.is_bold) { try appendSgrCode(alloc, &buf, "1", &need_semi); }
        if (_.is_dim) { try appendSgrCode(alloc, &buf, "2", &need_semi); }
        if (_.is_italic) { try appendSgrCode(alloc, &buf, "3", &need_semi); }
        if (_.is_underline) { try appendSgrCode(alloc, &buf, "4", &need_semi); }
        if (_.is_blink) { try appendSgrCode(alloc, &buf, "5", &need_semi); }
        if (_.is_reverse) { try appendSgrCode(alloc, &buf, "7", &need_semi); }
        if (_.is_strike) { try appendSgrCode(alloc, &buf, "9", &need_semi); }

        if (rgb := _.fg_rgb) {
            if (need_semi) try buf.append(alloc, ';');
            need_semi = true;
            const part = try std.fmt.allocPrint(alloc, "38;2;{d};{d};{d}", .{ rgb.r, rgb.g, rgb.b });
            defer { unsafe { alloc.free(part); } }
            try buf.appendSlice(alloc, part);
        } else if (code := _.fg_code) {
            if (need_semi) try buf.append(alloc, ';');
            need_semi = true;
            const part = try std.fmt.allocPrint(alloc, "38;5;{d}", .{ code });
            defer { unsafe { alloc.free(part); } }
            try buf.appendSlice(alloc, part);
        }

        if (rgb := _.bg_rgb) {
            if (need_semi) try buf.append(alloc, ';');
            need_semi = true;
            const part = try std.fmt.allocPrint(alloc, "48;2;{d};{d};{d}", .{ rgb.r, rgb.g, rgb.b });
            defer { unsafe { alloc.free(part); } }
            try buf.appendSlice(alloc, part);
        } else if (code := _.bg_code) {
            if (need_semi) try buf.append(alloc, ';');
            need_semi = true;
            const part = try std.fmt.allocPrint(alloc, "48;5;{d}", .{ code });
            defer { unsafe { alloc.free(part); } }
            try buf.appendSlice(alloc, part);
        }

        if (!need_semi) {
            return Color.empty();
        }
        try buf.append(alloc, 'm');
        return try Color.newOwned(alloc, buf.items, ANSI_RESET);
    }
}

fn appendSgrCode(alloc: std.mem.Allocator, buf: *std.ArrayList(u8), code: []const u8, need_semi: *bool): !void {
    if (need_semi.*) try buf.append(alloc, ';');
    need_semi.* = true;
    try buf.appendSlice(alloc, code);
}

/// Curated terminal table color palette (header, even row, odd row, border).
pub struct ColorPalette {
    pub name: []const u8,
    pub header_fg: Rgb,
    pub row_even_fg: Rgb,
    pub row_odd_fg: Rgb,
    pub border_fg: Rgb,

    pub static fn nord(): ColorPalette {
        return ColorPalette {
            .name = "nord",
            .header_fg = Rgb.init(136, 192, 208),
            .row_even_fg = Rgb.init(236, 239, 244),
            .row_odd_fg = Rgb.init(216, 222, 233),
            .border_fg = Rgb.init(76, 86, 106),
        };
    }

    pub static fn dracula(): ColorPalette {
        return ColorPalette {
            .name = "dracula",
            .header_fg = Rgb.init(189, 147, 249),
            .row_even_fg = Rgb.init(248, 248, 242),
            .row_odd_fg = Rgb.init(139, 233, 253),
            .border_fg = Rgb.init(98, 114, 164),
        };
    }

    pub static fn solarizedDark(): ColorPalette {
        return ColorPalette {
            .name = "solarized_dark",
            .header_fg = Rgb.init(181, 137, 0),
            .row_even_fg = Rgb.init(147, 161, 161),
            .row_odd_fg = Rgb.init(131, 148, 150),
            .border_fg = Rgb.init(88, 110, 117),
        };
    }

    pub static fn gruvbox(): ColorPalette {
        return ColorPalette {
            .name = "gruvbox",
            .header_fg = Rgb.init(250, 189, 47),
            .row_even_fg = Rgb.init(235, 219, 178),
            .row_odd_fg = Rgb.init(213, 196, 161),
            .border_fg = Rgb.init(146, 131, 116),
        };
    }

    pub static fn monokai(): ColorPalette {
        return ColorPalette {
            .name = "monokai",
            .header_fg = Rgb.init(249, 38, 114),
            .row_even_fg = Rgb.init(248, 248, 242),
            .row_odd_fg = Rgb.init(166, 226, 46),
            .border_fg = Rgb.init(117, 113, 94),
        };
    }

    /// Applies this palette to `cfg` across all rows of `records`.
    pub fn apply(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *ColoredConfig): !void {
        const n_rows = records.countRows();
        if (n_rows == 0) return;

        let hdr_clr = try AnsiStyleBuilder.init().fgRgb(_.header_fg.r, _.header_fg.g, _.header_fg.b).bold().build(alloc);
        defer hdr_clr.deinit(alloc);
        try hdr_clr.applyEntity(alloc, cfg, Entity.row(0));

        let even_clr = try _.row_even_fg.toFgColor(alloc);
        defer even_clr.deinit(alloc);
        let odd_clr = try _.row_odd_fg.toFgColor(alloc);
        defer odd_clr.deinit(alloc);

        let r: usize = 1;
        while (r < n_rows) {
            defer r += 1;
            if ((r % 2) == 1) {
                try odd_clr.applyEntity(alloc, cfg, Entity.row(r));
            } else {
                try even_clr.applyEntity(alloc, cfg, Entity.row(r));
            }
        }
    }
}

/// Applies a smooth linear RGB gradient across rows or columns.
pub enum GradientAxis {
    Rows,
    Columns,
}

pub struct GradientColorization {
    pub start: Rgb,
    pub end: Rgb,
    pub axis: GradientAxis = .Rows,

    pub static fn rows(start: Rgb, end: Rgb): GradientColorization {
        return GradientColorization { .start = start, .end = end, .axis = .Rows };
    }

    pub static fn columns(start: Rgb, end: Rgb): GradientColorization {
        return GradientColorization { .start = start, .end = end, .axis = .Columns };
    }

    pub fn apply(alloc: std.mem.Allocator, records: *const VecRecords, cfg: *ColoredConfig): !void {
        switch (_.axis) {
            .Rows => {
                const n = records.countRows();
                if (n == 0) return;
                let r: usize = 0;
                while (r < n) {
                    defer r += 1;
                    const t: f64 = if (n <= 1) 0.0 else @as(f64, @floatFromInt(r)) / @as(f64, @floatFromInt(n - 1));
                    const rgb = _.start.lerp(_.end, t);
                    let clr = try rgb.toFgColor(alloc);
                    defer clr.deinit(alloc);
                    try clr.applyEntity(alloc, cfg, Entity.row(r));
                }
            },
            .Columns => {
                const n = records.countColumns();
                if (n == 0) return;
                let c: usize = 0;
                while (c < n) {
                    defer c += 1;
                    const t: f64 = if (n <= 1) 0.0 else @as(f64, @floatFromInt(c)) / @as(f64, @floatFromInt(n - 1));
                    const rgb = _.start.lerp(_.end, t);
                    let clr = try rgb.toFgColor(alloc);
                    defer clr.deinit(alloc);
                    try clr.applyEntity(alloc, cfg, Entity.column(c));
                }
            },
        }
    }
}
