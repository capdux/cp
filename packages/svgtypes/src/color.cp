// Copyright 2021 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/color.rs`).

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream, isHexDigit } from "./stream.cp";
import { parseAngle, parseListAngle } from "./geometry.cp";
import { lookupNamedColor } from "./colors.cp";

/// Representation of the `<color>` type (CSS Color 3 + CSS Color 4 hex/hwb).
pub struct Color {
    red: u8;
    green: u8;
    blue: u8;
    alpha: u8;

    /// Constructs a new `Color` from RGB values (alpha = 255).
    pub static fn newRgb(red: u8, green: u8, blue: u8): Color {
        return Color { red: red, green: green, blue: blue, alpha: 255 };
    }

    /// Constructs a new `Color` from RGBA values.
    pub static fn newRgba(red: u8, green: u8, blue: u8, alpha: u8): Color {
        return Color { red: red, green: green, blue: blue, alpha: alpha };
    }

    /// Constructs a new `Color` from RGB values in `0.0..=1.0`.
    pub static fn newRgbF32(red: f32, green: f32, blue: f32): Color {
        return Color {
            red: floatToU8(@as(f64, red) * 255.0),
            green: floatToU8(@as(f64, green) * 255.0),
            blue: floatToU8(@as(f64, blue) * 255.0),
            alpha: 255,
        };
    }

    /// Constructs a new `Color` set to black (`#000000`).
    pub static fn black(): Color {
        return Color.newRgb(0, 0, 0);
    }

    /// Constructs a new `Color` set to white (`#ffffff`).
    pub static fn white(): Color {
        return Color.newRgb(255, 255, 255);
    }

    /// Constructs a new `Color` set to gray (`#808080`).
    pub static fn gray(): Color {
        return Color.newRgb(128, 128, 128);
    }

    /// Constructs a new `Color` set to red (`#ff0000`).
    pub static fn colorRed(): Color {
        return Color.newRgb(255, 0, 0);
    }

    /// Constructs a new `Color` set to green (`#008000`).
    pub static fn colorGreen(): Color {
        return Color.newRgb(0, 128, 0);
    }

    /// Constructs a new `Color` set to blue (`#0000ff`).
    pub static fn colorBlue(): Color {
        return Color.newRgb(0, 0, 255);
    }

    /// Parses CSS3 / CSS4 `Color` from `text`.
    pub static fn fromStr(text: []const u8): Color! {
        let s = Stream.from(text);
        const color = try parseColor(*s);
        s.skipSpaces();
        if (!s.atEnd()) {
            return SvgError.UnexpectedData;
        }
        return color;
    }

    /// Compares two `Color` values for equality.
    pub fn eql(other: Color): bool {
        return _.red == other.red
            && _.green == other.green
            && _.blue == other.blue
            && _.alpha == other.alpha;
    }
}

/// Tries to parse a color from `s` without advancing `s` on failure.
pub fn tryParseColor(s: *Stream): Color? {
    let copy = Stream { text: s.text, cursor: s.cursor };
    const color = parseColor(*copy) catch return null;
    s.cursor = copy.cursor;
    return color;
}

/// Parses a `<color>` from `s`.
pub fn parseColor(s: *Stream): Color! {
    s.skipSpaces();
    let color = Color.black();

    const first = try s.currByte();
    if (first == '#') {
        s.advance(1);
        const color_str = s.consumeBytesWhile(isHexDigit);
        switch (color_str.len) {
            6 => {
                color.red = hexPair(color_str[0], color_str[1]);
                color.green = hexPair(color_str[2], color_str[3]);
                color.blue = hexPair(color_str[4], color_str[5]);
            },
            8 => {
                color.red = hexPair(color_str[0], color_str[1]);
                color.green = hexPair(color_str[2], color_str[3]);
                color.blue = hexPair(color_str[4], color_str[5]);
                color.alpha = hexPair(color_str[6], color_str[7]);
            },
            3 => {
                color.red = shortHex(color_str[0]);
                color.green = shortHex(color_str[1]);
                color.blue = shortHex(color_str[2]);
            },
            4 => {
                color.red = shortHex(color_str[0]);
                color.green = shortHex(color_str[1]);
                color.blue = shortHex(color_str[2]);
                color.alpha = shortHex(color_str[3]);
            },
            else => return SvgError.InvalidValue,
        }
        return color;
    }

    const name = s.consumeAsciiIdent();
    if (std.ascii.eqlIgnoreCase(name, "rgb") || std.ascii.eqlIgnoreCase(name, "rgba")) {
        try s.consumeByte('(');
        let is_percent = false;
        const value = try s.parseNumber();
        if (std.mem.startsWith(u8, s.sliceTail(), "%")) {
            s.advance(1);
            is_percent = true;
        }
        s.skipSpaces();
        s.parseListSeparator();

        if (is_percent) {
            color.red = floatToU8((value / 100.0) * 255.0);
            color.green = floatToU8((try s.parseListNumberOrPercent()) * 255.0);
            color.blue = floatToU8((try s.parseListNumberOrPercent()) * 255.0);
        } else {
            color.red = floatToU8(value);
            color.green = floatToU8(try s.parseListNumber());
            color.blue = floatToU8(try s.parseListNumber());
        }

        s.skipSpaces();
        if (!std.mem.startsWith(u8, s.sliceTail(), ")")) {
            if (s.isCurrByteEq('/')) {
                s.advance(1);
                s.skipSpaces();
            }
            color.alpha = floatToU8((try s.parseListNumber()) * 255.0);
        }
        s.skipSpaces();
        try s.consumeByte(')');
        return color;
    }

    if (std.ascii.eqlIgnoreCase(name, "hsl") || std.ascii.eqlIgnoreCase(name, "hsla")) {
        try s.consumeByte('(');
        let hue = (try parseListAngle(s)).toDegrees();
        hue = @mod(@mod(hue, 360.0) + 360.0, 360.0);

        const saturation = f64Bound(0.0, try s.parseListNumberOrPercent(), 1.0);
        const lightness = f64Bound(0.0, try s.parseListNumberOrPercent(), 1.0);
        color = hslToRgb((hue as f32) / 60.0, saturation as f32, lightness as f32);

        s.skipSpaces();
        if (!std.mem.startsWith(u8, s.sliceTail(), ")")) {
            if (s.isCurrByteEq('/')) {
                s.advance(1);
                s.skipSpaces();
            }
            color.alpha = floatToU8((try s.parseListNumberOrPercent()) * 255.0);
        }
        s.skipSpaces();
        try s.consumeByte(')');
        return color;
    }

    if (std.ascii.eqlIgnoreCase(name, "hwb")) {
        try s.consumeByte('(');
        let hue = (try parseAngle(s)).toDegrees();
        hue = @mod(@mod(hue, 360.0) + 360.0, 360.0);

        const white = f64Bound(0.0, try parseHwbComponent(s), 1.0);
        const black = f64Bound(0.0, try parseHwbComponent(s), 1.0);
        color = hwbToRgb((hue as f32) / 60.0, white as f32, black as f32);

        s.skipSpaces();
        if (s.isCurrByteEq('/')) {
            s.advance(1);
            color.alpha = floatToU8((try s.parseNumberOrPercent()) * 255.0);
        }
        s.skipSpaces();
        try s.consumeByte(')');
        return color;
    }

    if (entry := lookupNamedColor(name)) {
        return Color.newRgba(entry.red, entry.green, entry.blue, entry.alpha);
    }
    return SvgError.InvalidValue;
}

fn parseHwbComponent(s: *Stream): f64! {
    const n = try s.parseNumber();
    if (std.mem.startsWith(u8, s.sliceTail(), "%")) {
        s.advance(1);
    }
    return n / 100.0;
}

fn floatToU8(v: f64): u8 {
    const clamped = f64Bound(0.0, @round(v), 255.0);
    return @as(u8, @intFromFloat(clamped));
}

fn fromHex(c: u8): u8 {
    if (c >= '0' && c <= '9') { return c - '0'; }
    if (c >= 'a' && c <= 'f') { return c - 'a' + 10; }
    if (c >= 'A' && c <= 'F') { return c - 'A' + 10; }
    return 0;
}

fn shortHex(c: u8): u8 {
    const h = fromHex(c);
    return (h << 4) | h;
}

fn hexPair(c1: u8, c2: u8): u8 {
    const h1 = fromHex(c1);
    const h2 = fromHex(c2);
    return (h1 << 4) | h2;
}

struct RgbF32 {
    r: f32;
    g: f32;
    b: f32;
}

fn hslToRgb(hue: f32, saturation: f32, lightness: f32): Color {
    const rgb = hslToRgbF32(hue, saturation, lightness);
    return Color.newRgbF32(rgb.r, rgb.g, rgb.b);
}

fn hslToRgbF32(hue: f32, saturation: f32, lightness: f32): RgbF32 {
    const t2 = if (lightness <= 0.5)
        lightness * (saturation + 1.0)
    else
        lightness + saturation - (lightness * saturation);
    const t1 = lightness * 2.0 - t2;
    return RgbF32 {
        r: hueToRgb(t1, t2, hue + 2.0),
        g: hueToRgb(t1, t2, hue),
        b: hueToRgb(t1, t2, hue - 2.0),
    };
}

fn hueToRgb(t1: f32, t2: f32, hue_in: f32): f32 {
    let hue = hue_in;
    if (hue < 0.0) { hue += 6.0; }
    if (hue >= 6.0) { hue -= 6.0; }
    if (hue < 1.0) { return (t2 - t1) * hue + t1; }
    if (hue < 3.0) { return t2; }
    if (hue < 4.0) { return (t2 - t1) * (4.0 - hue) + t1; }
    return t1;
}

fn hwbToRgb(hue: f32, white: f32, black: f32): Color {
    if (white + black >= 1.0) {
        const gray = white / (white + black);
        return Color.newRgbF32(gray, gray, gray);
    }
    const factor = 1.0 - white - black;
    const base = hslToRgbF32(hue, 1.0, 0.5);
    return Color.newRgbF32(
        base.r * factor + white,
        base.g * factor + white,
        base.b * factor + white,
    );
}

fn f64Bound(min_v: f64, val: f64, max_v: f64): f64 {
    if (val < min_v) { return min_v; }
    if (val > max_v) { return max_v; }
    return val;
}
