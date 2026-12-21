// Channel math, clamping, RGB<->HSL conversion, and numeric parsing utilities for khroma
const std = @import("std");

pub const MAX_R: f64 = 255.0;
pub const MAX_G: f64 = 255.0;
pub const MAX_B: f64 = 255.0;
pub const MAX_H: f64 = 360.0;
pub const MAX_S: f64 = 100.0;
pub const MAX_L: f64 = 100.0;
pub const MAX_A: f64 = 1.0;

pub const EPSILON: f64 = 2.220446049250313e-16;

pub fn clamp(val: f64, lower: f64, upper: f64): f64 {
    if (lower > upper) {
        return @min(lower, @max(upper, val));
    }
    return @min(upper, @max(lower, val));
}

pub fn round10(val: f64): f64 {
    const scale: f64 = 10000000000.0;
    return @round(val * scale) / scale;
}

pub fn roundInt(val: f64): i32 {
    return @intFromFloat(@round(val));
}

pub fn roundByte(val: f64): u8 {
    const c = clamp(@round(val), 0.0, 255.0);
    return @intFromFloat(c);
}

pub fn clampR(r: f64): f64 {
    return if (r >= 255.0) 255.0 else (if (r < 0.0) 0.0 else r);
}

pub fn clampG(g: f64): f64 {
    return if (g >= 255.0) 255.0 else (if (g < 0.0) 0.0 else g);
}

pub fn clampB(b: f64): f64 {
    return if (b >= 255.0) 255.0 else (if (b < 0.0) 0.0 else b);
}

pub fn clampH(h: f64): f64 {
    let m = @rem(h, 360.0);
    if (m < 0.0) m += 360.0;
    return m;
}

pub fn clampS(s: f64): f64 {
    return if (s >= 100.0) 100.0 else (if (s < 0.0) 0.0 else s);
}

pub fn clampL(l: f64): f64 {
    return if (l >= 100.0) 100.0 else (if (l < 0.0) 0.0 else l);
}

pub fn clampA(a: f64): f64 {
    return if (a >= 1.0) 1.0 else (if (a < 0.0) 0.0 else a);
}

pub fn toLinear(c: f64): f64 {
    const n = c / 255.0;
    if (c > 0.03928) {
        return std.math.pow(f64, (n + 0.055) / 1.055, 2.4);
    }
    return n / 12.92;
}

pub fn hue2rgb(p: f64, q: f64, t_in: f64): f64 {
    let t = t_in;
    if (t < 0.0) t += 1.0;
    if (t > 1.0) t -= 1.0;
    if (t < 1.0 / 6.0) return p + (q - p) * 6.0 * t;
    if (t < 0.5) return q;
    if (t < 2.0 / 3.0) return p + (q - p) * (2.0 / 3.0 - t) * 6.0;
    return p;
}

pub struct RgbTriple {
    pub r: f64,
    pub g: f64,
    pub b: f64,
}

pub struct HslTriple {
    pub h: f64,
    pub s: f64,
    pub l: f64,
}

pub fn hsl2rgbAll(h_deg: f64, s_pct: f64, l_pct: f64): RgbTriple {
    if (s_pct == 0.0) {
        const gray = l_pct * 2.55;
        return RgbTriple { r: gray, g: gray, b: gray };
    }
    const h = h_deg / 360.0;
    const s = s_pct / 100.0;
    const l = l_pct / 100.0;
    const q = if (l < 0.5) l * (1.0 + s) else (l + s) - (l * s);
    const p = 2.0 * l - q;
    return RgbTriple {
        r: hue2rgb(p, q, h + 1.0 / 3.0) * 255.0,
        g: hue2rgb(p, q, h) * 255.0,
        b: hue2rgb(p, q, h - 1.0 / 3.0) * 255.0,
    };
}

pub fn rgb2hslAll(r_in: f64, g_in: f64, b_in: f64): HslTriple {
    const r = r_in / 255.0;
    const g = g_in / 255.0;
    const b = b_in / 255.0;
    const mx = @max(r, @max(g, b));
    const mn = @min(r, @min(g, b));
    const l = (mx + mn) / 2.0;
    if (mx == mn) {
        return HslTriple { h: 0.0, s: 0.0, l: l * 100.0 };
    }
    const d = mx - mn;
    const s = if (l > 0.5) d / (2.0 - mx - mn) else d / (mx + mn);
    let h: f64 = 0.0;
    if (mx == r) {
        h = ((g - b) / d + (if (g < b) 6.0 else 0.0)) * 60.0;
    } else if (mx == g) {
        h = ((b - r) / d + 2.0) * 60.0;
    } else {
        h = ((r - g) / d + 4.0) * 60.0;
    }
    return HslTriple { h: h, s: s * 100.0, l: l * 100.0 };
}

pub fn hexNibble(ch: u8): u8? {
    if (ch >= '0' && ch <= '9') return ch - '0';
    if (ch >= 'a' && ch <= 'f') return ch - 'a' + 10;
    if (ch >= 'A' && ch <= 'F') return ch - 'A' + 10;
    return null;
}

pub fn byteToHexPair(val: u8): [2]u8 {
    const digits = "0123456789abcdef";
    return .{ digits[val >> 4], digits[val & 0x0f] };
}

pub fn trimWs(s: []const u8): []const u8 {
    return std.mem.trim(u8, s, " \t\r\n");
}

pub fn parseFloatToken(s: []const u8): f64? {
    const t = trimWs(s);
    if (t.len == 0) return null;
    return std.fmt.parseFloat(f64, t) catch null;
}

pub fn parsePercentOrScalar(s: []const u8, max_val: f64): f64? {
    const t = trimWs(s);
    if (t.len == 0) return null;
    if (t[t.len - 1] == '%') {
        const pct = std.fmt.parseFloat(f64, t[0 .. t.len - 1]) catch return null;
        return (pct / 100.0) * max_val;
    }
    return std.fmt.parseFloat(f64, t) catch null;
}

pub fn parseAngleDeg(s: []const u8): f64? {
    const t = trimWs(s);
    if (t.len == 0) return null;
    if (std.mem.endsWith(u8, t, "deg")) {
        return std.fmt.parseFloat(f64, t[0 .. t.len - 3]) catch null;
    }
    if (std.mem.endsWith(u8, t, "grad")) {
        const v = std.fmt.parseFloat(f64, t[0 .. t.len - 4]) catch return null;
        return v * 0.9;
    }
    if (std.mem.endsWith(u8, t, "rad")) {
        const v = std.fmt.parseFloat(f64, t[0 .. t.len - 3]) catch return null;
        return v * (180.0 / std.math.pi);
    }
    if (std.mem.endsWith(u8, t, "turn")) {
        const v = std.fmt.parseFloat(f64, t[0 .. t.len - 4]) catch return null;
        return v * 360.0;
    }
    return std.fmt.parseFloat(f64, t) catch null;
}

pub fn formatFloatCompact(alloc: std.mem.Allocator, val: f64): ([]u8)! {
    const rounded = @round(val * 100.0) / 100.0;
    if (@abs(rounded - @round(rounded)) < 1e-9) {
        const iv: i64 = @intFromFloat(@round(rounded));
        return std.fmt.allocPrint(alloc, "{d}", .{iv});
    }
    const raw = try std.fmt.allocPrint(alloc, "{d:.2}", .{rounded});
    let end = raw.len;
    while (end > 0 && raw[end - 1] == '0') end -= 1;
    if (end > 0 && raw[end - 1] == '.') end -= 1;
    if (end == raw.len) return raw;
    const trimmed = try unsafe { alloc.dupe(u8, raw[0..end]) };
    unsafe { alloc.free(raw); }
    return trimmed;
}
