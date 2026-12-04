// Source: crates.io/cssparser (https://github.com/servo/rust-cssparser)
// General CSS Color Level 4 parsing & serialization utilities (1:1 port of color.rs).
// Reference: https://drafts.csswg.org/css-color-4/

import {
    CssBuffer,
    strEqIgnoreAsciiCase,
} from "./cow_rc_str.cp";
import {
    SourceLocation,
    Token,
} from "./tokenizer.cp";
import {
    BasicParseError,
    Parser,
    locNewBasicUnexpectedTokenError,
} from "./parser.cp";
import {
    ToCss,
    floatF32ToCss,
} from "./serializer.cp";

/// The opaque alpha value of `1.0`.
pub const OPAQUE: f32 = 1.0;

/// An RGB color triplet `(r, g, b)` with 8-bit channels.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RgbColor {
    /// Red channel (`0..=255`).
    pub r: u8,
    /// Green channel (`0..=255`).
    pub g: u8,
    /// Blue channel (`0..=255`).
    pub b: u8,
}

/// An RGBA color `(r, g, b, alpha)` where `alpha` is in `[0.0, 1.0]`.
@[Copy, Clone, PartialEq, Debug]
pub struct RgbaColor {
    /// Red channel (`0..=255`).
    pub r: u8,
    /// Green channel (`0..=255`).
    pub g: u8,
    /// Blue channel (`0..=255`).
    pub b: u8,
    /// Alpha channel (`0.0..=1.0`).
    pub alpha: f32,
}

/// An entry in the CSS Color Level 4 named color table.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NamedColorEntry {
    /// Lowercase ASCII color keyword (e.g. `"rebeccapurple"`).
    pub name: string,
    /// Corresponding sRGB triplet.
    pub rgb: RgbColor,
}

/// Clamp a `0.0..=1.0` unit float to a `0..=255` `u8` using round-half-away-from-zero.
///
/// Mirrors Rust `cssparser::color::clamp_unit_f32`.
pub fn clamp_unit_f32(val: f32): u8 {
    return clamp_floor_256_f32(val * 255.0);
}

/// Round and clamp a single `f32` to `[0, 255]` as `u8`.
///
/// Mirrors Rust `cssparser::color::clamp_floor_256_f32`.
pub fn clamp_floor_256_f32(val: f32): u8 {
    const rounded = @round(val);
    if (rounded <= 0.0) {
        return 0;
    }
    if (rounded >= 255.0) {
        return 255;
    }
    return rounded as u8;
}

/// Serialize the alpha component of a CSS color according to CSS Color Level 4 §15.
///
/// Mirrors Rust `cssparser::color::serialize_color_alpha`.
/// Reference: https://drafts.csswg.org/css-color-4/#serializing-alpha-values
pub fn serialize_color_alpha(
    dest: *CssBuffer,
    alpha_opt: f32?,
    legacy_syntax: bool,
): bool {
    if (alpha := alpha_opt) {
        if (alpha == OPAQUE) {
            return true;
        }
        if (legacy_syntax) {
            * = dest.writeStr(", ");
        } else {
            * = dest.writeStr(" / ");
        }
        let rounded_alpha = @round(alpha * 100.0) / 100.0;
        if (clamp_unit_f32(rounded_alpha) != clamp_unit_f32(alpha)) {
            rounded_alpha = @round(alpha * 1000.0) / 1000.0;
        }
        return floatF32ToCss(rounded_alpha, dest);
    }
    return dest.writeStr(" / none");
}

/// A predefined CSS Color Level 4 color space.
///
/// Mirrors Rust `cssparser::color::PredefinedColorSpace`.
/// Reference: https://drafts.csswg.org/css-color-4/#predefined
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum PredefinedColorSpace: u8 {
    /// `srgb`
    Srgb = 0,
    /// `srgb-linear`
    SrgbLinear = 1,
    /// `display-p3`
    DisplayP3 = 2,
    /// `display-p3-linear`
    DisplayP3Linear = 3,
    /// `a98-rgb`
    A98Rgb = 4,
    /// `prophoto-rgb`
    ProphotoRgb = 5,
    /// `rec2020`
    Rec2020 = 6,
    /// `xyz-d50`
    XyzD50 = 7,
    /// `xyz` / `xyz-d65`
    XyzD65 = 8,

    /// Parse a `PredefinedColorSpace` identifier from `input`.
    pub static fn parse(input: *Parser): ColorSpaceResult {
        const location = input.currentSourceLocation();
        const ident_res = input.expectIdent();
        if (!ident_res.is_ok) {
            return ColorSpaceResult.err(ident_res.err_val);
        }
        const ident = ident_res.ok_val;
        const s = ident.asStr();
        if (strEqIgnoreAsciiCase(s, "srgb")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.Srgb);
        }
        if (strEqIgnoreAsciiCase(s, "srgb-linear")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.SrgbLinear);
        }
        if (strEqIgnoreAsciiCase(s, "display-p3")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.DisplayP3);
        }
        if (strEqIgnoreAsciiCase(s, "display-p3-linear")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.DisplayP3Linear);
        }
        if (strEqIgnoreAsciiCase(s, "a98-rgb")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.A98Rgb);
        }
        if (strEqIgnoreAsciiCase(s, "prophoto-rgb")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.ProphotoRgb);
        }
        if (strEqIgnoreAsciiCase(s, "rec2020")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.Rec2020);
        }
        if (strEqIgnoreAsciiCase(s, "xyz-d50")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.XyzD50);
        }
        if (strEqIgnoreAsciiCase(s, "xyz") || strEqIgnoreAsciiCase(s, "xyz-d65")) {
            return ColorSpaceResult.ok(PredefinedColorSpace.XyzD65);
        }
        return ColorSpaceResult.err(
            locNewBasicUnexpectedTokenError(location, Token.ident(ident)),
        );
    }
}

/// Result returned by `PredefinedColorSpace.parse`.
@[Clone, Debug]
pub struct ColorSpaceResult {
    /// Whether parsing succeeded.
    pub is_ok: bool,
    /// Parsed color space when `is_ok == true`.
    pub ok_val: PredefinedColorSpace,
    /// Parse error details when `is_ok == false`.
    pub err_val: BasicParseError,

    pub static fn ok(cs: PredefinedColorSpace): ColorSpaceResult {
        return ColorSpaceResult{
            is_ok: true,
            ok_val: cs,
            err_val: BasicParseError.endOfInput(SourceLocation.defaultLoc()),
        };
    }

    pub static fn err(e: BasicParseError): ColorSpaceResult {
        return ColorSpaceResult{
            is_ok: false,
            ok_val: PredefinedColorSpace.Srgb,
            err_val: e,
        };
    }
}

impl ToCss for PredefinedColorSpace {
    pub fn toCss(dest: *CssBuffer): bool {
        const name = switch (_) {
            .Srgb => "srgb",
            .SrgbLinear => "srgb-linear",
            .DisplayP3 => "display-p3",
            .DisplayP3Linear => "display-p3-linear",
            .A98Rgb => "a98-rgb",
            .ProphotoRgb => "prophoto-rgb",
            .Rec2020 => "rec2020",
            .XyzD50 => "xyz-d50",
            .XyzD65 => "xyz-d65",
        };
        return dest.writeStr(name);
    }

    pub fn toCssString(): string {
        let buf = CssBuffer.new();
        * = _.toCss(*buf);
        return buf.asStr();
    }
}

/// Decode a single ASCII hexadecimal digit (`0-9`, `a-f`, `A-F`) to `0..=15`, or `null`.
pub fn fromHex(c: u8): u8? {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return null;
}

/// Parse a CSS hex color hash (without the leading `#` character) of length 3, 4, 6, or 8.
///
/// Mirrors Rust `cssparser::color::parse_hash_color`.
pub fn parse_hash_color(value: []const u8): RgbaColor? {
    if (value.len == 8) {
        const h0 = fromHex(value[0]) ?? return null;
        const h1 = fromHex(value[1]) ?? return null;
        const h2 = fromHex(value[2]) ?? return null;
        const h3 = fromHex(value[3]) ?? return null;
        const h4 = fromHex(value[4]) ?? return null;
        const h5 = fromHex(value[5]) ?? return null;
        const h6 = fromHex(value[6]) ?? return null;
        const h7 = fromHex(value[7]) ?? return null;
        return RgbaColor{
            r: h0 * 16 + h1,
            g: h2 * 16 + h3,
            b: h4 * 16 + h5,
            alpha: ((h6 * 16 + h7) as f32) / 255.0,
        };
    }
    if (value.len == 6) {
        const h0 = fromHex(value[0]) ?? return null;
        const h1 = fromHex(value[1]) ?? return null;
        const h2 = fromHex(value[2]) ?? return null;
        const h3 = fromHex(value[3]) ?? return null;
        const h4 = fromHex(value[4]) ?? return null;
        const h5 = fromHex(value[5]) ?? return null;
        return RgbaColor{
            r: h0 * 16 + h1,
            g: h2 * 16 + h3,
            b: h4 * 16 + h5,
            alpha: OPAQUE,
        };
    }
    if (value.len == 4) {
        const h0 = fromHex(value[0]) ?? return null;
        const h1 = fromHex(value[1]) ?? return null;
        const h2 = fromHex(value[2]) ?? return null;
        const h3 = fromHex(value[3]) ?? return null;
        return RgbaColor{
            r: h0 * 17,
            g: h1 * 17,
            b: h2 * 17,
            alpha: ((h3 * 17) as f32) / 255.0,
        };
    }
    if (value.len == 3) {
        const h0 = fromHex(value[0]) ?? return null;
        const h1 = fromHex(value[1]) ?? return null;
        const h2 = fromHex(value[2]) ?? return null;
        return RgbaColor{
            r: h0 * 17,
            g: h1 * 17,
            b: h2 * 17,
            alpha: OPAQUE,
        };
    }
    return null;
}

/// Complete table of all 148 CSS Color Level 4 named colors (migrated from `ascii_case_insensitive_phf_map!`).
pub const NAMED_COLORS: [148]NamedColorEntry = [
    NamedColorEntry{ name: "black", rgb: RgbColor{ r: 0, g: 0, b: 0 } },
    NamedColorEntry{ name: "silver", rgb: RgbColor{ r: 192, g: 192, b: 192 } },
    NamedColorEntry{ name: "gray", rgb: RgbColor{ r: 128, g: 128, b: 128 } },
    NamedColorEntry{ name: "white", rgb: RgbColor{ r: 255, g: 255, b: 255 } },
    NamedColorEntry{ name: "maroon", rgb: RgbColor{ r: 128, g: 0, b: 0 } },
    NamedColorEntry{ name: "red", rgb: RgbColor{ r: 255, g: 0, b: 0 } },
    NamedColorEntry{ name: "purple", rgb: RgbColor{ r: 128, g: 0, b: 128 } },
    NamedColorEntry{ name: "fuchsia", rgb: RgbColor{ r: 255, g: 0, b: 255 } },
    NamedColorEntry{ name: "green", rgb: RgbColor{ r: 0, g: 128, b: 0 } },
    NamedColorEntry{ name: "lime", rgb: RgbColor{ r: 0, g: 255, b: 0 } },
    NamedColorEntry{ name: "olive", rgb: RgbColor{ r: 128, g: 128, b: 0 } },
    NamedColorEntry{ name: "yellow", rgb: RgbColor{ r: 255, g: 255, b: 0 } },
    NamedColorEntry{ name: "navy", rgb: RgbColor{ r: 0, g: 0, b: 128 } },
    NamedColorEntry{ name: "blue", rgb: RgbColor{ r: 0, g: 0, b: 255 } },
    NamedColorEntry{ name: "teal", rgb: RgbColor{ r: 0, g: 128, b: 128 } },
    NamedColorEntry{ name: "aqua", rgb: RgbColor{ r: 0, g: 255, b: 255 } },
    NamedColorEntry{ name: "aliceblue", rgb: RgbColor{ r: 240, g: 248, b: 255 } },
    NamedColorEntry{ name: "antiquewhite", rgb: RgbColor{ r: 250, g: 235, b: 215 } },
    NamedColorEntry{ name: "aquamarine", rgb: RgbColor{ r: 127, g: 255, b: 212 } },
    NamedColorEntry{ name: "azure", rgb: RgbColor{ r: 240, g: 255, b: 255 } },
    NamedColorEntry{ name: "beige", rgb: RgbColor{ r: 245, g: 245, b: 220 } },
    NamedColorEntry{ name: "bisque", rgb: RgbColor{ r: 255, g: 228, b: 196 } },
    NamedColorEntry{ name: "blanchedalmond", rgb: RgbColor{ r: 255, g: 235, b: 205 } },
    NamedColorEntry{ name: "blueviolet", rgb: RgbColor{ r: 138, g: 43, b: 226 } },
    NamedColorEntry{ name: "brown", rgb: RgbColor{ r: 165, g: 42, b: 42 } },
    NamedColorEntry{ name: "burlywood", rgb: RgbColor{ r: 222, g: 184, b: 135 } },
    NamedColorEntry{ name: "cadetblue", rgb: RgbColor{ r: 95, g: 158, b: 160 } },
    NamedColorEntry{ name: "chartreuse", rgb: RgbColor{ r: 127, g: 255, b: 0 } },
    NamedColorEntry{ name: "chocolate", rgb: RgbColor{ r: 210, g: 105, b: 30 } },
    NamedColorEntry{ name: "coral", rgb: RgbColor{ r: 255, g: 127, b: 80 } },
    NamedColorEntry{ name: "cornflowerblue", rgb: RgbColor{ r: 100, g: 149, b: 237 } },
    NamedColorEntry{ name: "cornsilk", rgb: RgbColor{ r: 255, g: 248, b: 220 } },
    NamedColorEntry{ name: "crimson", rgb: RgbColor{ r: 220, g: 20, b: 60 } },
    NamedColorEntry{ name: "cyan", rgb: RgbColor{ r: 0, g: 255, b: 255 } },
    NamedColorEntry{ name: "darkblue", rgb: RgbColor{ r: 0, g: 0, b: 139 } },
    NamedColorEntry{ name: "darkcyan", rgb: RgbColor{ r: 0, g: 139, b: 139 } },
    NamedColorEntry{ name: "darkgoldenrod", rgb: RgbColor{ r: 184, g: 134, b: 11 } },
    NamedColorEntry{ name: "darkgray", rgb: RgbColor{ r: 169, g: 169, b: 169 } },
    NamedColorEntry{ name: "darkgreen", rgb: RgbColor{ r: 0, g: 100, b: 0 } },
    NamedColorEntry{ name: "darkgrey", rgb: RgbColor{ r: 169, g: 169, b: 169 } },
    NamedColorEntry{ name: "darkkhaki", rgb: RgbColor{ r: 189, g: 183, b: 107 } },
    NamedColorEntry{ name: "darkmagenta", rgb: RgbColor{ r: 139, g: 0, b: 139 } },
    NamedColorEntry{ name: "darkolivegreen", rgb: RgbColor{ r: 85, g: 107, b: 47 } },
    NamedColorEntry{ name: "darkorange", rgb: RgbColor{ r: 255, g: 140, b: 0 } },
    NamedColorEntry{ name: "darkorchid", rgb: RgbColor{ r: 153, g: 50, b: 204 } },
    NamedColorEntry{ name: "darkred", rgb: RgbColor{ r: 139, g: 0, b: 0 } },
    NamedColorEntry{ name: "darksalmon", rgb: RgbColor{ r: 233, g: 150, b: 122 } },
    NamedColorEntry{ name: "darkseagreen", rgb: RgbColor{ r: 143, g: 188, b: 143 } },
    NamedColorEntry{ name: "darkslateblue", rgb: RgbColor{ r: 72, g: 61, b: 139 } },
    NamedColorEntry{ name: "darkslategray", rgb: RgbColor{ r: 47, g: 79, b: 79 } },
    NamedColorEntry{ name: "darkslategrey", rgb: RgbColor{ r: 47, g: 79, b: 79 } },
    NamedColorEntry{ name: "darkturquoise", rgb: RgbColor{ r: 0, g: 206, b: 209 } },
    NamedColorEntry{ name: "darkviolet", rgb: RgbColor{ r: 148, g: 0, b: 211 } },
    NamedColorEntry{ name: "deeppink", rgb: RgbColor{ r: 255, g: 20, b: 147 } },
    NamedColorEntry{ name: "deepskyblue", rgb: RgbColor{ r: 0, g: 191, b: 255 } },
    NamedColorEntry{ name: "dimgray", rgb: RgbColor{ r: 105, g: 105, b: 105 } },
    NamedColorEntry{ name: "dimgrey", rgb: RgbColor{ r: 105, g: 105, b: 105 } },
    NamedColorEntry{ name: "dodgerblue", rgb: RgbColor{ r: 30, g: 144, b: 255 } },
    NamedColorEntry{ name: "firebrick", rgb: RgbColor{ r: 178, g: 34, b: 34 } },
    NamedColorEntry{ name: "floralwhite", rgb: RgbColor{ r: 255, g: 250, b: 240 } },
    NamedColorEntry{ name: "forestgreen", rgb: RgbColor{ r: 34, g: 139, b: 34 } },
    NamedColorEntry{ name: "gainsboro", rgb: RgbColor{ r: 220, g: 220, b: 220 } },
    NamedColorEntry{ name: "ghostwhite", rgb: RgbColor{ r: 248, g: 248, b: 255 } },
    NamedColorEntry{ name: "gold", rgb: RgbColor{ r: 255, g: 215, b: 0 } },
    NamedColorEntry{ name: "goldenrod", rgb: RgbColor{ r: 218, g: 165, b: 32 } },
    NamedColorEntry{ name: "greenyellow", rgb: RgbColor{ r: 173, g: 255, b: 47 } },
    NamedColorEntry{ name: "grey", rgb: RgbColor{ r: 128, g: 128, b: 128 } },
    NamedColorEntry{ name: "honeydew", rgb: RgbColor{ r: 240, g: 255, b: 240 } },
    NamedColorEntry{ name: "hotpink", rgb: RgbColor{ r: 255, g: 105, b: 180 } },
    NamedColorEntry{ name: "indianred", rgb: RgbColor{ r: 205, g: 92, b: 92 } },
    NamedColorEntry{ name: "indigo", rgb: RgbColor{ r: 75, g: 0, b: 130 } },
    NamedColorEntry{ name: "ivory", rgb: RgbColor{ r: 255, g: 255, b: 240 } },
    NamedColorEntry{ name: "khaki", rgb: RgbColor{ r: 240, g: 230, b: 140 } },
    NamedColorEntry{ name: "lavender", rgb: RgbColor{ r: 230, g: 230, b: 250 } },
    NamedColorEntry{ name: "lavenderblush", rgb: RgbColor{ r: 255, g: 240, b: 245 } },
    NamedColorEntry{ name: "lawngreen", rgb: RgbColor{ r: 124, g: 252, b: 0 } },
    NamedColorEntry{ name: "lemonchiffon", rgb: RgbColor{ r: 255, g: 250, b: 205 } },
    NamedColorEntry{ name: "lightblue", rgb: RgbColor{ r: 173, g: 216, b: 230 } },
    NamedColorEntry{ name: "lightcoral", rgb: RgbColor{ r: 240, g: 128, b: 128 } },
    NamedColorEntry{ name: "lightcyan", rgb: RgbColor{ r: 224, g: 255, b: 255 } },
    NamedColorEntry{ name: "lightgoldenrodyellow", rgb: RgbColor{ r: 250, g: 250, b: 210 } },
    NamedColorEntry{ name: "lightgray", rgb: RgbColor{ r: 211, g: 211, b: 211 } },
    NamedColorEntry{ name: "lightgreen", rgb: RgbColor{ r: 144, g: 238, b: 144 } },
    NamedColorEntry{ name: "lightgrey", rgb: RgbColor{ r: 211, g: 211, b: 211 } },
    NamedColorEntry{ name: "lightpink", rgb: RgbColor{ r: 255, g: 182, b: 193 } },
    NamedColorEntry{ name: "lightsalmon", rgb: RgbColor{ r: 255, g: 160, b: 122 } },
    NamedColorEntry{ name: "lightseagreen", rgb: RgbColor{ r: 32, g: 178, b: 170 } },
    NamedColorEntry{ name: "lightskyblue", rgb: RgbColor{ r: 135, g: 206, b: 250 } },
    NamedColorEntry{ name: "lightslategray", rgb: RgbColor{ r: 119, g: 136, b: 153 } },
    NamedColorEntry{ name: "lightslategrey", rgb: RgbColor{ r: 119, g: 136, b: 153 } },
    NamedColorEntry{ name: "lightsteelblue", rgb: RgbColor{ r: 176, g: 196, b: 222 } },
    NamedColorEntry{ name: "lightyellow", rgb: RgbColor{ r: 255, g: 255, b: 224 } },
    NamedColorEntry{ name: "limegreen", rgb: RgbColor{ r: 50, g: 205, b: 50 } },
    NamedColorEntry{ name: "linen", rgb: RgbColor{ r: 250, g: 240, b: 230 } },
    NamedColorEntry{ name: "magenta", rgb: RgbColor{ r: 255, g: 0, b: 255 } },
    NamedColorEntry{ name: "mediumaquamarine", rgb: RgbColor{ r: 102, g: 205, b: 170 } },
    NamedColorEntry{ name: "mediumblue", rgb: RgbColor{ r: 0, g: 0, b: 205 } },
    NamedColorEntry{ name: "mediumorchid", rgb: RgbColor{ r: 186, g: 85, b: 211 } },
    NamedColorEntry{ name: "mediumpurple", rgb: RgbColor{ r: 147, g: 112, b: 219 } },
    NamedColorEntry{ name: "mediumseagreen", rgb: RgbColor{ r: 60, g: 179, b: 113 } },
    NamedColorEntry{ name: "mediumslateblue", rgb: RgbColor{ r: 123, g: 104, b: 238 } },
    NamedColorEntry{ name: "mediumspringgreen", rgb: RgbColor{ r: 0, g: 250, b: 154 } },
    NamedColorEntry{ name: "mediumturquoise", rgb: RgbColor{ r: 72, g: 209, b: 204 } },
    NamedColorEntry{ name: "mediumvioletred", rgb: RgbColor{ r: 199, g: 21, b: 133 } },
    NamedColorEntry{ name: "midnightblue", rgb: RgbColor{ r: 25, g: 25, b: 112 } },
    NamedColorEntry{ name: "mintcream", rgb: RgbColor{ r: 245, g: 255, b: 250 } },
    NamedColorEntry{ name: "mistyrose", rgb: RgbColor{ r: 255, g: 228, b: 225 } },
    NamedColorEntry{ name: "moccasin", rgb: RgbColor{ r: 255, g: 228, b: 181 } },
    NamedColorEntry{ name: "navajowhite", rgb: RgbColor{ r: 255, g: 222, b: 173 } },
    NamedColorEntry{ name: "oldlace", rgb: RgbColor{ r: 253, g: 245, b: 230 } },
    NamedColorEntry{ name: "olivedrab", rgb: RgbColor{ r: 107, g: 142, b: 35 } },
    NamedColorEntry{ name: "orange", rgb: RgbColor{ r: 255, g: 165, b: 0 } },
    NamedColorEntry{ name: "orangered", rgb: RgbColor{ r: 255, g: 69, b: 0 } },
    NamedColorEntry{ name: "orchid", rgb: RgbColor{ r: 218, g: 112, b: 214 } },
    NamedColorEntry{ name: "palegoldenrod", rgb: RgbColor{ r: 238, g: 232, b: 170 } },
    NamedColorEntry{ name: "palegreen", rgb: RgbColor{ r: 152, g: 251, b: 152 } },
    NamedColorEntry{ name: "paleturquoise", rgb: RgbColor{ r: 175, g: 238, b: 238 } },
    NamedColorEntry{ name: "palevioletred", rgb: RgbColor{ r: 219, g: 112, b: 147 } },
    NamedColorEntry{ name: "papayawhip", rgb: RgbColor{ r: 255, g: 239, b: 213 } },
    NamedColorEntry{ name: "peachpuff", rgb: RgbColor{ r: 255, g: 218, b: 185 } },
    NamedColorEntry{ name: "peru", rgb: RgbColor{ r: 205, g: 133, b: 63 } },
    NamedColorEntry{ name: "pink", rgb: RgbColor{ r: 255, g: 192, b: 203 } },
    NamedColorEntry{ name: "plum", rgb: RgbColor{ r: 221, g: 160, b: 221 } },
    NamedColorEntry{ name: "powderblue", rgb: RgbColor{ r: 176, g: 224, b: 230 } },
    NamedColorEntry{ name: "rebeccapurple", rgb: RgbColor{ r: 102, g: 51, b: 153 } },
    NamedColorEntry{ name: "rosybrown", rgb: RgbColor{ r: 188, g: 143, b: 143 } },
    NamedColorEntry{ name: "royalblue", rgb: RgbColor{ r: 65, g: 105, b: 225 } },
    NamedColorEntry{ name: "saddlebrown", rgb: RgbColor{ r: 139, g: 69, b: 19 } },
    NamedColorEntry{ name: "salmon", rgb: RgbColor{ r: 250, g: 128, b: 114 } },
    NamedColorEntry{ name: "sandybrown", rgb: RgbColor{ r: 244, g: 164, b: 96 } },
    NamedColorEntry{ name: "seagreen", rgb: RgbColor{ r: 46, g: 139, b: 87 } },
    NamedColorEntry{ name: "seashell", rgb: RgbColor{ r: 255, g: 245, b: 238 } },
    NamedColorEntry{ name: "sienna", rgb: RgbColor{ r: 160, g: 82, b: 45 } },
    NamedColorEntry{ name: "skyblue", rgb: RgbColor{ r: 135, g: 206, b: 235 } },
    NamedColorEntry{ name: "slateblue", rgb: RgbColor{ r: 106, g: 90, b: 205 } },
    NamedColorEntry{ name: "slategray", rgb: RgbColor{ r: 112, g: 128, b: 144 } },
    NamedColorEntry{ name: "slategrey", rgb: RgbColor{ r: 112, g: 128, b: 144 } },
    NamedColorEntry{ name: "snow", rgb: RgbColor{ r: 255, g: 250, b: 250 } },
    NamedColorEntry{ name: "springgreen", rgb: RgbColor{ r: 0, g: 255, b: 127 } },
    NamedColorEntry{ name: "steelblue", rgb: RgbColor{ r: 70, g: 130, b: 180 } },
    NamedColorEntry{ name: "tan", rgb: RgbColor{ r: 210, g: 180, b: 140 } },
    NamedColorEntry{ name: "thistle", rgb: RgbColor{ r: 216, g: 191, b: 216 } },
    NamedColorEntry{ name: "tomato", rgb: RgbColor{ r: 255, g: 99, b: 71 } },
    NamedColorEntry{ name: "turquoise", rgb: RgbColor{ r: 64, g: 224, b: 208 } },
    NamedColorEntry{ name: "violet", rgb: RgbColor{ r: 238, g: 130, b: 238 } },
    NamedColorEntry{ name: "wheat", rgb: RgbColor{ r: 245, g: 222, b: 179 } },
    NamedColorEntry{ name: "whitesmoke", rgb: RgbColor{ r: 245, g: 245, b: 245 } },
    NamedColorEntry{ name: "yellowgreen", rgb: RgbColor{ r: 154, g: 205, b: 50 } },
];

/// Look up a CSS Color Level 4 named color (ASCII case-insensitive).
///
/// Mirrors Rust `cssparser::color::parse_named_color`.
/// Reference: https://drafts.csswg.org/css-color-4/#typedef-named-color
pub fn parse_named_color(ident: string): RgbColor? {
    if (ident.len < 3 || ident.len > 20) {
        return null;
    }
    let i: usize = 0;
    while (i < NAMED_COLORS.len) {
        if (strEqIgnoreAsciiCase(ident, NAMED_COLORS[i].name)) {
            return NAMED_COLORS[i].rgb;
        }
        i += 1;
    }
    return null;
}

/// Return a slice of all 148 CSS Color Level 4 named colors.
///
/// Mirrors Rust `cssparser::color::all_named_colors`.
pub fn all_named_colors(): []const NamedColorEntry {
    return NAMED_COLORS[0..148];
}
