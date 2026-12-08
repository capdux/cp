// CSS Color 4 Named Colors (148 standard keywords + transparent)
// Pure CP port of src/keywords.js

import { eqIgnoreCase } from "cap:ascii";
import { Vec3, vec3 } from "./math_util.cp";

pub struct NamedColorEntry {
    name: []const u8;
    r: u8;
    g: u8;
    b: u8;

    fn toSrgb(): Vec3 {
        return vec3(f64(_.r) / 255.0, f64(_.g) / 255.0, f64(_.b) / 255.0);
    }
}

/// Complete sorted table of all 148 CSS Color 4 named colors.
pub const CSS_KEYWORDS: [148]NamedColorEntry = [
    NamedColorEntry{ name: "aliceblue", r: 240, g: 248, b: 255 },
    NamedColorEntry{ name: "antiquewhite", r: 250, g: 235, b: 215 },
    NamedColorEntry{ name: "aqua", r: 0, g: 255, b: 255 },
    NamedColorEntry{ name: "aquamarine", r: 127, g: 255, b: 212 },
    NamedColorEntry{ name: "azure", r: 240, g: 255, b: 255 },
    NamedColorEntry{ name: "beige", r: 245, g: 245, b: 220 },
    NamedColorEntry{ name: "bisque", r: 255, g: 228, b: 196 },
    NamedColorEntry{ name: "black", r: 0, g: 0, b: 0 },
    NamedColorEntry{ name: "blanchedalmond", r: 255, g: 235, b: 205 },
    NamedColorEntry{ name: "blue", r: 0, g: 0, b: 255 },
    NamedColorEntry{ name: "blueviolet", r: 138, g: 43, b: 226 },
    NamedColorEntry{ name: "brown", r: 165, g: 42, b: 42 },
    NamedColorEntry{ name: "burlywood", r: 222, g: 184, b: 135 },
    NamedColorEntry{ name: "cadetblue", r: 95, g: 158, b: 160 },
    NamedColorEntry{ name: "chartreuse", r: 127, g: 255, b: 0 },
    NamedColorEntry{ name: "chocolate", r: 210, g: 105, b: 30 },
    NamedColorEntry{ name: "coral", r: 255, g: 127, b: 80 },
    NamedColorEntry{ name: "cornflowerblue", r: 100, g: 149, b: 237 },
    NamedColorEntry{ name: "cornsilk", r: 255, g: 248, b: 220 },
    NamedColorEntry{ name: "crimson", r: 220, g: 20, b: 60 },
    NamedColorEntry{ name: "cyan", r: 0, g: 255, b: 255 },
    NamedColorEntry{ name: "darkblue", r: 0, g: 0, b: 139 },
    NamedColorEntry{ name: "darkcyan", r: 0, g: 139, b: 139 },
    NamedColorEntry{ name: "darkgoldenrod", r: 184, g: 134, b: 11 },
    NamedColorEntry{ name: "darkgray", r: 169, g: 169, b: 169 },
    NamedColorEntry{ name: "darkgreen", r: 0, g: 100, b: 0 },
    NamedColorEntry{ name: "darkgrey", r: 169, g: 169, b: 169 },
    NamedColorEntry{ name: "darkkhaki", r: 189, g: 183, b: 107 },
    NamedColorEntry{ name: "darkmagenta", r: 139, g: 0, b: 139 },
    NamedColorEntry{ name: "darkolivegreen", r: 85, g: 107, b: 47 },
    NamedColorEntry{ name: "darkorange", r: 255, g: 140, b: 0 },
    NamedColorEntry{ name: "darkorchid", r: 153, g: 50, b: 204 },
    NamedColorEntry{ name: "darkred", r: 139, g: 0, b: 0 },
    NamedColorEntry{ name: "darksalmon", r: 233, g: 150, b: 122 },
    NamedColorEntry{ name: "darkseagreen", r: 143, g: 188, b: 143 },
    NamedColorEntry{ name: "darkslateblue", r: 72, g: 61, b: 139 },
    NamedColorEntry{ name: "darkslategray", r: 47, g: 79, b: 79 },
    NamedColorEntry{ name: "darkslategrey", r: 47, g: 79, b: 79 },
    NamedColorEntry{ name: "darkturquoise", r: 0, g: 206, b: 209 },
    NamedColorEntry{ name: "darkviolet", r: 148, g: 0, b: 211 },
    NamedColorEntry{ name: "deeppink", r: 255, g: 20, b: 147 },
    NamedColorEntry{ name: "deepskyblue", r: 0, g: 191, b: 255 },
    NamedColorEntry{ name: "dimgray", r: 105, g: 105, b: 105 },
    NamedColorEntry{ name: "dimgrey", r: 105, g: 105, b: 105 },
    NamedColorEntry{ name: "dodgerblue", r: 30, g: 144, b: 255 },
    NamedColorEntry{ name: "firebrick", r: 178, g: 34, b: 34 },
    NamedColorEntry{ name: "floralwhite", r: 255, g: 250, b: 240 },
    NamedColorEntry{ name: "forestgreen", r: 34, g: 139, b: 34 },
    NamedColorEntry{ name: "fuchsia", r: 255, g: 0, b: 255 },
    NamedColorEntry{ name: "gainsboro", r: 220, g: 220, b: 220 },
    NamedColorEntry{ name: "ghostwhite", r: 248, g: 248, b: 255 },
    NamedColorEntry{ name: "gold", r: 255, g: 215, b: 0 },
    NamedColorEntry{ name: "goldenrod", r: 218, g: 165, b: 32 },
    NamedColorEntry{ name: "gray", r: 128, g: 128, b: 128 },
    NamedColorEntry{ name: "green", r: 0, g: 128, b: 0 },
    NamedColorEntry{ name: "greenyellow", r: 173, g: 255, b: 47 },
    NamedColorEntry{ name: "grey", r: 128, g: 128, b: 128 },
    NamedColorEntry{ name: "honeydew", r: 240, g: 255, b: 240 },
    NamedColorEntry{ name: "hotpink", r: 255, g: 105, b: 180 },
    NamedColorEntry{ name: "indianred", r: 205, g: 92, b: 92 },
    NamedColorEntry{ name: "indigo", r: 75, g: 0, b: 130 },
    NamedColorEntry{ name: "ivory", r: 255, g: 255, b: 240 },
    NamedColorEntry{ name: "khaki", r: 240, g: 230, b: 140 },
    NamedColorEntry{ name: "lavender", r: 230, g: 230, b: 250 },
    NamedColorEntry{ name: "lavenderblush", r: 255, g: 240, b: 245 },
    NamedColorEntry{ name: "lawngreen", r: 124, g: 252, b: 0 },
    NamedColorEntry{ name: "lemonchiffon", r: 255, g: 250, b: 205 },
    NamedColorEntry{ name: "lightblue", r: 173, g: 216, b: 230 },
    NamedColorEntry{ name: "lightcoral", r: 240, g: 128, b: 128 },
    NamedColorEntry{ name: "lightcyan", r: 224, g: 255, b: 255 },
    NamedColorEntry{ name: "lightgoldenrodyellow", r: 250, g: 250, b: 210 },
    NamedColorEntry{ name: "lightgray", r: 211, g: 211, b: 211 },
    NamedColorEntry{ name: "lightgreen", r: 144, g: 238, b: 144 },
    NamedColorEntry{ name: "lightgrey", r: 211, g: 211, b: 211 },
    NamedColorEntry{ name: "lightpink", r: 255, g: 182, b: 193 },
    NamedColorEntry{ name: "lightsalmon", r: 255, g: 160, b: 122 },
    NamedColorEntry{ name: "lightseagreen", r: 32, g: 178, b: 170 },
    NamedColorEntry{ name: "lightskyblue", r: 135, g: 206, b: 250 },
    NamedColorEntry{ name: "lightslategray", r: 119, g: 136, b: 153 },
    NamedColorEntry{ name: "lightslategrey", r: 119, g: 136, b: 153 },
    NamedColorEntry{ name: "lightsteelblue", r: 176, g: 196, b: 222 },
    NamedColorEntry{ name: "lightyellow", r: 255, g: 255, b: 224 },
    NamedColorEntry{ name: "lime", r: 0, g: 255, b: 0 },
    NamedColorEntry{ name: "limegreen", r: 50, g: 205, b: 50 },
    NamedColorEntry{ name: "linen", r: 250, g: 240, b: 230 },
    NamedColorEntry{ name: "magenta", r: 255, g: 0, b: 255 },
    NamedColorEntry{ name: "maroon", r: 128, g: 0, b: 0 },
    NamedColorEntry{ name: "mediumaquamarine", r: 102, g: 205, b: 170 },
    NamedColorEntry{ name: "mediumblue", r: 0, g: 0, b: 205 },
    NamedColorEntry{ name: "mediumorchid", r: 186, g: 85, b: 211 },
    NamedColorEntry{ name: "mediumpurple", r: 147, g: 112, b: 219 },
    NamedColorEntry{ name: "mediumseagreen", r: 60, g: 179, b: 113 },
    NamedColorEntry{ name: "mediumslateblue", r: 123, g: 104, b: 238 },
    NamedColorEntry{ name: "mediumspringgreen", r: 0, g: 250, b: 154 },
    NamedColorEntry{ name: "mediumturquoise", r: 72, g: 209, b: 204 },
    NamedColorEntry{ name: "mediumvioletred", r: 199, g: 21, b: 133 },
    NamedColorEntry{ name: "midnightblue", r: 25, g: 25, b: 112 },
    NamedColorEntry{ name: "mintcream", r: 245, g: 255, b: 250 },
    NamedColorEntry{ name: "mistyrose", r: 255, g: 228, b: 225 },
    NamedColorEntry{ name: "moccasin", r: 255, g: 228, b: 181 },
    NamedColorEntry{ name: "navajowhite", r: 255, g: 222, b: 173 },
    NamedColorEntry{ name: "navy", r: 0, g: 0, b: 128 },
    NamedColorEntry{ name: "oldlace", r: 253, g: 245, b: 230 },
    NamedColorEntry{ name: "olive", r: 128, g: 128, b: 0 },
    NamedColorEntry{ name: "olivedrab", r: 107, g: 142, b: 35 },
    NamedColorEntry{ name: "orange", r: 255, g: 165, b: 0 },
    NamedColorEntry{ name: "orangered", r: 255, g: 69, b: 0 },
    NamedColorEntry{ name: "orchid", r: 218, g: 112, b: 214 },
    NamedColorEntry{ name: "palegoldenrod", r: 238, g: 232, b: 170 },
    NamedColorEntry{ name: "palegreen", r: 152, g: 251, b: 152 },
    NamedColorEntry{ name: "paleturquoise", r: 175, g: 238, b: 238 },
    NamedColorEntry{ name: "palevioletred", r: 219, g: 112, b: 147 },
    NamedColorEntry{ name: "papayawhip", r: 255, g: 239, b: 213 },
    NamedColorEntry{ name: "peachpuff", r: 255, g: 218, b: 185 },
    NamedColorEntry{ name: "peru", r: 205, g: 133, b: 63 },
    NamedColorEntry{ name: "pink", r: 255, g: 192, b: 203 },
    NamedColorEntry{ name: "plum", r: 221, g: 160, b: 221 },
    NamedColorEntry{ name: "powderblue", r: 176, g: 224, b: 230 },
    NamedColorEntry{ name: "purple", r: 128, g: 0, b: 128 },
    NamedColorEntry{ name: "rebeccapurple", r: 102, g: 51, b: 153 },
    NamedColorEntry{ name: "red", r: 255, g: 0, b: 0 },
    NamedColorEntry{ name: "rosybrown", r: 188, g: 143, b: 143 },
    NamedColorEntry{ name: "royalblue", r: 65, g: 105, b: 225 },
    NamedColorEntry{ name: "saddlebrown", r: 139, g: 69, b: 19 },
    NamedColorEntry{ name: "salmon", r: 250, g: 128, b: 114 },
    NamedColorEntry{ name: "sandybrown", r: 244, g: 164, b: 96 },
    NamedColorEntry{ name: "seagreen", r: 46, g: 139, b: 87 },
    NamedColorEntry{ name: "seashell", r: 255, g: 245, b: 238 },
    NamedColorEntry{ name: "sienna", r: 160, g: 82, b: 45 },
    NamedColorEntry{ name: "silver", r: 192, g: 192, b: 192 },
    NamedColorEntry{ name: "skyblue", r: 135, g: 206, b: 235 },
    NamedColorEntry{ name: "slateblue", r: 106, g: 90, b: 205 },
    NamedColorEntry{ name: "slategray", r: 112, g: 128, b: 144 },
    NamedColorEntry{ name: "slategrey", r: 112, g: 128, b: 144 },
    NamedColorEntry{ name: "snow", r: 255, g: 250, b: 250 },
    NamedColorEntry{ name: "springgreen", r: 0, g: 255, b: 127 },
    NamedColorEntry{ name: "steelblue", r: 70, g: 130, b: 180 },
    NamedColorEntry{ name: "tan", r: 210, g: 180, b: 140 },
    NamedColorEntry{ name: "teal", r: 0, g: 128, b: 128 },
    NamedColorEntry{ name: "thistle", r: 216, g: 191, b: 216 },
    NamedColorEntry{ name: "tomato", r: 255, g: 99, b: 71 },
    NamedColorEntry{ name: "turquoise", r: 64, g: 224, b: 208 },
    NamedColorEntry{ name: "violet", r: 238, g: 130, b: 238 },
    NamedColorEntry{ name: "wheat", r: 245, g: 222, b: 179 },
    NamedColorEntry{ name: "white", r: 255, g: 255, b: 255 },
    NamedColorEntry{ name: "whitesmoke", r: 245, g: 245, b: 245 },
    NamedColorEntry{ name: "yellow", r: 255, g: 255, b: 0 },
    NamedColorEntry{ name: "yellowgreen", r: 154, g: 205, b: 50 },
];

pub struct KeywordResult {
    coords: Vec3;
    alpha: f64;
}

/// Case-insensitive lookup for any CSS Color 4 named color or `transparent`.
pub fn lookupKeyword(name: []const u8): KeywordResult? {
    if (name.len < 3 || name.len > 20) return null;
    if (eqIgnoreCase(name, "transparent")) {
        return KeywordResult{ coords: vec3(0.0, 0.0, 0.0), alpha: 0.0 };
    }
    let lo: usize = 0;
    let hi: usize = CSS_KEYWORDS.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const cmp = cmpIgnoreCaseAscii(name, CSS_KEYWORDS[mid].name);
        if (cmp == 0) {
            return KeywordResult{ coords: CSS_KEYWORDS[mid].toSrgb(), alpha: 1.0 };
        } else if (cmp < 0) {
            hi = mid;
        } else {
            lo = mid + 1;
        }
    }
    return null;
}

/// Look up an exact CSS keyword name for an sRGB triple (8-bit quantized).
pub fn findExactKeyword(srgb: Vec3): ([]const u8)? {
    const r_i = @round(srgb[0] * 255.0);
    const g_i = @round(srgb[1] * 255.0);
    const b_i = @round(srgb[2] * 255.0);
    if (r_i < 0.0 || r_i > 255.0 || g_i < 0.0 || g_i > 255.0 || b_i < 0.0 || b_i > 255.0) {
        return null;
    }
    const r: u8 = @intFromFloat(r_i);
    const g: u8 = @intFromFloat(g_i);
    const b: u8 = @intFromFloat(b_i);
    let i: usize = 0;
    while (i < CSS_KEYWORDS.len) : (i += 1) {
        const entry = CSS_KEYWORDS[i];
        if (entry.r == r && entry.g == g && entry.b == b) {
            return entry.name;
        }
    }
    return null;
}

/// Find the closest CSS keyword name in Euclidean sRGB space.
pub fn findNearestKeyword(srgb: Vec3): []const u8 {
    let best_idx: usize = 0;
    let best_dist: f64 = 1e18;
    let i: usize = 0;
    while (i < CSS_KEYWORDS.len) : (i += 1) {
        const c = CSS_KEYWORDS[i].toSrgb();
        const dr = srgb[0] - c[0];
        const dg = srgb[1] - c[1];
        const db = srgb[2] - c[2];
        const d2 = dr * dr + dg * dg + db * db;
        if (d2 < best_dist) {
            best_dist = d2;
            best_idx = i;
        }
    }
    return CSS_KEYWORDS[best_idx].name;
}

/// ASCII case-insensitive lexicographical comparison (-1, 0, +1).
fn cmpIgnoreCaseAscii(a: []const u8, b: []const u8): i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        const ca = if (a[i] >= 'A' && a[i] <= 'Z') a[i] + 32 else a[i];
        const cb = if (b[i] >= 'A' && b[i] <= 'Z') b[i] + 32 else b[i];
        if (ca < cb) return -1;
        if (ca > cb) return 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}
