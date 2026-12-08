// Autohinter script & style classification (`ScriptGroup`, `ScriptClass`,
// `StyleClass`, `GlyphStyle`, `GlyphStyleMap`, Unicode range tables & blue specs).
//
// Ported from `skrifa::outline::autohint::style` and generated script tables
// (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId, Tag } from "../../../../font-types/src/index.cp";
import { FontRef } from "../../../../read-fonts/src/index.cp";
import { Charmap } from "../../charmap.cp";

// ============================================================================
// ScriptGroup & ScriptId
// ============================================================================

/// High-level writing system category controlling autohint algorithm selection.
pub enum ScriptGroup: u8 {
    /// Latin-like scripts (Latin, Greek, Cyrillic, Armenian, Georgian, etc.).
    defaultGroup,
    /// East Asian ideographic / Hangul / Kana scripts (CJK blue zones & metrics).
    cjk,
    /// Indic scripts (Devanagari, Bengali, Tamil, Telugu, etc. with top/bottom matras).
    indic,
}

/// Script identifier mirroring `skrifa::outline::autohint::style::ScriptClass`.
pub enum ScriptId: u8 {
    latin = 0,
    greek = 1,
    cyrillic = 2,
    arabic = 3,
    armenian = 4,
    bengali = 5,
    cherokee = 6,
    coptic = 7,
    devanagari = 8,
    ethiopic = 9,
    georgian = 10,
    gujarati = 11,
    gurmukhi = 12,
    hebrew = 13,
    kannada = 14,
    khmer = 15,
    khmerSymbols = 16,
    lao = 17,
    malayalam = 18,
    myanmar = 19,
    oriya = 20,
    sinhala = 21,
    tamil = 22,
    telugu = 23,
    thai = 24,
    cjk = 25,
    hangul = 26,
    adlam = 27,
    avestan = 28,
    bamum = 29,
    buhid = 30,
    chakma = 31,
    deseret = 32,
    glagolitic = 33,
    kayahLi = 34,
    lisu = 35,
    mongolian = 36,
    nko = 37,
    olChiki = 38,
    osage = 39,
    osmanya = 40,
    saurashtra = 41,
    shavian = 42,
    sundanese = 43,
    taiViet = 44,
    tifinagh = 45,
    vai = 46,
    none = 47,
}

/// Blue zone property flags (matching FreeType `AF_BLUE_PROPERTY_*`).
pub struct BlueProperty {
    bits: u16,

    pub const NONE: BlueProperty = .{ .bits = 0 };
    pub const LATIN_TOP: BlueProperty = .{ .bits = 1 << 0 };
    pub const LATIN_SUB_TOP: BlueProperty = .{ .bits = 1 << 1 };
    pub const LATIN_NEUTRAL: BlueProperty = .{ .bits = 1 << 2 };
    pub const LATIN_X_HEIGHT: BlueProperty = .{ .bits = 1 << 3 };
    pub const LATIN_LONG: BlueProperty = .{ .bits = 1 << 4 };
    pub const CJK_TOP: BlueProperty = .{ .bits = 1 << 5 };
    pub const CJK_HORIZ: BlueProperty = .{ .bits = 1 << 6 };
    pub const CJK_RIGHT: BlueProperty = .{ .bits = 1 << 7 };

    pub fn isTop(): bool {
        return (_.bits & (LATIN_TOP.bits | CJK_TOP.bits)) != 0;
    }

    pub fn isXHeight(): bool {
        return (_.bits & LATIN_X_HEIGHT.bits) != 0;
    }

    pub fn isNeutral(): bool {
        return (_.bits & LATIN_NEUTRAL.bits) != 0;
    }

    pub fn isLong(): bool {
        return (_.bits & LATIN_LONG.bits) != 0;
    }

    pub fn isCjkHoriz(): bool {
        return (_.bits & CJK_HORIZ.bits) != 0;
    }
}

/// Specification of a single blue zone sample string and its properties.
pub struct BlueZoneSpec {
    /// Sample Unicode codepoints used to measure this blue zone's ref/shoot.
    chars: []const u21,
    /// Blue zone property flags (top, x-height, neutral, etc.).
    properties: BlueProperty,
}

/// Metadata for a script class used by the autohinter.
pub struct ScriptClass {
    id: ScriptId,
    name: []const u8,
    group: ScriptGroup,
    tag: Tag,
    /// Representative standard characters used to measure default stem widths.
    standardChars: [3]u21,
    /// True if horizontal hinting is enabled for this script.
    hintTopToBottom: bool,

    /// Returns the script class descriptor for `id`.
    pub static fn forId(id: ScriptId): ScriptClass {
        return switch (id) {
            .latin => .{ .id = .latin, .name = "Latin", .group = .defaultGroup, .tag = Tag.new(.{ 'l', 'a', 't', 'n' }), .standardChars = .{ 'o', 'H', '0' }, .hintTopToBottom = false },
            .greek => .{ .id = .greek, .name = "Greek", .group = .defaultGroup, .tag = Tag.new(.{ 'g', 'r', 'e', 'k' }), .standardChars = .{ 0x03BF, 0x039F, 0 }, .hintTopToBottom = false },
            .cyrillic => .{ .id = .cyrillic, .name = "Cyrillic", .group = .defaultGroup, .tag = Tag.new(.{ 'c', 'y', 'r', 'l' }), .standardChars = .{ 0x043E, 0x041E, 0 }, .hintTopToBottom = false },
            .arabic => .{ .id = .arabic, .name = "Arabic", .group = .defaultGroup, .tag = Tag.new(.{ 'a', 'r', 'a', 'b' }), .standardChars = .{ 0x0644, 0x062D, 0x0640 }, .hintTopToBottom = false },
            .armenian => .{ .id = .armenian, .name = "Armenian", .group = .defaultGroup, .tag = Tag.new(.{ 'a', 'r', 'm', 'n' }), .standardChars = .{ 0x0578, 0x057D, 0 }, .hintTopToBottom = false },
            .bengali => .{ .id = .bengali, .name = "Bengali", .group = .indic, .tag = Tag.new(.{ 'b', 'n', 'g', '2' }), .standardChars = .{ 0x09E6, 0x09AC, 0 }, .hintTopToBottom = true },
            .cherokee => .{ .id = .cherokee, .name = "Cherokee", .group = .defaultGroup, .tag = Tag.new(.{ 'c', 'h', 'e', 'r' }), .standardChars = .{ 0x13A4, 0x13B6, 0xAB74 }, .hintTopToBottom = false },
            .coptic => .{ .id = .coptic, .name = "Coptic", .group = .defaultGroup, .tag = Tag.new(.{ 'c', 'o', 'p', 't' }), .standardChars = .{ 0x2C9F, 0x2C9E, 0 }, .hintTopToBottom = false },
            .devanagari => .{ .id = .devanagari, .name = "Devanagari", .group = .indic, .tag = Tag.new(.{ 'd', 'e', 'v', '2' }), .standardChars = .{ 0x0920, 0x0935, 0x091F }, .hintTopToBottom = true },
            .ethiopic => .{ .id = .ethiopic, .name = "Ethiopic", .group = .defaultGroup, .tag = Tag.new(.{ 'e', 't', 'h', 'i' }), .standardChars = .{ 0x12D0, 0, 0 }, .hintTopToBottom = false },
            .georgian => .{ .id = .georgian, .name = "Georgian", .group = .defaultGroup, .tag = Tag.new(.{ 'g', 'e', 'o', 'r' }), .standardChars = .{ 0x10DD, 0, 0 }, .hintTopToBottom = false },
            .gujarati => .{ .id = .gujarati, .name = "Gujarati", .group = .indic, .tag = Tag.new(.{ 'g', 'j', 'r', '2' }), .standardChars = .{ 0x0A9F, 0x0AE6, 0 }, .hintTopToBottom = false },
            .gurmukhi => .{ .id = .gurmukhi, .name = "Gurmukhi", .group = .indic, .tag = Tag.new(.{ 'g', 'u', 'r', '2' }), .standardChars = .{ 0x0A20, 0x0A30, 0x0A66 }, .hintTopToBottom = true },
            .hebrew => .{ .id = .hebrew, .name = "Hebrew", .group = .defaultGroup, .tag = Tag.new(.{ 'h', 'e', 'b', 'r' }), .standardChars = .{ 0x05DD, 0, 0 }, .hintTopToBottom = true },
            .kannada => .{ .id = .kannada, .name = "Kannada", .group = .indic, .tag = Tag.new(.{ 'k', 'n', 'd', '2' }), .standardChars = .{ 0x0CE6, 0x0CAC, 0 }, .hintTopToBottom = false },
            .khmer => .{ .id = .khmer, .name = "Khmer", .group = .indic, .tag = Tag.new(.{ 'k', 'h', 'm', 'r' }), .standardChars = .{ 0x17E0, 0x17E8, 0 }, .hintTopToBottom = false },
            .khmerSymbols => .{ .id = .khmerSymbols, .name = "Khmer Symbols", .group = .defaultGroup, .tag = Tag.new(.{ 'k', 'h', 'm', 'r' }), .standardChars = .{ 0x19E1, 0x19EA, 0 }, .hintTopToBottom = false },
            .lao => .{ .id = .lao, .name = "Lao", .group = .defaultGroup, .tag = Tag.new(.{ 'l', 'a', 'o', ' ' }), .standardChars = .{ 0x0ED0, 0, 0 }, .hintTopToBottom = false },
            .malayalam => .{ .id = .malayalam, .name = "Malayalam", .group = .indic, .tag = Tag.new(.{ 'm', 'l', 'm', '2' }), .standardChars = .{ 0x0D20, 0x0D31, 0 }, .hintTopToBottom = false },
            .myanmar => .{ .id = .myanmar, .name = "Myanmar", .group = .defaultGroup, .tag = Tag.new(.{ 'm', 'y', 'm', '2' }), .standardChars = .{ 0x101D, 0x1004, 0x1002 }, .hintTopToBottom = false },
            .oriya => .{ .id = .oriya, .name = "Oriya", .group = .indic, .tag = Tag.new(.{ 'o', 'r', 'y', '2' }), .standardChars = .{ 0x0B20, 0x0B21, 0 }, .hintTopToBottom = false },
            .sinhala => .{ .id = .sinhala, .name = "Sinhala", .group = .indic, .tag = Tag.new(.{ 's', 'i', 'n', 'h' }), .standardChars = .{ 0x0DA7, 0, 0 }, .hintTopToBottom = false },
            .tamil => .{ .id = .tamil, .name = "Tamil", .group = .indic, .tag = Tag.new(.{ 't', 'm', 'l', '2' }), .standardChars = .{ 0x0BCA, 0, 0 }, .hintTopToBottom = false },
            .telugu => .{ .id = .telugu, .name = "Telugu", .group = .indic, .tag = Tag.new(.{ 't', 'e', 'l', '2' }), .standardChars = .{ 0x0C66, 0x0C67, 0 }, .hintTopToBottom = false },
            .thai => .{ .id = .thai, .name = "Thai", .group = .defaultGroup, .tag = Tag.new(.{ 't', 'h', 'a', 'i' }), .standardChars = .{ 0x0E32, 0x0E45, 0x0E50 }, .hintTopToBottom = false },
            .cjk => .{ .id = .cjk, .name = "CJK", .group = .cjk, .tag = Tag.new(.{ 'h', 'a', 'n', 'i' }), .standardChars = .{ 0x7530, 0x56D7, 0 }, .hintTopToBottom = false },
            .hangul => .{ .id = .hangul, .name = "Hangul", .group = .cjk, .tag = Tag.new(.{ 'h', 'a', 'n', 'g' }), .standardChars = .{ 0xAC00, 0xB098, 0 }, .hintTopToBottom = false },
            .adlam => .{ .id = .adlam, .name = "Adlam", .group = .defaultGroup, .tag = Tag.new(.{ 'a', 'd', 'l', 'm' }), .standardChars = .{ 0x1E90C, 0x1E92E, 0 }, .hintTopToBottom = false },
            .avestan => .{ .id = .avestan, .name = "Avestan", .group = .defaultGroup, .tag = Tag.new(.{ 'a', 'v', 's', 't' }), .standardChars = .{ 0x10B1A, 0, 0 }, .hintTopToBottom = false },
            .bamum => .{ .id = .bamum, .name = "Bamum", .group = .defaultGroup, .tag = Tag.new(.{ 'b', 'a', 'm', 'u' }), .standardChars = .{ 0xA6C1, 0xA6E6, 0 }, .hintTopToBottom = false },
            .buhid => .{ .id = .buhid, .name = "Buhid", .group = .defaultGroup, .tag = Tag.new(.{ 'b', 'u', 'h', 'd' }), .standardChars = .{ 0x174B, 0x174F, 0 }, .hintTopToBottom = false },
            .chakma => .{ .id = .chakma, .name = "Chakma", .group = .defaultGroup, .tag = Tag.new(.{ 'c', 'a', 'k', 'm' }), .standardChars = .{ 0x11124, 0x11109, 0x1111B }, .hintTopToBottom = false },
            .deseret => .{ .id = .deseret, .name = "Deseret", .group = .defaultGroup, .tag = Tag.new(.{ 'd', 's', 'r', 't' }), .standardChars = .{ 0x10404, 0x1042C, 0 }, .hintTopToBottom = false },
            .glagolitic => .{ .id = .glagolitic, .name = "Glagolitic", .group = .defaultGroup, .tag = Tag.new(.{ 'g', 'l', 'a', 'g' }), .standardChars = .{ 0x2C15, 0x2C45, 0 }, .hintTopToBottom = false },
            .kayahLi => .{ .id = .kayahLi, .name = "Kayah Li", .group = .defaultGroup, .tag = Tag.new(.{ 'k', 'a', 'l', 'i' }), .standardChars = .{ 0xA90D, 0xA900, 0 }, .hintTopToBottom = false },
            .lisu => .{ .id = .lisu, .name = "Lisu", .group = .defaultGroup, .tag = Tag.new(.{ 'l', 'i', 's', 'u' }), .standardChars = .{ 0xA4F3, 0, 0 }, .hintTopToBottom = false },
            .mongolian => .{ .id = .mongolian, .name = "Mongolian", .group = .defaultGroup, .tag = Tag.new(.{ 'm', 'o', 'n', 'g' }), .standardChars = .{ 0x1826, 0, 0 }, .hintTopToBottom = false },
            .nko => .{ .id = .nko, .name = "N'Ko", .group = .defaultGroup, .tag = Tag.new(.{ 'n', 'k', 'o', ' ' }), .standardChars = .{ 0x07CA, 0x07C0, 0 }, .hintTopToBottom = false },
            .olChiki => .{ .id = .olChiki, .name = "Ol Chiki", .group = .defaultGroup, .tag = Tag.new(.{ 'o', 'l', 'c', 'k' }), .standardChars = .{ 0x1C5B, 0, 0 }, .hintTopToBottom = false },
            .osage => .{ .id = .osage, .name = "Osage", .group = .defaultGroup, .tag = Tag.new(.{ 'o', 's', 'g', 'e' }), .standardChars = .{ 0x104C2, 0x104EA, 0 }, .hintTopToBottom = false },
            .osmanya => .{ .id = .osmanya, .name = "Osmanya", .group = .defaultGroup, .tag = Tag.new(.{ 'o', 's', 'm', 'a' }), .standardChars = .{ 0x10486, 0x104A0, 0 }, .hintTopToBottom = false },
            .saurashtra => .{ .id = .saurashtra, .name = "Saurashtra", .group = .defaultGroup, .tag = Tag.new(.{ 's', 'a', 'u', 'r' }), .standardChars = .{ 0xA89D, 0xA8D0, 0 }, .hintTopToBottom = false },
            .shavian => .{ .id = .shavian, .name = "Shavian", .group = .defaultGroup, .tag = Tag.new(.{ 's', 'h', 'a', 'w' }), .standardChars = .{ 0x10474, 0, 0 }, .hintTopToBottom = false },
            .sundanese => .{ .id = .sundanese, .name = "Sundanese", .group = .defaultGroup, .tag = Tag.new(.{ 's', 'u', 'n', 'd' }), .standardChars = .{ 0x1BB6, 0, 0 }, .hintTopToBottom = false },
            .taiViet => .{ .id = .taiViet, .name = "Tai Viet", .group = .defaultGroup, .tag = Tag.new(.{ 't', 'a', 'v', 't' }), .standardChars = .{ 0xAA80, 0xAA92, 0 }, .hintTopToBottom = false },
            .tifinagh => .{ .id = .tifinagh, .name = "Tifinagh", .group = .defaultGroup, .tag = Tag.new(.{ 't', 'f', 'n', 'g' }), .standardChars = .{ 0x2D54, 0, 0 }, .hintTopToBottom = false },
            .vai => .{ .id = .vai, .name = "Vai", .group = .defaultGroup, .tag = Tag.new(.{ 'v', 'a', 'i', ' ' }), .standardChars = .{ 0xA513, 0xA59C, 0 }, .hintTopToBottom = false },
            .none => .{ .id = .none, .name = "None", .group = .defaultGroup, .tag = Tag.new(.{ 'D', 'F', 'L', 'T' }), .standardChars = .{ 'o', 0, 0 }, .hintTopToBottom = false },
        };
    }
}

// ============================================================================
// Latin / Greek / Cyrillic / CJK Blue Strings
// ============================================================================

/// Latin blue zone sample characters (caps top, caps bottom, x-height top,
/// x-height bottom, ascender top, descender bottom).
pub const LATIN_BLUE_CAPS_TOP: [8]u21 = .{ 'T', 'H', 'E', 'Z', 'O', 'C', 'Q', 'S' };
pub const LATIN_BLUE_CAPS_BOTTOM: [8]u21 = .{ 'H', 'E', 'Z', 'L', 'O', 'C', 'U', 'S' };
pub const LATIN_BLUE_ASCENDER: [7]u21 = .{ 'f', 'i', 'j', 'k', 'd', 'b', 'h' };
pub const LATIN_BLUE_X_TOP: [7]u21 = .{ 'x', 'z', 'r', 'o', 'e', 's', 'c' };
pub const LATIN_BLUE_X_BOTTOM: [7]u21 = .{ 'x', 'z', 'v', 'o', 'e', 's', 'c' };
pub const LATIN_BLUE_DESCENDER: [5]u21 = .{ 'p', 'q', 'g', 'j', 'y' };

/// Returns the default blue zone specifications for `scriptId`.
pub fn blueZoneSpecsForScript(scriptId: ScriptId): []const BlueZoneSpec {
    return switch (scriptId) {
        .latin, .greek, .cyrillic, .none => &.{
            BlueZoneSpec { .chars = &LATIN_BLUE_CAPS_TOP, .properties = BlueProperty.LATIN_TOP },
            BlueZoneSpec { .chars = &LATIN_BLUE_CAPS_BOTTOM, .properties = BlueProperty.NONE },
            BlueZoneSpec { .chars = &LATIN_BLUE_ASCENDER, .properties = BlueProperty.LATIN_TOP },
            BlueZoneSpec { .chars = &LATIN_BLUE_X_TOP, .properties = BlueProperty { .bits = BlueProperty.LATIN_TOP.bits | BlueProperty.LATIN_X_HEIGHT.bits } },
            BlueZoneSpec { .chars = &LATIN_BLUE_X_BOTTOM, .properties = BlueProperty.NONE },
            BlueZoneSpec { .chars = &LATIN_BLUE_DESCENDER, .properties = BlueProperty.NONE },
        },
        else => &.{
            BlueZoneSpec { .chars = &LATIN_BLUE_CAPS_TOP, .properties = BlueProperty.LATIN_TOP },
            BlueZoneSpec { .chars = &LATIN_BLUE_CAPS_BOTTOM, .properties = BlueProperty.NONE },
        },
    };
}

// ============================================================================
// Unicode Range -> ScriptId Classification Table
// ============================================================================

/// Inclusive Unicode range mapped to an autohinter `ScriptId`.
pub struct ScriptRange {
    first: u32,
    last: u32,
    script: ScriptId,
    isNonBase: bool,
}

/// Sorted Unicode codepoint ranges for O(log N) script classification.
pub const SCRIPT_RANGES: [69]ScriptRange = .{
    .{ .first = 0x0020, .last = 0x007F, .script = .latin, .isNonBase = false },
    .{ .first = 0x00A0, .last = 0x00FF, .script = .latin, .isNonBase = false },
    .{ .first = 0x0100, .last = 0x017F, .script = .latin, .isNonBase = false },
    .{ .first = 0x0180, .last = 0x024F, .script = .latin, .isNonBase = false },
    .{ .first = 0x0250, .last = 0x02AF, .script = .latin, .isNonBase = false },
    .{ .first = 0x02B0, .last = 0x02FF, .script = .latin, .isNonBase = false },
    .{ .first = 0x0300, .last = 0x036F, .script = .latin, .isNonBase = true },
    .{ .first = 0x0370, .last = 0x03FF, .script = .greek, .isNonBase = false },
    .{ .first = 0x0400, .last = 0x04FF, .script = .cyrillic, .isNonBase = false },
    .{ .first = 0x0500, .last = 0x052F, .script = .cyrillic, .isNonBase = false },
    .{ .first = 0x0530, .last = 0x058F, .script = .armenian, .isNonBase = false },
    .{ .first = 0x0590, .last = 0x05FF, .script = .hebrew, .isNonBase = false },
    .{ .first = 0x0600, .last = 0x06FF, .script = .arabic, .isNonBase = false },
    .{ .first = 0x0750, .last = 0x077F, .script = .arabic, .isNonBase = false },
    .{ .first = 0x07C0, .last = 0x07FF, .script = .nko, .isNonBase = false },
    .{ .first = 0x08A0, .last = 0x08FF, .script = .arabic, .isNonBase = false },
    .{ .first = 0x0900, .last = 0x097F, .script = .devanagari, .isNonBase = false },
    .{ .first = 0x0980, .last = 0x09FF, .script = .bengali, .isNonBase = false },
    .{ .first = 0x0A00, .last = 0x0A7F, .script = .gurmukhi, .isNonBase = false },
    .{ .first = 0x0A80, .last = 0x0AFF, .script = .gujarati, .isNonBase = false },
    .{ .first = 0x0B00, .last = 0x0B7F, .script = .oriya, .isNonBase = false },
    .{ .first = 0x0B80, .last = 0x0BFF, .script = .tamil, .isNonBase = false },
    .{ .first = 0x0C00, .last = 0x0C7F, .script = .telugu, .isNonBase = false },
    .{ .first = 0x0C80, .last = 0x0CFF, .script = .kannada, .isNonBase = false },
    .{ .first = 0x0D00, .last = 0x0D7F, .script = .malayalam, .isNonBase = false },
    .{ .first = 0x0D80, .last = 0x0DFF, .script = .sinhala, .isNonBase = false },
    .{ .first = 0x0E00, .last = 0x0E7F, .script = .thai, .isNonBase = false },
    .{ .first = 0x0E80, .last = 0x0EFF, .script = .lao, .isNonBase = false },
    .{ .first = 0x1000, .last = 0x109F, .script = .myanmar, .isNonBase = false },
    .{ .first = 0x10A0, .last = 0x10FF, .script = .georgian, .isNonBase = false },
    .{ .first = 0x1100, .last = 0x11FF, .script = .hangul, .isNonBase = false },
    .{ .first = 0x1200, .last = 0x137F, .script = .ethiopic, .isNonBase = false },
    .{ .first = 0x13A0, .last = 0x13FF, .script = .cherokee, .isNonBase = false },
    .{ .first = 0x1740, .last = 0x175F, .script = .buhid, .isNonBase = false },
    .{ .first = 0x1780, .last = 0x17FF, .script = .khmer, .isNonBase = false },
    .{ .first = 0x1800, .last = 0x18AF, .script = .mongolian, .isNonBase = false },
    .{ .first = 0x19E0, .last = 0x19FF, .script = .khmerSymbols, .isNonBase = false },
    .{ .first = 0x1B80, .last = 0x1BBF, .script = .sundanese, .isNonBase = false },
    .{ .first = 0x1C50, .last = 0x1C7F, .script = .olChiki, .isNonBase = false },
    .{ .first = 0x1E00, .last = 0x1EFF, .script = .latin, .isNonBase = false },
    .{ .first = 0x1F00, .last = 0x1FFF, .script = .greek, .isNonBase = false },
    .{ .first = 0x2000, .last = 0x206F, .script = .latin, .isNonBase = false },
    .{ .first = 0x20A0, .last = 0x20CF, .script = .latin, .isNonBase = false },
    .{ .first = 0x2C00, .last = 0x2C5F, .script = .glagolitic, .isNonBase = false },
    .{ .first = 0x2C80, .last = 0x2CFF, .script = .coptic, .isNonBase = false },
    .{ .first = 0x2D30, .last = 0x2D7F, .script = .tifinagh, .isNonBase = false },
    .{ .first = 0x2E80, .last = 0x2EFF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x3000, .last = 0x30FF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x3130, .last = 0x318F, .script = .hangul, .isNonBase = false },
    .{ .first = 0x3400, .last = 0x4DBF, .script = .cjk, .isNonBase = false },
    .{ .first = 0x4E00, .last = 0x9FFF, .script = .cjk, .isNonBase = false },
    .{ .first = 0xA4D0, .last = 0xA4FF, .script = .lisu, .isNonBase = false },
    .{ .first = 0xA500, .last = 0xA63F, .script = .vai, .isNonBase = false },
    .{ .first = 0xA6A0, .last = 0xA6FF, .script = .bamum, .isNonBase = false },
    .{ .first = 0xA880, .last = 0xA8DF, .script = .saurashtra, .isNonBase = false },
    .{ .first = 0xA900, .last = 0xA92F, .script = .kayahLi, .isNonBase = false },
    .{ .first = 0xAA80, .last = 0xAADF, .script = .taiViet, .isNonBase = false },
    .{ .first = 0xAC00, .last = 0xD7AF, .script = .hangul, .isNonBase = false },
    .{ .first = 0xF900, .last = 0xFAFF, .script = .cjk, .isNonBase = false },
    .{ .first = 0xFB50, .last = 0xFDFF, .script = .arabic, .isNonBase = false },
    .{ .first = 0xFE70, .last = 0xFEFF, .script = .arabic, .isNonBase = false },
    .{ .first = 0x10400, .last = 0x1044F, .script = .deseret, .isNonBase = false },
    .{ .first = 0x10450, .last = 0x1047F, .script = .shavian, .isNonBase = false },
    .{ .first = 0x10480, .last = 0x104AF, .script = .osmanya, .isNonBase = false },
    .{ .first = 0x104B0, .last = 0x104FF, .script = .osage, .isNonBase = false },
    .{ .first = 0x10B00, .last = 0x10B3F, .script = .avestan, .isNonBase = false },
    .{ .first = 0x11100, .last = 0x1114F, .script = .chakma, .isNonBase = false },
    .{ .first = 0x1E900, .last = 0x1E95F, .script = .adlam, .isNonBase = false },
    .{ .first = 0x20000, .last = 0x2A6DF, .script = .cjk, .isNonBase = false },
};

/// Looks up the autohinter `ScriptId` for Unicode `codepoint` using binary search.
pub fn scriptForCodepoint(codepoint: u32): ScriptId {
    let lo: usize = 0;
    let hi: usize = SCRIPT_RANGES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const r = SCRIPT_RANGES[mid];
        if (codepoint < r.first) {
            hi = mid;
        } else if (codepoint > r.last) {
            lo = mid + 1;
        } else {
            return r.script;
        }
    }
    return .none;
}

/// Returns true if `codepoint` is a combining/non-base mark in `SCRIPT_RANGES`.
pub fn isNonBaseCodepoint(codepoint: u32): bool {
    let lo: usize = 0;
    let hi: usize = SCRIPT_RANGES.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const r = SCRIPT_RANGES[mid];
        if (codepoint < r.first) {
            hi = mid;
        } else if (codepoint > r.last) {
            lo = mid + 1;
        } else {
            return r.isNonBase;
        }
    }
    return false;
}

// ============================================================================
// GlyphStyle & GlyphStyleMap
// ============================================================================

/// Compact per-glyph autohinter style assignment (16 bits).
pub struct GlyphStyle {
    bits: u16,

    /// Unassigned glyph sentinel.
    pub const UNASSIGNED: GlyphStyle = .{ .bits = 0xFFFF };

    pub static fn new(script: ScriptId, nonBaseFlag: bool, digitFlag: bool): GlyphStyle {
        let b: u16 = @as(u16, @intFromEnum(script)) & 0x00FF;
        if (nonBaseFlag) b |= 0x0100;
        if (digitFlag) b |= 0x0200;
        return GlyphStyle { .bits = b };
    }

    pub fn isUnassigned(): bool {
        return _.bits == 0xFFFF;
    }

    pub fn scriptId(): ScriptId {
        const raw: u8 = @intCast(_.bits & 0x00FF);
        if (raw > @intFromEnum(ScriptId.none)) return .none;
        return @enumFromInt(raw);
    }

    pub fn isNonBase(): bool {
        return (_.bits & 0x0100) != 0;
    }

    pub fn isDigit(): bool {
        return (_.bits & 0x0200) != 0;
    }
}

/// Maps every glyph in a font to its autohinting `GlyphStyle` by scanning the
/// font's `cmap` table.
pub struct GlyphStyleMap {
    styles: std.ArrayListUnmanaged(GlyphStyle),
    allocator: std.mem.Allocator,
    defaultScript: ScriptId,

    pub static fn build(allocator: std.mem.Allocator, font: FontRef): GlyphStyleMap! {
        const numGlyphs: usize = @as(usize, font.glyphCount());
        let styles = std.ArrayListUnmanaged(GlyphStyle).empty;
        errdefer styles.deinit(allocator);
        try styles.resize(allocator, numGlyphs);
        let i: usize = 0;
        while (i < numGlyphs) : (i += 1) {
            styles.items[i] = GlyphStyle.UNASSIGNED;
        }

        const cmap = Charmap.new(font);
        let it = cmap.mappings();
        let latinCount: usize = 0;
        let cjkCount: usize = 0;
        while (entry := it.next()) {
            const gidIdx: usize = @intCast(entry.glyphId.toU32());
            if (gidIdx >= numGlyphs) continue;
            if (!styles.items[gidIdx].isUnassigned()) continue;
            const sc = scriptForCodepoint(entry.codepoint);
            if (sc == .none) continue;
            const isDig = (entry.codepoint >= '0' and entry.codepoint <= '9');
            styles.items[gidIdx] = GlyphStyle.new(sc, isNonBaseCodepoint(entry.codepoint), isDig);
            if (sc == .latin) latinCount += 1;
            if (sc == .cjk or sc == .hangul) cjkCount += 1;
        }

        const defScript: ScriptId = if (cjkCount > latinCount * 4) .cjk else .latin;
        // Fill unassigned glyphs with default script
        let k: usize = 0;
        while (k < numGlyphs) : (k += 1) {
            if (styles.items[k].isUnassigned()) {
                styles.items[k] = GlyphStyle.new(defScript, false, false);
            }
        }

        return GlyphStyleMap {
            .styles = styles,
            .allocator = allocator,
            .defaultScript = defScript,
        };
    }

    pub fn deinit(*_) {
        _.styles.deinit(_.allocator);
    }

    pub fn get(gid: GlyphId): GlyphStyle {
        const idx: usize = @intCast(gid.toU32());
        if (idx < _.styles.items.len) {
            return _.styles.items[idx];
        }
        return GlyphStyle.new(_.defaultScript, false, false);
    }
}
