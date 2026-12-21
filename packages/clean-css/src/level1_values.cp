// clean-css/src/level1_values.cp — Level 1 value, color & property optimizers
// Mirrors lib/optimizer/level-1/value-optimizers/*.js and property-optimizers/*.js
import { isSpace, isAlpha, isDigit, isAlnum, isHexDigit, toLowerByte, strEq, eqIgnoreCase, startsWith, endsWith, trim } from "cap:ascii";
import {
    startsWithIgnoreCase,
    endsWithIgnoreCase,
    containsByte,
    containsSliceIgnoreCase,
    parseFloatStrict,
    formatFloatPrecision,
    hexDigitLower,
    cssHexNibble,
    stripQuotes,
    splitTopLevel,
} from "./utils.cp";
import { CleanCssOptions, RoundingPrecision, PRECISION_OFF } from "./options.cp";
import { Validator, parseNumericPart } from "./validator.cp";
import { WrappedProperty } from "./property_ops.cp";
const std = @import("std");

// ---------------------------------------------------------------------------
// Complete 148-entry W3C CSS4 Named Color -> Hex Table (mirrors shorten-hex.js)
// ---------------------------------------------------------------------------
pub struct ColorNameHex {
    pub name: string,
    pub hex: string,
}

pub const CSS_COLOR_TABLE: [148]ColorNameHex = [
    ColorNameHex{ name: "aliceblue", hex: "#f0f8ff" },
    ColorNameHex{ name: "antiquewhite", hex: "#faebd7" },
    ColorNameHex{ name: "aqua", hex: "#0ff" },
    ColorNameHex{ name: "aquamarine", hex: "#7fffd4" },
    ColorNameHex{ name: "azure", hex: "#f0ffff" },
    ColorNameHex{ name: "beige", hex: "#f5f5dc" },
    ColorNameHex{ name: "bisque", hex: "#ffe4c4" },
    ColorNameHex{ name: "black", hex: "#000" },
    ColorNameHex{ name: "blanchedalmond", hex: "#ffebcd" },
    ColorNameHex{ name: "blue", hex: "#00f" },
    ColorNameHex{ name: "blueviolet", hex: "#8a2be2" },
    ColorNameHex{ name: "brown", hex: "#a52a2a" },
    ColorNameHex{ name: "burlywood", hex: "#deb887" },
    ColorNameHex{ name: "cadetblue", hex: "#5f9ea0" },
    ColorNameHex{ name: "chartreuse", hex: "#7fff00" },
    ColorNameHex{ name: "chocolate", hex: "#d2691e" },
    ColorNameHex{ name: "coral", hex: "#ff7f50" },
    ColorNameHex{ name: "cornflowerblue", hex: "#6495ed" },
    ColorNameHex{ name: "cornsilk", hex: "#fff8dc" },
    ColorNameHex{ name: "crimson", hex: "#dc143c" },
    ColorNameHex{ name: "cyan", hex: "#0ff" },
    ColorNameHex{ name: "darkblue", hex: "#00008b" },
    ColorNameHex{ name: "darkcyan", hex: "#008b8b" },
    ColorNameHex{ name: "darkgoldenrod", hex: "#b8860b" },
    ColorNameHex{ name: "darkgray", hex: "#a9a9a9" },
    ColorNameHex{ name: "darkgreen", hex: "#006400" },
    ColorNameHex{ name: "darkgrey", hex: "#a9a9a9" },
    ColorNameHex{ name: "darkkhaki", hex: "#bdb76b" },
    ColorNameHex{ name: "darkmagenta", hex: "#8b008b" },
    ColorNameHex{ name: "darkolivegreen", hex: "#556b2f" },
    ColorNameHex{ name: "darkorange", hex: "#ff8c00" },
    ColorNameHex{ name: "darkorchid", hex: "#9932cc" },
    ColorNameHex{ name: "darkred", hex: "#8b0000" },
    ColorNameHex{ name: "darksalmon", hex: "#e9967a" },
    ColorNameHex{ name: "darkseagreen", hex: "#8fbc8f" },
    ColorNameHex{ name: "darkslateblue", hex: "#483d8b" },
    ColorNameHex{ name: "darkslategray", hex: "#2f4f4f" },
    ColorNameHex{ name: "darkslategrey", hex: "#2f4f4f" },
    ColorNameHex{ name: "darkturquoise", hex: "#00ced1" },
    ColorNameHex{ name: "darkviolet", hex: "#9400d3" },
    ColorNameHex{ name: "deeppink", hex: "#ff1493" },
    ColorNameHex{ name: "deepskyblue", hex: "#00bfff" },
    ColorNameHex{ name: "dimgray", hex: "#696969" },
    ColorNameHex{ name: "dimgrey", hex: "#696969" },
    ColorNameHex{ name: "dodgerblue", hex: "#1e90ff" },
    ColorNameHex{ name: "firebrick", hex: "#b22222" },
    ColorNameHex{ name: "floralwhite", hex: "#fffaf0" },
    ColorNameHex{ name: "forestgreen", hex: "#228b22" },
    ColorNameHex{ name: "fuchsia", hex: "#f0f" },
    ColorNameHex{ name: "gainsboro", hex: "#dcdcdc" },
    ColorNameHex{ name: "ghostwhite", hex: "#f8f8ff" },
    ColorNameHex{ name: "gold", hex: "#ffd700" },
    ColorNameHex{ name: "goldenrod", hex: "#daa520" },
    ColorNameHex{ name: "gray", hex: "#808080" },
    ColorNameHex{ name: "green", hex: "#008000" },
    ColorNameHex{ name: "greenyellow", hex: "#adff2f" },
    ColorNameHex{ name: "grey", hex: "#808080" },
    ColorNameHex{ name: "honeydew", hex: "#f0fff0" },
    ColorNameHex{ name: "hotpink", hex: "#ff69b4" },
    ColorNameHex{ name: "indianred", hex: "#cd5c5c" },
    ColorNameHex{ name: "indigo", hex: "#4b0082" },
    ColorNameHex{ name: "ivory", hex: "#fffff0" },
    ColorNameHex{ name: "khaki", hex: "#f0e68c" },
    ColorNameHex{ name: "lavender", hex: "#e6e6fa" },
    ColorNameHex{ name: "lavenderblush", hex: "#fff0f5" },
    ColorNameHex{ name: "lawngreen", hex: "#7cfc00" },
    ColorNameHex{ name: "lemonchiffon", hex: "#fffacd" },
    ColorNameHex{ name: "lightblue", hex: "#add8e6" },
    ColorNameHex{ name: "lightcoral", hex: "#f08080" },
    ColorNameHex{ name: "lightcyan", hex: "#e0ffff" },
    ColorNameHex{ name: "lightgoldenrodyellow", hex: "#fafad2" },
    ColorNameHex{ name: "lightgray", hex: "#d3d3d3" },
    ColorNameHex{ name: "lightgreen", hex: "#90ee90" },
    ColorNameHex{ name: "lightgrey", hex: "#d3d3d3" },
    ColorNameHex{ name: "lightpink", hex: "#ffb6c1" },
    ColorNameHex{ name: "lightsalmon", hex: "#ffa07a" },
    ColorNameHex{ name: "lightseagreen", hex: "#20b2aa" },
    ColorNameHex{ name: "lightskyblue", hex: "#87cefa" },
    ColorNameHex{ name: "lightslategray", hex: "#778899" },
    ColorNameHex{ name: "lightslategrey", hex: "#778899" },
    ColorNameHex{ name: "lightsteelblue", hex: "#b0c4de" },
    ColorNameHex{ name: "lightyellow", hex: "#ffffe0" },
    ColorNameHex{ name: "lime", hex: "#0f0" },
    ColorNameHex{ name: "limegreen", hex: "#32cd32" },
    ColorNameHex{ name: "linen", hex: "#faf0e6" },
    ColorNameHex{ name: "magenta", hex: "#ff00ff" },
    ColorNameHex{ name: "maroon", hex: "#800000" },
    ColorNameHex{ name: "mediumaquamarine", hex: "#66cdaa" },
    ColorNameHex{ name: "mediumblue", hex: "#0000cd" },
    ColorNameHex{ name: "mediumorchid", hex: "#ba55d3" },
    ColorNameHex{ name: "mediumpurple", hex: "#9370db" },
    ColorNameHex{ name: "mediumseagreen", hex: "#3cb371" },
    ColorNameHex{ name: "mediumslateblue", hex: "#7b68ee" },
    ColorNameHex{ name: "mediumspringgreen", hex: "#00fa9a" },
    ColorNameHex{ name: "mediumturquoise", hex: "#48d1cc" },
    ColorNameHex{ name: "mediumvioletred", hex: "#c71585" },
    ColorNameHex{ name: "midnightblue", hex: "#191970" },
    ColorNameHex{ name: "mintcream", hex: "#f5fffa" },
    ColorNameHex{ name: "mistyrose", hex: "#ffe4e1" },
    ColorNameHex{ name: "moccasin", hex: "#ffe4b5" },
    ColorNameHex{ name: "navajowhite", hex: "#ffdead" },
    ColorNameHex{ name: "navy", hex: "#000080" },
    ColorNameHex{ name: "oldlace", hex: "#fdf5e6" },
    ColorNameHex{ name: "olive", hex: "#808000" },
    ColorNameHex{ name: "olivedrab", hex: "#6b8e23" },
    ColorNameHex{ name: "orange", hex: "#ffa500" },
    ColorNameHex{ name: "orangered", hex: "#ff4500" },
    ColorNameHex{ name: "orchid", hex: "#da70d6" },
    ColorNameHex{ name: "palegoldenrod", hex: "#eee8aa" },
    ColorNameHex{ name: "palegreen", hex: "#98fb98" },
    ColorNameHex{ name: "paleturquoise", hex: "#afeeee" },
    ColorNameHex{ name: "palevioletred", hex: "#db7093" },
    ColorNameHex{ name: "papayawhip", hex: "#ffefd5" },
    ColorNameHex{ name: "peachpuff", hex: "#ffdab9" },
    ColorNameHex{ name: "peru", hex: "#cd853f" },
    ColorNameHex{ name: "pink", hex: "#ffc0cb" },
    ColorNameHex{ name: "plum", hex: "#dda0dd" },
    ColorNameHex{ name: "powderblue", hex: "#b0e0e6" },
    ColorNameHex{ name: "purple", hex: "#800080" },
    ColorNameHex{ name: "rebeccapurple", hex: "#663399" },
    ColorNameHex{ name: "red", hex: "#f00" },
    ColorNameHex{ name: "rosybrown", hex: "#bc8f8f" },
    ColorNameHex{ name: "royalblue", hex: "#4169e1" },
    ColorNameHex{ name: "saddlebrown", hex: "#8b4513" },
    ColorNameHex{ name: "salmon", hex: "#fa8072" },
    ColorNameHex{ name: "sandybrown", hex: "#f4a460" },
    ColorNameHex{ name: "seagreen", hex: "#2e8b57" },
    ColorNameHex{ name: "seashell", hex: "#fff5ee" },
    ColorNameHex{ name: "sienna", hex: "#a0522d" },
    ColorNameHex{ name: "silver", hex: "#c0c0c0" },
    ColorNameHex{ name: "skyblue", hex: "#87ceeb" },
    ColorNameHex{ name: "slateblue", hex: "#6a5acd" },
    ColorNameHex{ name: "slategray", hex: "#708090" },
    ColorNameHex{ name: "slategrey", hex: "#708090" },
    ColorNameHex{ name: "snow", hex: "#fffafa" },
    ColorNameHex{ name: "springgreen", hex: "#00ff7f" },
    ColorNameHex{ name: "steelblue", hex: "#4682b4" },
    ColorNameHex{ name: "tan", hex: "#d2b48c" },
    ColorNameHex{ name: "teal", hex: "#008080" },
    ColorNameHex{ name: "thistle", hex: "#d8bfd8" },
    ColorNameHex{ name: "tomato", hex: "#ff6347" },
    ColorNameHex{ name: "turquoise", hex: "#40e0d0" },
    ColorNameHex{ name: "violet", hex: "#ee82ee" },
    ColorNameHex{ name: "wheat", hex: "#f5deb3" },
    ColorNameHex{ name: "white", hex: "#fff" },
    ColorNameHex{ name: "whitesmoke", hex: "#f5f5f5" },
    ColorNameHex{ name: "yellow", hex: "#ff0" },
    ColorNameHex{ name: "yellowgreen", hex: "#9acd32" },
];

// ---------------------------------------------------------------------------
// Color shortening helpers (mirrors color/shorten-hex.js, shorten-rgb.js, shorten-hsl.js)
// ---------------------------------------------------------------------------
pub fn shortenRgbChannels(allocator: std.mem.Allocator, r_raw: i32, g_raw: i32, b_raw: i32): string! {
    let r: u8 = if (r_raw < 0) 0 else if (r_raw > 255) 255 else r_raw as u8;
    let g: u8 = if (g_raw < 0) 0 else if (g_raw > 255) 255 else g_raw as u8;
    let b: u8 = if (b_raw < 0) 0 else if (b_raw > 255) 255 else b_raw as u8;

    let buf: [7]u8 = undefined;
    buf[0] = '#';
    buf[1] = hexDigitLower(r >> 4);
    buf[2] = hexDigitLower(r & 0x0F);
    buf[3] = hexDigitLower(g >> 4);
    buf[4] = hexDigitLower(g & 0x0F);
    buf[5] = hexDigitLower(b >> 4);
    buf[6] = hexDigitLower(b & 0x0F);
    return shortenHexAtom(allocator, buf[0..]);
}

fn hslHueToRgbChannel(p: f64, q: f64, t_in: f64): f64 {
    let t = t_in;
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

pub fn shortenHslChannels(allocator: std.mem.Allocator, h_deg: f64, s_pct: f64, l_pct: f64): string! {
    let h_norm = @mod(h_deg, 360.0);
    if (h_norm < 0.0) h_norm += 360.0;
    let h = h_norm / 360.0;
    let s = if (s_pct < 0.0) 0.0 else if (s_pct > 100.0) 1.0 else s_pct / 100.0;
    let l = if (l_pct < 0.0) 0.0 else if (l_pct > 100.0) 1.0 else l_pct / 100.0;

    let r_f: f64 = l;
    let g_f: f64 = l;
    let b_f: f64 = l;
    if (s > 0.0) {
        let q = if (l < 0.5) l * (1.0 + s) else l + s - l * s;
        let p = 2.0 * l - q;
        r_f = hslHueToRgbChannel(p, q, h + 1.0 / 3.0);
        g_f = hslHueToRgbChannel(p, q, h);
        b_f = hslHueToRgbChannel(p, q, h - 1.0 / 3.0);
    }

    let r_i: i32 = @intFromFloat(@round(r_f * 255.0));
    let g_i: i32 = @intFromFloat(@round(g_f * 255.0));
    let b_i: i32 = @intFromFloat(@round(b_f * 255.0));
    return shortenRgbChannels(allocator, r_i, g_i, b_i);
}

pub fn shortenHexAtom(allocator: std.mem.Allocator, value: string): string! {
    // 1. Named color -> shorter hex (e.g. "white" -> "#fff", "black" -> "#000", "yellow" -> "#ff0")
    if (value.len >= 3 && value[0] != '#') {
        let i: usize = 0;
        while (i < CSS_COLOR_TABLE.len) {
            let entry = CSS_COLOR_TABLE[i];
            if (eqIgnoreCase(value, entry.name)) {
                if (entry.hex.len <= entry.name.len) {
                    return unsafe { allocator.dupe(u8, entry.hex) };
                }
                return unsafe { allocator.dupe(u8, entry.name) };
            }
            i += 1;
        }
        return unsafe { allocator.dupe(u8, value) };
    }

    // 2. Hex color: lowercase + 6->3 / 8->4 + hex -> shorter named color (e.g. "#f00" -> "red")
    if (value.len >= 4 && value[0] == '#') {
        let lower_buf: [9]u8 = undefined;
        if (value.len <= 9) {
            let k: usize = 0;
            while (k < value.len) {
                lower_buf[k] = toLowerByte(value[k]);
                k += 1;
            }
            let lower = lower_buf[0..value.len];

            // 6-digit hex -> 3-digit hex if pairs match
            let short_buf: [5]u8 = undefined;
            let cand: string = lower;
            if (lower.len == 7
                && isHexDigit(lower[1]) && isHexDigit(lower[2])
                && isHexDigit(lower[3]) && isHexDigit(lower[4])
                && isHexDigit(lower[5]) && isHexDigit(lower[6])
                && lower[1] == lower[2] && lower[3] == lower[4] && lower[5] == lower[6])
            {
                short_buf[0] = '#';
                short_buf[1] = lower[1];
                short_buf[2] = lower[3];
                short_buf[3] = lower[5];
                cand = short_buf[0..4];
            } else if (lower.len == 9
                && isHexDigit(lower[1]) && isHexDigit(lower[2])
                && isHexDigit(lower[3]) && isHexDigit(lower[4])
                && isHexDigit(lower[5]) && isHexDigit(lower[6])
                && isHexDigit(lower[7]) && isHexDigit(lower[8])
                && lower[1] == lower[2] && lower[3] == lower[4]
                && lower[5] == lower[6] && lower[7] == lower[8])
            {
                short_buf[0] = '#';
                short_buf[1] = lower[1];
                short_buf[2] = lower[3];
                short_buf[3] = lower[5];
                short_buf[4] = lower[7];
                cand = short_buf[0..5];
            }

            // Check if a named color is strictly shorter than cand (e.g. #f00 -> red, #ff0000 -> red, #d2b48c -> tan)
            let j: usize = 0;
            while (j < CSS_COLOR_TABLE.len) {
                let entry = CSS_COLOR_TABLE[j];
                if (strEq(cand, entry.hex) && entry.name.len < cand.len) {
                    return unsafe { allocator.dupe(u8, entry.name) };
                }
                j += 1;
            }
            return unsafe { allocator.dupe(u8, cand) };
        }
    }

    return unsafe { allocator.dupe(u8, value) };
}

// Optimize a full CSS value token for colors (rgb/rgba/hsl/hsla/hex/named)
pub fn optimizeColorValue(
    allocator: std.mem.Allocator,
    prop_name: string,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!options.compatibility.properties.colors) {
        return unsafe { allocator.dupe(u8, value) };
    }

    let t = trim(value);
    if (t.len == 0) return unsafe { allocator.dupe(u8, t) };

    // Handle rgb(...) / rgba(...)
    if (startsWithIgnoreCase(t, "rgb(") && t[t.len - 1] == ')') {
        if (hex := tryShortenRgbCall(allocator, t[4..(t.len - 1)], false, prop_name, options)?) {
            return hex;
        }
    }
    if (startsWithIgnoreCase(t, "rgba(") && t[t.len - 1] == ')') {
        if (hex := tryShortenRgbCall(allocator, t[5..(t.len - 1)], true, prop_name, options)?) {
            return hex;
        }
    }

    // Handle hsl(...) / hsla(...)
    if (startsWithIgnoreCase(t, "hsl(") && t[t.len - 1] == ')') {
        if (hex := tryShortenHslCall(allocator, t[4..(t.len - 1)], false, prop_name, options)?) {
            return hex;
        }
    }
    if (startsWithIgnoreCase(t, "hsla(") && t[t.len - 1] == ')') {
        if (hex := tryShortenHslCall(allocator, t[5..(t.len - 1)], true, prop_name, options)?) {
            return hex;
        }
    }

    // Single hex or named color token
    if (t[0] == '#' || isAllAlpha(t)) {
        return shortenHexAtom(allocator, t);
    }

    return unsafe { allocator.dupe(u8, value) };
}

fn isAllAlpha(s: string): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) {
        if (!isAlpha(s[i])) return false;
        i += 1;
    }
    return true;
}

fn tryShortenRgbCall(
    allocator: std.mem.Allocator,
    inner: string,
    has_alpha: bool,
    prop_name: string,
    options: CleanCssOptions,
): string?! {
    let parts = splitTopLevel(allocator, inner, ',')?;
    defer parts.deinit(allocator);

    let expected: usize = if (has_alpha) 4 else 3;
    if (parts.items.len != expected) return null;

    let p0 = trim(parts.items[0]);
    let p1 = trim(parts.items[1]);
    let p2 = trim(parts.items[2]);
    if (containsByte(p0, '%') || containsByte(p1, '%') || containsByte(p2, '%')) {
        return null;
    }

    let r_f = parseFloatStrict(p0) ?? return null;
    let g_f = parseFloatStrict(p1) ?? return null;
    let b_f = parseFloatStrict(p2) ?? return null;

    if (has_alpha) {
        let a_f = parseFloatStrict(trim(parts.items[3])) ?? return null;
        if (a_f == 0.0 && r_f == 0.0 && g_f == 0.0 && b_f == 0.0) {
            if (options.compatibility.colors.opacity && !containsSliceIgnoreCase(prop_name, "background")) {
                let res = unsafe { allocator.dupe(u8, "transparent") }?;
                return res;
            }
            return null;
        }
        if (a_f >= 1.0) {
            let res = shortenRgbChannels(allocator, @intFromFloat(r_f), @intFromFloat(g_f), @intFromFloat(b_f))?;
            return res;
        }
        return null;
    }

    let res = shortenRgbChannels(allocator, @intFromFloat(r_f), @intFromFloat(g_f), @intFromFloat(b_f))?;
    return res;
}

fn tryShortenHslCall(
    allocator: std.mem.Allocator,
    inner: string,
    has_alpha: bool,
    prop_name: string,
    options: CleanCssOptions,
): string?! {
    let parts = splitTopLevel(allocator, inner, ',')?;
    defer parts.deinit(allocator);

    let expected: usize = if (has_alpha) 4 else 3;
    if (parts.items.len != expected) return null;

    let h_str = trim(parts.items[0]);
    let s_str = trim(parts.items[1]);
    let l_str = trim(parts.items[2]);

    if (endsWith(s_str, "%")) s_str = s_str[0..(s_str.len - 1)];
    if (endsWith(l_str, "%")) l_str = l_str[0..(l_str.len - 1)];

    let h_f = parseFloatStrict(h_str) ?? return null;
    let s_f = parseFloatStrict(s_str) ?? return null;
    let l_f = parseFloatStrict(l_str) ?? return null;

    if (has_alpha) {
        let a_f = parseFloatStrict(trim(parts.items[3])) ?? return null;
        if (a_f == 0.0 && h_f == 0.0 && s_f == 0.0 && l_f == 0.0) {
            if (options.compatibility.colors.opacity && !containsSliceIgnoreCase(prop_name, "background")) {
                let res = unsafe { allocator.dupe(u8, "transparent") }?;
                return res;
            }
            return null;
        }
        if (a_f >= 1.0) {
            let res = shortenHslChannels(allocator, h_f, s_f, l_f)?;
            return res;
        }
        return null;
    }

    let res = shortenHslChannels(allocator, h_f, s_f, l_f)?;
    return res;
}

// ---------------------------------------------------------------------------
// Whitespace optimization inside value tokens (mirrors value-optimizers/whitespace.js)
// ---------------------------------------------------------------------------
pub fn optimizeWhitespaceValue(
    allocator: std.mem.Allocator,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!options.level.level1.remove_whitespace) {
        return unsafe { allocator.dupe(u8, value) };
    }

    // Preserve spaces around + and - inside calc()
    let is_calc = startsWithIgnoreCase(value, "calc(")
        || startsWithIgnoreCase(value, "-webkit-calc(")
        || startsWithIgnoreCase(value, "-moz-calc(");

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    let in_single = false;
    let in_double = false;
    let escaped = false;
    let prev_space = false;
    let i: usize = 0;

    while (i < value.len) {
        let ch = value[i];
        if (escaped) {
            out.append(allocator, ch)?;
            escaped = false;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == '\\') {
            out.append(allocator, ch)?;
            escaped = true;
            prev_space = false;
            i += 1;
            continue;
        }
        if (in_single) {
            out.append(allocator, ch)?;
            if (ch == '\'') in_single = false;
            prev_space = false;
            i += 1;
            continue;
        }
        if (in_double) {
            out.append(allocator, ch)?;
            if (ch == '"') in_double = false;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == '\'') {
            in_single = true;
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }
        if (ch == '"') {
            in_double = true;
            out.append(allocator, ch)?;
            prev_space = false;
            i += 1;
            continue;
        }

        if (isSpace(ch)) {
            if (!prev_space && out.items.len > 0) {
                let prev = out.items[out.items.len - 1];
                // Drop space right after '(' or ','
                if (prev != '(' && prev != ',') {
                    out.append(allocator, ' ')?;
                    prev_space = true;
                }
            }
            i += 1;
            continue;
        }

        // Drop space right before ')' or ','
        if ((ch == ')' || ch == ',') && out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
            * = out.pop();
        }
        if (!is_calc && ch == '/' && out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
            * = out.pop();
        }

        out.append(allocator, ch)?;
        prev_space = false;
        i += 1;
    }

    // Trim trailing space
    while (out.items.len > 0 && out.items[out.items.len - 1] == ' ') {
        * = out.pop();
    }

    return out.toOwnedSlice(allocator);
}

// ---------------------------------------------------------------------------
// Fraction & Precision optimization (mirrors fraction.js & precision.js)
// ---------------------------------------------------------------------------
pub fn optimizeFractionValue(allocator: std.mem.Allocator, value: string): string! {
    let p = parseNumericPart(value);
    if (!p.valid) return unsafe { allocator.dupe(u8, value) };

    let num = p.num_str;
    let unit = p.unit_str;

    // Must contain a decimal point or leading '+' or leading zeros
    let has_dot = containsByte(num, '.');
    let has_plus = num.len > 0 && num[0] == '+';
    let has_leading_zero = (num.len >= 2 && num[0] == '0' && num[1] != '.')
        || (num.len >= 3 && num[0] == '-' && num[1] == '0' && num[2] != '.')
        || (num.len >= 2 && num[0] == '0' && num[1] == '.')
        || (num.len >= 3 && num[0] == '-' && num[1] == '0' && num[2] == '.');

    if (!has_dot && !has_plus && !has_leading_zero) {
        return unsafe { allocator.dupe(u8, value) };
    }

    let neg = num[0] == '-';
    let start: usize = if (num[0] == '-' || num[0] == '+') 1 else 0;
    let body = num[start..];

    // Strip leading zeros before integer part
    let nz: usize = 0;
    while (nz < body.len && body[nz] == '0') {
        nz += 1;
    }
    let trimmed_body = body[nz..];

    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(allocator);

    if (has_dot) {
        // Trim trailing zeros after decimal point
        let end = trimmed_body.len;
        while (end > 0 && trimmed_body[end - 1] == '0') {
            end -= 1;
        }
        if (end > 0 && trimmed_body[end - 1] == '.') {
            end -= 1;
        }
        let clean = trimmed_body[0..end];
        if (clean.len == 0) {
            out.append(allocator, '0')?;
        } else {
            if (neg) out.append(allocator, '-')?;
            out.appendSlice(allocator, clean)?;
        }
    } else {
        if (trimmed_body.len == 0) {
            out.append(allocator, '0')?;
        } else {
            if (neg) out.append(allocator, '-')?;
            out.appendSlice(allocator, trimmed_body)?;
        }
    }

    out.appendSlice(allocator, unit)?;
    return out.toOwnedSlice(allocator);
}

pub fn optimizePrecisionValue(
    allocator: std.mem.Allocator,
    value: string,
    rp: RoundingPrecision,
): string! {
    if (!rp.isEnabled()) return unsafe { allocator.dupe(u8, value) };
    let p = parseNumericPart(value);
    if (!p.valid || !containsByte(p.num_str, '.')) return unsafe { allocator.dupe(u8, value) };

    let prec = rp.forUnit(p.unit_str);
    if (prec == PRECISION_OFF) return unsafe { allocator.dupe(u8, value) };

    let num_f = parseFloatStrict(p.num_str) ?? return unsafe { allocator.dupe(u8, value) };
    let formatted = formatFloatPrecision(allocator, num_f, prec)?;
    defer { unsafe { allocator.free(formatted); } }

    return std.fmt.allocPrint(allocator, "{s}{s}", .{ formatted, p.unit_str });
}

// ---------------------------------------------------------------------------
// Zero & Unit optimization (mirrors zero.js, unit.js, time.js, degrees.js)
// ---------------------------------------------------------------------------
pub fn optimizeZeroValue(
    allocator: std.mem.Allocator,
    prop_name: string,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!options.level.level1.replace_zero_units || !options.compatibility.properties.zero_units) {
        return unsafe { allocator.dupe(u8, value) };
    }

    let p = parseNumericPart(value);
    if (!p.valid) return unsafe { allocator.dupe(u8, value) };

    let num_f = parseFloatStrict(p.num_str) ?? return unsafe { allocator.dupe(u8, value) };
    if (num_f != 0.0) return unsafe { allocator.dupe(u8, value) };

    // -0 -> 0
    if (p.unit_str.len == 0) {
        return unsafe { allocator.dupe(u8, "0") };
    }

    // Preserve 0% for flex, flex-basis, opacity, and color/gradient properties
    if (strEq(p.unit_str, "%")) {
        if (strEq(prop_name, "flex") || strEq(prop_name, "flex-basis")
            || strEq(prop_name, "height") || strEq(prop_name, "min-height")
            || strEq(prop_name, "max-height") || strEq(prop_name, "width")
            || strEq(prop_name, "min-width") || strEq(prop_name, "max-width"))
        {
            return unsafe { allocator.dupe(u8, "0%") };
        }
        return unsafe { allocator.dupe(u8, "0") };
    }

    // Preserve 0s / 0ms in animation/transition duration/delay
    if (eqIgnoreCase(p.unit_str, "s") || eqIgnoreCase(p.unit_str, "ms")) {
        if (startsWithIgnoreCase(prop_name, "animation") || startsWithIgnoreCase(prop_name, "transition")) {
            return unsafe { allocator.dupe(u8, "0s") };
        }
    }

    // Standard length/angle units: 0px, 0em, 0rem, 0pt, 0pc, 0in, 0cm, 0mm, 0vh, 0vw, 0deg -> 0
    if (eqIgnoreCase(p.unit_str, "px") || eqIgnoreCase(p.unit_str, "em")
        || eqIgnoreCase(p.unit_str, "rem") || eqIgnoreCase(p.unit_str, "ex")
        || eqIgnoreCase(p.unit_str, "ch") || eqIgnoreCase(p.unit_str, "cm")
        || eqIgnoreCase(p.unit_str, "mm") || eqIgnoreCase(p.unit_str, "in")
        || eqIgnoreCase(p.unit_str, "pt") || eqIgnoreCase(p.unit_str, "pc")
        || eqIgnoreCase(p.unit_str, "vh") || eqIgnoreCase(p.unit_str, "vw")
        || eqIgnoreCase(p.unit_str, "vmin") || eqIgnoreCase(p.unit_str, "vmax")
        || eqIgnoreCase(p.unit_str, "deg") || eqIgnoreCase(p.unit_str, "rad")
        || eqIgnoreCase(p.unit_str, "grad") || eqIgnoreCase(p.unit_str, "turn"))
    {
        return unsafe { allocator.dupe(u8, "0") };
    }

    return unsafe { allocator.dupe(u8, value) };
}

pub fn optimizeTimeValue(
    allocator: std.mem.Allocator,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!options.level.level1.replace_time_units) {
        return unsafe { allocator.dupe(u8, value) };
    }
    let p = parseNumericPart(value);
    if (!p.valid) return unsafe { allocator.dupe(u8, value) };

    if (eqIgnoreCase(p.unit_str, "ms")) {
        let ms = parseFloatStrict(p.num_str) ?? return unsafe { allocator.dupe(u8, value) };
        if (ms == 0.0) return unsafe { allocator.dupe(u8, "0s") };
        let secs = ms / 1000.0;
        let sec_num = formatFloatPrecision(allocator, secs, 4)?;
        defer { unsafe { allocator.free(sec_num); } }
        let cand = std.fmt.allocPrint(allocator, "{s}s", .{sec_num})?;
        if (cand.len <= value.len) {
            return cand;
        }
        unsafe { allocator.free(cand); }
    } else if (eqIgnoreCase(p.unit_str, "s")) {
        let s = parseFloatStrict(p.num_str) ?? return unsafe { allocator.dupe(u8, value) };
        if (s == 0.0) return unsafe { allocator.dupe(u8, "0s") };
        let ms = s * 1000.0;
        let ms_num = formatFloatPrecision(allocator, ms, 2)?;
        defer { unsafe { allocator.free(ms_num); } }
        let cand = std.fmt.allocPrint(allocator, "{s}ms", .{ms_num})?;
        if (cand.len < value.len) {
            return cand;
        }
        unsafe { allocator.free(cand); }
    }
    return unsafe { allocator.dupe(u8, value) };
}

pub fn optimizeDegreesValue(allocator: std.mem.Allocator, value: string): string! {
    let p = parseNumericPart(value);
    if (!p.valid || !eqIgnoreCase(p.unit_str, "deg")) return unsafe { allocator.dupe(u8, value) };
    let deg = parseFloatStrict(p.num_str) ?? return unsafe { allocator.dupe(u8, value) };
    if (deg == 360.0 || deg == -360.0 || deg == 0.0) {
        return unsafe { allocator.dupe(u8, "0") };
    }
    return unsafe { allocator.dupe(u8, value) };
}

pub fn optimizeShorterLengthUnit(
    allocator: std.mem.Allocator,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!options.compatibility.properties.shorter_length_units) {
        return unsafe { allocator.dupe(u8, value) };
    }
    let p = parseNumericPart(value);
    if (!p.valid || !eqIgnoreCase(p.unit_str, "px")) return unsafe { allocator.dupe(u8, value) };
    let px = parseFloatStrict(p.num_str) ?? return unsafe { allocator.dupe(u8, value) };
    if (px == 0.0) return unsafe { allocator.dupe(u8, value) };

    // 96px = 1in, 16px = 1pc, 4px = 3pt
    let inches = px / 96.0;
    if (inches == @floor(inches) && options.compatibility.units.inch) {
        let s = formatFloatPrecision(allocator, inches, 0)?;
        defer { unsafe { allocator.free(s); } }
        let cand = std.fmt.allocPrint(allocator, "{s}in", .{s})?;
        if (cand.len < value.len) return cand;
        unsafe { allocator.free(cand); }
    }
    let picas = px / 16.0;
    if (picas == @floor(picas) && options.compatibility.units.pc) {
        let s = formatFloatPrecision(allocator, picas, 0)?;
        defer { unsafe { allocator.free(s); } }
        let cand = std.fmt.allocPrint(allocator, "{s}pc", .{s})?;
        if (cand.len < value.len) return cand;
        unsafe { allocator.free(cand); }
    }
    return unsafe { allocator.dupe(u8, value) };
}

// ---------------------------------------------------------------------------
// URL & Quote optimization (mirrors url-prefix.js, url-quotes.js, url-whitespace.js, text-quotes.js)
// ---------------------------------------------------------------------------
pub fn optimizeUrlValue(
    allocator: std.mem.Allocator,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!startsWithIgnoreCase(value, "url(") || value[value.len - 1] != ')') {
        return unsafe { allocator.dupe(u8, value) };
    }
    if (!options.level.level1.normalize_urls) {
        return unsafe { allocator.dupe(u8, value) };
    }

    let inner = trim(value[4..(value.len - 1)]);
    let unquoted = trim(stripQuotes(inner));

    // Decide whether quotes can be safely removed
    let can_unquote = options.level.level1.remove_quotes
        && !startsWithIgnoreCase(unquoted, "data:")
        && isSafeUnquotedUrl(unquoted);

    if (can_unquote) {
        return std.fmt.allocPrint(allocator, "url({s})", .{unquoted});
    }

    if (inner.len >= 2 && (inner[0] == '"' || inner[0] == '\'')) {
        return std.fmt.allocPrint(allocator, "url({s})", .{inner});
    }
    return std.fmt.allocPrint(allocator, "url({s})", .{unquoted});
}

fn isSafeUnquotedUrl(s: string): bool {
    if (s.len == 0) return false;
    let i: usize = 0;
    while (i < s.len) {
        let ch = s[i];
        if (isSpace(ch) || ch == '(' || ch == ')' || ch == '\'' || ch == '"' || ch == '\\') {
            return false;
        }
        i += 1;
    }
    return true;
}

pub fn optimizeTextQuotesValue(
    allocator: std.mem.Allocator,
    prop_name: string,
    value: string,
    options: CleanCssOptions,
): string! {
    if (!options.level.level1.remove_quotes) {
        return unsafe { allocator.dupe(u8, value) };
    }
    if (!strEq(prop_name, "font-family") && !strEq(prop_name, "animation")
        && !strEq(prop_name, "animation-name") && !strEq(prop_name, "font"))
    {
        return unsafe { allocator.dupe(u8, value) };
    }
    if (value.len >= 2 && ((value[0] == '"' && value[value.len - 1] == '"')
        || (value[0] == '\'' && value[value.len - 1] == '\'')))
    {
        let inner = value[1..(value.len - 1)];
        if (isSafeUnquotedIdent(inner)) {
            return unsafe { allocator.dupe(u8, inner) };
        }
    }
    return unsafe { allocator.dupe(u8, value) };
}

fn isSafeUnquotedIdent(s: string): bool {
    if (s.len == 0) return false;
    if (isDigit(s[0])) return false;
    let i: usize = 0;
    while (i < s.len) {
        let ch = s[i];
        if (!isAlnum(ch) && ch != '-' && ch != '_') return false;
        i += 1;
    }
    return true;
}

// ---------------------------------------------------------------------------
// Full Level 1 value pipeline on a single value string
// ---------------------------------------------------------------------------
pub fn optimizeSingleValue(
    allocator: std.mem.Allocator,
    prop_name: string,
    raw_value: string,
    options: CleanCssOptions,
): string! {
    let cur = optimizeWhitespaceValue(allocator, raw_value, options)?;

    let next1 = optimizeUrlValue(allocator, cur, options)?;
    unsafe { allocator.free(cur); }
    cur = next1;

    let next2 = optimizeTextQuotesValue(allocator, prop_name, cur, options)?;
    unsafe { allocator.free(cur); }
    cur = next2;

    let next3 = optimizePrecisionValue(allocator, cur, options.level.level1.rounding_precision)?;
    unsafe { allocator.free(cur); }
    cur = next3;

    let next4 = optimizeFractionValue(allocator, cur)?;
    unsafe { allocator.free(cur); }
    cur = next4;

    let next5 = optimizeTimeValue(allocator, cur, options)?;
    unsafe { allocator.free(cur); }
    cur = next5;

    let next6 = optimizeDegreesValue(allocator, cur)?;
    unsafe { allocator.free(cur); }
    cur = next6;

    let next7 = optimizeZeroValue(allocator, prop_name, cur, options)?;
    unsafe { allocator.free(cur); }
    cur = next7;

    let next8 = optimizeShorterLengthUnit(allocator, cur, options)?;
    unsafe { allocator.free(cur); }
    cur = next8;

    let next9 = optimizeColorValue(allocator, prop_name, cur, options)?;
    unsafe { allocator.free(cur); }
    cur = next9;

    return cur;
}

// ---------------------------------------------------------------------------
// Level 1 Property Optimizers (mirrors lib/optimizer/level-1/property-optimizers/*.js)
// ---------------------------------------------------------------------------
pub fn optimizeLevel1Property(
    allocator: std.mem.Allocator,
    prop: *WrappedProperty,
    options: CleanCssOptions,
)! {
    let l1 = options.level.level1;

    // 1. font-weight: normal -> 400, bold -> 700
    if (l1.optimize_font_weight && strEq(prop.name, "font-weight") && prop.values.items.len == 1) {
        if (eqIgnoreCase(prop.values.items[0], "normal")) {
            prop.setSingleValue(allocator, "400")?;
        } else if (eqIgnoreCase(prop.values.items[0], "bold")) {
            prop.setSingleValue(allocator, "700")?;
        }
    }

    // 2. background: none / transparent -> 0 0
    if (l1.optimize_background && strEq(prop.name, "background") && prop.values.items.len == 1) {
        if (eqIgnoreCase(prop.values.items[0], "none") || eqIgnoreCase(prop.values.items[0], "transparent")) {
            prop.setSingleValue(allocator, "0 0")?;
        }
    }

    // 3. outline: none -> 0
    if (l1.optimize_outline && strEq(prop.name, "outline") && prop.values.items.len == 1) {
        if (eqIgnoreCase(prop.values.items[0], "none")) {
            prop.setSingleValue(allocator, "0")?;
        }
    }

    // 4. padding: remove negative paddings & collapse 4-value shorthands
    if (strEq(prop.name, "padding") || startsWith(prop.name, "padding-")) {
        if (l1.remove_negative_paddings) {
            let i: usize = 0;
            while (i < prop.values.items.len) {
                if (prop.values.items[i].len > 1 && prop.values.items[i][0] == '-') {
                    prop.unused = true;
                    return;
                }
                i += 1;
            }
        }
        if (strEq(prop.name, "padding") && l1.replace_multiple_zeros) {
            collapseFourValuesInPlace(allocator, *prop.values)?;
        }
    }

    // 5. margin: collapse 4-value shorthands (e.g. "0 0 0 0" -> "0", "10px 5px 10px 5px" -> "10px 5px")
    if (strEq(prop.name, "margin") && l1.replace_multiple_zeros) {
        collapseFourValuesInPlace(allocator, *prop.values)?;
    }

    // 6. border-width / border-color / border-style: collapse 4-value shorthands
    if ((strEq(prop.name, "border-width") || strEq(prop.name, "border-color") || strEq(prop.name, "border-style"))
        && l1.replace_multiple_zeros)
    {
        collapseFourValuesInPlace(allocator, *prop.values)?;
    }

    // 7. border-radius: collapse 4-value shorthand (and elliptical h / v)
    if (l1.optimize_border_radius && (strEq(prop.name, "border-radius")
        || strEq(prop.name, "-webkit-border-radius") || strEq(prop.name, "-moz-border-radius")))
    {
        optimizeBorderRadiusValues(allocator, *prop.values)?;
    }

    // 8. box-shadow: collapse redundant trailing zeros (e.g. 0 0 0 0 -> 0 0)
    if (strEq(prop.name, "box-shadow") && l1.replace_multiple_zeros) {
        if (prop.values.items.len == 4
            && strEq(prop.values.items[0], "0") && strEq(prop.values.items[1], "0")
            && strEq(prop.values.items[2], "0") && strEq(prop.values.items[3], "0"))
        {
            unsafe { allocator.free(prop.values.items[3]); }
            unsafe { allocator.free(prop.values.items[2]); }
            prop.values.shrinkRetainingCapacity(2);
        }
    }

    // 9. filter: alpha(opacity=...) cleanup
    if (l1.optimize_filter && (strEq(prop.name, "filter") || strEq(prop.name, "-ms-filter"))) {
        if (prop.values.items.len == 1 && startsWithIgnoreCase(prop.values.items[0], "progid:DXImageTransform.Microsoft.Alpha(Opacity=")) {
            let v = prop.values.items[0];
            let prefix_len: usize = 48;
            if (v.len > prefix_len) {
                let short_alpha = std.fmt.allocPrint(allocator, "alpha(opacity={s}", .{v[prefix_len..]})?;
                defer { unsafe { allocator.free(short_alpha); } }
                prop.setSingleValue(allocator, short_alpha)?;
            }
        }
    }
}

pub fn collapseFourValuesInPlace(allocator: std.mem.Allocator, values: *std.ArrayList(string))! {
    let n = values.items.len;
    if (n < 2 || n > 4) return;

    if (n == 4) {
        // top right bottom left: if right == left -> drop left
        if (strEq(values.items[1], values.items[3])) {
            unsafe { allocator.free(values.items[3]); }
            values.shrinkRetainingCapacity(3);
            n = 3;
        }
    }
    if (n == 3) {
        // top right bottom: if top == bottom -> drop bottom
        if (strEq(values.items[0], values.items[2])) {
            unsafe { allocator.free(values.items[2]); }
            values.shrinkRetainingCapacity(2);
            n = 2;
        }
    }
    if (n == 2) {
        // top right: if top == right -> drop right
        if (strEq(values.items[0], values.items[1])) {
            unsafe { allocator.free(values.items[1]); }
            values.shrinkRetainingCapacity(1);
        }
    }
}

fn optimizeBorderRadiusValues(allocator: std.mem.Allocator, values: *std.ArrayList(string))! {
    let slash_idx: usize? = null;
    let i: usize = 0;
    while (i < values.items.len) {
        if (strEq(values.items[i], "/")) {
            slash_idx = i;
            break;
        }
        i += 1;
    }

    if (slash_idx == null) {
        collapseFourValuesInPlace(allocator, values)?;
        return;
    }

    let s = slash_idx.?;
    let left = std.ArrayList(string).empty;
    defer {
        let li: usize = 0;
        while (li < left.items.len) {
            unsafe { allocator.free(left.items[li]); }
            li += 1;
        }
        left.deinit(allocator);
    }
    let right = std.ArrayList(string).empty;
    defer {
        let ri: usize = 0;
        while (ri < right.items.len) {
            unsafe { allocator.free(right.items[ri]); }
            ri += 1;
        }
        right.deinit(allocator);
    }

    let a: usize = 0;
    while (a < s) {
        left.append(allocator, unsafe { allocator.dupe(u8, values.items[a]) }?)?;
        a += 1;
    }
    let b = s + 1;
    while (b < values.items.len) {
        right.append(allocator, unsafe { allocator.dupe(u8, values.items[b]) }?)?;
        b += 1;
    }

    collapseFourValuesInPlace(allocator, *left)?;
    collapseFourValuesInPlace(allocator, *right)?;

    // Check if left and right are identical -> drop "/ right"
    let identical = left.items.len == right.items.len;
    if (identical) {
        let k: usize = 0;
        while (k < left.items.len) {
            if (!strEq(left.items[k], right.items[k])) {
                identical = false;
                break;
            }
            k += 1;
        }
    }

    // Rebuild values
    let old_i: usize = 0;
    while (old_i < values.items.len) {
        unsafe { allocator.free(values.items[old_i]); }
        old_i += 1;
    }
    values.clearRetainingCapacity();

    let li2: usize = 0;
    while (li2 < left.items.len) {
        values.append(allocator, unsafe { allocator.dupe(u8, left.items[li2]) }?)?;
        li2 += 1;
    }
    if (!identical) {
        values.append(allocator, unsafe { allocator.dupe(u8, "/") }?)?;
        let ri2: usize = 0;
        while (ri2 < right.items.len) {
            values.append(allocator, unsafe { allocator.dupe(u8, right.items[ri2]) }?)?;
            ri2 += 1;
        }
    }
}
