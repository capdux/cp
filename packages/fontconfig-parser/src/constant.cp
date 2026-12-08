// packages/fontconfig-parser/src/constant.cp — Fontconfig named constants (`<const>`)
// 1:1 port of crates.io/fontconfig-parser@0.5.9 `src/types/constant.rs`

import { PropertyKindTag } from "./property.cp";

const std = @import("std");

/// Named Fontconfig constants used in `<const>...</const>` elements.
pub enum Constant {
    Thin,
    Extralight,
    Ultralight,
    Light,
    Demilight,
    Semilight,
    Book,
    Regular,
    Normal,
    Medium,
    Demibold,
    Semibold,
    Bold,
    Extrabold,
    Black,
    Heavy,
    Roman,
    Italic,
    Oblique,
    Ultracondensed,
    Extracondensed,
    Condensed,
    Semicondensed,
    Semiexpanded,
    Expanded,
    Extraexpanded,
    Ultraexpanded,
    Proportional,
    Dual,
    Mono,
    Charcell,
    Unknown,
    Rgb,
    Bgr,
    Vrgb,
    Vbgr,
    None,
    Lcdnone,
    Lcddefault,
    Lcdlight,
    Lcdlegacy,
    Hintnone,
    Hintslight,
    Hintmedium,
    Hintfull,

    /// Parses a Fontconfig constant name (e.g. `"bold"`, `"hintslight"`, `"rgb"`).
    pub static fn fromStr(s: []const u8): Constant? {
        if (std.mem.eql(u8, s, "thin")) return Constant.Thin;
        if (std.mem.eql(u8, s, "extralight")) return Constant.Extralight;
        if (std.mem.eql(u8, s, "ultralight")) return Constant.Ultralight;
        if (std.mem.eql(u8, s, "light")) return Constant.Light;
        if (std.mem.eql(u8, s, "demilight")) return Constant.Demilight;
        if (std.mem.eql(u8, s, "semilight")) return Constant.Semilight;
        if (std.mem.eql(u8, s, "book")) return Constant.Book;
        if (std.mem.eql(u8, s, "regular")) return Constant.Regular;
        if (std.mem.eql(u8, s, "normal")) return Constant.Normal;
        if (std.mem.eql(u8, s, "medium")) return Constant.Medium;
        if (std.mem.eql(u8, s, "demibold")) return Constant.Demibold;
        if (std.mem.eql(u8, s, "semibold")) return Constant.Semibold;
        if (std.mem.eql(u8, s, "bold")) return Constant.Bold;
        if (std.mem.eql(u8, s, "extrabold")) return Constant.Extrabold;
        if (std.mem.eql(u8, s, "black")) return Constant.Black;
        if (std.mem.eql(u8, s, "heavy")) return Constant.Heavy;
        if (std.mem.eql(u8, s, "roman")) return Constant.Roman;
        if (std.mem.eql(u8, s, "italic")) return Constant.Italic;
        if (std.mem.eql(u8, s, "oblique")) return Constant.Oblique;
        if (std.mem.eql(u8, s, "ultracondensed")) return Constant.Ultracondensed;
        if (std.mem.eql(u8, s, "extracondensed")) return Constant.Extracondensed;
        if (std.mem.eql(u8, s, "condensed")) return Constant.Condensed;
        if (std.mem.eql(u8, s, "semicondensed")) return Constant.Semicondensed;
        if (std.mem.eql(u8, s, "semiexpanded")) return Constant.Semiexpanded;
        if (std.mem.eql(u8, s, "expanded")) return Constant.Expanded;
        if (std.mem.eql(u8, s, "extraexpanded")) return Constant.Extraexpanded;
        if (std.mem.eql(u8, s, "ultraexpanded")) return Constant.Ultraexpanded;
        if (std.mem.eql(u8, s, "proportional")) return Constant.Proportional;
        if (std.mem.eql(u8, s, "dual")) return Constant.Dual;
        if (std.mem.eql(u8, s, "mono")) return Constant.Mono;
        if (std.mem.eql(u8, s, "charcell")) return Constant.Charcell;
        if (std.mem.eql(u8, s, "unknown")) return Constant.Unknown;
        if (std.mem.eql(u8, s, "rgb")) return Constant.Rgb;
        if (std.mem.eql(u8, s, "bgr")) return Constant.Bgr;
        if (std.mem.eql(u8, s, "vrgb")) return Constant.Vrgb;
        if (std.mem.eql(u8, s, "vbgr")) return Constant.Vbgr;
        if (std.mem.eql(u8, s, "none")) return Constant.None;
        if (std.mem.eql(u8, s, "lcdnone")) return Constant.Lcdnone;
        if (std.mem.eql(u8, s, "lcddefault")) return Constant.Lcddefault;
        if (std.mem.eql(u8, s, "lcdlight")) return Constant.Lcdlight;
        if (std.mem.eql(u8, s, "lcdlegacy")) return Constant.Lcdlegacy;
        if (std.mem.eql(u8, s, "hintnone")) return Constant.Hintnone;
        if (std.mem.eql(u8, s, "hintslight")) return Constant.Hintslight;
        if (std.mem.eql(u8, s, "hintmedium")) return Constant.Hintmedium;
        if (std.mem.eql(u8, s, "hintfull")) return Constant.Hintfull;
        return null;
    }

    /// Returns the canonical lowercase Fontconfig string name for this constant.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .Thin => "thin",
            .Extralight => "extralight",
            .Ultralight => "ultralight",
            .Light => "light",
            .Demilight => "demilight",
            .Semilight => "semilight",
            .Book => "book",
            .Regular => "regular",
            .Normal => "normal",
            .Medium => "medium",
            .Demibold => "demibold",
            .Semibold => "semibold",
            .Bold => "bold",
            .Extrabold => "extrabold",
            .Black => "black",
            .Heavy => "heavy",
            .Roman => "roman",
            .Italic => "italic",
            .Oblique => "oblique",
            .Ultracondensed => "ultracondensed",
            .Extracondensed => "extracondensed",
            .Condensed => "condensed",
            .Semicondensed => "semicondensed",
            .Semiexpanded => "semiexpanded",
            .Expanded => "expanded",
            .Extraexpanded => "extraexpanded",
            .Ultraexpanded => "ultraexpanded",
            .Proportional => "proportional",
            .Dual => "dual",
            .Mono => "mono",
            .Charcell => "charcell",
            .Unknown => "unknown",
            .Rgb => "rgb",
            .Bgr => "bgr",
            .Vrgb => "vrgb",
            .Vbgr => "vbgr",
            .None => "none",
            .Lcdnone => "lcdnone",
            .Lcddefault => "lcddefault",
            .Lcdlight => "lcdlight",
            .Lcdlegacy => "lcdlegacy",
            .Hintnone => "hintnone",
            .Hintslight => "hintslight",
            .Hintmedium => "hintmedium",
            .Hintfull => "hintfull",
        };
    }

    /// Resolves this constant to its numeric Fontconfig value for a given `PropertyKindTag`.
    pub fn getValue(kind: PropertyKindTag): u32? {
        return switch (_) {
            .Thin => if (kind == PropertyKindTag.Weight) 0 else null,
            .Extralight => if (kind == PropertyKindTag.Weight) 40 else null,
            .Ultralight => if (kind == PropertyKindTag.Weight) 40 else null,
            .Light => if (kind == PropertyKindTag.Weight) 50 else null,
            .Demilight => if (kind == PropertyKindTag.Weight) 55 else null,
            .Semilight => if (kind == PropertyKindTag.Weight) 55 else null,
            .Book => if (kind == PropertyKindTag.Weight) 75 else null,
            .Regular => if (kind == PropertyKindTag.Weight) 80 else null,
            .Normal => if (kind == PropertyKindTag.Weight) 80 else if (kind == PropertyKindTag.Width) 100 else null,
            .Medium => if (kind == PropertyKindTag.Weight) 100 else null,
            .Demibold => if (kind == PropertyKindTag.Weight) 180 else null,
            .Semibold => if (kind == PropertyKindTag.Weight) 180 else null,
            .Bold => if (kind == PropertyKindTag.Weight) 200 else null,
            .Extrabold => if (kind == PropertyKindTag.Weight) 205 else null,
            .Black => if (kind == PropertyKindTag.Weight) 210 else null,
            .Heavy => if (kind == PropertyKindTag.Weight) 210 else null,
            .Roman => if (kind == PropertyKindTag.Slant) 0 else null,
            .Italic => if (kind == PropertyKindTag.Slant) 100 else null,
            .Oblique => if (kind == PropertyKindTag.Slant) 110 else null,
            .Ultracondensed => if (kind == PropertyKindTag.Width) 50 else null,
            .Extracondensed => if (kind == PropertyKindTag.Width) 63 else null,
            .Condensed => if (kind == PropertyKindTag.Width) 75 else null,
            .Semicondensed => if (kind == PropertyKindTag.Width) 87 else null,
            .Semiexpanded => if (kind == PropertyKindTag.Width) 113 else null,
            .Expanded => if (kind == PropertyKindTag.Width) 125 else null,
            .Extraexpanded => if (kind == PropertyKindTag.Width) 150 else null,
            .Ultraexpanded => if (kind == PropertyKindTag.Width) 200 else null,
            .Proportional => if (kind == PropertyKindTag.Spacing) 0 else null,
            .Dual => if (kind == PropertyKindTag.Spacing) 90 else null,
            .Mono => if (kind == PropertyKindTag.Spacing) 100 else null,
            .Charcell => if (kind == PropertyKindTag.Spacing) 110 else null,
            .Unknown => if (kind == PropertyKindTag.Rgba) 0 else null,
            .Rgb => if (kind == PropertyKindTag.Rgba) 1 else null,
            .Bgr => if (kind == PropertyKindTag.Rgba) 2 else null,
            .Vrgb => if (kind == PropertyKindTag.Rgba) 3 else null,
            .Vbgr => if (kind == PropertyKindTag.Rgba) 4 else null,
            .None => if (kind == PropertyKindTag.Rgba) 5 else null,
            .Lcdnone => if (kind == PropertyKindTag.Lcdfilter) 0 else null,
            .Lcddefault => if (kind == PropertyKindTag.Lcdfilter) 1 else null,
            .Lcdlight => if (kind == PropertyKindTag.Lcdfilter) 2 else null,
            .Lcdlegacy => if (kind == PropertyKindTag.Lcdfilter) 3 else null,
            .Hintnone => if (kind == PropertyKindTag.HintStyle) 0 else null,
            .Hintslight => if (kind == PropertyKindTag.HintStyle) 1 else null,
            .Hintmedium => if (kind == PropertyKindTag.HintStyle) 2 else null,
            .Hintfull => if (kind == PropertyKindTag.HintStyle) 3 else null,
        };
    }
}
