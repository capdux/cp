// Script detection, RTL directionality, DefaultShaper, and Shaper dispatch registry.
// Ported from fontkit@3.0.0 shapers/DefaultShaper.js.

const std = @import("std");
import { GlyphInfo, ShapingPlan } from "./layout.cp";

pub enum ShaperKind {
    Default,
    Arabic,
    Hebrew,
    Hangul,
    Thai,
    Myanmar,
    Indic,
    Universal,
}

pub const VARIATION_FEATURES: [1][]const u8 = ["rvrn"];
pub const COMMON_FEATURES: [5][]const u8 = ["ccmp", "locl", "mark", "mkmk", "rlig"];
pub const FRACTIONAL_FEATURES: [3][]const u8 = ["frac", "numr", "dnom"];
pub const HORIZONTAL_FEATURES: [6][]const u8 = ["calt", "clig", "curs", "kern", "liga", "rclt"];
pub const LTR_FEATURES: [2][]const u8 = ["ltra", "ltrm"];
pub const RTL_FEATURES: [2][]const u8 = ["rtla", "rtlm"];

/// Check whether an OpenType script tag is Right-To-Left (RTL).
pub fn isRtlScript(script: []const u8): bool {
    return std.mem.eql(u8, script, "arab") or
        std.mem.eql(u8, script, "hebr") or
        std.mem.eql(u8, script, "syrc") or
        std.mem.eql(u8, script, "thaa") or
        std.mem.eql(u8, script, "nko ") or
        std.mem.eql(u8, script, "mand") or
        std.mem.eql(u8, script, "adlm") or
        std.mem.eql(u8, script, "samr") or
        std.mem.eql(u8, script, "rohg") or
        std.mem.eql(u8, script, "phnx") or
        std.mem.eql(u8, script, "khar") or
        std.mem.eql(u8, script, "mani") or
        std.mem.eql(u8, script, "mend") or
        std.mem.eql(u8, script, "nbat") or
        std.mem.eql(u8, script, "palm") or
        std.mem.eql(u8, script, "yezi");
}

/// Return "rtl" or "ltr" for a given OpenType script tag.
pub fn directionForScript(script: []const u8): []const u8 {
    return if (isRtlScript(script)) "rtl" else "ltr";
}

/// Detect the OpenType script tag for a single Unicode code point.
pub fn scriptForCodePoint(cp: u32): []const u8 {
    if ((cp >= 0x0041 and cp <= 0x005A) or (cp >= 0x0061 and cp <= 0x007A) or (cp >= 0x00C0 and cp <= 0x024F)) return "latn";
    if (cp >= 0x0370 and cp <= 0x03FF) return "grek";
    if (cp >= 0x0400 and cp <= 0x052F) return "cyrl";
    if (cp >= 0x0530 and cp <= 0x058F) return "armn";
    if (cp >= 0x0590 and cp <= 0x05FF) return "hebr";
    if ((cp >= 0x0600 and cp <= 0x06FF) or (cp >= 0x0750 and cp <= 0x077F) or (cp >= 0x08A0 and cp <= 0x08FF)) return "arab";
    if (cp >= 0x0700 and cp <= 0x074F) return "syrc";
    if (cp >= 0x0780 and cp <= 0x07BF) return "thaa";
    if (cp >= 0x07C0 and cp <= 0x07FF) return "nko ";
    if (cp >= 0x0900 and cp <= 0x097F) return "dev2";
    if (cp >= 0x0980 and cp <= 0x09FF) return "bng2";
    if (cp >= 0x0A00 and cp <= 0x0A7F) return "gur2";
    if (cp >= 0x0A80 and cp <= 0x0AFF) return "gjr2";
    if (cp >= 0x0B00 and cp <= 0x0B7F) return "ory2";
    if (cp >= 0x0B80 and cp <= 0x0BFF) return "tml2";
    if (cp >= 0x0C00 and cp <= 0x0C7F) return "tel2";
    if (cp >= 0x0C80 and cp <= 0x0CFF) return "knd2";
    if (cp >= 0x0D00 and cp <= 0x0D7F) return "mlm2";
    if (cp >= 0x0D80 and cp <= 0x0DFF) return "sinh";
    if (cp >= 0x0E00 and cp <= 0x0E7F) return "thai";
    if (cp >= 0x0E80 and cp <= 0x0EFF) return "lao ";
    if (cp >= 0x0F00 and cp <= 0x0FFF) return "tibt";
    if (cp >= 0x1000 and cp <= 0x109F) return "mym2";
    if (cp >= 0x10A0 and cp <= 0x10FF) return "geor";
    if ((cp >= 0x1100 and cp <= 0x11FF) or (cp >= 0x3130 and cp <= 0x318F) or (cp >= 0xAC00 and cp <= 0xD7AF)) return "hang";
    if (cp >= 0x1200 and cp <= 0x137F) return "ethi";
    if (cp >= 0x1780 and cp <= 0x17FF) return "khmr";
    if (cp >= 0x1800 and cp <= 0x18AF) return "mong";
    if (cp >= 0x1900 and cp <= 0x194F) return "limb";
    if (cp >= 0x1A20 and cp <= 0x1AAF) return "lana";
    if (cp >= 0x1B00 and cp <= 0x1B7F) return "bali";
    if (cp >= 0x3040 and cp <= 0x30FF) return "kana";
    if (cp >= 0x4E00 and cp <= 0x9FFF) return "hani";
    return "DFLT";
}

/// Detect the dominant OpenType script tag for a slice of Unicode code points.
pub fn scriptForCodePoints(codePoints: []const u32): []const u8 {
    let i: usize = 0;
    while (i < codePoints.len) {
        const sc = scriptForCodePoint(codePoints[i]);
        if (!std.mem.eql(u8, sc, "DFLT")) return sc;
        i += 1;
    }
    return "latn";
}

/// Choose the appropriate shaper for an OpenType script tag.
pub fn chooseShaper(script: []const u8): ShaperKind {
    if (std.mem.eql(u8, script, "arab") or
        std.mem.eql(u8, script, "syrc") or
        std.mem.eql(u8, script, "mong") or
        std.mem.eql(u8, script, "nko ") or
        std.mem.eql(u8, script, "mand") or
        std.mem.eql(u8, script, "adlm"))
    {
        return ShaperKind.Arabic;
    }
    if (std.mem.eql(u8, script, "hebr")) return ShaperKind.Hebrew;
    if (std.mem.eql(u8, script, "hang")) return ShaperKind.Hangul;
    if (std.mem.eql(u8, script, "thai") or std.mem.eql(u8, script, "lao ")) return ShaperKind.Thai;
    if (std.mem.eql(u8, script, "mymr") or std.mem.eql(u8, script, "mym2")) return ShaperKind.Myanmar;
    if (std.mem.eql(u8, script, "deva") or std.mem.eql(u8, script, "dev2") or
        std.mem.eql(u8, script, "beng") or std.mem.eql(u8, script, "bng2") or
        std.mem.eql(u8, script, "guru") or std.mem.eql(u8, script, "gur2") or
        std.mem.eql(u8, script, "gujr") or std.mem.eql(u8, script, "gjr2") or
        std.mem.eql(u8, script, "orya") or std.mem.eql(u8, script, "ory2") or
        std.mem.eql(u8, script, "taml") or std.mem.eql(u8, script, "tml2") or
        std.mem.eql(u8, script, "telu") or std.mem.eql(u8, script, "tel2") or
        std.mem.eql(u8, script, "knda") or std.mem.eql(u8, script, "knd2") or
        std.mem.eql(u8, script, "mlym") or std.mem.eql(u8, script, "mlm2") or
        std.mem.eql(u8, script, "sinh") or std.mem.eql(u8, script, "khmr"))
    {
        return ShaperKind.Indic;
    }
    if (std.mem.eql(u8, script, "tibt") or
        std.mem.eql(u8, script, "bali") or
        std.mem.eql(u8, script, "java") or
        std.mem.eql(u8, script, "lana") or
        std.mem.eql(u8, script, "limb") or
        std.mem.eql(u8, script, "cham") or
        std.mem.eql(u8, script, "khar"))
    {
        return ShaperKind.Universal;
    }
    return ShaperKind.Default;
}

/// Default OpenType shaper configuring standard variation, common, directional, and horizontal features.
pub struct DefaultShaper {
    pub static fn planFeatures(plan: *ShapingPlan): !void {
        try plan.addFeatures(&VARIATION_FEATURES);
        try plan.addFeatures(&COMMON_FEATURES);
        if (std.mem.eql(u8, plan.direction, "rtl")) {
            try plan.addFeatures(&RTL_FEATURES);
        } else {
            try plan.addFeatures(&LTR_FEATURES);
        }
        try plan.addFeatures(&HORIZONTAL_FEATURES);
    }

    pub static fn isZeroMarkWidth(cp: u32): bool {
        return (cp >= 0x0300 and cp <= 0x036F) or
            (cp >= 0x0591 and cp <= 0x05BD) or
            (cp >= 0x064B and cp <= 0x065F) or
            cp == 0x200B or cp == 0x200C or cp == 0x200D;
    }
}
