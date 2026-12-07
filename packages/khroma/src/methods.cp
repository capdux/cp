// Color creation, conversion, inspection, and transformation methods for khroma
const std = @import("std");
import { Channels, ChannelKind, ChannelPatch } from "./channels.cp";
import {
    parseColor,
    parseColorWithFormat,
    stringifyHex,
    stringifyRgba,
    stringifyHsla,
    stringifyKeyword,
    stringifyByFormat,
    isValidColor,
} from "./parser.cp";
import { clamp, round10, toLinear, EPSILON } from "./utils.cp";

// --- CREATE ---

pub fn rgba(alloc: std.mem.Allocator, r: f64, g: f64, b: f64, a: f64): ([]u8)! {
    const ch = Channels.fromRgba(r, g, b, a);
    return stringifyRgba(alloc, ch);
}

pub fn rgb(alloc: std.mem.Allocator, r: f64, g: f64, b: f64): ([]u8)! {
    return rgba(alloc, r, g, b, 1.0);
}

pub fn hex(alloc: std.mem.Allocator, r: f64, g: f64, b: f64, a: f64): ([]u8)! {
    const ch = Channels.fromRgba(r, g, b, a);
    return stringifyHex(alloc, ch);
}

pub fn hsla(alloc: std.mem.Allocator, h: f64, s: f64, l: f64, a: f64): ([]u8)! {
    const ch = Channels.fromHsla(h, s, l, a);
    return stringifyHsla(alloc, ch);
}

pub fn hsl(alloc: std.mem.Allocator, h: f64, s: f64, l: f64): ([]u8)! {
    return hsla(alloc, h, s, l, 1.0);
}

// --- CONVERT ---

pub fn toHex(alloc: std.mem.Allocator, color: []const u8): ([]u8)! {
    const ch = try parseColor(color);
    return stringifyHex(alloc, ch);
}

pub fn toRgba(alloc: std.mem.Allocator, color: []const u8): ([]u8)! {
    const ch = try parseColor(color);
    return stringifyRgba(alloc, ch);
}

pub fn toHsla(alloc: std.mem.Allocator, color: []const u8): ([]u8)! {
    const ch = try parseColor(color);
    return stringifyHsla(alloc, ch);
}

pub fn toKeyword(alloc: std.mem.Allocator, color: []const u8): (([]u8)?)! {
    const ch = try parseColor(color);
    return stringifyKeyword(alloc, ch);
}

// --- GET CHANNEL ---

pub fn channel(color: []const u8, kind: ChannelKind): f64! {
    let ch = try parseColor(color);
    return round10(ch.get(kind));
}

pub fn red(color: []const u8): f64! {
    return channel(color, .r);
}

pub fn green(color: []const u8): f64! {
    return channel(color, .g);
}

pub fn blue(color: []const u8): f64! {
    return channel(color, .b);
}

pub fn hue(color: []const u8): f64! {
    return channel(color, .h);
}

pub fn saturation(color: []const u8): f64! {
    return channel(color, .s);
}

pub fn lightness(color: []const u8): f64! {
    return channel(color, .l);
}

pub fn alpha(color: []const u8): f64! {
    return channel(color, .a);
}

pub fn opacity(color: []const u8): f64! {
    return alpha(color);
}

// --- GET MORE ---

pub fn luminance(color: []const u8): f64! {
    let ch = try parseColor(color);
    const lum = 0.2126 * toLinear(ch.getR()) + 0.7152 * toLinear(ch.getG()) + 0.0722 * toLinear(ch.getB());
    return round10(lum);
}

pub fn contrast(color1: []const u8, color2: []const u8): f64! {
    const lum1 = try luminance(color1);
    const lum2 = try luminance(color2);
    const mx = @max(lum1, lum2);
    const mn = @min(lum1, lum2);
    const ratio = (mx + EPSILON) / (mn + EPSILON);
    return round10(clamp(ratio, 1.0, 10.0));
}

pub fn wcagContrast(color1: []const u8, color2: []const u8): f64! {
    const lum1 = try luminance(color1);
    const lum2 = try luminance(color2);
    const mx = @max(lum1, lum2);
    const mn = @min(lum1, lum2);
    return round10((mx + 0.05) / (mn + 0.05));
}

pub fn isLight(color: []const u8): bool! {
    let ch = try parseColor(color);
    const yiq = ((ch.getR() * 299.0) + (ch.getG() * 587.0) + (ch.getB() * 114.0)) / 1000.0;
    return yiq >= 128.0;
}

pub fn isDark(color: []const u8): bool! {
    return !(try isLight(color));
}

pub fn isTransparent(color: []const u8): bool! {
    const a = try alpha(color);
    return a == 0.0;
}

pub fn isValid(color: []const u8): bool {
    return isValidColor(color);
}

// --- EDIT CHANNEL ---

pub fn adjustChannel(alloc: std.mem.Allocator, color: []const u8, kind: ChannelKind, amount: f64): ([]u8)! {
    const parsed = parseColorWithFormat(color) orelse return error.InvalidColor;
    let ch = parsed.channels;
    ch.adjust(kind, amount);
    return stringifyByFormat(alloc, ch, parsed.format);
}

pub fn saturate(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return adjustChannel(alloc, color, .s, amount);
}

pub fn desaturate(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return adjustChannel(alloc, color, .s, -amount);
}

pub fn lighten(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return adjustChannel(alloc, color, .l, amount);
}

pub fn darken(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return adjustChannel(alloc, color, .l, -amount);
}

pub fn opacify(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return adjustChannel(alloc, color, .a, amount);
}

pub fn fadeIn(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return opacify(alloc, color, amount);
}

pub fn transparentize(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return adjustChannel(alloc, color, .a, -amount);
}

pub fn fadeOut(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return transparentize(alloc, color, amount);
}

pub fn fade(alloc: std.mem.Allocator, color: []const u8, amount: f64): ([]u8)! {
    return transparentize(alloc, color, amount);
}

pub fn complement(alloc: std.mem.Allocator, color: []const u8): ([]u8)! {
    return adjustChannel(alloc, color, .h, 180.0);
}

pub fn grayscale(alloc: std.mem.Allocator, color: []const u8): ([]u8)! {
    return desaturate(alloc, color, 100.0);
}

// --- EDIT MORE ---

pub fn adjust(alloc: std.mem.Allocator, color: []const u8, patch: ChannelPatch): ([]u8)! {
    const parsed = parseColorWithFormat(color) orelse return error.InvalidColor;
    let ch = parsed.channels;
    ch.applyAdjust(patch);
    return stringifyByFormat(alloc, ch, parsed.format);
}

pub fn change(alloc: std.mem.Allocator, color: []const u8, patch: ChannelPatch): ([]u8)! {
    const parsed = parseColorWithFormat(color) orelse return error.InvalidColor;
    let ch = parsed.channels;
    ch.applyChange(patch);
    return stringifyByFormat(alloc, ch, parsed.format);
}

pub fn scale(alloc: std.mem.Allocator, color: []const u8, patch: ChannelPatch): ([]u8)! {
    const parsed = parseColorWithFormat(color) orelse return error.InvalidColor;
    let ch = parsed.channels;
    ch.applyScale(patch);
    return stringifyByFormat(alloc, ch, parsed.format);
}

pub fn mixChannels(ch1_in: Channels, ch2_in: Channels, weight: f64): Channels {
    let ch1 = ch1_in;
    let ch2 = ch2_in;
    const w_scale = clamp(weight, 0.0, 100.0) / 100.0;
    const w_norm = (w_scale * 2.0) - 1.0;
    const a_delta = ch1.getA() - ch2.getA();
    const w1_comb = if (w_norm * a_delta == -1.0) w_norm else (w_norm + a_delta) / (1.0 + w_norm * a_delta);
    const w1 = (w1_comb + 1.0) / 2.0;
    const w2 = 1.0 - w1;
    const r = (ch1.getR() * w1) + (ch2.getR() * w2);
    const g = (ch1.getG() * w1) + (ch2.getG() * w2);
    const b = (ch1.getB() * w1) + (ch2.getB() * w2);
    const a = (ch1.getA() * w_scale) + (ch2.getA() * (1.0 - w_scale));
    return Channels.fromRgba(r, g, b, a);
}

pub fn mix(alloc: std.mem.Allocator, color1: []const u8, color2: []const u8, weight: f64): ([]u8)! {
    const ch1 = try parseColor(color1);
    const ch2 = try parseColor(color2);
    const mixed = mixChannels(ch1, ch2, weight);
    return stringifyRgba(alloc, mixed);
}

pub fn invert(alloc: std.mem.Allocator, color: []const u8, weight: f64): ([]u8)! {
    let orig = try parseColor(color);
    let inv = Channels.fromRgba(255.0 - orig.getR(), 255.0 - orig.getG(), 255.0 - orig.getB(), orig.getA());
    const mixed = mixChannels(inv, orig, weight);
    return stringifyRgba(alloc, mixed);
}

// --- FLUENT COLOR WRAPPER ---

pub struct Color {
    pub channels: Channels,

    pub static fn parse(input: []const u8): Color! {
        return Color { channels: try parseColor(input) };
    }

    pub static fn fromRgba(r_v: f64, g_v: f64, b_v: f64, a_v: f64): Color {
        return Color { channels: Channels.fromRgba(r_v, g_v, b_v, a_v) };
    }

    pub static fn fromHsla(h_v: f64, s_v: f64, l_v: f64, a_v: f64): Color {
        return Color { channels: Channels.fromHsla(h_v, s_v, l_v, a_v) };
    }

    pub fn getR(): f64 { return round10(_.channels.getR()); }
    pub fn getG(): f64 { return round10(_.channels.getG()); }
    pub fn getB(): f64 { return round10(_.channels.getB()); }
    pub fn getH(): f64 { return round10(_.channels.getH()); }
    pub fn getS(): f64 { return round10(_.channels.getS()); }
    pub fn getL(): f64 { return round10(_.channels.getL()); }
    pub fn getA(): f64 { return round10(_.channels.getA()); }

    pub fn formatHex(alloc: std.mem.Allocator): ([]u8)! {
        return stringifyHex(alloc, _.channels);
    }

    pub fn formatRgba(alloc: std.mem.Allocator): ([]u8)! {
        return stringifyRgba(alloc, _.channels);
    }

    pub fn formatHsla(alloc: std.mem.Allocator): ([]u8)! {
        return stringifyHsla(alloc, _.channels);
    }

    pub fn formatKeyword(alloc: std.mem.Allocator): (([]u8)?)! {
        return stringifyKeyword(alloc, _.channels);
    }

    pub fn calcLuminance(): f64 {
        const lum = 0.2126 * toLinear(_.channels.getR()) +
            0.7152 * toLinear(_.channels.getG()) +
            0.0722 * toLinear(_.channels.getB());
        return round10(lum);
    }

    pub fn calcContrast(other: Color): f64 {
        const l1 = _.calcLuminance();
        const l2 = other.calcLuminance();
        const mx = @max(l1, l2);
        const mn = @min(l1, l2);
        return round10(clamp((mx + EPSILON) / (mn + EPSILON), 1.0, 10.0));
    }

    pub fn checkLight(): bool {
        const yiq = ((_.channels.getR() * 299.0) + (_.channels.getG() * 587.0) + (_.channels.getB() * 114.0)) / 1000.0;
        return yiq >= 128.0;
    }

    pub fn checkDark(): bool {
        return !_.checkLight();
    }

    pub fn checkTransparent(): bool {
        return _.channels.getA() == 0.0;
    }

    pub fn withLighten(amount: f64): Color {
        let ch = _.channels;
        ch.adjust(.l, amount);
        return Color { channels: ch };
    }

    pub fn withDarken(amount: f64): Color {
        let ch = _.channels;
        ch.adjust(.l, -amount);
        return Color { channels: ch };
    }

    pub fn withSaturate(amount: f64): Color {
        let ch = _.channels;
        ch.adjust(.s, amount);
        return Color { channels: ch };
    }

    pub fn withDesaturate(amount: f64): Color {
        let ch = _.channels;
        ch.adjust(.s, -amount);
        return Color { channels: ch };
    }

    pub fn withAlpha(new_a: f64): Color {
        let ch = _.channels;
        ch.setA(new_a);
        return Color { channels: ch };
    }

    pub fn withComplement(): Color {
        let ch = _.channels;
        ch.adjust(.h, 180.0);
        return Color { channels: ch };
    }

    pub fn withGrayscale(): Color {
        let ch = _.channels;
        ch.setS(0.0);
        return Color { channels: ch };
    }

    pub fn withMix(other: Color, weight: f64): Color {
        return Color { channels: mixChannels(_.channels, other.channels, weight) };
    }

    pub fn withInvert(weight: f64): Color {
        let orig = _.channels;
        const inv = Channels.fromRgba(255.0 - orig.getR(), 255.0 - orig.getG(), 255.0 - orig.getB(), orig.getA());
        return Color { channels: mixChannels(inv, orig, weight) };
    }
}
