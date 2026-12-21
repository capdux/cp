// Cytoscape CSS color table, parser, converter (RGB/RGBA/HSL/HSLA/Hex), and interpolation
// Ported from cytoscape/src/util/colors.mjs
const std = @import("std");
import { trimAscii, eqlIgnoreCase, hexVal, parseFloatLoose, clampF64, lerpF64, splitComma } from "./util.cp";

pub struct RgbColor {
    pub r: u8 = 0,
    pub g: u8 = 0,
    pub b: u8 = 0,

    pub static fn init(r: u8, g: u8, b: u8): RgbColor {
        return RgbColor{ r: r, g: g, b: b };
    }

    pub fn eql(other: RgbColor): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b;
    }

    pub fn toRgba(a: f64): RgbaColor {
        return RgbaColor{ r: _.r, g: _.g, b: _.b, a: clampF64(a, 0.0, 1.0) };
    }

    pub fn toHex(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "#{x:0>2}{x:0>2}{x:0>2}", .{ _.r, _.g, _.b });
    }

    pub fn toRgbString(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(allocator, "rgb({d},{d},{d})", .{ _.r, _.g, _.b });
    }

    pub fn luminance(): f64 {
        const rs = @as(f64, @floatFromInt(_.r)) / 255.0;
        const gs = @as(f64, @floatFromInt(_.g)) / 255.0;
        const bs = @as(f64, @floatFromInt(_.b)) / 255.0;
        const rl = if (rs <= 0.03928) rs / 12.92 else std.math.pow(f64, (rs + 0.055) / 1.055, 2.4);
        const gl = if (gs <= 0.03928) gs / 12.92 else std.math.pow(f64, (gs + 0.055) / 1.055, 2.4);
        const bl = if (bs <= 0.03928) bs / 12.92 else std.math.pow(f64, (bs + 0.055) / 1.055, 2.4);
        return 0.2126 * rl + 0.7152 * gl + 0.0722 * bl;
    }
}

pub struct RgbaColor {
    pub r: u8 = 0,
    pub g: u8 = 0,
    pub b: u8 = 0,
    pub a: f64 = 1.0,

    pub static fn init(r: u8, g: u8, b: u8, a: f64): RgbaColor {
        return RgbaColor{ r: r, g: g, b: b, a: clampF64(a, 0.0, 1.0) };
    }

    pub fn toRgb(): RgbColor {
        return RgbColor{ r: _.r, g: _.g, b: _.b };
    }

    pub fn eql(other: RgbaColor): bool {
        return _.r == other.r && _.g == other.g && _.b == other.b && @abs(_.a - other.a) < 1e-6;
    }

    pub fn toCssString(allocator: std.mem.Allocator): ![]u8 {
        if (_.a >= 0.9999) {
            return try std.fmt.allocPrint(allocator, "rgb({d},{d},{d})", .{ _.r, _.g, _.b });
        }
        return try std.fmt.allocPrint(allocator, "rgba({d},{d},{d},{d:.3})", .{ _.r, _.g, _.b, _.a });
    }

    pub fn toHex(allocator: std.mem.Allocator): ![]u8 {
        if (_.a >= 0.9999) {
            return try std.fmt.allocPrint(allocator, "#{x:0>2}{x:0>2}{x:0>2}", .{ _.r, _.g, _.b });
        }
        const ab: u8 = @as(u8, @intFromFloat(@round(clampF64(_.a, 0.0, 1.0) * 255.0)));
        return try std.fmt.allocPrint(allocator, "#{x:0>2}{x:0>2}{x:0>2}{x:0>2}", .{ _.r, _.g, _.b, ab });
    }
}

pub struct HslColor {
    pub h: f64 = 0.0, // degrees [0, 360)
    pub s: f64 = 0.0, // [0, 1]
    pub l: f64 = 0.0, // [0, 1]
    pub a: f64 = 1.0, // [0, 1]
}

pub struct NamedColorEntry {
    pub name: []const u8,
    pub r: u8,
    pub g: u8,
    pub b: u8,
}

/// Complete W3C / CSS4 named color table (148 colors) matching Cytoscape `src/util/colors.mjs`.
pub const NAMED_COLORS: [148]NamedColorEntry = .{
    .{ name: "aliceblue", r: 240, g: 248, b: 255 },
    .{ name: "antiquewhite", r: 250, g: 235, b: 215 },
    .{ name: "aqua", r: 0, g: 255, b: 255 },
    .{ name: "aquamarine", r: 127, g: 255, b: 212 },
    .{ name: "azure", r: 240, g: 255, b: 255 },
    .{ name: "beige", r: 245, g: 245, b: 220 },
    .{ name: "bisque", r: 255, g: 228, b: 196 },
    .{ name: "black", r: 0, g: 0, b: 0 },
    .{ name: "blanchedalmond", r: 255, g: 235, b: 205 },
    .{ name: "blue", r: 0, g: 0, b: 255 },
    .{ name: "blueviolet", r: 138, g: 43, b: 226 },
    .{ name: "brown", r: 165, g: 42, b: 42 },
    .{ name: "burlywood", r: 222, g: 184, b: 135 },
    .{ name: "cadetblue", r: 95, g: 158, b: 160 },
    .{ name: "chartreuse", r: 127, g: 255, b: 0 },
    .{ name: "chocolate", r: 210, g: 105, b: 30 },
    .{ name: "coral", r: 255, g: 127, b: 80 },
    .{ name: "cornflowerblue", r: 100, g: 149, b: 237 },
    .{ name: "cornsilk", r: 255, g: 248, b: 220 },
    .{ name: "crimson", r: 220, g: 20, b: 60 },
    .{ name: "cyan", r: 0, g: 255, b: 255 },
    .{ name: "darkblue", r: 0, g: 0, b: 139 },
    .{ name: "darkcyan", r: 0, g: 139, b: 139 },
    .{ name: "darkgoldenrod", r: 184, g: 134, b: 11 },
    .{ name: "darkgray", r: 169, g: 169, b: 169 },
    .{ name: "darkgreen", r: 0, g: 100, b: 0 },
    .{ name: "darkgrey", r: 169, g: 169, b: 169 },
    .{ name: "darkkhaki", r: 189, g: 183, b: 107 },
    .{ name: "darkmagenta", r: 139, g: 0, b: 139 },
    .{ name: "darkolivegreen", r: 85, g: 107, b: 47 },
    .{ name: "darkorange", r: 255, g: 140, b: 0 },
    .{ name: "darkorchid", r: 153, g: 50, b: 204 },
    .{ name: "darkred", r: 139, g: 0, b: 0 },
    .{ name: "darksalmon", r: 233, g: 150, b: 122 },
    .{ name: "darkseagreen", r: 143, g: 188, b: 143 },
    .{ name: "darkslateblue", r: 72, g: 61, b: 139 },
    .{ name: "darkslategray", r: 47, g: 79, b: 79 },
    .{ name: "darkslategrey", r: 47, g: 79, b: 79 },
    .{ name: "darkturquoise", r: 0, g: 206, b: 209 },
    .{ name: "darkviolet", r: 148, g: 0, b: 211 },
    .{ name: "deeppink", r: 255, g: 20, b: 147 },
    .{ name: "deepskyblue", r: 0, g: 191, b: 255 },
    .{ name: "dimgray", r: 105, g: 105, b: 105 },
    .{ name: "dimgrey", r: 105, g: 105, b: 105 },
    .{ name: "dodgerblue", r: 30, g: 144, b: 255 },
    .{ name: "firebrick", r: 178, g: 34, b: 34 },
    .{ name: "floralwhite", r: 255, g: 250, b: 240 },
    .{ name: "forestgreen", r: 34, g: 139, b: 34 },
    .{ name: "fuchsia", r: 255, g: 0, b: 255 },
    .{ name: "gainsboro", r: 220, g: 220, b: 220 },
    .{ name: "ghostwhite", r: 248, g: 248, b: 255 },
    .{ name: "gold", r: 255, g: 215, b: 0 },
    .{ name: "goldenrod", r: 218, g: 165, b: 32 },
    .{ name: "gray", r: 128, g: 128, b: 128 },
    .{ name: "green", r: 0, g: 128, b: 0 },
    .{ name: "greenyellow", r: 173, g: 255, b: 47 },
    .{ name: "grey", r: 128, g: 128, b: 128 },
    .{ name: "honeydew", r: 240, g: 255, b: 240 },
    .{ name: "hotpink", r: 255, g: 105, b: 180 },
    .{ name: "indianred", r: 205, g: 92, b: 92 },
    .{ name: "indigo", r: 75, g: 0, b: 130 },
    .{ name: "ivory", r: 255, g: 255, b: 240 },
    .{ name: "khaki", r: 240, g: 230, b: 140 },
    .{ name: "lavender", r: 230, g: 230, b: 250 },
    .{ name: "lavenderblush", r: 255, g: 240, b: 245 },
    .{ name: "lawngreen", r: 124, g: 252, b: 0 },
    .{ name: "lemonchiffon", r: 255, g: 250, b: 205 },
    .{ name: "lightblue", r: 173, g: 216, b: 230 },
    .{ name: "lightcoral", r: 240, g: 128, b: 128 },
    .{ name: "lightcyan", r: 224, g: 255, b: 255 },
    .{ name: "lightgoldenrodyellow", r: 250, g: 250, b: 210 },
    .{ name: "lightgray", r: 211, g: 211, b: 211 },
    .{ name: "lightgreen", r: 144, g: 238, b: 144 },
    .{ name: "lightgrey", r: 211, g: 211, b: 211 },
    .{ name: "lightpink", r: 255, g: 182, b: 193 },
    .{ name: "lightsalmon", r: 255, g: 160, b: 122 },
    .{ name: "lightseagreen", r: 32, g: 178, b: 170 },
    .{ name: "lightskyblue", r: 135, g: 206, b: 250 },
    .{ name: "lightslategray", r: 119, g: 136, b: 153 },
    .{ name: "lightslategrey", r: 119, g: 136, b: 153 },
    .{ name: "lightsteelblue", r: 176, g: 196, b: 222 },
    .{ name: "lightyellow", r: 255, g: 255, b: 224 },
    .{ name: "lime", r: 0, g: 255, b: 0 },
    .{ name: "limegreen", r: 50, g: 205, b: 50 },
    .{ name: "linen", r: 250, g: 240, b: 230 },
    .{ name: "magenta", r: 255, g: 0, b: 255 },
    .{ name: "maroon", r: 128, g: 0, b: 0 },
    .{ name: "mediumaquamarine", r: 102, g: 205, b: 170 },
    .{ name: "mediumblue", r: 0, g: 0, b: 205 },
    .{ name: "mediumorchid", r: 186, g: 85, b: 211 },
    .{ name: "mediumpurple", r: 147, g: 112, b: 219 },
    .{ name: "mediumseagreen", r: 60, g: 179, b: 113 },
    .{ name: "mediumslateblue", r: 123, g: 104, b: 238 },
    .{ name: "mediumspringgreen", r: 0, g: 250, b: 154 },
    .{ name: "mediumturquoise", r: 72, g: 209, b: 204 },
    .{ name: "mediumvioletred", r: 199, g: 21, b: 133 },
    .{ name: "midnightblue", r: 25, g: 25, b: 112 },
    .{ name: "mintcream", r: 245, g: 255, b: 250 },
    .{ name: "mistyrose", r: 255, g: 228, b: 225 },
    .{ name: "moccasin", r: 255, g: 228, b: 181 },
    .{ name: "navajowhite", r: 255, g: 222, b: 173 },
    .{ name: "navy", r: 0, g: 0, b: 128 },
    .{ name: "oldlace", r: 253, g: 245, b: 230 },
    .{ name: "olive", r: 128, g: 128, b: 0 },
    .{ name: "olivedrab", r: 107, g: 142, b: 35 },
    .{ name: "orange", r: 255, g: 165, b: 0 },
    .{ name: "orangered", r: 255, g: 69, b: 0 },
    .{ name: "orchid", r: 218, g: 112, b: 214 },
    .{ name: "palegoldenrod", r: 238, g: 232, b: 170 },
    .{ name: "palegreen", r: 152, g: 251, b: 152 },
    .{ name: "paleturquoise", r: 175, g: 238, b: 238 },
    .{ name: "palevioletred", r: 219, g: 112, b: 147 },
    .{ name: "papayawhip", r: 255, g: 239, b: 213 },
    .{ name: "peachpuff", r: 255, g: 218, b: 185 },
    .{ name: "peru", r: 205, g: 133, b: 63 },
    .{ name: "pink", r: 255, g: 192, b: 203 },
    .{ name: "plum", r: 221, g: 160, b: 221 },
    .{ name: "powderblue", r: 176, g: 224, b: 230 },
    .{ name: "purple", r: 128, g: 0, b: 128 },
    .{ name: "rebeccapurple", r: 102, g: 51, b: 153 },
    .{ name: "red", r: 255, g: 0, b: 0 },
    .{ name: "rosybrown", r: 188, g: 143, b: 143 },
    .{ name: "royalblue", r: 65, g: 105, b: 225 },
    .{ name: "saddlebrown", r: 139, g: 69, b: 19 },
    .{ name: "salmon", r: 250, g: 128, b: 114 },
    .{ name: "sandybrown", r: 244, g: 164, b: 96 },
    .{ name: "seagreen", r: 46, g: 139, b: 87 },
    .{ name: "seashell", r: 255, g: 245, b: 238 },
    .{ name: "sienna", r: 160, g: 82, b: 45 },
    .{ name: "silver", r: 192, g: 192, b: 192 },
    .{ name: "skyblue", r: 135, g: 206, b: 235 },
    .{ name: "slateblue", r: 106, g: 90, b: 205 },
    .{ name: "slategray", r: 112, g: 128, b: 144 },
    .{ name: "slategrey", r: 112, g: 128, b: 144 },
    .{ name: "snow", r: 255, g: 250, b: 250 },
    .{ name: "springgreen", r: 0, g: 255, b: 127 },
    .{ name: "steelblue", r: 70, g: 130, b: 180 },
    .{ name: "tan", r: 210, g: 180, b: 140 },
    .{ name: "teal", r: 0, g: 128, b: 128 },
    .{ name: "thistle", r: 216, g: 191, b: 216 },
    .{ name: "tomato", r: 255, g: 99, b: 71 },
    .{ name: "turquoise", r: 64, g: 224, b: 208 },
    .{ name: "violet", r: 238, g: 130, b: 238 },
    .{ name: "wheat", r: 245, g: 222, b: 179 },
    .{ name: "white", r: 255, g: 255, b: 255 },
    .{ name: "whitesmoke", r: 245, g: 245, b: 245 },
    .{ name: "yellow", r: 255, g: 255, b: 0 },
    .{ name: "yellowgreen", r: 154, g: 205, b: 50 },
};

pub fn lookupNamedColor(name: []const u8): RgbColor? {
    const trimmed = trimAscii(name);
    for (entry of NAMED_COLORS) {
        if (eqlIgnoreCase(entry.name, trimmed)) {
            return RgbColor{ r: entry.r, g: entry.g, b: entry.b };
        }
    }
    return null;
}

fn parseHexByte(hi: u8, lo: u8): u8? {
    const h = hexVal(hi) orelse return null;
    const l = hexVal(lo) orelse return null;
    return (h << 4) | l;
}

fn parseHexNibble(ch: u8): u8? {
    const n = hexVal(ch) orelse return null;
    return (n << 4) | n;
}

/// Parse #rgb, #rgba, #rrggbb, or #rrggbbaa hex colors.
pub fn parseHexColor(raw: []const u8): RgbaColor? {
    const s = trimAscii(raw);
    if (s.len == 0 || s[0] != '#') return null;
    const hex = s[1..];
    if (hex.len == 3) {
        const r = parseHexNibble(hex[0]) orelse return null;
        const g = parseHexNibble(hex[1]) orelse return null;
        const b = parseHexNibble(hex[2]) orelse return null;
        return RgbaColor{ r: r, g: g, b: b, a: 1.0 };
    } else if (hex.len == 4) {
        const r = parseHexNibble(hex[0]) orelse return null;
        const g = parseHexNibble(hex[1]) orelse return null;
        const b = parseHexNibble(hex[2]) orelse return null;
        const a = parseHexNibble(hex[3]) orelse return null;
        return RgbaColor{ r: r, g: g, b: b, a: @as(f64, @floatFromInt(a)) / 255.0 };
    } else if (hex.len == 6) {
        const r = parseHexByte(hex[0], hex[1]) orelse return null;
        const g = parseHexByte(hex[2], hex[3]) orelse return null;
        const b = parseHexByte(hex[4], hex[5]) orelse return null;
        return RgbaColor{ r: r, g: g, b: b, a: 1.0 };
    } else if (hex.len == 8) {
        const r = parseHexByte(hex[0], hex[1]) orelse return null;
        const g = parseHexByte(hex[2], hex[3]) orelse return null;
        const b = parseHexByte(hex[4], hex[5]) orelse return null;
        const a = parseHexByte(hex[6], hex[7]) orelse return null;
        return RgbaColor{ r: r, g: g, b: b, a: @as(f64, @floatFromInt(a)) / 255.0 };
    }
    return null;
}

fn parseRgbChannel(raw: []const u8): u8? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;
    if (s[s.len - 1] == '%') {
        const pct = parseFloatLoose(s[0..s.len - 1]) orelse return null;
        const scaled = clampF64(pct, 0.0, 100.0) * 2.55;
        return @as(u8, @intFromFloat(@round(scaled)));
    }
    const v = parseFloatLoose(s) orelse return null;
    return @as(u8, @intFromFloat(@round(clampF64(v, 0.0, 255.0))));
}

fn parseAlphaChannel(raw: []const u8): f64? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;
    if (s[s.len - 1] == '%') {
        const pct = parseFloatLoose(s[0..s.len - 1]) orelse return null;
        return clampF64(pct / 100.0, 0.0, 1.0);
    }
    const v = parseFloatLoose(s) orelse return null;
    return clampF64(v, 0.0, 1.0);
}

fn hueToRgb(p: f64, q: f64, tIn: f64): f64 {
    let t = tIn;
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

/// Convert HSL (h in [0, 360), s in [0, 1], l in [0, 1]) to RGBA.
pub fn hslToRgba(hsl: HslColor): RgbaColor {
    let hNorm = @mod(hsl.h, 360.0);
    if (hNorm < 0.0) hNorm += 360.0;
    const h = hNorm / 360.0;
    const s = clampF64(hsl.s, 0.0, 1.0);
    const l = clampF64(hsl.l, 0.0, 1.0);

    let rf: f64 = l;
    let gf: f64 = l;
    let bf: f64 = l;
    if (s > 0.0) {
        const q = if (l < 0.5) l * (1.0 + s) else l + s - l * s;
        const p = 2.0 * l - q;
        rf = hueToRgb(p, q, h + 1.0 / 3.0);
        gf = hueToRgb(p, q, h);
        bf = hueToRgb(p, q, h - 1.0 / 3.0);
    }
    return RgbaColor{
        r: @as(u8, @intFromFloat(@round(clampF64(rf, 0.0, 1.0) * 255.0))),
        g: @as(u8, @intFromFloat(@round(clampF64(gf, 0.0, 1.0) * 255.0))),
        b: @as(u8, @intFromFloat(@round(clampF64(bf, 0.0, 1.0) * 255.0))),
        a: clampF64(hsl.a, 0.0, 1.0),
    };
}

/// Convert RGBA to HSL.
pub fn rgbaToHsl(c: RgbaColor): HslColor {
    const r = @as(f64, @floatFromInt(c.r)) / 255.0;
    const g = @as(f64, @floatFromInt(c.g)) / 255.0;
    const b = @as(f64, @floatFromInt(c.b)) / 255.0;
    const maxC = @max(r, @max(g, b));
    const minC = @min(r, @min(g, b));
    const l = (maxC + minC) * 0.5;
    let h: f64 = 0.0;
    let s: f64 = 0.0;
    if (maxC != minC) {
        const d = maxC - minC;
        s = if (l > 0.5) d / (2.0 - maxC - minC) else d / (maxC + minC);
        if (maxC == r) {
            h = (g - b) / d + (if (g < b) 6.0 else 0.0);
        } else if (maxC == g) {
            h = (b - r) / d + 2.0;
        } else {
            h = (r - g) / d + 4.0;
        }
        h *= 60.0;
    }
    return HslColor{ h: h, s: s, l: l, a: c.a };
}

/// Parse `rgb(...)`, `rgba(...)`, `hsl(...)`, `hsla(...)`, `#hex`, `transparent`, or CSS named color.
pub fn parseColor(allocator: std.mem.Allocator, raw: []const u8): RgbaColor? {
    const s = trimAscii(raw);
    if (s.len == 0) return null;

    if (eqlIgnoreCase(s, "transparent")) {
        return RgbaColor{ r: 0, g: 0, b: 0, a: 0.0 };
    }

    if (s[0] == '#') {
        return parseHexColor(s);
    }

    if (openIdx := std.mem.indexOfScalar(u8, s, '(')) {
        if (s[s.len - 1] != ')') return null;
        const fnName = trimAscii(s[0..openIdx]);
        const argsStr = trimAscii(s[openIdx + 1..s.len - 1]);
        const parts = splitComma(allocator, argsStr) catch return null;
        defer { unsafe { allocator.free(parts); } }

        if (eqlIgnoreCase(fnName, "rgb") && parts.len == 3) {
            const r = parseRgbChannel(parts[0]) orelse return null;
            const g = parseRgbChannel(parts[1]) orelse return null;
            const b = parseRgbChannel(parts[2]) orelse return null;
            return RgbaColor{ r: r, g: g, b: b, a: 1.0 };
        }
        if (eqlIgnoreCase(fnName, "rgba") && (parts.len == 3 || parts.len == 4)) {
            const r = parseRgbChannel(parts[0]) orelse return null;
            const g = parseRgbChannel(parts[1]) orelse return null;
            const b = parseRgbChannel(parts[2]) orelse return null;
            const a = if (parts.len == 4) (parseAlphaChannel(parts[3]) orelse return null) else 1.0;
            return RgbaColor{ r: r, g: g, b: b, a: a };
        }
        if ((eqlIgnoreCase(fnName, "hsl") && parts.len == 3) || (eqlIgnoreCase(fnName, "hsla") && (parts.len == 3 || parts.len == 4))) {
            const h = parseFloatLoose(parts[0]) orelse return null;
            const sPart = trimAscii(parts[1]);
            const lPart = trimAscii(parts[2]);
            const sNum = if (sPart.len > 0 && sPart[sPart.len - 1] == '%')
                (parseFloatLoose(sPart[0..sPart.len - 1]) orelse return null) / 100.0
            else
                (parseFloatLoose(sPart) orelse return null);
            const lNum = if (lPart.len > 0 && lPart[lPart.len - 1] == '%')
                (parseFloatLoose(lPart[0..lPart.len - 1]) orelse return null) / 100.0
            else
                (parseFloatLoose(lPart) orelse return null);
            const a = if (parts.len == 4) (parseAlphaChannel(parts[3]) orelse return null) else 1.0;
            return hslToRgba(HslColor{ h: h, s: sNum, l: lNum, a: a });
        }
        return null;
    }

    if (named := lookupNamedColor(s)) {
        return named.toRgba(1.0);
    }
    return null;
}

/// Linearly interpolate between two RGBA colors (used by `mapData` color mappers and CSS transitions).
pub fn lerpColor(a: RgbaColor, b: RgbaColor, tIn: f64): RgbaColor {
    const t = clampF64(tIn, 0.0, 1.0);
    return RgbaColor{
        r: @as(u8, @intFromFloat(@round(lerpF64(@as(f64, @floatFromInt(a.r)), @as(f64, @floatFromInt(b.r)), t)))),
        g: @as(u8, @intFromFloat(@round(lerpF64(@as(f64, @floatFromInt(a.g)), @as(f64, @floatFromInt(b.g)), t)))),
        b: @as(u8, @intFromFloat(@round(lerpF64(@as(f64, @floatFromInt(a.b)), @as(f64, @floatFromInt(b.b)), t)))),
        a: lerpF64(a.a, b.a, t),
    };
}

/// Alpha-composite `fg` over `bg` (Porter-Duff source-over).
pub fn blendOver(fg: RgbaColor, bg: RgbaColor): RgbaColor {
    const a = fg.a + bg.a * (1.0 - fg.a);
    if (a <= 1e-9) return RgbaColor{ r: 0, g: 0, b: 0, a: 0.0 };
    const r = (@as(f64, @floatFromInt(fg.r)) * fg.a + @as(f64, @floatFromInt(bg.r)) * bg.a * (1.0 - fg.a)) / a;
    const g = (@as(f64, @floatFromInt(fg.g)) * fg.a + @as(f64, @floatFromInt(bg.g)) * bg.a * (1.0 - fg.a)) / a;
    const b = (@as(f64, @floatFromInt(fg.b)) * fg.a + @as(f64, @floatFromInt(bg.b)) * bg.a * (1.0 - fg.a)) / a;
    return RgbaColor{
        r: @as(u8, @intFromFloat(@round(clampF64(r, 0.0, 255.0)))),
        g: @as(u8, @intFromFloat(@round(clampF64(g, 0.0, 255.0)))),
        b: @as(u8, @intFromFloat(@round(clampF64(b, 0.0, 255.0)))),
        a: clampF64(a, 0.0, 1.0),
    };
}

/// WCAG contrast ratio between two RGB colors in [1.0, 21.0].
pub fn contrastRatio(a: RgbColor, b: RgbColor): f64 {
    const la = a.luminance();
    const lb = b.luminance();
    const hi = @max(la, lb);
    const lo = @min(la, lb);
    return (hi + 0.05) / (lo + 0.05);
}
