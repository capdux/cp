// PDF 2D Affine Transform Matrix (CTM / Text Matrix), Page Sizes, Graphics State, and Inline Image Parser
// Ported from crates.io/lopdf@0.48.0 src/parser/inline_image_parser.rs & graphics primitives
const std = @import("std");
import { PdfErr, Object, Dictionary } from "./object.cp";

// Standard ISO / ANSI PDF page dimensions in points (1 pt = 1/72 inch)
pub struct PageSize {
    pub width: f64;
    pub height: f64;

    pub const A3: PageSize = PageSize{ width: 841.89, height: 1190.55 };
    pub const A4: PageSize = PageSize{ width: 595.28, height: 841.89 };
    pub const A5: PageSize = PageSize{ width: 419.53, height: 595.28 };
    pub const LETTER: PageSize = PageSize{ width: 612.0, height: 792.0 };
    pub const LEGAL: PageSize = PageSize{ width: 612.0, height: 1008.0 };
    pub const TABLOID: PageSize = PageSize{ width: 792.0, height: 1224.0 };

    pub fn landscape(): PageSize {
        return PageSize{ width: _.height, height: _.width };
    }
}

// 2D Affine transformation matrix [a b 0; c d 0; e f 1] (ISO 32000-1 Section 8.3.3)
pub struct PdfMatrix {
    pub a: f64 = 1.0;
    pub b: f64 = 0.0;
    pub c: f64 = 0.0;
    pub d: f64 = 1.0;
    pub e: f64 = 0.0;
    pub f: f64 = 0.0;

    pub const IDENTITY: PdfMatrix = PdfMatrix{};

    pub static fn translate(tx: f64, ty: f64): PdfMatrix {
        return PdfMatrix{ a: 1.0, b: 0.0, c: 0.0, d: 1.0, e: tx, f: ty };
    }

    pub static fn scale(sx: f64, sy: f64): PdfMatrix {
        return PdfMatrix{ a: sx, b: 0.0, c: 0.0, d: sy, e: 0.0, f: 0.0 };
    }

    pub static fn rotate(radians: f64): PdfMatrix {
        const cs = @cos(radians);
        const sn = @sin(radians);
        return PdfMatrix{ a: cs, b: sn, c: -sn, d: cs, e: 0.0, f: 0.0 };
    }

    pub fn mul(other: PdfMatrix): PdfMatrix {
        return PdfMatrix{
            a: _.a * other.a + _.b * other.c,
            b: _.a * other.b + _.b * other.d,
            c: _.c * other.a + _.d * other.c,
            d: _.c * other.b + _.d * other.d,
            e: _.e * other.a + _.f * other.c + other.e,
            f: _.e * other.b + _.f * other.d + other.f,
        };
    }

    pub fn transformX(x: f64, y: f64): f64 {
        return _.a * x + _.c * y + _.e;
    }

    pub fn transformY(x: f64, y: f64): f64 {
        return _.b * x + _.d * y + _.f;
    }

    pub fn determinant(): f64 {
        return _.a * _.d - _.b * _.c;
    }
}

pub struct GraphicsState {
    pub ctm: PdfMatrix = PdfMatrix.IDENTITY;
    pub line_width: f64 = 1.0;
    pub char_spacing: f64 = 0.0;
    pub word_spacing: f64 = 0.0;
    pub horizontal_scaling: f64 = 100.0;
    pub leading: f64 = 0.0;
    pub font_size: f64 = 12.0;
    pub text_rise: f64 = 0.0;
    pub fill_rgb: [3]f64 = [0.0, 0.0, 0.0];
    pub stroke_rgb: [3]f64 = [0.0, 0.0, 0.0];
}

// Expand PDF Inline Image abbreviated keys/values (ISO 32000-1 Table 93 & 94)
pub fn expandInlineImageKey(abbrev: string): string {
    if (std.mem.eql(u8, abbrev, "BPC")) { return "BitsPerComponent"; }
    if (std.mem.eql(u8, abbrev, "CS")) { return "ColorSpace"; }
    if (std.mem.eql(u8, abbrev, "D")) { return "Decode"; }
    if (std.mem.eql(u8, abbrev, "DP")) { return "DecodeParms"; }
    if (std.mem.eql(u8, abbrev, "F")) { return "Filter"; }
    if (std.mem.eql(u8, abbrev, "H")) { return "Height"; }
    if (std.mem.eql(u8, abbrev, "IM")) { return "ImageMask"; }
    if (std.mem.eql(u8, abbrev, "I")) { return "Interpolate"; }
    if (std.mem.eql(u8, abbrev, "W")) { return "Width"; }
    return abbrev;
}

pub fn expandInlineImageValue(abbrev: string): string {
    if (std.mem.eql(u8, abbrev, "G")) { return "DeviceGray"; }
    if (std.mem.eql(u8, abbrev, "RGB")) { return "DeviceRGB"; }
    if (std.mem.eql(u8, abbrev, "CMYK")) { return "DeviceCMYK"; }
    if (std.mem.eql(u8, abbrev, "I")) { return "Indexed"; }
    if (std.mem.eql(u8, abbrev, "AHx")) { return "ASCIIHexDecode"; }
    if (std.mem.eql(u8, abbrev, "A85")) { return "ASCII85Decode"; }
    if (std.mem.eql(u8, abbrev, "LZW")) { return "LZWDecode"; }
    if (std.mem.eql(u8, abbrev, "Fl")) { return "FlateDecode"; }
    if (std.mem.eql(u8, abbrev, "RL")) { return "RunLengthDecode"; }
    if (std.mem.eql(u8, abbrev, "CCF")) { return "CCITTFaxDecode"; }
    if (std.mem.eql(u8, abbrev, "DCT")) { return "DCTDecode"; }
    return abbrev;
}
