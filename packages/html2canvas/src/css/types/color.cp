// CSS Color type, named color table, hex/rgb/rgba/hsl/hsla parser (port of css/types/color.ts)
const std = @import("std");
import { CSSValue, Parser, isFunctionValue, isHashToken, isIdentToken, isNumberToken, isPercentageToken, nonFunctionArgSeparator } from "../syntax/parser.cp";
import { asciiEqualsIgnoreCase } from "../syntax/tokenizer.cp";
import { PI, deg, parseAngle } from "./angle.cp";
import { isLengthPercentage, parseLengthPercentage, getAbsoluteValue } from "./length.cp";

pub type Color = u32;

pub struct NamedColorEntry {
    pub name: []const u8,
    pub value: u32,
}

pub const COLOR_TRANSPARENT: u32 = 0x00000000;
pub const COLOR_BLACK: u32 = 0x000000ff;
pub const COLOR_WHITE: u32 = 0xffffffff;
pub const COLOR_RED: u32 = 0xff0000ff;
pub const COLOR_GREEN: u32 = 0x008000ff;
pub const COLOR_BLUE: u32 = 0x0000ffff;

pub const NAMED_COLORS: [149]NamedColorEntry = [
    NamedColorEntry { name: "aliceblue", value: 0xf0f8ffff },
    NamedColorEntry { name: "antiquewhite", value: 0xfaebd7ff },
    NamedColorEntry { name: "aqua", value: 0x00ffffff },
    NamedColorEntry { name: "aquamarine", value: 0x7fffd4ff },
    NamedColorEntry { name: "azure", value: 0xf0ffffff },
    NamedColorEntry { name: "beige", value: 0xf5f5dcff },
    NamedColorEntry { name: "bisque", value: 0xffe4c4ff },
    NamedColorEntry { name: "black", value: 0x000000ff },
    NamedColorEntry { name: "blanchedalmond", value: 0xffebcdff },
    NamedColorEntry { name: "blue", value: 0x0000ffff },
    NamedColorEntry { name: "blueviolet", value: 0x8a2be2ff },
    NamedColorEntry { name: "brown", value: 0xa52a2aff },
    NamedColorEntry { name: "burlywood", value: 0xdeb887ff },
    NamedColorEntry { name: "cadetblue", value: 0x5f9ea0ff },
    NamedColorEntry { name: "chartreuse", value: 0x7fff00ff },
    NamedColorEntry { name: "chocolate", value: 0xd2691eff },
    NamedColorEntry { name: "coral", value: 0xff7f50ff },
    NamedColorEntry { name: "cornflowerblue", value: 0x6495edff },
    NamedColorEntry { name: "cornsilk", value: 0xfff8dcff },
    NamedColorEntry { name: "crimson", value: 0xdc143cff },
    NamedColorEntry { name: "cyan", value: 0x00ffffff },
    NamedColorEntry { name: "darkblue", value: 0x00008bff },
    NamedColorEntry { name: "darkcyan", value: 0x008b8bff },
    NamedColorEntry { name: "darkgoldenrod", value: 0xb8860bff },
    NamedColorEntry { name: "darkgray", value: 0xa9a9a9ff },
    NamedColorEntry { name: "darkgreen", value: 0x006400ff },
    NamedColorEntry { name: "darkgrey", value: 0xa9a9a9ff },
    NamedColorEntry { name: "darkkhaki", value: 0xbdb76bff },
    NamedColorEntry { name: "darkmagenta", value: 0x8b008bff },
    NamedColorEntry { name: "darkolivegreen", value: 0x556b2fff },
    NamedColorEntry { name: "darkorange", value: 0xff8c00ff },
    NamedColorEntry { name: "darkorchid", value: 0x9932ccff },
    NamedColorEntry { name: "darkred", value: 0x8b0000ff },
    NamedColorEntry { name: "darksalmon", value: 0xe9967aff },
    NamedColorEntry { name: "darkseagreen", value: 0x8fbc8fff },
    NamedColorEntry { name: "darkslateblue", value: 0x483d8bff },
    NamedColorEntry { name: "darkslategray", value: 0x2f4f4fff },
    NamedColorEntry { name: "darkslategrey", value: 0x2f4f4fff },
    NamedColorEntry { name: "darkturquoise", value: 0x00ced1ff },
    NamedColorEntry { name: "darkviolet", value: 0x9400d3ff },
    NamedColorEntry { name: "deeppink", value: 0xff1493ff },
    NamedColorEntry { name: "deepskyblue", value: 0x00bfffff },
    NamedColorEntry { name: "dimgray", value: 0x696969ff },
    NamedColorEntry { name: "dimgrey", value: 0x696969ff },
    NamedColorEntry { name: "dodgerblue", value: 0x1e90ffff },
    NamedColorEntry { name: "firebrick", value: 0xb22222ff },
    NamedColorEntry { name: "floralwhite", value: 0xfffaf0ff },
    NamedColorEntry { name: "forestgreen", value: 0x228b22ff },
    NamedColorEntry { name: "fuchsia", value: 0xff00ffff },
    NamedColorEntry { name: "gainsboro", value: 0xdcdcdcff },
    NamedColorEntry { name: "ghostwhite", value: 0xf8f8ffff },
    NamedColorEntry { name: "gold", value: 0xffd700ff },
    NamedColorEntry { name: "goldenrod", value: 0xdaa520ff },
    NamedColorEntry { name: "gray", value: 0x808080ff },
    NamedColorEntry { name: "green", value: 0x008000ff },
    NamedColorEntry { name: "greenyellow", value: 0xadff2fff },
    NamedColorEntry { name: "grey", value: 0x808080ff },
    NamedColorEntry { name: "honeydew", value: 0xf0fff0ff },
    NamedColorEntry { name: "hotpink", value: 0xff69b4ff },
    NamedColorEntry { name: "indianred", value: 0xcd5c5cff },
    NamedColorEntry { name: "indigo", value: 0x4b0082ff },
    NamedColorEntry { name: "ivory", value: 0xfffff0ff },
    NamedColorEntry { name: "khaki", value: 0xf0e68cff },
    NamedColorEntry { name: "lavender", value: 0xe6e6faff },
    NamedColorEntry { name: "lavenderblush", value: 0xfff0f5ff },
    NamedColorEntry { name: "lawngreen", value: 0x7cfc00ff },
    NamedColorEntry { name: "lemonchiffon", value: 0xfffacdff },
    NamedColorEntry { name: "lightblue", value: 0xadd8e6ff },
    NamedColorEntry { name: "lightcoral", value: 0xf08080ff },
    NamedColorEntry { name: "lightcyan", value: 0xe0ffffff },
    NamedColorEntry { name: "lightgoldenrodyellow", value: 0xfafad2ff },
    NamedColorEntry { name: "lightgray", value: 0xd3d3d3ff },
    NamedColorEntry { name: "lightgreen", value: 0x90ee90ff },
    NamedColorEntry { name: "lightgrey", value: 0xd3d3d3ff },
    NamedColorEntry { name: "lightpink", value: 0xffb6c1ff },
    NamedColorEntry { name: "lightsalmon", value: 0xffa07aff },
    NamedColorEntry { name: "lightseagreen", value: 0x20b2aaff },
    NamedColorEntry { name: "lightskyblue", value: 0x87cefaff },
    NamedColorEntry { name: "lightslategray", value: 0x778899ff },
    NamedColorEntry { name: "lightslategrey", value: 0x778899ff },
    NamedColorEntry { name: "lightsteelblue", value: 0xb0c4deff },
    NamedColorEntry { name: "lightyellow", value: 0xffffe0ff },
    NamedColorEntry { name: "lime", value: 0x00ff00ff },
    NamedColorEntry { name: "limegreen", value: 0x32cd32ff },
    NamedColorEntry { name: "linen", value: 0xfaf0e6ff },
    NamedColorEntry { name: "magenta", value: 0xff00ffff },
    NamedColorEntry { name: "maroon", value: 0x800000ff },
    NamedColorEntry { name: "mediumaquamarine", value: 0x66cdaaff },
    NamedColorEntry { name: "mediumblue", value: 0x0000cdff },
    NamedColorEntry { name: "mediumorchid", value: 0xba55d3ff },
    NamedColorEntry { name: "mediumpurple", value: 0x9370dbff },
    NamedColorEntry { name: "mediumseagreen", value: 0x3cb371ff },
    NamedColorEntry { name: "mediumslateblue", value: 0x7b68eeff },
    NamedColorEntry { name: "mediumspringgreen", value: 0x00fa9aff },
    NamedColorEntry { name: "mediumturquoise", value: 0x48d1ccff },
    NamedColorEntry { name: "mediumvioletred", value: 0xc71585ff },
    NamedColorEntry { name: "midnightblue", value: 0x191970ff },
    NamedColorEntry { name: "mintcream", value: 0xf5fffaff },
    NamedColorEntry { name: "mistyrose", value: 0xffe4e1ff },
    NamedColorEntry { name: "moccasin", value: 0xffe4b5ff },
    NamedColorEntry { name: "navajowhite", value: 0xffdeadff },
    NamedColorEntry { name: "navy", value: 0x000080ff },
    NamedColorEntry { name: "oldlace", value: 0xfdf5e6ff },
    NamedColorEntry { name: "olive", value: 0x808000ff },
    NamedColorEntry { name: "olivedrab", value: 0x6b8e23ff },
    NamedColorEntry { name: "orange", value: 0xffa500ff },
    NamedColorEntry { name: "orangered", value: 0xff4500ff },
    NamedColorEntry { name: "orchid", value: 0xda70d6ff },
    NamedColorEntry { name: "palegoldenrod", value: 0xeee8aaff },
    NamedColorEntry { name: "palegreen", value: 0x98fb98ff },
    NamedColorEntry { name: "paleturquoise", value: 0xafeeeeff },
    NamedColorEntry { name: "palevioletred", value: 0xdb7093ff },
    NamedColorEntry { name: "papayawhip", value: 0xffefd5ff },
    NamedColorEntry { name: "peachpuff", value: 0xffdab9ff },
    NamedColorEntry { name: "peru", value: 0xcd853fff },
    NamedColorEntry { name: "pink", value: 0xffc0cbff },
    NamedColorEntry { name: "plum", value: 0xdda0ddff },
    NamedColorEntry { name: "powderblue", value: 0xb0e0e6ff },
    NamedColorEntry { name: "purple", value: 0x800080ff },
    NamedColorEntry { name: "rebeccapurple", value: 0x663399ff },
    NamedColorEntry { name: "red", value: 0xff0000ff },
    NamedColorEntry { name: "rosybrown", value: 0xbc8f8fff },
    NamedColorEntry { name: "royalblue", value: 0x4169e1ff },
    NamedColorEntry { name: "saddlebrown", value: 0x8b4513ff },
    NamedColorEntry { name: "salmon", value: 0xfa8072ff },
    NamedColorEntry { name: "sandybrown", value: 0xf4a460ff },
    NamedColorEntry { name: "seagreen", value: 0x2e8b57ff },
    NamedColorEntry { name: "seashell", value: 0xfff5eeff },
    NamedColorEntry { name: "sienna", value: 0xa0522dff },
    NamedColorEntry { name: "silver", value: 0xc0c0c0ff },
    NamedColorEntry { name: "skyblue", value: 0x87ceebff },
    NamedColorEntry { name: "slateblue", value: 0x6a5acdff },
    NamedColorEntry { name: "slategray", value: 0x708090ff },
    NamedColorEntry { name: "slategrey", value: 0x708090ff },
    NamedColorEntry { name: "snow", value: 0xfffafaff },
    NamedColorEntry { name: "springgreen", value: 0x00ff7fff },
    NamedColorEntry { name: "steelblue", value: 0x4682b4ff },
    NamedColorEntry { name: "tan", value: 0xd2b48cff },
    NamedColorEntry { name: "teal", value: 0x008080ff },
    NamedColorEntry { name: "thistle", value: 0xd8bfd8ff },
    NamedColorEntry { name: "tomato", value: 0xff6347ff },
    NamedColorEntry { name: "transparent", value: 0x00000000 },
    NamedColorEntry { name: "turquoise", value: 0x40e0d0ff },
    NamedColorEntry { name: "violet", value: 0xee82eeff },
    NamedColorEntry { name: "wheat", value: 0xf5deb3ff },
    NamedColorEntry { name: "white", value: 0xffffffff },
    NamedColorEntry { name: "whitesmoke", value: 0xf5f5f5ff },
    NamedColorEntry { name: "yellow", value: 0xffff00ff },
    NamedColorEntry { name: "yellowgreen", value: 0x9acd32ff },
];

pub fn lookupNamedColor(name: []const u8): u32? {
    for (entry of NAMED_COLORS) {
        if (asciiEqualsIgnoreCase(entry.name, name)) {
            return entry.value;
        }
    }
    return null;
}

pub fn clampByte(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (@round(v)) as u8;
}

pub fn pack(r: f64, g: f64, b: f64, a: f64): Color {
    const rb: u32 = clampByte(r) as u32;
    const gb: u32 = clampByte(g) as u32;
    const bb: u32 = clampByte(b) as u32;
    const ab: u32 = clampByte(a * 255.0) as u32;
    return (rb << 24) | (gb << 16) | (bb << 8) | ab;
}

pub fn packBytes(r: u8, g: u8, b: u8, a: u8): Color {
    return ((r as u32) << 24) | ((g as u32) << 16) | ((b as u32) << 8) | (a as u32);
}

pub struct Rgba {
    pub r: u8,
    pub g: u8,
    pub b: u8,
    pub a: u8,
}

pub fn unpack(color: Color): Rgba {
    return Rgba {
        r: ((color >> 24) & 0xff) as u8,
        g: ((color >> 16) & 0xff) as u8,
        b: ((color >> 8) & 0xff) as u8,
        a: (color & 0xff) as u8,
    };
}

pub fn isTransparent(color: Color): bool {
    return (color & 0xff) == 0;
}

pub fn asString(alloc: std.mem.Allocator, color: Color): ![]u8 {
    const c = unpack(color);
    if (c.a < 255) {
        const alpha: f64 = (c.a as f64) / 255.0;
        return std.fmt.allocPrint(alloc, "rgba({d},{d},{d},{d})", .{ c.r, c.g, c.b, alpha });
    }
    return std.fmt.allocPrint(alloc, "rgb({d},{d},{d})", .{ c.r, c.g, c.b });
}

fn parseHexDigit(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

fn parseHexByte(hi: u8, lo: u8): u8? {
    const h = parseHexDigit(hi) orelse return null;
    const l = parseHexDigit(lo) orelse return null;
    return (h << 4) | l;
}

pub fn parseHexColor(hex: []const u8): Color? {
    if (hex.len == 3) {
        const r = parseHexByte(hex[0], hex[0]) orelse return null;
        const g = parseHexByte(hex[1], hex[1]) orelse return null;
        const b = parseHexByte(hex[2], hex[2]) orelse return null;
        return packBytes(r, g, b, 255);
    }
    if (hex.len == 4) {
        const r = parseHexByte(hex[0], hex[0]) orelse return null;
        const g = parseHexByte(hex[1], hex[1]) orelse return null;
        const b = parseHexByte(hex[2], hex[2]) orelse return null;
        const a = parseHexByte(hex[3], hex[3]) orelse return null;
        return packBytes(r, g, b, a);
    }
    if (hex.len == 6) {
        const r = parseHexByte(hex[0], hex[1]) orelse return null;
        const g = parseHexByte(hex[2], hex[3]) orelse return null;
        const b = parseHexByte(hex[4], hex[5]) orelse return null;
        return packBytes(r, g, b, 255);
    }
    if (hex.len == 8) {
        const r = parseHexByte(hex[0], hex[1]) orelse return null;
        const g = parseHexByte(hex[2], hex[3]) orelse return null;
        const b = parseHexByte(hex[4], hex[5]) orelse return null;
        const a = parseHexByte(hex[6], hex[7]) orelse return null;
        return packBytes(r, g, b, a);
    }
    return null;
}

fn getTokenColorValue(val: CSSValue, index: usize): f64 {
    if (isNumberToken(val)) {
        return val.token.number;
    }
    if (isPercentageToken(val)) {
        const max_val: f64 = if (index == 3) 1.0 else 255.0;
        if (index == 3) {
            return (val.token.number / 100.0) * max_val;
        }
        return @round((val.token.number / 100.0) * max_val);
    }
    return 0.0;
}

pub fn parseRgbArgs(args: []const CSSValue): Color {
    let filtered: [4]CSSValue = undefined;
    let count: usize = 0;
    for (a of args) {
        if (nonFunctionArgSeparator(a)) {
            if (a.token.value.len == 1 && a.token.value[0] == '/') {
                continue;
            }
            if (count < 4) {
                filtered[count] = a;
                count += 1;
            }
        }
    }
    if (count == 3) {
        const r = getTokenColorValue(filtered[0], 0);
        const g = getTokenColorValue(filtered[1], 1);
        const b = getTokenColorValue(filtered[2], 2);
        return pack(r, g, b, 1.0);
    }
    if (count == 4) {
        const r = getTokenColorValue(filtered[0], 0);
        const g = getTokenColorValue(filtered[1], 1);
        const b = getTokenColorValue(filtered[2], 2);
        const a = getTokenColorValue(filtered[3], 3);
        return pack(r, g, b, a);
    }
    return COLOR_TRANSPARENT;
}

pub fn hue2rgb(t1: f64, t2: f64, hue_in: f64): f64 {
    let hue = hue_in;
    while (hue < 0.0) hue += 1.0;
    while (hue >= 1.0) hue -= 1.0;
    if (hue < 1.0 / 6.0) {
        return (t2 - t1) * hue * 6.0 + t1;
    }
    if (hue < 0.5) {
        return t2;
    }
    if (hue < 2.0 / 3.0) {
        return (t2 - t1) * 6.0 * (2.0 / 3.0 - hue) + t1;
    }
    return t1;
}

pub fn parseHslArgs(args: []const CSSValue): Color {
    let filtered: [4]CSSValue = undefined;
    let count: usize = 0;
    for (a of args) {
        if (nonFunctionArgSeparator(a)) {
            if (a.token.value.len == 1 && a.token.value[0] == '/') {
                continue;
            }
            if (count < 4) {
                filtered[count] = a;
                count += 1;
            }
        }
    }
    if (count < 3) return COLOR_TRANSPARENT;

    const hue_tok = filtered[0];
    const sat_tok = filtered[1];
    const light_tok = filtered[2];

    const h_rad = if (isNumberToken(hue_tok)) deg(hue_tok.token.number) else parseAngle(hue_tok);
    const h = h_rad / (PI * 2.0);
    const s = if (isLengthPercentage(sat_tok)) sat_tok.token.number / 100.0 else 0.0;
    const l = if (isLengthPercentage(light_tok)) light_tok.token.number / 100.0 else 0.0;
    let a: f64 = 1.0;
    if (count == 4 && isLengthPercentage(filtered[3])) {
        a = getAbsoluteValue(parseLengthPercentage(filtered[3]), 1.0);
    }

    if (s == 0.0) {
        return pack(l * 255.0, l * 255.0, l * 255.0, a);
    }
    const t2 = if (l <= 0.5) l * (s + 1.0) else l + s - l * s;
    const t1 = l * 2.0 - t2;
    const r = hue2rgb(t1, t2, h + 1.0 / 3.0);
    const g = hue2rgb(t1, t2, h);
    const b = hue2rgb(t1, t2, h - 1.0 / 3.0);
    return pack(r * 255.0, g * 255.0, b * 255.0, a);
}

pub fn parseColorValue(val: CSSValue): Color {
    if (isFunctionValue(val)) {
        if (asciiEqualsIgnoreCase(val.name, "rgb") || asciiEqualsIgnoreCase(val.name, "rgba")) {
            return parseRgbArgs(val.values.items);
        }
        if (asciiEqualsIgnoreCase(val.name, "hsl") || asciiEqualsIgnoreCase(val.name, "hsla")) {
            return parseHslArgs(val.values.items);
        }
        return COLOR_TRANSPARENT;
    }
    if (isHashToken(val)) {
        if (c := parseHexColor(val.token.value)) {
            return c;
        }
        return COLOR_TRANSPARENT;
    }
    if (isIdentToken(val)) {
        if (c := lookupNamedColor(val.token.value)) {
            return c;
        }
    }
    return COLOR_TRANSPARENT;
}

pub fn parseColor(alloc: std.mem.Allocator, value: []const u8): !Color {
    let val = try Parser.parseValue(alloc, value);
    defer val.deinit(alloc);
    return parseColorValue(val);
}

pub fn isColorValue(val: CSSValue): bool {
    if (isHashToken(val)) return true;
    if (isFunctionValue(val)) {
        return asciiEqualsIgnoreCase(val.name, "rgb") ||
            asciiEqualsIgnoreCase(val.name, "rgba") ||
            asciiEqualsIgnoreCase(val.name, "hsl") ||
            asciiEqualsIgnoreCase(val.name, "hsla");
    }
    if (isIdentToken(val)) {
        return lookupNamedColor(val.token.value) != null;
    }
    return false;
}
