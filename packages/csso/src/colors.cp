import { trim, strEq, eqIgnoreCase } from "cap:ascii";
import { toLowerAlloc } from "./ast.cp";
const std = @import("std");

pub struct W3cColor {
    pub name: []const u8,
    pub hex6: []const u8,
    pub hex3: []const u8,
}

pub const ALL_W3C_COLORS: [148]W3cColor = .{
    W3cColor{ .name = "aliceblue", .hex6 = "#f0f8ff", .hex3 = "" },
    W3cColor{ .name = "antiquewhite", .hex6 = "#faebd7", .hex3 = "" },
    W3cColor{ .name = "aqua", .hex6 = "#00ffff", .hex3 = "#0ff" },
    W3cColor{ .name = "aquamarine", .hex6 = "#7fffd4", .hex3 = "" },
    W3cColor{ .name = "azure", .hex6 = "#f0ffff", .hex3 = "" },
    W3cColor{ .name = "beige", .hex6 = "#f5f5dc", .hex3 = "" },
    W3cColor{ .name = "bisque", .hex6 = "#ffe4c4", .hex3 = "" },
    W3cColor{ .name = "black", .hex6 = "#000000", .hex3 = "#000" },
    W3cColor{ .name = "blanchedalmond", .hex6 = "#ffebcd", .hex3 = "" },
    W3cColor{ .name = "blue", .hex6 = "#0000ff", .hex3 = "#00f" },
    W3cColor{ .name = "blueviolet", .hex6 = "#8a2be2", .hex3 = "" },
    W3cColor{ .name = "brown", .hex6 = "#a52a2a", .hex3 = "" },
    W3cColor{ .name = "burlywood", .hex6 = "#deb887", .hex3 = "" },
    W3cColor{ .name = "cadetblue", .hex6 = "#5f9ea0", .hex3 = "" },
    W3cColor{ .name = "chartreuse", .hex6 = "#7fff00", .hex3 = "" },
    W3cColor{ .name = "chocolate", .hex6 = "#d2691e", .hex3 = "" },
    W3cColor{ .name = "coral", .hex6 = "#ff7f50", .hex3 = "" },
    W3cColor{ .name = "cornflowerblue", .hex6 = "#6495ed", .hex3 = "" },
    W3cColor{ .name = "cornsilk", .hex6 = "#fff8dc", .hex3 = "" },
    W3cColor{ .name = "crimson", .hex6 = "#dc143c", .hex3 = "" },
    W3cColor{ .name = "cyan", .hex6 = "#00ffff", .hex3 = "#0ff" },
    W3cColor{ .name = "darkblue", .hex6 = "#00008b", .hex3 = "" },
    W3cColor{ .name = "darkcyan", .hex6 = "#008b8b", .hex3 = "" },
    W3cColor{ .name = "darkgoldenrod", .hex6 = "#b8860b", .hex3 = "" },
    W3cColor{ .name = "darkgray", .hex6 = "#a9a9a9", .hex3 = "" },
    W3cColor{ .name = "darkgreen", .hex6 = "#006400", .hex3 = "" },
    W3cColor{ .name = "darkgrey", .hex6 = "#a9a9a9", .hex3 = "" },
    W3cColor{ .name = "darkkhaki", .hex6 = "#bdb76b", .hex3 = "" },
    W3cColor{ .name = "darkmagenta", .hex6 = "#8b008b", .hex3 = "" },
    W3cColor{ .name = "darkolivegreen", .hex6 = "#556b2f", .hex3 = "" },
    W3cColor{ .name = "darkorange", .hex6 = "#ff8c00", .hex3 = "" },
    W3cColor{ .name = "darkorchid", .hex6 = "#9932cc", .hex3 = "" },
    W3cColor{ .name = "darkred", .hex6 = "#8b0000", .hex3 = "" },
    W3cColor{ .name = "darksalmon", .hex6 = "#e9967a", .hex3 = "" },
    W3cColor{ .name = "darkseagreen", .hex6 = "#8fbc8f", .hex3 = "" },
    W3cColor{ .name = "darkslateblue", .hex6 = "#483d8b", .hex3 = "" },
    W3cColor{ .name = "darkslategray", .hex6 = "#2f4f4f", .hex3 = "" },
    W3cColor{ .name = "darkslategrey", .hex6 = "#2f4f4f", .hex3 = "" },
    W3cColor{ .name = "darkturquoise", .hex6 = "#00ced1", .hex3 = "" },
    W3cColor{ .name = "darkviolet", .hex6 = "#9400d3", .hex3 = "" },
    W3cColor{ .name = "deeppink", .hex6 = "#ff1493", .hex3 = "" },
    W3cColor{ .name = "deepskyblue", .hex6 = "#00bfff", .hex3 = "" },
    W3cColor{ .name = "dimgray", .hex6 = "#696969", .hex3 = "" },
    W3cColor{ .name = "dimgrey", .hex6 = "#696969", .hex3 = "" },
    W3cColor{ .name = "dodgerblue", .hex6 = "#1e90ff", .hex3 = "" },
    W3cColor{ .name = "firebrick", .hex6 = "#b22222", .hex3 = "" },
    W3cColor{ .name = "floralwhite", .hex6 = "#fffaf0", .hex3 = "" },
    W3cColor{ .name = "forestgreen", .hex6 = "#228b22", .hex3 = "" },
    W3cColor{ .name = "fuchsia", .hex6 = "#ff00ff", .hex3 = "#f0f" },
    W3cColor{ .name = "gainsboro", .hex6 = "#dcdcdc", .hex3 = "" },
    W3cColor{ .name = "ghostwhite", .hex6 = "#f8f8ff", .hex3 = "" },
    W3cColor{ .name = "gold", .hex6 = "#ffd700", .hex3 = "" },
    W3cColor{ .name = "goldenrod", .hex6 = "#daa520", .hex3 = "" },
    W3cColor{ .name = "gray", .hex6 = "#808080", .hex3 = "" },
    W3cColor{ .name = "green", .hex6 = "#008000", .hex3 = "" },
    W3cColor{ .name = "greenyellow", .hex6 = "#adff2f", .hex3 = "" },
    W3cColor{ .name = "grey", .hex6 = "#808080", .hex3 = "" },
    W3cColor{ .name = "honeydew", .hex6 = "#f0fff0", .hex3 = "" },
    W3cColor{ .name = "hotpink", .hex6 = "#ff69b4", .hex3 = "" },
    W3cColor{ .name = "indianred", .hex6 = "#cd5c5c", .hex3 = "" },
    W3cColor{ .name = "indigo", .hex6 = "#4b0082", .hex3 = "" },
    W3cColor{ .name = "ivory", .hex6 = "#fffff0", .hex3 = "" },
    W3cColor{ .name = "khaki", .hex6 = "#f0e68c", .hex3 = "" },
    W3cColor{ .name = "lavender", .hex6 = "#e6e6fa", .hex3 = "" },
    W3cColor{ .name = "lavenderblush", .hex6 = "#fff0f5", .hex3 = "" },
    W3cColor{ .name = "lawngreen", .hex6 = "#7cfc00", .hex3 = "" },
    W3cColor{ .name = "lemonchiffon", .hex6 = "#fffacd", .hex3 = "" },
    W3cColor{ .name = "lightblue", .hex6 = "#add8e6", .hex3 = "" },
    W3cColor{ .name = "lightcoral", .hex6 = "#f08080", .hex3 = "" },
    W3cColor{ .name = "lightcyan", .hex6 = "#e0ffff", .hex3 = "" },
    W3cColor{ .name = "lightgoldenrodyellow", .hex6 = "#fafad2", .hex3 = "" },
    W3cColor{ .name = "lightgray", .hex6 = "#d3d3d3", .hex3 = "" },
    W3cColor{ .name = "lightgreen", .hex6 = "#90ee90", .hex3 = "" },
    W3cColor{ .name = "lightgrey", .hex6 = "#d3d3d3", .hex3 = "" },
    W3cColor{ .name = "lightpink", .hex6 = "#ffb6c1", .hex3 = "" },
    W3cColor{ .name = "lightsalmon", .hex6 = "#ffa07a", .hex3 = "" },
    W3cColor{ .name = "lightseagreen", .hex6 = "#20b2aa", .hex3 = "" },
    W3cColor{ .name = "lightskyblue", .hex6 = "#87cefa", .hex3 = "" },
    W3cColor{ .name = "lightslategray", .hex6 = "#778899", .hex3 = "#789" },
    W3cColor{ .name = "lightslategrey", .hex6 = "#778899", .hex3 = "#789" },
    W3cColor{ .name = "lightsteelblue", .hex6 = "#b0c4de", .hex3 = "" },
    W3cColor{ .name = "lightyellow", .hex6 = "#ffffe0", .hex3 = "" },
    W3cColor{ .name = "lime", .hex6 = "#00ff00", .hex3 = "#0f0" },
    W3cColor{ .name = "limegreen", .hex6 = "#32cd32", .hex3 = "" },
    W3cColor{ .name = "linen", .hex6 = "#faf0e6", .hex3 = "" },
    W3cColor{ .name = "magenta", .hex6 = "#ff00ff", .hex3 = "#f0f" },
    W3cColor{ .name = "maroon", .hex6 = "#800000", .hex3 = "" },
    W3cColor{ .name = "mediumaquamarine", .hex6 = "#66cdaa", .hex3 = "" },
    W3cColor{ .name = "mediumblue", .hex6 = "#0000cd", .hex3 = "" },
    W3cColor{ .name = "mediumorchid", .hex6 = "#ba55d3", .hex3 = "" },
    W3cColor{ .name = "mediumpurple", .hex6 = "#9370db", .hex3 = "" },
    W3cColor{ .name = "mediumseagreen", .hex6 = "#3cb371", .hex3 = "" },
    W3cColor{ .name = "mediumslateblue", .hex6 = "#7b68ee", .hex3 = "" },
    W3cColor{ .name = "mediumspringgreen", .hex6 = "#00fa9a", .hex3 = "" },
    W3cColor{ .name = "mediumturquoise", .hex6 = "#48d1cc", .hex3 = "" },
    W3cColor{ .name = "mediumvioletred", .hex6 = "#c71585", .hex3 = "" },
    W3cColor{ .name = "midnightblue", .hex6 = "#191970", .hex3 = "" },
    W3cColor{ .name = "mintcream", .hex6 = "#f5fffa", .hex3 = "" },
    W3cColor{ .name = "mistyrose", .hex6 = "#ffe4e1", .hex3 = "" },
    W3cColor{ .name = "moccasin", .hex6 = "#ffe4b5", .hex3 = "" },
    W3cColor{ .name = "navajowhite", .hex6 = "#ffdead", .hex3 = "" },
    W3cColor{ .name = "navy", .hex6 = "#000080", .hex3 = "" },
    W3cColor{ .name = "oldlace", .hex6 = "#fdf5e6", .hex3 = "" },
    W3cColor{ .name = "olive", .hex6 = "#808000", .hex3 = "" },
    W3cColor{ .name = "olivedrab", .hex6 = "#6b8e23", .hex3 = "" },
    W3cColor{ .name = "orange", .hex6 = "#ffa500", .hex3 = "" },
    W3cColor{ .name = "orangered", .hex6 = "#ff4500", .hex3 = "" },
    W3cColor{ .name = "orchid", .hex6 = "#da70d6", .hex3 = "" },
    W3cColor{ .name = "palegoldenrod", .hex6 = "#eee8aa", .hex3 = "" },
    W3cColor{ .name = "palegreen", .hex6 = "#98fb98", .hex3 = "" },
    W3cColor{ .name = "paleturquoise", .hex6 = "#afeeee", .hex3 = "" },
    W3cColor{ .name = "palevioletred", .hex6 = "#db7093", .hex3 = "" },
    W3cColor{ .name = "papayawhip", .hex6 = "#ffefd5", .hex3 = "" },
    W3cColor{ .name = "peachpuff", .hex6 = "#ffdab9", .hex3 = "" },
    W3cColor{ .name = "peru", .hex6 = "#cd853f", .hex3 = "" },
    W3cColor{ .name = "pink", .hex6 = "#ffc0cb", .hex3 = "" },
    W3cColor{ .name = "plum", .hex6 = "#dda0dd", .hex3 = "" },
    W3cColor{ .name = "powderblue", .hex6 = "#b0e0e6", .hex3 = "" },
    W3cColor{ .name = "purple", .hex6 = "#800080", .hex3 = "" },
    W3cColor{ .name = "rebeccapurple", .hex6 = "#663399", .hex3 = "#639" },
    W3cColor{ .name = "red", .hex6 = "#ff0000", .hex3 = "#f00" },
    W3cColor{ .name = "rosybrown", .hex6 = "#bc8f8f", .hex3 = "" },
    W3cColor{ .name = "royalblue", .hex6 = "#4169e1", .hex3 = "" },
    W3cColor{ .name = "saddlebrown", .hex6 = "#8b4513", .hex3 = "" },
    W3cColor{ .name = "salmon", .hex6 = "#fa8072", .hex3 = "" },
    W3cColor{ .name = "sandybrown", .hex6 = "#f4a460", .hex3 = "" },
    W3cColor{ .name = "seagreen", .hex6 = "#2e8b57", .hex3 = "" },
    W3cColor{ .name = "seashell", .hex6 = "#fff5ee", .hex3 = "" },
    W3cColor{ .name = "sienna", .hex6 = "#a0522d", .hex3 = "" },
    W3cColor{ .name = "silver", .hex6 = "#c0c0c0", .hex3 = "" },
    W3cColor{ .name = "skyblue", .hex6 = "#87ceeb", .hex3 = "" },
    W3cColor{ .name = "slateblue", .hex6 = "#6a5acd", .hex3 = "" },
    W3cColor{ .name = "slategray", .hex6 = "#708090", .hex3 = "" },
    W3cColor{ .name = "slategrey", .hex6 = "#708090", .hex3 = "" },
    W3cColor{ .name = "snow", .hex6 = "#fffafa", .hex3 = "" },
    W3cColor{ .name = "springgreen", .hex6 = "#00ff7f", .hex3 = "" },
    W3cColor{ .name = "steelblue", .hex6 = "#4682b4", .hex3 = "" },
    W3cColor{ .name = "tan", .hex6 = "#d2b48c", .hex3 = "" },
    W3cColor{ .name = "teal", .hex6 = "#008080", .hex3 = "" },
    W3cColor{ .name = "thistle", .hex6 = "#d8bfd8", .hex3 = "" },
    W3cColor{ .name = "tomato", .hex6 = "#ff6347", .hex3 = "" },
    W3cColor{ .name = "turquoise", .hex6 = "#40e0d0", .hex3 = "" },
    W3cColor{ .name = "violet", .hex6 = "#ee82ee", .hex3 = "" },
    W3cColor{ .name = "wheat", .hex6 = "#f5deb3", .hex3 = "" },
    W3cColor{ .name = "white", .hex6 = "#ffffff", .hex3 = "#fff" },
    W3cColor{ .name = "whitesmoke", .hex6 = "#f5f5f5", .hex3 = "" },
    W3cColor{ .name = "yellow", .hex6 = "#ffff00", .hex3 = "#ff0" },
    W3cColor{ .name = "yellowgreen", .hex6 = "#9acd32", .hex3 = "" },
};

pub struct RgbTriple {
    pub r: u8,
    pub g: u8,
    pub b: u8,
}

pub fn lookupW3cName(name: []const u8): W3cColor? {
    for (c of ALL_W3C_COLORS) {
        if (eqIgnoreCase(c.name, name)) return c;
    }
    return null;
}

pub fn lookupW3cHex6(hex6: []const u8): W3cColor? {
    for (c of ALL_W3C_COLORS) {
        if (eqIgnoreCase(c.hex6, hex6)) return c;
    }
    return null;
}

pub fn shortestRepresentationForName(alloc: std.mem.Allocator, name: []const u8): !([]u8)? {
    const entry = lookupW3cName(name) orelse return null;
    let best = entry.name;
    if (entry.hex3.len > 0 and entry.hex3.len < best.len) best = entry.hex3;
    if (entry.hex6.len < best.len) best = entry.hex6;
    return try unsafe { alloc.dupe(u8, best) };
}

pub fn shortestRepresentationForHex(alloc: std.mem.Allocator, raw_hex: []const u8): ![]u8 {
    if (raw_hex.len == 0 or raw_hex[0] != '#') return unsafe { alloc.dupe(u8, raw_hex) };
    const lc = try toLowerAlloc(alloc, raw_hex);
    if (lc.len == 9) {
        if (lc[7] == 'f' and lc[8] == 'f') {
            const sub = try unsafe { alloc.dupe(u8, lc[0..7]) };
            unsafe { alloc.free(lc); }
            defer { unsafe { alloc.free(sub); } }
            return shortestRepresentationForHex(alloc, sub);
        }
        if (lc[1] == lc[2] and lc[3] == lc[4] and lc[5] == lc[6] and lc[7] == lc[8]) {
            let s4 = try unsafe { alloc.alloc(u8, 5) };
            s4[0] = '#';
            s4[1] = lc[1];
            s4[2] = lc[3];
            s4[3] = lc[5];
            s4[4] = lc[7];
            unsafe { alloc.free(lc); }
            return s4;
        }
        return lc;
    }
    if (lc.len == 5 and lc[4] == 'f') {
        const sub = try unsafe { alloc.dupe(u8, lc[0..4]) };
        unsafe { alloc.free(lc); }
        defer { unsafe { alloc.free(sub); } }
        return shortestRepresentationForHex(alloc, sub);
    }
    if (lc.len == 7) {
        let best: []const u8 = lc;
        let short_buf: [4]u8 = .{ @as(u8, '#'), @as(u8, 0), @as(u8, 0), @as(u8, 0) };
        let has_short = false;
        if (lc[1] == lc[2] and lc[3] == lc[4] and lc[5] == lc[6]) {
            short_buf[1] = lc[1];
            short_buf[2] = lc[3];
            short_buf[3] = lc[5];
            has_short = true;
            best = &short_buf;
        }
        const named = lookupW3cHex6(lc);
        if (named != null and named.?.name.len < best.len) {
            const res = try unsafe { alloc.dupe(u8, named.?.name) };
            unsafe { alloc.free(lc); }
            return res;
        }
        if (has_short) {
            const res = try unsafe { alloc.dupe(u8, &short_buf) };
            unsafe { alloc.free(lc); }
            return res;
        }
        return lc;
    }
    if (lc.len == 4) {
        if (strEq(lc, "#f00")) {
            unsafe { alloc.free(lc); }
            return unsafe { alloc.dupe(u8, "red") };
        }
        return lc;
    }
    return lc;
}

fn hueToRgbChannel(p: f64, q: f64, t_in: f64): f64 {
    let t = t_in;
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

pub fn hslToRgb(h_deg: f64, s_pct: f64, l_pct: f64): RgbTriple {
    let h = @mod(h_deg, 360.0);
    if (h < 0.0) h += 360.0;
    h = h / 360.0;
    const s = std.math.clamp(s_pct / 100.0, 0.0, 1.0);
    const l = std.math.clamp(l_pct / 100.0, 0.0, 1.0);
    if (s == 0.0) {
        const v: u8 = @intFromFloat(@round(l * 255.0));
        return RgbTriple{ .r = v, .g = v, .b = v };
    }
    const q = if (l < 0.5) l * (1.0 + s) else l + s - l * s;
    const p = 2.0 * l - q;
    const r = hueToRgbChannel(p, q, h + 1.0 / 3.0);
    const g = hueToRgbChannel(p, q, h);
    const b = hueToRgbChannel(p, q, h - 1.0 / 3.0);
    return RgbTriple{
        .r = @intFromFloat(@round(r * 255.0)),
        .g = @intFromFloat(@round(g * 255.0)),
        .b = @intFromFloat(@round(b * 255.0)),
    };
}

fn parseAngleDeg(raw: []const u8): f64? {
    const t = trim(raw);
    if (t.len == 0) return null;
    if (t.len > 3 and eqIgnoreCase(t[t.len - 3 ..], "deg")) {
        return std.fmt.parseFloat(f64, t[0 .. t.len - 3]) catch null;
    }
    if (t.len > 4 and eqIgnoreCase(t[t.len - 4 ..], "turn")) {
        const v = std.fmt.parseFloat(f64, t[0 .. t.len - 4]) catch return null;
        return v * 360.0;
    }
    if (t.len > 3 and eqIgnoreCase(t[t.len - 3 ..], "rad")) {
        const v = std.fmt.parseFloat(f64, t[0 .. t.len - 3]) catch return null;
        return v * (180.0 / std.math.pi);
    }
    return std.fmt.parseFloat(f64, t) catch null;
}

fn parsePercentVal(raw: []const u8): f64? {
    const t = trim(raw);
    if (t.len < 2 or t[t.len - 1] != '%') return null;
    return std.fmt.parseFloat(f64, t[0 .. t.len - 1]) catch null;
}

pub fn compressHslFunction(alloc: std.mem.Allocator, fn_name: []const u8, args_str: []const u8): !([]u8)? {
    let parts: [4][]const u8 = .{ "", "", "", "" };
    let count: usize = 0;
    let it = std.mem.splitScalar(u8, args_str, ',');
    while (seg := it.next()) {
        if (count >= 4) return null;
        parts[count] = trim(seg);
        count += 1;
    }
    if (count < 3) return null;
    const h = parseAngleDeg(parts[0]) orelse return null;
    const s = parsePercentVal(parts[1]) orelse return null;
    const l = parsePercentVal(parts[2]) orelse return null;
    const rgb = hslToRgb(h, s, l);
    if (eqIgnoreCase(fn_name, "hsl") and count == 3) {
        const hex = try std.fmt.allocPrint(alloc, "#{x:0>2}{x:0>2}{x:0>2}", .{ rgb.r, rgb.g, rgb.b });
        defer { unsafe { alloc.free(hex); } }
        return try shortestRepresentationForHex(alloc, hex);
    }
    if (eqIgnoreCase(fn_name, "hsla") and count == 4) {
        const a = std.fmt.parseFloat(f64, parts[3]) catch return null;
        if (a >= 1.0) {
            const hex = try std.fmt.allocPrint(alloc, "#{x:0>2}{x:0>2}{x:0>2}", .{ rgb.r, rgb.g, rgb.b });
            defer { unsafe { alloc.free(hex); } }
            return try shortestRepresentationForHex(alloc, hex);
        }
        if (a <= 0.0 and rgb.r == 0 and rgb.g == 0 and rgb.b == 0) {
            return try unsafe { alloc.dupe(u8, "transparent") };
        }
        return try std.fmt.allocPrint(alloc, "rgba({d},{d},{d},{s})", .{ rgb.r, rgb.g, rgb.b, parts[3] });
    }
    return null;
}
