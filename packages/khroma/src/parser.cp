// Hex, RGB/RGBA, HSL/HSLA, and CSS Keyword color parsers & stringifiers for khroma
const std = @import("std");
import { Channels } from "./channels.cp";
import { lookupKeywordHex, lookupHexKeyword } from "./keywords.cp";
import {
    hexNibble,
    byteToHexPair,
    roundByte,
    roundInt,
    trimWs,
    parsePercentOrScalar,
    parseAngleDeg,
    formatFloatCompact,
} from "./utils.cp";

pub enum ColorFormat {
    hex,
    rgb,
    hsl,
    keyword,
}

pub struct ParsedColor {
    pub channels: Channels,
    pub format: ColorFormat,
}

pub fn parseHex(color: []const u8): Channels? {
    const s = trimWs(color);
    if (s.len < 4 || s[0] != '#') return null;
    const digits = s[1..];
    if (digits.len != 3 && digits.len != 4 && digits.len != 6 && digits.len != 8) return null;

    let vals: [8]u8 = undefined;
    for (i of 0..digits.len) {
        vals[i] = hexNibble(digits[i]) orelse return null;
    }

    if (digits.len == 3 || digits.len == 4) {
        const r: f64 = @floatFromInt(vals[0] * 17);
        const g: f64 = @floatFromInt(vals[1] * 17);
        const b: f64 = @floatFromInt(vals[2] * 17);
        const a: f64 = if (digits.len == 4) @as(f64, @floatFromInt(vals[3] * 17)) / 255.0 else 1.0;
        return Channels.fromRgba(r, g, b, a);
    }

    const r: f64 = @floatFromInt((vals[0] << 4) | vals[1]);
    const g: f64 = @floatFromInt((vals[2] << 4) | vals[3]);
    const b: f64 = @floatFromInt((vals[4] << 4) | vals[5]);
    const a: f64 = if (digits.len == 8) @as(f64, @floatFromInt((vals[6] << 4) | vals[7])) / 255.0 else 1.0;
    return Channels.fromRgba(r, g, b, a);
}

pub fn stringifyHex(alloc: std.mem.Allocator, ch_in: Channels): ([]u8)! {
    let ch = ch_in;
    const rb = byteToHexPair(roundByte(ch.getR()));
    const gb = byteToHexPair(roundByte(ch.getG()));
    const bb = byteToHexPair(roundByte(ch.getB()));
    const a = ch.getA();
    if (a < 1.0) {
        const ab = byteToHexPair(roundByte(a * 255.0));
        let out = try unsafe { alloc.alloc(u8, 9) };
        out[0] = '#';
        out[1] = rb[0];
        out[2] = rb[1];
        out[3] = gb[0];
        out[4] = gb[1];
        out[5] = bb[0];
        out[6] = bb[1];
        out[7] = ab[0];
        out[8] = ab[1];
        return out;
    }
    let out = try unsafe { alloc.alloc(u8, 7) };
    out[0] = '#';
    out[1] = rb[0];
    out[2] = rb[1];
    out[3] = gb[0];
    out[4] = gb[1];
    out[5] = bb[0];
    out[6] = bb[1];
    return out;
}

struct FuncArgs {
    parts: [4][]const u8,
    count: usize,
}

fn splitColorArgs(body: []const u8): FuncArgs? {
    const s = trimWs(body);
    if (s.len == 0) return null;
    let res = FuncArgs { parts: undefined, count: 0 };

    if (std.mem.indexOfScalar(u8, s, ',') != null) {
        let it = std.mem.splitScalar(u8, s, ',');
        while (tok := it.next()) {
            const t = trimWs(tok);
            if (t.len == 0) return null;
            if (res.count >= 4) return null;
            res.parts[res.count] = t;
            res.count += 1;
        }
        if (res.count != 3 && res.count != 4) return null;
        return res;
    }

    let main_part = s;
    let alpha_part: ([]const u8)? = null;
    if (slash := std.mem.indexOfScalar(u8, s, '/')) {
        main_part = trimWs(s[0..slash]);
        alpha_part = trimWs(s[slash + 1 ..]);
        if (alpha_part.?.len == 0) return null;
    }

    let it = std.mem.tokenizeAny(u8, main_part, " \t");
    while (tok := it.next()) {
        if (res.count >= 3) return null;
        res.parts[res.count] = tok;
        res.count += 1;
    }
    if (res.count != 3) return null;
    if (ap := alpha_part) {
        res.parts[3] = ap;
        res.count = 4;
    }
    return res;
}

fn extractFuncBody(s: []const u8, prefix3: []const u8, prefix4: []const u8): ([]const u8)? {
    const t = trimWs(s);
    if (t.len < 6 || t[t.len - 1] != ')') return null;
    if (t.len > prefix4.len && std.ascii.eqlIgnoreCase(t[0..prefix4.len], prefix4) && t[prefix4.len] == '(') {
        return t[prefix4.len + 1 .. t.len - 1];
    }
    if (t.len > prefix3.len && std.ascii.eqlIgnoreCase(t[0..prefix3.len], prefix3) && t[prefix3.len] == '(') {
        return t[prefix3.len + 1 .. t.len - 1];
    }
    return null;
}

pub fn parseRgb(color: []const u8): Channels? {
    const body = extractFuncBody(color, "rgb", "rgba") orelse return null;
    const args = splitColorArgs(body) orelse return null;
    const r = parsePercentOrScalar(args.parts[0], 255.0) orelse return null;
    const g = parsePercentOrScalar(args.parts[1], 255.0) orelse return null;
    const b = parsePercentOrScalar(args.parts[2], 255.0) orelse return null;
    const a: f64 = if (args.count == 4) (parsePercentOrScalar(args.parts[3], 1.0) orelse return null) else 1.0;
    return Channels.fromRgba(r, g, b, a);
}

pub fn stringifyRgba(alloc: std.mem.Allocator, ch_in: Channels): ([]u8)! {
    let ch = ch_in;
    const r = roundInt(ch.getR());
    const g = roundInt(ch.getG());
    const b = roundInt(ch.getB());
    const a = ch.getA();
    if (a < 1.0) {
        const a_str = try formatFloatCompact(alloc, a);
        defer { unsafe { alloc.free(a_str); } }
        return std.fmt.allocPrint(alloc, "rgba({d}, {d}, {d}, {s})", .{ r, g, b, a_str });
    }
    return std.fmt.allocPrint(alloc, "rgb({d}, {d}, {d})", .{ r, g, b });
}

pub fn parseHsl(color: []const u8): Channels? {
    const body = extractFuncBody(color, "hsl", "hsla") orelse return null;
    const args = splitColorArgs(body) orelse return null;
    const h = parseAngleDeg(args.parts[0]) orelse return null;
    const s = parsePercentOrScalar(args.parts[1], 100.0) orelse return null;
    const l = parsePercentOrScalar(args.parts[2], 100.0) orelse return null;
    const a: f64 = if (args.count == 4) (parsePercentOrScalar(args.parts[3], 1.0) orelse return null) else 1.0;
    return Channels.fromHsla(h, s, l, a);
}

pub fn stringifyHsla(alloc: std.mem.Allocator, ch_in: Channels): ([]u8)! {
    let ch = ch_in;
    const h = roundInt(ch.getH());
    const s = roundInt(ch.getS());
    const l = roundInt(ch.getL());
    const a = ch.getA();
    if (a < 1.0) {
        const a_str = try formatFloatCompact(alloc, a);
        defer { unsafe { alloc.free(a_str); } }
        return std.fmt.allocPrint(alloc, "hsla({d}, {d}%, {d}%, {s})", .{ h, s, l, a_str });
    }
    return std.fmt.allocPrint(alloc, "hsl({d}, {d}%, {d}%)", .{ h, s, l });
}

pub fn parseKeyword(color: []const u8): Channels? {
    const s = trimWs(color);
    if (std.ascii.eqlIgnoreCase(s, "transparent")) {
        return Channels.fromRgba(0.0, 0.0, 0.0, 0.0);
    }
    const hex = lookupKeywordHex(s) orelse return null;
    return parseHex(hex);
}

pub fn stringifyKeyword(alloc: std.mem.Allocator, ch_in: Channels): (([]u8)?)! {
    let ch = ch_in;
    if (ch.getA() == 0.0 && roundInt(ch.getR()) == 0 && roundInt(ch.getG()) == 0 && roundInt(ch.getB()) == 0) {
        return try unsafe { alloc.dupe(u8, "transparent") };
    }
    const hex = try stringifyHex(alloc, ch);
    defer { unsafe { alloc.free(hex); } }
    if (kw := lookupHexKeyword(hex)) {
        return try unsafe { alloc.dupe(u8, kw) };
    }
    return null;
}

pub fn parseColorWithFormat(color: []const u8): ParsedColor? {
    if (ch := parseHex(color)) return ParsedColor { channels: ch, format: .hex };
    if (ch := parseRgb(color)) return ParsedColor { channels: ch, format: .rgb };
    if (ch := parseHsl(color)) return ParsedColor { channels: ch, format: .hsl };
    if (ch := parseKeyword(color)) return ParsedColor { channels: ch, format: .keyword };
    return null;
}

pub fn parseColor(color: []const u8): Channels! {
    const parsed = parseColorWithFormat(color) orelse return error.InvalidColor;
    return parsed.channels;
}

pub fn stringifyByFormat(alloc: std.mem.Allocator, ch: Channels, format: ColorFormat): ([]u8)! {
    switch (format) {
        .hex => return stringifyHex(alloc, ch),
        .rgb => return stringifyRgba(alloc, ch),
        .hsl => return stringifyHsla(alloc, ch),
        .keyword => {
            if (kw := try stringifyKeyword(alloc, ch)) return kw;
            return stringifyHex(alloc, ch);
        },
    }
}

pub fn isValidColor(color: []const u8): bool {
    return parseColorWithFormat(color) != null;
}
