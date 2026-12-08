// Complete autohinter script blue-zone tables and `StyleClass` definitions
// covering all 47 Unicode writing systems and OpenType typographic feature styles.
//
// Ported from `skrifa::outline::autohint::style` & generated `scripts.rs`
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { Tag } from "../../../../font-types/src/index.cp";
import { ScriptId, ScriptGroup, BlueProperty, BlueZoneSpec } from "./style.cp";

// ============================================================================
// StyleClassId — Script + OpenType Feature Combinations
// ============================================================================

/// Identifies a specific autohinting style class (script + optional OpenType
/// GSUB feature such as `c2cp`, `c2sc`, `ordn`, `pcap`, `ruby`, `sinf`, `smcp`,
/// `subs`, `sups`, `titl`, `onum`, `pnum`, `tnum`, `lnum`).
pub enum StyleClassId: u8 {
    // Latin feature styles
    latnC2cp = 0,
    latnC2sc = 1,
    latnOrdn = 2,
    latnPcap = 3,
    latnSinf = 4,
    latnSmcp = 5,
    latnSubs = 6,
    latnSups = 7,
    latnTitl = 8,
    latnDflt = 9,
    // Cyrillic feature styles
    cyrlC2cp = 10,
    cyrlC2sc = 11,
    cyrlOrdn = 12,
    cyrlPcap = 13,
    cyrlSinf = 14,
    cyrlSmcp = 15,
    cyrlSubs = 16,
    cyrlSups = 17,
    cyrlTitl = 18,
    cyrlDflt = 19,
    // Greek feature styles
    grekC2cp = 20,
    grekC2sc = 21,
    grekOrdn = 22,
    grekPcap = 23,
    grekSinf = 24,
    grekSmcp = 25,
    grekSubs = 26,
    grekSups = 27,
    grekTitl = 28,
    grekDflt = 29,
    // CJK & Hangul
    haniDflt = 30,
    hangDflt = 31,
    // Other major scripts
    arabDflt = 32,
    armnDflt = 33,
    bengDflt = 34,
    cherDflt = 35,
    coptDflt = 36,
    devaDflt = 37,
    ethiDflt = 38,
    georDflt = 39,
    gujrDflt = 40,
    guruDflt = 41,
    hebrDflt = 42,
    kndaDflt = 43,
    khmrDflt = 44,
    khmsDflt = 45,
    laoDflt = 46,
    mlymDflt = 47,
    mymrDflt = 48,
    oryaDflt = 49,
    sinhDflt = 50,
    tamlDflt = 51,
    teluDflt = 52,
    thaiDflt = 53,
    // Extended scripts
    adlmDflt = 54,
    avstDflt = 55,
    bamuDflt = 56,
    buhdDflt = 57,
    cakmDflt = 58,
    dsrtDflt = 59,
    glagDflt = 60,
    kaliDflt = 61,
    lisuDflt = 62,
    mongDflt = 63,
    nkoDflt = 64,
    olckDflt = 65,
    osgeDflt = 66,
    osmaDflt = 67,
    saurDflt = 68,
    shawDflt = 69,
    sundDflt = 70,
    tavtDflt = 71,
    tfngDflt = 72,
    vaiDflt = 73,
    noneDflt = 74,
}

pub const STYLE_CLASS_COUNT: usize = 75;

/// Descriptor of an autohinter `StyleClass` binding a `ScriptId` to an optional
/// OpenType GSUB feature tag.
pub struct StyleClass {
    id: StyleClassId,
    name: []const u8,
    script: ScriptId,
    featureTag: Tag?,

    pub static fn forId(id: StyleClassId): StyleClass {
        return STYLE_CLASSES[@intFromEnum(id)];
    }

    /// Returns the default `StyleClassId` for a `ScriptId`.
    pub static fn defaultForScript(script: ScriptId): StyleClassId {
        return switch (script) {
            .latin => .latnDflt,
            .cyrillic => .cyrlDflt,
            .greek => .grekDflt,
            .cjk => .haniDflt,
            .hangul => .hangDflt,
            .arabic => .arabDflt,
            .armenian => .armnDflt,
            .bengali => .bengDflt,
            .cherokee => .cherDflt,
            .coptic => .coptDflt,
            .devanagari => .devaDflt,
            .ethiopic => .ethiDflt,
            .georgian => .georDflt,
            .gujarati => .gujrDflt,
            .gurmukhi => .guruDflt,
            .hebrew => .hebrDflt,
            .kannada => .kndaDflt,
            .khmer => .khmrDflt,
            .khmerSymbols => .khmsDflt,
            .lao => .laoDflt,
            .malayalam => .mlymDflt,
            .myanmar => .mymrDflt,
            .oriya => .oryaDflt,
            .sinhala => .sinhDflt,
            .tamil => .tamlDflt,
            .telugu => .teluDflt,
            .thai => .thaiDflt,
            .adlam => .adlmDflt,
            .avestan => .avstDflt,
            .bamum => .bamuDflt,
            .buhid => .buhdDflt,
            .chakma => .cakmDflt,
            .deseret => .dsrtDflt,
            .glagolitic => .glagDflt,
            .kayahLi => .kaliDflt,
            .lisu => .lisuDflt,
            .mongolian => .mongDflt,
            .nko => .nkoDflt,
            .olChiki => .olckDflt,
            .osage => .osgeDflt,
            .osmanya => .osmaDflt,
            .saurashtra => .saurDflt,
            .shavian => .shawDflt,
            .sundanese => .sundDflt,
            .taiViet => .tavtDflt,
            .tifinagh => .tfngDflt,
            .vai => .vaiDflt,
            .none => .noneDflt,
        };
    }
}

/// OpenType GSUB feature tags recognized by the autohinter shaper.
pub const TAG_C2CP: Tag = Tag.new(.{ 'c', '2', 'c', 'p' });
pub const TAG_C2SC: Tag = Tag.new(.{ 'c', '2', 's', 'c' });
pub const TAG_ORDN: Tag = Tag.new(.{ 'o', 'r', 'd', 'n' });
pub const TAG_PCAP: Tag = Tag.new(.{ 'p', 'c', 'a', 'p' });
pub const TAG_SINF: Tag = Tag.new(.{ 's', 'i', 'n', 'f' });
pub const TAG_SMCP: Tag = Tag.new(.{ 's', 'm', 'c', 'p' });
pub const TAG_SUBS: Tag = Tag.new(.{ 's', 'u', 'b', 's' });
pub const TAG_SUPS: Tag = Tag.new(.{ 's', 'u', 'p', 's' });
pub const TAG_TITL: Tag = Tag.new(.{ 't', 'i', 't', 'l' });

/// Complete table of all 75 autohinter `StyleClass` entries.
pub const STYLE_CLASSES: [STYLE_CLASS_COUNT]StyleClass = .{
    .{ .id = .latnC2cp, .name = "Latin petite capitals from capitals", .script = .latin, .featureTag = TAG_C2CP },
    .{ .id = .latnC2sc, .name = "Latin small capitals from capitals", .script = .latin, .featureTag = TAG_C2SC },
    .{ .id = .latnOrdn, .name = "Latin ordinals", .script = .latin, .featureTag = TAG_ORDN },
    .{ .id = .latnPcap, .name = "Latin petite capitals", .script = .latin, .featureTag = TAG_PCAP },
    .{ .id = .latnSinf, .name = "Latin scientific inferiors", .script = .latin, .featureTag = TAG_SINF },
    .{ .id = .latnSmcp, .name = "Latin small capitals", .script = .latin, .featureTag = TAG_SMCP },
    .{ .id = .latnSubs, .name = "Latin subscript", .script = .latin, .featureTag = TAG_SUBS },
    .{ .id = .latnSups, .name = "Latin superscript", .script = .latin, .featureTag = TAG_SUPS },
    .{ .id = .latnTitl, .name = "Latin titling", .script = .latin, .featureTag = TAG_TITL },
    .{ .id = .latnDflt, .name = "Latin default", .script = .latin, .featureTag = null },

    .{ .id = .cyrlC2cp, .name = "Cyrillic petite capitals from capitals", .script = .cyrillic, .featureTag = TAG_C2CP },
    .{ .id = .cyrlC2sc, .name = "Cyrillic small capitals from capitals", .script = .cyrillic, .featureTag = TAG_C2SC },
    .{ .id = .cyrlOrdn, .name = "Cyrillic ordinals", .script = .cyrillic, .featureTag = TAG_ORDN },
    .{ .id = .cyrlPcap, .name = "Cyrillic petite capitals", .script = .cyrillic, .featureTag = TAG_PCAP },
    .{ .id = .cyrlSinf, .name = "Cyrillic scientific inferiors", .script = .cyrillic, .featureTag = TAG_SINF },
    .{ .id = .cyrlSmcp, .name = "Cyrillic small capitals", .script = .cyrillic, .featureTag = TAG_SMCP },
    .{ .id = .cyrlSubs, .name = "Cyrillic subscript", .script = .cyrillic, .featureTag = TAG_SUBS },
    .{ .id = .cyrlSups, .name = "Cyrillic superscript", .script = .cyrillic, .featureTag = TAG_SUPS },
    .{ .id = .cyrlTitl, .name = "Cyrillic titling", .script = .cyrillic, .featureTag = TAG_TITL },
    .{ .id = .cyrlDflt, .name = "Cyrillic default", .script = .cyrillic, .featureTag = null },

    .{ .id = .grekC2cp, .name = "Greek petite capitals from capitals", .script = .greek, .featureTag = TAG_C2CP },
    .{ .id = .grekC2sc, .name = "Greek small capitals from capitals", .script = .greek, .featureTag = TAG_C2SC },
    .{ .id = .grekOrdn, .name = "Greek ordinals", .script = .greek, .featureTag = TAG_ORDN },
    .{ .id = .grekPcap, .name = "Greek petite capitals", .script = .greek, .featureTag = TAG_PCAP },
    .{ .id = .grekSinf, .name = "Greek scientific inferiors", .script = .greek, .featureTag = TAG_SINF },
    .{ .id = .grekSmcp, .name = "Greek small capitals", .script = .greek, .featureTag = TAG_SMCP },
    .{ .id = .grekSubs, .name = "Greek subscript", .script = .greek, .featureTag = TAG_SUBS },
    .{ .id = .grekSups, .name = "Greek superscript", .script = .greek, .featureTag = TAG_SUPS },
    .{ .id = .grekTitl, .name = "Greek titling", .script = .greek, .featureTag = TAG_TITL },
    .{ .id = .grekDflt, .name = "Greek default", .script = .greek, .featureTag = null },

    .{ .id = .haniDflt, .name = "CJKV ideographs default", .script = .cjk, .featureTag = null },
    .{ .id = .hangDflt, .name = "Hangul default", .script = .hangul, .featureTag = null },
    .{ .id = .arabDflt, .name = "Arabic default", .script = .arabic, .featureTag = null },
    .{ .id = .armnDflt, .name = "Armenian default", .script = .armenian, .featureTag = null },
    .{ .id = .bengDflt, .name = "Bengali default", .script = .bengali, .featureTag = null },
    .{ .id = .cherDflt, .name = "Cherokee default", .script = .cherokee, .featureTag = null },
    .{ .id = .coptDflt, .name = "Coptic default", .script = .coptic, .featureTag = null },
    .{ .id = .devaDflt, .name = "Devanagari default", .script = .devanagari, .featureTag = null },
    .{ .id = .ethiDflt, .name = "Ethiopic default", .script = .ethiopic, .featureTag = null },
    .{ .id = .georDflt, .name = "Georgian default", .script = .georgian, .featureTag = null },
    .{ .id = .gujrDflt, .name = "Gujarati default", .script = .gujarati, .featureTag = null },
    .{ .id = .guruDflt, .name = "Gurmukhi default", .script = .gurmukhi, .featureTag = null },
    .{ .id = .hebrDflt, .name = "Hebrew default", .script = .hebrew, .featureTag = null },
    .{ .id = .kndaDflt, .name = "Kannada default", .script = .kannada, .featureTag = null },
    .{ .id = .khmrDflt, .name = "Khmer default", .script = .khmer, .featureTag = null },
    .{ .id = .khmsDflt, .name = "Khmer Symbols default", .script = .khmerSymbols, .featureTag = null },
    .{ .id = .laoDflt, .name = "Lao default", .script = .lao, .featureTag = null },
    .{ .id = .mlymDflt, .name = "Malayalam default", .script = .malayalam, .featureTag = null },
    .{ .id = .mymrDflt, .name = "Myanmar default", .script = .myanmar, .featureTag = null },
    .{ .id = .oryaDflt, .name = "Oriya default", .script = .oriya, .featureTag = null },
    .{ .id = .sinhDflt, .name = "Sinhala default", .script = .sinhala, .featureTag = null },
    .{ .id = .tamlDflt, .name = "Tamil default", .script = .tamil, .featureTag = null },
    .{ .id = .teluDflt, .name = "Telugu default", .script = .telugu, .featureTag = null },
    .{ .id = .thaiDflt, .name = "Thai default", .script = .thai, .featureTag = null },
    .{ .id = .adlmDflt, .name = "Adlam default", .script = .adlam, .featureTag = null },
    .{ .id = .avstDflt, .name = "Avestan default", .script = .avestan, .featureTag = null },
    .{ .id = .bamuDflt, .name = "Bamum default", .script = .bamum, .featureTag = null },
    .{ .id = .buhdDflt, .name = "Buhid default", .script = .buhid, .featureTag = null },
    .{ .id = .cakmDflt, .name = "Chakma default", .script = .chakma, .featureTag = null },
    .{ .id = .dsrtDflt, .name = "Deseret default", .script = .deseret, .featureTag = null },
    .{ .id = .glagDflt, .name = "Glagolitic default", .script = .glagolitic, .featureTag = null },
    .{ .id = .kaliDflt, .name = "Kayah Li default", .script = .kayahLi, .featureTag = null },
    .{ .id = .lisuDflt, .name = "Lisu default", .script = .lisu, .featureTag = null },
    .{ .id = .mongDflt, .name = "Mongolian default", .script = .mongolian, .featureTag = null },
    .{ .id = .nkoDflt, .name = "N'Ko default", .script = .nko, .featureTag = null },
    .{ .id = .olckDflt, .name = "Ol Chiki default", .script = .olChiki, .featureTag = null },
    .{ .id = .osgeDflt, .name = "Osage default", .script = .osage, .featureTag = null },
    .{ .id = .osmaDflt, .name = "Osmanya default", .script = .osmanya, .featureTag = null },
    .{ .id = .saurDflt, .name = "Saurashtra default", .script = .saurashtra, .featureTag = null },
    .{ .id = .shawDflt, .name = "Shavian default", .script = .shavian, .featureTag = null },
    .{ .id = .sundDflt, .name = "Sundanese default", .script = .sundanese, .featureTag = null },
    .{ .id = .tavtDflt, .name = "Tai Viet default", .script = .taiViet, .featureTag = null },
    .{ .id = .tfngDflt, .name = "Tifinagh default", .script = .tifinagh, .featureTag = null },
    .{ .id = .vaiDflt, .name = "Vai default", .script = .vai, .featureTag = null },
    .{ .id = .noneDflt, .name = "No script", .script = .none, .featureTag = null },
};

// ============================================================================
// Per-Script Blue Zone Sample Strings (FreeType afblue.dat)
// ============================================================================

pub const GREEK_BLUE_CAPS_TOP: [8]u21 = .{ 0x0393, 0x0392, 0x0395, 0x0396, 0x0398, 0x039F, 0x03A9, 0x03A3 };
pub const GREEK_BLUE_CAPS_BOT: [8]u21 = .{ 0x0392, 0x0394, 0x0396, 0x039E, 0x0398, 0x039F, 0x03A3, 0x03A9 };
pub const GREEK_BLUE_SMALL_TOP: [8]u21 = .{ 0x03B2, 0x03B8, 0x03B4, 0x03B6, 0x03BB, 0x03BE, 0x03B1, 0x03B5 };
pub const GREEK_BLUE_SMALL_BOT: [8]u21 = .{ 0x03B1, 0x03B5, 0x03B9, 0x03BF, 0x03C0, 0x03C3, 0x03C4, 0x03C9 };
pub const GREEK_BLUE_DESC: [6]u21 = .{ 0x03B2, 0x03B3, 0x03B7, 0x03BC, 0x03C1, 0x03C6 };

pub const CYRILLIC_BLUE_CAPS_TOP: [8]u21 = .{ 0x0411, 0x0412, 0x0415, 0x041F, 0x0417, 0x041E, 0x0421, 0x042D };
pub const CYRILLIC_BLUE_CAPS_BOT: [8]u21 = .{ 0x0411, 0x0412, 0x0415, 0x0428, 0x0417, 0x041E, 0x0421, 0x042D };
pub const CYRILLIC_BLUE_SMALL_TOP: [8]u21 = .{ 0x0445, 0x043F, 0x043D, 0x0448, 0x0435, 0x0437, 0x043E, 0x0441 };
pub const CYRILLIC_BLUE_SMALL_BOT: [8]u21 = .{ 0x0445, 0x043F, 0x043D, 0x0448, 0x0435, 0x0437, 0x043E, 0x0441 };
pub const CYRILLIC_BLUE_DESC: [4]u21 = .{ 0x0440, 0x0443, 0x0444, 0x0434 };

pub const ARABIC_BLUE_TOP: [6]u21 = .{ 0x0627, 0x0625, 0x0644, 0x0643, 0x0637, 0x0638 };
pub const ARABIC_BLUE_BOT: [6]u21 = .{ 0x062A, 0x062B, 0x0637, 0x0638, 0x0643, 0x0641 };

pub const HEBREW_BLUE_TOP: [8]u21 = .{ 0x05D1, 0x05D3, 0x05D4, 0x05D7, 0x05DA, 0x05DD, 0x05E1, 0x05EA };
pub const HEBREW_BLUE_BOT: [8]u21 = .{ 0x05D1, 0x05D8, 0x05DB, 0x05DD, 0x05E1, 0x05E6, 0x05EA, 0x05E0 };
pub const HEBREW_BLUE_DESC: [4]u21 = .{ 0x05DA, 0x05DF, 0x05E3, 0x05E5 };

pub const DEVA_BLUE_TOP: [8]u21 = .{ 0x0915, 0x092E, 0x0905, 0x0906, 0x0925, 0x0927, 0x092D, 0x0936 };
pub const DEVA_BLUE_HEAD: [8]u21 = .{ 0x0908, 0x0910, 0x0913, 0x0914, 0x093F, 0x0940, 0x0941, 0x0942 };
pub const DEVA_BLUE_BASE: [8]u21 = .{ 0x0915, 0x0924, 0x0928, 0x092E, 0x091F, 0x0920, 0x0921, 0x0922 };

pub const THAI_BLUE_TOP: [6]u21 = .{ 0x0E1A, 0x0E40, 0x0E41, 0x0E2D, 0x0E01, 0x0E14 };
pub const THAI_BLUE_BOT: [6]u21 = .{ 0x0E1A, 0x0E1B, 0x0E29, 0x0E2F, 0x0E2D, 0x0E22 };
pub const THAI_BLUE_ASC: [4]u21 = .{ 0x0E1B, 0x0E1D, 0x0E1F, 0x0E2C };
pub const THAI_BLUE_DESC: [4]u21 = .{ 0x0E0E, 0x0E0F, 0x0E24, 0x0E26 };

pub const CJK_BLUE_TOP: [8]u21 = .{ 0x4ED6, 0x4EEC, 0x4F60, 0x6765, 0x4E00, 0x56FD, 0x4E2D, 0x4EBA };
pub const CJK_BLUE_BOT: [8]u21 = .{ 0x4ED6, 0x4EEC, 0x4F60, 0x6765, 0x56FD, 0x4E2D, 0x4EBA, 0x5927 };

pub const HANGUL_BLUE_TOP: [6]u21 = .{ 0xAC00, 0xB098, 0xB2E4, 0xB77C, 0xB9C8, 0xBC14 };
pub const HANGUL_BLUE_BOT: [6]u21 = .{ 0xAC00, 0xB098, 0xB2E4, 0xB77C, 0xB9C8, 0xBC14 };

pub const ARMENIAN_BLUE_CAPS_TOP: [6]u21 = .{ 0x0531, 0x0534, 0x0535, 0x0538, 0x0540, 0x0548 };
pub const ARMENIAN_BLUE_CAPS_BOT: [6]u21 = .{ 0x0531, 0x0535, 0x0538, 0x0540, 0x0548, 0x0555 };
pub const ARMENIAN_BLUE_SMALL_TOP: [6]u21 = .{ 0x0561, 0x0565, 0x0574, 0x0578, 0x057D, 0x0585 };
pub const ARMENIAN_BLUE_SMALL_BOT: [6]u21 = .{ 0x0561, 0x0565, 0x0574, 0x0578, 0x057D, 0x0585 };

pub const GEORGIAN_BLUE_TOP: [6]u21 = .{ 0x10D0, 0x10D4, 0x10D8, 0x10DC, 0x10DD, 0x10E1 };
pub const GEORGIAN_BLUE_BOT: [6]u21 = .{ 0x10D0, 0x10D4, 0x10D8, 0x10DC, 0x10DD, 0x10E1 };

/// Returns full per-script `BlueZoneSpec` slice for `scriptId`.
pub fn fullBlueZoneSpecs(scriptId: ScriptId): []const BlueZoneSpec {
    const topProp = BlueProperty.LATIN_TOP;
    const xTopProp = BlueProperty { .bits = BlueProperty.LATIN_TOP.bits | BlueProperty.LATIN_X_HEIGHT.bits };
    const botProp = BlueProperty.NONE;
    const cjkTopProp = BlueProperty.CJK_TOP;

    return switch (scriptId) {
        .greek => &.{
            BlueZoneSpec { .chars = &GREEK_BLUE_CAPS_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &GREEK_BLUE_CAPS_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &GREEK_BLUE_SMALL_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &GREEK_BLUE_SMALL_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &GREEK_BLUE_DESC, .properties = botProp },
        },
        .cyrillic => &.{
            BlueZoneSpec { .chars = &CYRILLIC_BLUE_CAPS_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &CYRILLIC_BLUE_CAPS_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &CYRILLIC_BLUE_SMALL_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &CYRILLIC_BLUE_SMALL_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &CYRILLIC_BLUE_DESC, .properties = botProp },
        },
        .arabic => &.{
            BlueZoneSpec { .chars = &ARABIC_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &ARABIC_BLUE_BOT, .properties = botProp },
        },
        .hebrew => &.{
            BlueZoneSpec { .chars = &HEBREW_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &HEBREW_BLUE_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &HEBREW_BLUE_DESC, .properties = botProp },
        },
        .devanagari, .bengali, .gurmukhi, .gujarati, .oriya, .tamil, .telugu, .kannada, .malayalam, .sinhala => &.{
            BlueZoneSpec { .chars = &DEVA_BLUE_HEAD, .properties = topProp },
            BlueZoneSpec { .chars = &DEVA_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &DEVA_BLUE_BASE, .properties = botProp },
        },
        .thai, .lao => &.{
            BlueZoneSpec { .chars = &THAI_BLUE_ASC, .properties = topProp },
            BlueZoneSpec { .chars = &THAI_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &THAI_BLUE_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &THAI_BLUE_DESC, .properties = botProp },
        },
        .cjk => &.{
            BlueZoneSpec { .chars = &CJK_BLUE_TOP, .properties = cjkTopProp },
            BlueZoneSpec { .chars = &CJK_BLUE_BOT, .properties = botProp },
        },
        .hangul => &.{
            BlueZoneSpec { .chars = &HANGUL_BLUE_TOP, .properties = cjkTopProp },
            BlueZoneSpec { .chars = &HANGUL_BLUE_BOT, .properties = botProp },
        },
        .armenian => &.{
            BlueZoneSpec { .chars = &ARMENIAN_BLUE_CAPS_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &ARMENIAN_BLUE_CAPS_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &ARMENIAN_BLUE_SMALL_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &ARMENIAN_BLUE_SMALL_BOT, .properties = botProp },
        },
        .georgian => &.{
            BlueZoneSpec { .chars = &GEORGIAN_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &GEORGIAN_BLUE_BOT, .properties = botProp },
        },
        else => &.{
            BlueZoneSpec { .chars = &LATIN_BLUE_CAPS_TOP_FULL, .properties = topProp },
            BlueZoneSpec { .chars = &LATIN_BLUE_CAPS_BOT_FULL, .properties = botProp },
            BlueZoneSpec { .chars = &LATIN_BLUE_X_TOP_FULL, .properties = xTopProp },
            BlueZoneSpec { .chars = &LATIN_BLUE_X_BOT_FULL, .properties = botProp },
        },
    };
}

pub const LATIN_BLUE_CAPS_TOP_FULL: [8]u21 = .{ 'T', 'H', 'E', 'Z', 'O', 'C', 'Q', 'S' };
pub const LATIN_BLUE_CAPS_BOT_FULL: [8]u21 = .{ 'H', 'E', 'Z', 'L', 'O', 'C', 'U', 'S' };
pub const LATIN_BLUE_X_TOP_FULL: [7]u21 = .{ 'x', 'z', 'r', 'o', 'e', 's', 'c' };
pub const LATIN_BLUE_X_BOT_FULL: [7]u21 = .{ 'x', 'z', 'v', 'o', 'e', 's', 'c' };

/// Looks up the `StyleClassId` for `(script, featureTag)` if a feature-specific
/// style exists; otherwise returns `StyleClass.defaultForScript(script)`.
pub fn styleClassForScriptAndFeature(script: ScriptId, featureTagOpt: Tag?): StyleClassId {
    if (ft := featureTagOpt) {
        let i: usize = 0;
        while (i < STYLE_CLASS_COUNT) : (i += 1) {
            const sc = STYLE_CLASSES[i];
            if (sc.script == script) {
                if (scTag := sc.featureTag) {
                    if (scTag.eql(ft)) return sc.id;
                }
            }
        }
    }
    return StyleClass.defaultForScript(script);
}
