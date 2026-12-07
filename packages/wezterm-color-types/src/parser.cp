// CSS, X11, hex, and HSL color string parser for wezterm-color-types.
const std = @import("std");
import { hslaToSrgb } from "./tables.cp";
import { lookupNamedColor } from "./named.cp";

pub error ParseColorError {
    InvalidColor,
}

pub struct ParsedRgba {
    pub r: f32,
    pub g: f32,
    pub b: f32,
    pub a: f32,
}

fn hexDigit(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn isAsciiStr(s: []const u8): bool {
    for (i of 0..s.len) {
        if (s[i] >= 0x80) return false;
    }
    return true;
}

/// From XParseColor, scales a 1..4 hex digit component into 0.0..1.0.
pub fn xParseColorComponent(value: []const u8): ParseColorError!f32 {
    if (value.len == 0 || value.len > 4) {
        return ParseColorError.InvalidColor;
    }
    let component: u16 = 0;
    for (i of 0..value.len) {
        const nybble = hexDigit(value[i]) orelse return ParseColorError.InvalidColor;
        component = (component << 4) | @as(u16, nybble);
    }
    let scaled: f32 = 0.0;
    if (value.len == 1) {
        scaled = @floatFromInt(component | (component << 4));
    } else if (value.len == 2) {
        scaled = @floatFromInt(component);
    } else if (value.len == 3) {
        scaled = @floatFromInt(component >> 4);
    } else {
        scaled = @floatFromInt(component >> 8);
    }
    return scaled / 255.0;
}

fn parseHexComponent(slice: []const u8): ParseColorError!f32 {
    let component: u16 = 0;
    for (i of 0..slice.len) {
        const nybble = hexDigit(slice[i]) orelse return ParseColorError.InvalidColor;
        component = (component << 4) | @as(u16, nybble);
    }
    // Matches upstream wezterm-color-types XParseColor `#` semantics (MSB)
    let scaled: f32 = 0.0;
    if (slice.len == 1) {
        scaled = @floatFromInt(component << 4);
    } else if (slice.len == 2) {
        scaled = @floatFromInt(component);
    } else if (slice.len == 3) {
        scaled = @floatFromInt(component >> 4);
    } else if (slice.len == 4) {
        scaled = @floatFromInt(component >> 8);
    } else {
        return ParseColorError.InvalidColor;
    }
    return scaled / 255.0;
}

fn parseRgbaField(s: []const u8): ParseColorError!f32 {
    if (s.len == 0) return ParseColorError.InvalidColor;
    if (s[s.len - 1] == '%') {
        const v = std.fmt.parseFloat(f32, s[0..s.len - 1]) catch return ParseColorError.InvalidColor;
        return v / 100.0;
    }
    const v = std.fmt.parseFloat(f32, s) catch return ParseColorError.InvalidColor;
    if (v > 255.0 || v < 0.0) {
        return ParseColorError.InvalidColor;
    }
    return v / 255.0;
}

fn parseCssAlphaField(s: []const u8): ParseColorError!f32 {
    if (s.len == 0) return ParseColorError.InvalidColor;
    if (s[s.len - 1] == '%') {
        const v = std.fmt.parseFloat(f32, s[0..s.len - 1]) catch return ParseColorError.InvalidColor;
        return std.math.clamp(v / 100.0, 0.0, 1.0);
    }
    const v = std.fmt.parseFloat(f32, s) catch return ParseColorError.InvalidColor;
    return std.math.clamp(v, 0.0, 1.0);
}

fn parseCssRgbChannel(s: []const u8): ParseColorError!f32 {
    if (s.len == 0) return ParseColorError.InvalidColor;
    if (s[s.len - 1] == '%') {
        const v = std.fmt.parseFloat(f32, s[0..s.len - 1]) catch return ParseColorError.InvalidColor;
        return std.math.clamp(v / 100.0, 0.0, 1.0);
    }
    const v = std.fmt.parseFloat(f32, s) catch return ParseColorError.InvalidColor;
    return std.math.clamp(v / 255.0, 0.0, 1.0);
}

fn parseCssHue(s: []const u8): ParseColorError!f64 {
    if (s.len == 0) return ParseColorError.InvalidColor;
    if (std.mem.endsWith(u8, s, "deg")) {
        return std.fmt.parseFloat(f64, s[0..s.len - 3]) catch return ParseColorError.InvalidColor;
    } else if (std.mem.endsWith(u8, s, "grad")) {
        const v = std.fmt.parseFloat(f64, s[0..s.len - 4]) catch return ParseColorError.InvalidColor;
        return v * 0.9;
    } else if (std.mem.endsWith(u8, s, "rad")) {
        const v = std.fmt.parseFloat(f64, s[0..s.len - 3]) catch return ParseColorError.InvalidColor;
        return v * (180.0 / std.math.pi);
    } else if (std.mem.endsWith(u8, s, "turn")) {
        const v = std.fmt.parseFloat(f64, s[0..s.len - 4]) catch return ParseColorError.InvalidColor;
        return v * 360.0;
    }
    return std.fmt.parseFloat(f64, s) catch return ParseColorError.InvalidColor;
}

fn parseCssPercent(s: []const u8): ParseColorError!f64 {
    if (s.len < 2 || s[s.len - 1] != '%') {
        return ParseColorError.InvalidColor;
    }
    const v = std.fmt.parseFloat(f64, s[0..s.len - 1]) catch return ParseColorError.InvalidColor;
    return std.math.clamp(v / 100.0, 0.0, 1.0);
}

fn splitCssArgs(inner: []const u8, out: *[4][]const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < inner.len && count < 4) {
        while (i < inner.len && (inner[i] == ' ' || inner[i] == '\t' || inner[i] == ',' || inner[i] == '/')) {
            i += 1;
        }
        if (i >= inner.len) break;
        const start = i;
        while (i < inner.len && inner[i] != ' ' && inner[i] != '\t' && inner[i] != ',' && inner[i] != '/') {
            i += 1;
        }
        out[count] = inner[start..i];
        count += 1;
    }
    return count;
}

fn parseCssFunction(s: []const u8): ParseColorError!ParsedRgba {
    const trimmed = std.mem.trim(u8, s, " \t\r\n");
    if (trimmed.len < 6 || trimmed[trimmed.len - 1] != ')') {
        return ParseColorError.InvalidColor;
    }
    const open_idx = std.mem.indexOfScalar(u8, trimmed, '(') orelse return ParseColorError.InvalidColor;
    const func_name = trimmed[0..open_idx];
    const inner = trimmed[open_idx + 1 .. trimmed.len - 1];
    let args: [4][]const u8 = undefined;
    const argc = splitCssArgs(inner, &args);
    if (std.ascii.eqlIgnoreCase(func_name, "rgb") || std.ascii.eqlIgnoreCase(func_name, "rgba")) {
        if (argc != 3 && argc != 4) return ParseColorError.InvalidColor;
        const r = try parseCssRgbChannel(args[0]);
        const g = try parseCssRgbChannel(args[1]);
        const b = try parseCssRgbChannel(args[2]);
        const a: f32 = if (argc == 4) try parseCssAlphaField(args[3]) else 1.0;
        return ParsedRgba { r: r, g: g, b: b, a: a };
    }
    if (std.ascii.eqlIgnoreCase(func_name, "hsl") || std.ascii.eqlIgnoreCase(func_name, "hsla")) {
        if (argc != 3 && argc != 4) return ParseColorError.InvalidColor;
        const h = try parseCssHue(args[0]);
        const sat = try parseCssPercent(args[1]);
        const lit = try parseCssPercent(args[2]);
        const a: f64 = if (argc == 4) @floatCast(try parseCssAlphaField(args[3])) else 1.0;
        const q = hslaToSrgb(h, sat, lit, a);
        return ParsedRgba {
            r: @floatCast(q.c0),
            g: @floatCast(q.c1),
            b: @floatCast(q.c2),
            a: @floatCast(q.c3),
        };
    }
    return ParseColorError.InvalidColor;
}

fn hslIntToRgb(hue_in: i32, sat_in: i32, light_in: i32): ParsedRgba {
    let hue_mod = @rem(hue_in, 360);
    if (hue_mod < 0) hue_mod += 360;
    const hue: f32 = @floatFromInt(hue_mod);
    const sat: f32 = @as(f32, @floatFromInt(sat_in)) / 100.0;
    const light: f32 = @as(f32, @floatFromInt(light_in)) / 100.0;
    const a_val = sat * @min(light, 1.0 - light);

    const k0 = @rem(0.0 + hue / 30.0, 12.0);
    const r = light - a_val * @max(@min(@min(k0 - 3.0, 9.0 - k0), 1.0), -1.0);
    const k8 = @rem(8.0 + hue / 30.0, 12.0);
    const g = light - a_val * @max(@min(@min(k8 - 3.0, 9.0 - k8), 1.0), -1.0);
    const k4 = @rem(4.0 + hue / 30.0, 12.0);
    const b = light - a_val * @max(@min(@min(k4 - 3.0, 9.0 - k4), 1.0), -1.0);
    return ParsedRgba { r: r, g: g, b: b, a: 1.0 };
}

/// Parse a WezTerm / X11 / CSS color string into RGBA f32 components (0.0-1.0).
pub fn parseColorString(s: []const u8): ParseColorError!ParsedRgba {
    if (s.len == 0 || !isAsciiStr(s)) {
        return ParseColorError.InvalidColor;
    }
    if (s[0] == '#') {
        const hex_len = s.len - 1;
        const digits = hex_len / 3;
        if (1 + digits * 3 != s.len) {
            return ParseColorError.InvalidColor;
        }
        if (digits == 0 || digits > 4) {
            return ParseColorError.InvalidColor;
        }
        const r = try parseHexComponent(s[1 .. 1 + digits]);
        const g = try parseHexComponent(s[1 + digits .. 1 + 2 * digits]);
        const b = try parseHexComponent(s[1 + 2 * digits .. 1 + 3 * digits]);
        return ParsedRgba { r: r, g: g, b: b, a: 1.0 };
    }
    if (std.mem.startsWith(u8, s, "rgb:")) {
        const rest = s[4..];
        let it = std.mem.splitScalar(u8, rest, '/');
        const f0 = it.next() orelse return ParseColorError.InvalidColor;
        const f1 = it.next() orelse return ParseColorError.InvalidColor;
        const f2 = it.next() orelse return ParseColorError.InvalidColor;
        if (it.next() != null) return ParseColorError.InvalidColor;
        const r = try xParseColorComponent(f0);
        const g = try xParseColorComponent(f1);
        const b = try xParseColorComponent(f2);
        return ParsedRgba { r: r, g: g, b: b, a: 1.0 };
    }
    if (std.mem.startsWith(u8, s, "rgba:")) {
        const rest = s[5..];
        let slash_it = std.mem.splitScalar(u8, rest, '/');
        const s0 = slash_it.next();
        const s1 = slash_it.next();
        const s2 = slash_it.next();
        const s3 = slash_it.next();
        if (s0 != null && s1 != null && s2 != null && s3 != null && slash_it.next() == null) {
            const r = try xParseColorComponent(s0.?);
            const g = try xParseColorComponent(s1.?);
            const b = try xParseColorComponent(s2.?);
            const a = try xParseColorComponent(s3.?);
            return ParsedRgba { r: r, g: g, b: b, a: a };
        }
        let ws_it = std.mem.tokenizeAny(u8, rest, " \t\r\n");
        const w0 = ws_it.next() orelse return ParseColorError.InvalidColor;
        const w1 = ws_it.next() orelse return ParseColorError.InvalidColor;
        const w2 = ws_it.next() orelse return ParseColorError.InvalidColor;
        const w3 = ws_it.next() orelse return ParseColorError.InvalidColor;
        if (ws_it.next() != null) return ParseColorError.InvalidColor;
        const r = try parseRgbaField(w0);
        const g = try parseRgbaField(w1);
        const b = try parseRgbaField(w2);
        const a = try parseRgbaField(w3);
        return ParsedRgba { r: r, g: g, b: b, a: a };
    }
    if (std.mem.startsWith(u8, s, "hsl:")) {
        const rest = s[4..];
        let ws_it = std.mem.tokenizeAny(u8, rest, " \t\r\n");
        const w0 = ws_it.next() orelse return ParseColorError.InvalidColor;
        const w1 = ws_it.next() orelse return ParseColorError.InvalidColor;
        const w2 = ws_it.next() orelse return ParseColorError.InvalidColor;
        if (ws_it.next() != null) return ParseColorError.InvalidColor;
        const h = std.fmt.parseInt(i32, w0, 10) catch return ParseColorError.InvalidColor;
        const sat = std.fmt.parseInt(i32, w1, 10) catch return ParseColorError.InvalidColor;
        const lit = std.fmt.parseInt(i32, w2, 10) catch return ParseColorError.InvalidColor;
        return hslIntToRgb(h, sat, lit);
    }
    if (std.mem.indexOfScalar(u8, s, '(') != null) {
        return parseCssFunction(s);
    }
    if (nc := lookupNamedColor(s)) {
        return ParsedRgba { r: nc.r, g: nc.g, b: nc.b, a: nc.a };
    }
    return ParseColorError.InvalidColor;
}
