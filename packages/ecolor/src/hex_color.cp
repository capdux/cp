// CSS Color 4 runtime hex color parser & formatter for ecolor (crates.io/ecolor@0.38.0)
// Mirrors upstream `ecolor/src/hex_color_runtime.rs` and `hex_color_macro.rs`.

const std = @import("std");
import { hexVal, hexCharLower } from "cap:ascii";
import { Color32 } from "./color32.cp";

pub const ParseHexColorError = error{
    MissingHash,
    InvalidLength,
    InvalidHexDigit,
};

/// CSS Color 4 hex format variant (3, 4, 6, or 8 hex digits).
pub enum HexColorKind: u8 {
    Hex3,
    Hex4,
    Hex6,
    Hex8,
}

/// Wrapper around `Color32` preserving its CSS hex format (3, 4, 6, or 8 digits).
pub struct HexColor {
    pub kind: HexColorKind,
    pub value: Color32,

    pub static fn hex3(c: Color32): HexColor {
        return HexColor{ kind: HexColorKind.Hex3, value: c };
    }

    pub static fn hex4(c: Color32): HexColor {
        return HexColor{ kind: HexColorKind.Hex4, value: c };
    }

    pub static fn hex6(c: Color32): HexColor {
        return HexColor{ kind: HexColorKind.Hex6, value: c };
    }

    pub static fn hex8(c: Color32): HexColor {
        return HexColor{ kind: HexColorKind.Hex8, value: c };
    }

    /// Retrieves the inner `Color32`.
    pub fn color(): Color32 {
        return _.value;
    }

    /// Parses a `#RGB`, `#RGBA`, `#RRGGBB`, or `#RRGGBBAA` hex color string.
    pub static fn fromStr(s: []const u8): ParseHexColorError!HexColor {
        if (s.len == 0 || s[0] != '#') {
            return ParseHexColorError.MissingHash;
        }
        return try HexColor.fromStrWithoutHash(s[1..]);
    }

    /// Parses a hex color string without the leading `#`.
    pub static fn fromStrWithoutHash(s: []const u8): ParseHexColorError!HexColor {
        if (s.len == 3) {
            const r4 = hexVal(s[0]) ?? return ParseHexColorError.InvalidHexDigit;
            const g4 = hexVal(s[1]) ?? return ParseHexColorError.InvalidHexDigit;
            const b4 = hexVal(s[2]) ?? return ParseHexColorError.InvalidHexDigit;
            return HexColor.hex3(Color32.fromRgb((r4 << 4) | r4, (g4 << 4) | g4, (b4 << 4) | b4));
        }
        if (s.len == 4) {
            const r4 = hexVal(s[0]) ?? return ParseHexColorError.InvalidHexDigit;
            const g4 = hexVal(s[1]) ?? return ParseHexColorError.InvalidHexDigit;
            const b4 = hexVal(s[2]) ?? return ParseHexColorError.InvalidHexDigit;
            const a4 = hexVal(s[3]) ?? return ParseHexColorError.InvalidHexDigit;
            return HexColor.hex4(Color32.fromRgbaUnmultiplied(
                (r4 << 4) | r4,
                (g4 << 4) | g4,
                (b4 << 4) | b4,
                (a4 << 4) | a4,
            ));
        }
        if (s.len == 6) {
            const r = try parseHexByte(s[0], s[1]);
            const g = try parseHexByte(s[2], s[3]);
            const b = try parseHexByte(s[4], s[5]);
            return HexColor.hex6(Color32.fromRgb(r, g, b));
        }
        if (s.len == 8) {
            const r = try parseHexByte(s[0], s[1]);
            const g = try parseHexByte(s[2], s[3]);
            const b = try parseHexByte(s[4], s[5]);
            const a = try parseHexByte(s[6], s[7]);
            return HexColor.hex8(Color32.fromRgbaUnmultiplied(r, g, b, a));
        }
        return ParseHexColorError.InvalidLength;
    }

    /// Formats this `HexColor` into a newly allocated CSS hex string (`#rgb`, `#rgba`, `#rrggbb`, or `#rrggbbaa`).
    pub fn toString(alloc: std.mem.Allocator): ![]u8 {
        const rgba = _.value.toSrgbaUnmultiplied();
        return switch (_.kind) {
            .Hex3 => {
                let out = try unsafe { alloc.alloc(u8, 4) };
                out[0] = '#';
                out[1] = hexCharLower(rgba[0] >> 4);
                out[2] = hexCharLower(rgba[1] >> 4);
                out[3] = hexCharLower(rgba[2] >> 4);
                return out;
            },
            .Hex4 => {
                let out = try unsafe { alloc.alloc(u8, 5) };
                out[0] = '#';
                out[1] = hexCharLower(rgba[0] >> 4);
                out[2] = hexCharLower(rgba[1] >> 4);
                out[3] = hexCharLower(rgba[2] >> 4);
                out[4] = hexCharLower(rgba[3] >> 4);
                return out;
            },
            .Hex6 => {
                let out = try unsafe { alloc.alloc(u8, 7) };
                out[0] = '#';
                out[1] = hexCharLower(rgba[0] >> 4);
                out[2] = hexCharLower(rgba[0] & 0x0F);
                out[3] = hexCharLower(rgba[1] >> 4);
                out[4] = hexCharLower(rgba[1] & 0x0F);
                out[5] = hexCharLower(rgba[2] >> 4);
                out[6] = hexCharLower(rgba[2] & 0x0F);
                return out;
            },
            .Hex8 => {
                let out = try unsafe { alloc.alloc(u8, 9) };
                out[0] = '#';
                out[1] = hexCharLower(rgba[0] >> 4);
                out[2] = hexCharLower(rgba[0] & 0x0F);
                out[3] = hexCharLower(rgba[1] >> 4);
                out[4] = hexCharLower(rgba[1] & 0x0F);
                out[5] = hexCharLower(rgba[2] >> 4);
                out[6] = hexCharLower(rgba[2] & 0x0F);
                out[7] = hexCharLower(rgba[3] >> 4);
                out[8] = hexCharLower(rgba[3] & 0x0F);
                return out;
            },
        };
    }

    pub fn eql(other: HexColor): bool {
        return _.kind == other.kind && _.value.eql(other.value);
    }
}

fn parseHexByte(hi_ch: u8, lo_ch: u8): ParseHexColorError!u8 {
    const hi = hexVal(hi_ch) ?? return ParseHexColorError.InvalidHexDigit;
    const lo = hexVal(lo_ch) ?? return ParseHexColorError.InvalidHexDigit;
    return (hi << 4) | lo;
}

/// Parses a CSS hex color string into `Color32` (mirrors `Color32::from_hex` and `hex_color!`).
pub fn color32FromHex(hex: []const u8): ParseHexColorError!Color32 {
    const hc = try HexColor.fromStr(hex);
    return hc.color();
}

/// Convenience alias mirroring `ecolor::hex_color!`.
pub fn hexColor(hex: []const u8): ParseHexColorError!Color32 {
    return try color32FromHex(hex);
}

/// Formats a `Color32` as a lossless 8-digit lowercase hex string (`#rrggbbaa`).
pub fn color32ToHex(alloc: std.mem.Allocator, c: Color32): ![]u8 {
    return try HexColor.hex8(c).toString(alloc);
}
