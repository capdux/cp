// packages/gix-config-value/src/color.cp — Git-config color name, attribute bitflags, and Color parser

const std = @import("std");
import { eqIgnoreCase, hexVal, strEq, startsWith, isSpace } from "cap:ascii";
import { isValidUtf8 } from "cap:utf8";
import { ErrorKind, ConfigValueError } from "./error.cp";

pub const COLOR_ERR_MSG: []const u8 =
    "Colors are specific color values and their attributes, like 'brightred', or 'blue'";

pub struct Rgb {
    pub r: u8 = 0;
    pub g: u8 = 0;
    pub b: u8 = 0;

    pub fn eql(other: Rgb): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b;
    }
}

pub enum ColorNameKind {
    Normal,
    Default,
    Black,
    BrightBlack,
    Red,
    BrightRed,
    Green,
    BrightGreen,
    Yellow,
    BrightYellow,
    Blue,
    BrightBlue,
    Magenta,
    BrightMagenta,
    Cyan,
    BrightCyan,
    White,
    BrightWhite,
    Ansi,
    Rgb,
}

/// Discriminating color name: 8 standard colors, 8 bright variants, normal, default,
/// ANSI 256-color index (`0..=255`), or 24-bit RGB (`#rrggbb` / `#rgb`).
pub struct ColorName {
    pub kind: ColorNameKind = ColorNameKind.Normal;
    pub ansi: u8 = 0;
    pub rgb: Rgb = Rgb {},

    pub static fn normal(): ColorName { return ColorName { kind: ColorNameKind.Normal }; }
    pub static fn defaultColor(): ColorName { return ColorName { kind: ColorNameKind.Default }; }
    pub static fn black(): ColorName { return ColorName { kind: ColorNameKind.Black }; }
    pub static fn brightBlack(): ColorName { return ColorName { kind: ColorNameKind.BrightBlack }; }
    pub static fn red(): ColorName { return ColorName { kind: ColorNameKind.Red }; }
    pub static fn brightRed(): ColorName { return ColorName { kind: ColorNameKind.BrightRed }; }
    pub static fn green(): ColorName { return ColorName { kind: ColorNameKind.Green }; }
    pub static fn brightGreen(): ColorName { return ColorName { kind: ColorNameKind.BrightGreen }; }
    pub static fn yellow(): ColorName { return ColorName { kind: ColorNameKind.Yellow }; }
    pub static fn brightYellow(): ColorName { return ColorName { kind: ColorNameKind.BrightYellow }; }
    pub static fn blue(): ColorName { return ColorName { kind: ColorNameKind.Blue }; }
    pub static fn brightBlue(): ColorName { return ColorName { kind: ColorNameKind.BrightBlue }; }
    pub static fn magenta(): ColorName { return ColorName { kind: ColorNameKind.Magenta }; }
    pub static fn brightMagenta(): ColorName { return ColorName { kind: ColorNameKind.BrightMagenta }; }
    pub static fn cyan(): ColorName { return ColorName { kind: ColorNameKind.Cyan }; }
    pub static fn brightCyan(): ColorName { return ColorName { kind: ColorNameKind.BrightCyan }; }
    pub static fn white(): ColorName { return ColorName { kind: ColorNameKind.White }; }
    pub static fn brightWhite(): ColorName { return ColorName { kind: ColorNameKind.BrightWhite }; }

    pub static fn fromAnsi(idx: u8): ColorName {
        return ColorName { kind: ColorNameKind.Ansi, ansi: idx };
    }

    pub static fn fromRgb(r: u8, g: u8, b: u8): ColorName {
        return ColorName { kind: ColorNameKind.Rgb, rgb: Rgb { r: r, g: g, b: b } };
    }

    pub fn eql(other: ColorName): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == ColorNameKind.Ansi) return _.ansi == other.ansi;
        if (_.kind == ColorNameKind.Rgb) return _.rgb.eql(other.rgb);
        return true;
    }

    pub fn formatInto(buf: []u8): []const u8 {
        if (_.kind == ColorNameKind.Normal) return std.fmt.bufPrint(buf, "normal", .{}) catch "";
        if (_.kind == ColorNameKind.Default) return std.fmt.bufPrint(buf, "default", .{}) catch "";
        if (_.kind == ColorNameKind.Black) return std.fmt.bufPrint(buf, "black", .{}) catch "";
        if (_.kind == ColorNameKind.BrightBlack) return std.fmt.bufPrint(buf, "brightblack", .{}) catch "";
        if (_.kind == ColorNameKind.Red) return std.fmt.bufPrint(buf, "red", .{}) catch "";
        if (_.kind == ColorNameKind.BrightRed) return std.fmt.bufPrint(buf, "brightred", .{}) catch "";
        if (_.kind == ColorNameKind.Green) return std.fmt.bufPrint(buf, "green", .{}) catch "";
        if (_.kind == ColorNameKind.BrightGreen) return std.fmt.bufPrint(buf, "brightgreen", .{}) catch "";
        if (_.kind == ColorNameKind.Yellow) return std.fmt.bufPrint(buf, "yellow", .{}) catch "";
        if (_.kind == ColorNameKind.BrightYellow) return std.fmt.bufPrint(buf, "brightyellow", .{}) catch "";
        if (_.kind == ColorNameKind.Blue) return std.fmt.bufPrint(buf, "blue", .{}) catch "";
        if (_.kind == ColorNameKind.BrightBlue) return std.fmt.bufPrint(buf, "brightblue", .{}) catch "";
        if (_.kind == ColorNameKind.Magenta) return std.fmt.bufPrint(buf, "magenta", .{}) catch "";
        if (_.kind == ColorNameKind.BrightMagenta) return std.fmt.bufPrint(buf, "brightmagenta", .{}) catch "";
        if (_.kind == ColorNameKind.Cyan) return std.fmt.bufPrint(buf, "cyan", .{}) catch "";
        if (_.kind == ColorNameKind.BrightCyan) return std.fmt.bufPrint(buf, "brightcyan", .{}) catch "";
        if (_.kind == ColorNameKind.White) return std.fmt.bufPrint(buf, "white", .{}) catch "";
        if (_.kind == ColorNameKind.BrightWhite) return std.fmt.bufPrint(buf, "brightwhite", .{}) catch "";
        if (_.kind == ColorNameKind.Ansi) return std.fmt.bufPrint(buf, "{d}", .{_.ansi}) catch "";
        return std.fmt.bufPrint(buf, "#{x:0>2}{x:0>2}{x:0>2}", .{ _.rgb.r, _.rgb.g, _.rgb.b }) catch "";
    }

    pub static fn fromStr(s: []const u8): ColorNameResult {
        if (eqIgnoreCase(s, "normal")) {
            return ColorNameResult { value: ColorName.normal() };
        }

        let name: []const u8 = s;
        let is_bright: bool = false;
        if (s.len >= 6 && eqIgnoreCase(s[0..6], "bright")) {
            name = s[6..];
            is_bright = true;
        }

        if (eqIgnoreCase(name, "black")) return ColorNameResult { value: if (is_bright) ColorName.brightBlack() else ColorName.black() };
        if (eqIgnoreCase(name, "red")) return ColorNameResult { value: if (is_bright) ColorName.brightRed() else ColorName.red() };
        if (eqIgnoreCase(name, "green")) return ColorNameResult { value: if (is_bright) ColorName.brightGreen() else ColorName.green() };
        if (eqIgnoreCase(name, "yellow")) return ColorNameResult { value: if (is_bright) ColorName.brightYellow() else ColorName.yellow() };
        if (eqIgnoreCase(name, "blue")) return ColorNameResult { value: if (is_bright) ColorName.brightBlue() else ColorName.blue() };
        if (eqIgnoreCase(name, "magenta")) return ColorNameResult { value: if (is_bright) ColorName.brightMagenta() else ColorName.magenta() };
        if (eqIgnoreCase(name, "cyan")) return ColorNameResult { value: if (is_bright) ColorName.brightCyan() else ColorName.cyan() };
        if (eqIgnoreCase(name, "white")) return ColorNameResult { value: if (is_bright) ColorName.brightWhite() else ColorName.white() };

        if (is_bright) return ColorNameResult { err: ConfigValueError.validation(COLOR_ERR_MSG, s) };
        if (strEq(s, "-1")) return ColorNameResult { value: ColorName.normal() };
        if (eqIgnoreCase(s, "default")) return ColorNameResult { value: ColorName.defaultColor() };
        if (ansi_val := parseU8Decimal(s)) return ColorNameResult { value: ColorName.fromAnsi(ansi_val) };
        if (s.len > 1 && s[0] == '#') {
            if (rgb_val := parseHexColor(s[1..])) {
                return ColorNameResult { value: ColorName.fromRgb(rgb_val.r, rgb_val.g, rgb_val.b) };
            }
        }
        return ColorNameResult { err: ConfigValueError.validation(COLOR_ERR_MSG, s) };
    }

    pub static fn tryFromBytes(input: []const u8): ColorNameResult {
        if (!isValidUtf8(input)) {
            return ColorNameResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
        }
        return ColorName.fromStr(input);
    }
}

pub struct ColorNameResult {
    pub value: ColorName = ColorName.normal(),
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

/// Parse digits after `#` as either 24-bit `rrggbb` or 12-bit shorthand `rgb`.
pub fn parseHexColor(hex: []const u8): Rgb? {
    if (hex.len == 3) {
        const r = hexVal(hex[0]) ?? return null;
        const g = hexVal(hex[1]) ?? return null;
        const b = hexVal(hex[2]) ?? return null;
        return Rgb { r: r * 0x11, g: g * 0x11, b: b * 0x11 };
    }
    if (hex.len == 6) {
        const r1 = hexVal(hex[0]) ?? return null;
        const r0 = hexVal(hex[1]) ?? return null;
        const g1 = hexVal(hex[2]) ?? return null;
        const g0 = hexVal(hex[3]) ?? return null;
        const b1 = hexVal(hex[4]) ?? return null;
        const b0 = hexVal(hex[5]) ?? return null;
        return Rgb {
            r: (r1 << 4) | r0,
            g: (g1 << 4) | g0,
            b: (b1 << 4) | b0,
        };
    }
    return null;
}

fn parseU8Decimal(s: []const u8): u8? {
    if (s.len == 0 || s.len > 3) {
        return null;
    }
    let acc: u16 = 0;
    for (i of 0..s.len) {
        const b = s[i];
        if (b < '0' || b > '9') {
            return null;
        }
        acc = acc * 10 + @as(u16, b - '0');
        if (acc > 255) {
            return null;
        }
    }
    return @as(u8, @intCast(acc));
}

pub const ATTR_BOLD: u32 = 1 << 1;
pub const ATTR_DIM: u32 = 1 << 2;
pub const ATTR_ITALIC: u32 = 1 << 3;
pub const ATTR_UL: u32 = 1 << 4;
pub const ATTR_BLINK: u32 = 1 << 5;
pub const ATTR_REVERSE: u32 = 1 << 6;
pub const ATTR_STRIKE: u32 = 1 << 7;
pub const ATTR_RESET: u32 = 1 << 8;
pub const ATTR_NO_DIM: u32 = 1 << 21;
pub const ATTR_NO_BOLD: u32 = 1 << 22;
pub const ATTR_NO_ITALIC: u32 = 1 << 23;
pub const ATTR_NO_UL: u32 = 1 << 24;
pub const ATTR_NO_BLINK: u32 = 1 << 25;
pub const ATTR_NO_REVERSE: u32 = 1 << 26;
pub const ATTR_NO_STRIKE: u32 = 1 << 27;

pub const ATTR_ALL_MASK: u32 =
    ATTR_BOLD | ATTR_DIM | ATTR_ITALIC | ATTR_UL | ATTR_BLINK | ATTR_REVERSE | ATTR_STRIKE |
    ATTR_RESET | ATTR_NO_DIM | ATTR_NO_BOLD | ATTR_NO_ITALIC | ATTR_NO_UL | ATTR_NO_BLINK |
    ATTR_NO_REVERSE | ATTR_NO_STRIKE;

/// Bitflags for git-config color text attributes and their `no`/`no-` negators.
pub struct Attribute {
    pub bits: u32 = 0;

    pub static fn empty(): Attribute {
        return Attribute { bits: 0 };
    }

    pub static fn fromBits(raw: u32): Attribute? {
        if ((raw & ~ATTR_ALL_MASK) != 0) {
            return null;
        }
        return Attribute { bits: raw };
    }

    pub fn isEmpty(): bool {
        return _.bits == 0;
    }

    pub fn contains(other: Attribute): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn bitor(other: Attribute): Attribute {
        return Attribute { bits: _.bits | other.bits };
    }

    pub fn bitand(other: Attribute): Attribute {
        return Attribute { bits: _.bits & other.bits };
    }

    pub fn eql(other: Attribute): bool {
        return _.bits == other.bits;
    }

    pub static fn fromStr(input: []const u8): AttributeResult {
        let s: []const u8 = input;
        let inverted: bool = false;
        if (startsWith(s, "no-")) {
            s = s[3..];
            inverted = true;
        } else if (startsWith(s, "no")) {
            s = s[2..];
            inverted = true;
        }

        if (eqIgnoreCase(s, "reset")) {
            if (inverted) {
                return AttributeResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
            }
            return AttributeResult { value: Attribute { bits: ATTR_RESET } };
        }

        if (strEq(s, "bold")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_BOLD else ATTR_BOLD } };
        if (strEq(s, "dim")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_DIM else ATTR_DIM } };
        if (strEq(s, "ul")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_UL else ATTR_UL } };
        if (strEq(s, "blink")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_BLINK else ATTR_BLINK } };
        if (strEq(s, "reverse")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_REVERSE else ATTR_REVERSE } };
        if (strEq(s, "italic")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_ITALIC else ATTR_ITALIC } };
        if (strEq(s, "strike")) return AttributeResult { value: Attribute { bits: if (inverted) ATTR_NO_STRIKE else ATTR_STRIKE } };

        return AttributeResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
    }

    pub static fn tryFromBytes(input: []const u8): AttributeResult {
        if (!isValidUtf8(input)) {
            return AttributeResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
        }
        return Attribute.fromStr(input);
    }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)? {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let need_space: bool = false;

        for (bit of 1..32) {
            const shift: u5 = @as(u5, @intCast(bit));
            const flag: u32 = @as(u32, 1) << shift;
            if ((_.bits & flag) == 0) continue;

            const label = attrFlagLabel(flag) ?? continue;
            if (need_space) {
                out.append(alloc, ' ') catch return null;
            }
            out.appendSlice(alloc, label) catch return null;
            need_space = true;
        }
        return out.toOwnedSlice(alloc) catch null;
    }
}

fn attrFlagLabel(flag: u32): ([]const u8)? {
    if (flag == ATTR_BOLD) return "bold";
    if (flag == ATTR_DIM) return "dim";
    if (flag == ATTR_ITALIC) return "italic";
    if (flag == ATTR_UL) return "ul";
    if (flag == ATTR_BLINK) return "blink";
    if (flag == ATTR_REVERSE) return "reverse";
    if (flag == ATTR_STRIKE) return "strike";
    if (flag == ATTR_RESET) return "reset";
    if (flag == ATTR_NO_DIM) return "nodim";
    if (flag == ATTR_NO_BOLD) return "nobold";
    if (flag == ATTR_NO_ITALIC) return "noitalic";
    if (flag == ATTR_NO_UL) return "noul";
    if (flag == ATTR_NO_BLINK) return "noblink";
    if (flag == ATTR_NO_REVERSE) return "noreverse";
    if (flag == ATTR_NO_STRIKE) return "nostrike";
    return null;
}

pub struct AttributeResult {
    pub value: Attribute = Attribute.empty(),
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

pub struct ColorResult {
    pub value: Color = Color {},
    pub err: ConfigValueError = ConfigValueError.none(),

    pub fn isOk(): bool {
        return _.err.kind == ErrorKind.None;
    }
}

/// A git-config color specification: optional foreground, optional background, and text attributes.
pub struct Color {
    pub foreground: ColorName? = null;
    pub background: ColorName? = null;
    pub attributes: Attribute = Attribute.empty();

    pub static fn defaultVal(): Color {
        return Color {
            foreground: null,
            background: null,
            attributes: Attribute.empty(),
        };
    }

    pub static fn tryFromBytes(input: []const u8): ColorResult {
        if (!isValidUtf8(input)) {
            return ColorResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
        }

        let fg: ColorName? = null;
        let bg: ColorName? = null;
        let attrs: Attribute = Attribute.empty();

        let i: usize = 0;
        while (i < input.len) {
            while (i < input.len && isSpace(input[i])) {
                i += 1;
            }
            if (i >= input.len) break;
            const start = i;
            while (i < input.len && !isSpace(input[i])) {
                i += 1;
            }
            const token = input[start..i];
            if (token.len == 0) continue;

            const name_res = ColorName.fromStr(token);
            if (name_res.isOk()) {
                if (fg == null) {
                    fg = name_res.value;
                } else if (bg == null) {
                    bg = name_res.value;
                } else {
                    return ColorResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
                }
            } else {
                const attr_res = Attribute.fromStr(token);
                if (attr_res.isOk()) {
                    attrs = attrs.bitor(attr_res.value);
                } else {
                    return ColorResult { err: ConfigValueError.validation(COLOR_ERR_MSG, input) };
                }
            }
        }

        return ColorResult {
            value: Color {
                foreground: fg,
                background: bg,
                attributes: attrs,
            },
        };
    }

    pub static fn tryFromStr(s: []const u8): ColorResult {
        return Color.tryFromBytes(s);
    }

    pub fn eql(other: Color): bool {
        const fg_eq = if (a := _.foreground) (if (b := other.foreground) a.eql(b) else false) else (other.foreground == null);
        if (!fg_eq) return false;
        const bg_eq = if (a := _.background) (if (b := other.background) a.eql(b) else false) else (other.background == null);
        if (!bg_eq) return false;
        return _.attributes.eql(other.attributes);
    }

    pub fn toString(alloc: std.mem.Allocator): ([]u8)? {
        let out = std.ArrayList(u8).empty;
        errdefer out.deinit(alloc);
        let need_space: bool = false;
        let name_buf: [32]u8 = undefined;

        if (fg := _.foreground) {
            const s = fg.formatInto(&name_buf);
            out.appendSlice(alloc, s) catch return null;
            need_space = true;
        }
        if (bg := _.background) {
            if (need_space) {
                out.append(alloc, ' ') catch return null;
            }
            const s = bg.formatInto(&name_buf);
            out.appendSlice(alloc, s) catch return null;
            need_space = true;
        }
        if (!_.attributes.isEmpty()) {
            if (need_space) {
                out.append(alloc, ' ') catch return null;
            }
            const attr_str = _.attributes.toString(alloc) ?? return null;
            defer alloc.free(attr_str);
            out.appendSlice(alloc, attr_str) catch return null;
        }
        return out.toOwnedSlice(alloc) catch null;
    }
}
