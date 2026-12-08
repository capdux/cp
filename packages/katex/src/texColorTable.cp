// KaTeX Color Palette & Color Validation (CSS, dvipsnames, xcolor, Khan Academy)
const std = @import("std");
import { isHexDigit, hexValue } from "./utils.cp";

pub struct RgbColor {
    r: u8,
    g: u8,
    b: u8,

    pub fn toHex(buf: *[7]u8): []const u8 {
        const HEX = "0123456789abcdef";
        buf[0] = '#';
        buf[1] = HEX[( _.r >> 4) & 0xF];
        buf[2] = HEX[_.r & 0xF];
        buf[3] = HEX[(_.g >> 4) & 0xF];
        buf[4] = HEX[_.g & 0xF];
        buf[5] = HEX[(_.b >> 4) & 0xF];
        buf[6] = HEX[_.b & 0xF];
        return buf[0..7];
    }
}

pub struct NamedColor {
    name: []const u8,
    hex: []const u8,
    r: u8,
    g: u8,
    b: u8,
}

// Standard LaTeX xcolor + dvipsnames + CSS basic + KaTeX/Khan Academy colors
pub const NAMED_COLORS: [96]NamedColor = [
    NamedColor{ name: "black", hex: "#000000", r: 0, g: 0, b: 0 },
    NamedColor{ name: "white", hex: "#ffffff", r: 255, g: 255, b: 255 },
    NamedColor{ name: "red", hex: "#ff0000", r: 255, g: 0, b: 0 },
    NamedColor{ name: "green", hex: "#008000", r: 0, g: 128, b: 0 },
    NamedColor{ name: "blue", hex: "#0000ff", r: 0, g: 0, b: 255 },
    NamedColor{ name: "cyan", hex: "#00ffff", r: 0, g: 255, b: 255 },
    NamedColor{ name: "magenta", hex: "#ff00ff", r: 255, g: 0, b: 255 },
    NamedColor{ name: "yellow", hex: "#ffff00", r: 255, g: 255, b: 0 },
    NamedColor{ name: "gray", hex: "#808080", r: 128, g: 128, b: 128 },
    NamedColor{ name: "grey", hex: "#808080", r: 128, g: 128, b: 128 },
    NamedColor{ name: "darkgray", hex: "#a9a9a9", r: 169, g: 169, b: 169 },
    NamedColor{ name: "lightgray", hex: "#d3d3d3", r: 211, g: 211, b: 211 },
    NamedColor{ name: "brown", hex: "#a52a2a", r: 165, g: 42, b: 42 },
    NamedColor{ name: "lime", hex: "#00ff00", r: 0, g: 255, b: 0 },
    NamedColor{ name: "olive", hex: "#808000", r: 128, g: 128, b: 0 },
    NamedColor{ name: "orange", hex: "#ffa500", r: 255, g: 165, b: 0 },
    NamedColor{ name: "pink", hex: "#ffc0cb", r: 255, g: 192, b: 203 },
    NamedColor{ name: "purple", hex: "#800080", r: 128, g: 0, b: 128 },
    NamedColor{ name: "teal", hex: "#008080", r: 0, g: 128, b: 128 },
    NamedColor{ name: "violet", hex: "#ee82ee", r: 238, g: 130, b: 238 },
    NamedColor{ name: "navy", hex: "#000080", r: 0, g: 0, b: 128 },
    NamedColor{ name: "maroon", hex: "#800000", r: 128, g: 0, b: 0 },
    NamedColor{ name: "silver", hex: "#c0c0c0", r: 192, g: 192, b: 192 },
    NamedColor{ name: "aqua", hex: "#00ffff", r: 0, g: 255, b: 255 },
    NamedColor{ name: "fuchsia", hex: "#ff00ff", r: 255, g: 0, b: 255 },
    NamedColor{ name: "indigo", hex: "#4b0082", r: 75, g: 0, b: 130 },
    NamedColor{ name: "gold", hex: "#ffd700", r: 255, g: 215, b: 0 },
    NamedColor{ name: "coral", hex: "#ff7f50", r: 255, g: 127, b: 80 },
    NamedColor{ name: "crimson", hex: "#dc143c", r: 220, g: 20, b: 60 },
    NamedColor{ name: "salmon", hex: "#fa8072", r: 250, g: 128, b: 114 },
    NamedColor{ name: "tomato", hex: "#ff6347", r: 255, g: 99, b: 71 },
    NamedColor{ name: "khaki", hex: "#f0e68c", r: 240, g: 230, b: 140 },
    NamedColor{ name: "plum", hex: "#dda0dd", r: 221, g: 160, b: 221 },
    NamedColor{ name: "orchid", hex: "#da70d6", r: 218, g: 112, b: 214 },
    NamedColor{ name: "turquoise", hex: "#40e0d0", r: 64, g: 224, b: 208 },
    NamedColor{ name: "tan", hex: "#d2b48c", r: 210, g: 180, b: 140 },
    NamedColor{ name: "beige", hex: "#f5f5dc", r: 245, g: 245, b: 220 },
    NamedColor{ name: "ivory", hex: "#fffff0", r: 255, g: 255, b: 240 },
    NamedColor{ name: "wheat", hex: "#f5deb3", r: 245, g: 222, b: 179 },
    NamedColor{ name: "chocolate", hex: "#d2691e", r: 210, g: 105, b: 30 },
    NamedColor{ name: "sienna", hex: "#a0522d", r: 160, g: 82, b: 45 },
    NamedColor{ name: "peru", hex: "#cd853f", r: 205, g: 133, b: 63 },
    NamedColor{ name: "firebrick", hex: "#b22222", r: 178, g: 34, b: 34 },
    NamedColor{ name: "darkred", hex: "#8b0000", r: 139, g: 0, b: 0 },
    NamedColor{ name: "darkgreen", hex: "#006400", r: 0, g: 100, b: 0 },
    NamedColor{ name: "darkblue", hex: "#00008b", r: 0, g: 0, b: 139 },
    NamedColor{ name: "darkcyan", hex: "#008b8b", r: 0, g: 139, b: 139 },
    NamedColor{ name: "darkmagenta", hex: "#8b008b", r: 139, g: 0, b: 139 },
    NamedColor{ name: "darkorange", hex: "#ff8c00", r: 255, g: 140, b: 0 },
    NamedColor{ name: "darkviolet", hex: "#9400d3", r: 148, g: 0, b: 211 },
    NamedColor{ name: "steelblue", hex: "#4682b4", r: 70, g: 130, b: 180 },
    NamedColor{ name: "royalblue", hex: "#4169e1", r: 65, g: 105, b: 225 },
    NamedColor{ name: "skyblue", hex: "#87ceeb", r: 135, g: 206, b: 235 },
    NamedColor{ name: "dodgerblue", hex: "#1e90ff", r: 30, g: 144, b: 255 },
    NamedColor{ name: "cornflowerblue", hex: "#6495ed", r: 100, g: 149, b: 237 },
    NamedColor{ name: "midnightblue", hex: "#191970", r: 25, g: 25, b: 112 },
    NamedColor{ name: "forestgreen", hex: "#228b22", r: 34, g: 139, b: 34 },
    NamedColor{ name: "seagreen", hex: "#2e8b57", r: 46, g: 139, b: 87 },
    NamedColor{ name: "limegreen", hex: "#32cd32", r: 50, g: 205, b: 50 },
    NamedColor{ name: "springgreen", hex: "#00ff7f", r: 0, g: 255, b: 127 },
    NamedColor{ name: "yellowgreen", hex: "#9acd32", r: 154, g: 205, b: 50 },
    NamedColor{ name: "olivedrab", hex: "#6b8e23", r: 107, g: 142, b: 35 },
    NamedColor{ name: "goldenrod", hex: "#daa520", r: 218, g: 165, b: 32 },
    NamedColor{ name: "darkgoldenrod", hex: "#b8860b", r: 184, g: 134, b: 11 },
    NamedColor{ name: "slateblue", hex: "#6a5acd", r: 106, g: 90, b: 205 },
    NamedColor{ name: "slategray", hex: "#708090", r: 112, g: 128, b: 144 },
    NamedColor{ name: "darkslategray", hex: "#2f4f4f", r: 47, g: 79, b: 79 },
    NamedColor{ name: "dimgray", hex: "#696969", r: 105, g: 105, b: 105 },
    NamedColor{ name: "gainsboro", hex: "#dcdcdc", r: 220, g: 220, b: 220 },
    NamedColor{ name: "whitesmoke", hex: "#f5f5f5", r: 245, g: 245, b: 245 },
    NamedColor{ name: "snow", hex: "#fffafa", r: 255, g: 250, b: 250 },
    NamedColor{ name: "azure", hex: "#f0ffff", r: 240, g: 255, b: 255 },
    NamedColor{ name: "aliceblue", hex: "#f0f8ff", r: 240, g: 248, b: 255 },
    NamedColor{ name: "mintcream", hex: "#f5fffa", r: 245, g: 255, b: 250 },
    NamedColor{ name: "honeydew", hex: "#f0fff0", r: 240, g: 255, b: 240 },
    NamedColor{ name: "lavender", hex: "#e6e6fa", r: 230, g: 230, b: 250 },
    NamedColor{ name: "mistyrose", hex: "#ffe4e1", r: 255, g: 228, b: 225 },
    NamedColor{ name: "linen", hex: "#faf0e6", r: 250, g: 240, b: 230 },
    NamedColor{ name: "oldlace", hex: "#fdf5e6", r: 253, g: 245, b: 230 },
    NamedColor{ name: "seashell", hex: "#fff5ee", r: 255, g: 245, b: 238 },
    NamedColor{ name: "cornsilk", hex: "#fff8dc", r: 255, g: 248, b: 220 },
    NamedColor{ name: "bisque", hex: "#ffe4c4", r: 255, g: 228, b: 196 },
    NamedColor{ name: "peachpuff", hex: "#ffdab9", r: 255, g: 218, b: 185 },
    NamedColor{ name: "moccasin", hex: "#ffe4b5", r: 255, g: 228, b: 181 },
    NamedColor{ name: "papayawhip", hex: "#ffefd5", r: 255, g: 239, b: 213 },
    NamedColor{ name: "blanchedalmond", hex: "#ffebcd", r: 255, g: 235, b: 205 },
    NamedColor{ name: "antiquewhite", hex: "#faebd7", r: 250, g: 235, b: 215 },
    NamedColor{ name: "floralwhite", hex: "#fffaf0", r: 255, g: 250, b: 240 },
    NamedColor{ name: "ghostwhite", hex: "#f8f8ff", r: 248, g: 248, b: 255 },
    NamedColor{ name: "lightyellow", hex: "#ffffe0", r: 255, g: 255, b: 224 },
    NamedColor{ name: "lightblue", hex: "#add8e6", r: 173, g: 216, b: 230 },
    NamedColor{ name: "lightgreen", hex: "#90ee90", r: 144, g: 238, b: 144 },
    NamedColor{ name: "lightpink", hex: "#ffb6c1", r: 255, g: 182, b: 193 },
    NamedColor{ name: "lightcyan", hex: "#e0ffff", r: 224, g: 255, b: 255 },
    NamedColor{ name: "lightsalmon", hex: "#ffa07a", r: 255, g: 160, b: 122 },
    NamedColor{ name: "lightcoral", hex: "#f08080", r: 240, g: 128, b: 128 },
];

pub fn lookupNamedColor(name: []const u8): NamedColor? {
    for (c of NAMED_COLORS) {
        if (std.ascii.eqlIgnoreCase(c.name, name)) return c;
    }
    return null;
}

pub fn parseHexColor(s: []const u8): RgbColor? {
    let raw = s;
    if (raw.len > 0 && raw[0] == '#') {
        raw = raw[1..];
    }
    if (raw.len == 3) {
        const r = hexValue(raw[0]) orelse return null;
        const g = hexValue(raw[1]) orelse return null;
        const b = hexValue(raw[2]) orelse return null;
        return RgbColor{
            r: (r << 4) | r,
            g: (g << 4) | g,
            b: (b << 4) | b,
        };
    } else if (raw.len == 6) {
        const r1 = hexValue(raw[0]) orelse return null;
        const r2 = hexValue(raw[1]) orelse return null;
        const g1 = hexValue(raw[2]) orelse return null;
        const g2 = hexValue(raw[3]) orelse return null;
        const b1 = hexValue(raw[4]) orelse return null;
        const b2 = hexValue(raw[5]) orelse return null;
        return RgbColor{
            r: (r1 << 4) | r2,
            g: (g1 << 4) | g2,
            b: (b1 << 4) | b2,
        };
    }
    return null;
}

pub fn isValidColor(s: []const u8): bool {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len == 0) return false;
    if (parseHexColor(trimmed) != null) return true;
    if (lookupNamedColor(trimmed) != null) return true;
    if (std.mem.eql(u8, trimmed, "transparent") || std.mem.eql(u8, trimmed, "currentColor")) return true;
    return false;
}

pub fn parseAnyColor(s: []const u8): RgbColor? {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (rgb := parseHexColor(trimmed)) return rgb;
    if (nc := lookupNamedColor(trimmed)) {
        return RgbColor{ r: nc.r, g: nc.g, b: nc.b };
    }
    return null;
}
