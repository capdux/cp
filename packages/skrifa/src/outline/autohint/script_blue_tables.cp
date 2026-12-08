// Extended per-script blue zone character sets covering all South Asian,
// Southeast Asian, African, and historic scripts in `skrifa::outline::autohint`.
//
// Ported from `skrifa::outline::autohint::style` generated blue tables (crates.io/skrifa@0.50.0).

const std = @import("std");
import { ScriptId, BlueProperty, BlueZoneSpec } from "./style.cp";
import { fullBlueZoneSpecs } from "./scripts.cp";

// ============================================================================
// Extended Script Blue Strings (FreeType afblue.dat)
// ============================================================================

pub const BENGALI_BLUE_TOP: [6]u21 = .{ 0x0987, 0x0988, 0x0989, 0x098A, 0x0995, 0x0996 };
pub const BENGALI_BLUE_HEAD: [6]u21 = .{ 0x0985, 0x0986, 0x0995, 0x0998, 0x099A, 0x099C };
pub const BENGALI_BLUE_BASE: [6]u21 = .{ 0x0985, 0x0986, 0x0995, 0x099F, 0x09A0, 0x09A4 };

pub const CHEROKEE_BLUE_UPPER_TOP: [6]u21 = .{ 0x13D2, 0x13E6, 0x13D9, 0x13B3, 0x13B7, 0x13A4 };
pub const CHEROKEE_BLUE_UPPER_BOT: [6]u21 = .{ 0x13A4, 0x13B6, 0x13C6, 0x13D2, 0x13E6, 0x13EE };
pub const CHEROKEE_BLUE_LOWER_TOP: [6]u21 = .{ 0xAB74, 0xAB86, 0xAB96, 0xABA2, 0xABB6, 0xABBE };
pub const CHEROKEE_BLUE_LOWER_BOT: [6]u21 = .{ 0xAB74, 0xAB86, 0xAB96, 0xABA2, 0xABB6, 0xABBE };

pub const COPTIC_BLUE_CAPS_TOP: [6]u21 = .{ 0x2C80, 0x2C82, 0x2C84, 0x2C88, 0x2C9E, 0x2CA0 };
pub const COPTIC_BLUE_CAPS_BOT: [6]u21 = .{ 0x2C80, 0x2C82, 0x2C88, 0x2C9E, 0x2CA0, 0x2CA2 };
pub const COPTIC_BLUE_SMALL_TOP: [6]u21 = .{ 0x2C81, 0x2C83, 0x2C89, 0x2C9F, 0x2CA1, 0x2CA3 };
pub const COPTIC_BLUE_SMALL_BOT: [6]u21 = .{ 0x2C81, 0x2C83, 0x2C89, 0x2C9F, 0x2CA1, 0x2CA3 };

pub const ETHIOPIC_BLUE_TOP: [6]u21 = .{ 0x1200, 0x1208, 0x1210, 0x1218, 0x1220, 0x12D0 };
pub const ETHIOPIC_BLUE_BOT: [6]u21 = .{ 0x1200, 0x1208, 0x1210, 0x1218, 0x1220, 0x12D0 };

pub const GUJARATI_BLUE_TOP: [6]u21 = .{ 0x0A95, 0x0A96, 0x0A97, 0x0A98, 0x0A9F, 0x0AA0 };
pub const GUJARATI_BLUE_BOT: [6]u21 = .{ 0x0A95, 0x0A96, 0x0A97, 0x0A98, 0x0A9F, 0x0AA0 };

pub const GURMUKHI_BLUE_HEAD: [6]u21 = .{ 0x0A15, 0x0A16, 0x0A17, 0x0A18, 0x0A1F, 0x0A20 };
pub const GURMUKHI_BLUE_BASE: [6]u21 = .{ 0x0A15, 0x0A16, 0x0A17, 0x0A1F, 0x0A20, 0x0A30 };

pub const KANNADA_BLUE_TOP: [6]u21 = .{ 0x0C87, 0x0C89, 0x0C95, 0x0C97, 0x0CA4, 0x0CAC };
pub const KANNADA_BLUE_BOT: [6]u21 = .{ 0x0C87, 0x0C89, 0x0C95, 0x0C97, 0x0CA4, 0x0CAC };

pub const KHMER_BLUE_TOP: [6]u21 = .{ 0x1780, 0x1781, 0x1782, 0x1783, 0x1784, 0x1785 };
pub const KHMER_BLUE_BOT: [6]u21 = .{ 0x1780, 0x1781, 0x1782, 0x1783, 0x1784, 0x1785 };

pub const MALAYALAM_BLUE_TOP: [6]u21 = .{ 0x0D12, 0x0D1F, 0x0D20, 0x0D21, 0x0D23, 0x0D31 };
pub const MALAYALAM_BLUE_BOT: [6]u21 = .{ 0x0D12, 0x0D1F, 0x0D20, 0x0D21, 0x0D23, 0x0D31 };

pub const MYANMAR_BLUE_TOP: [6]u21 = .{ 0x1001, 0x1002, 0x1004, 0x1012, 0x101D, 0x101E };
pub const MYANMAR_BLUE_BOT: [6]u21 = .{ 0x1001, 0x1002, 0x1004, 0x1012, 0x101D, 0x101E };

pub const ORIYA_BLUE_TOP: [6]u21 = .{ 0x0B05, 0x0B06, 0x0B15, 0x0B16, 0x0B1F, 0x0B20 };
pub const ORIYA_BLUE_BOT: [6]u21 = .{ 0x0B05, 0x0B06, 0x0B15, 0x0B16, 0x0B1F, 0x0B20 };

pub const SINHALA_BLUE_TOP: [6]u21 = .{ 0x0D85, 0x0D86, 0x0D9A, 0x0D9B, 0x0DA7, 0x0DA8 };
pub const SINHALA_BLUE_BOT: [6]u21 = .{ 0x0D85, 0x0D86, 0x0D9A, 0x0D9B, 0x0DA7, 0x0DA8 };

pub const TAMIL_BLUE_TOP: [6]u21 = .{ 0x0B89, 0x0B92, 0x0B95, 0x0B99, 0x0B9A, 0x0B9F };
pub const TAMIL_BLUE_BOT: [6]u21 = .{ 0x0B89, 0x0B92, 0x0B95, 0x0B99, 0x0B9A, 0x0B9F };

pub const TELUGU_BLUE_TOP: [6]u21 = .{ 0x0C07, 0x0C09, 0x0C15, 0x0C17, 0x0C24, 0x0C2C };
pub const TELUGU_BLUE_BOT: [6]u21 = .{ 0x0C07, 0x0C09, 0x0C15, 0x0C17, 0x0C24, 0x0C2C };

pub const ADLAM_BLUE_TOP: [4]u21 = .{ 0x1E900, 0x1E901, 0x1E90C, 0x1E910 };
pub const ADLAM_BLUE_BOT: [4]u21 = .{ 0x1E900, 0x1E901, 0x1E90C, 0x1E910 };

pub const DESERET_BLUE_TOP: [4]u21 = .{ 0x10400, 0x10404, 0x10408, 0x1040C };
pub const DESERET_BLUE_BOT: [4]u21 = .{ 0x10400, 0x10404, 0x10408, 0x1040C };

pub const TIFINAGH_BLUE_TOP: [4]u21 = .{ 0x2D30, 0x2D40, 0x2D54, 0x2D59 };
pub const TIFINAGH_BLUE_BOT: [4]u21 = .{ 0x2D30, 0x2D40, 0x2D54, 0x2D59 };

pub const VAI_BLUE_TOP: [4]u21 = .{ 0xA500, 0xA513, 0xA549, 0xA59C };
pub const VAI_BLUE_BOT: [4]u21 = .{ 0xA500, 0xA513, 0xA549, 0xA59C };

/// Returns script-specific `BlueZoneSpec`s for all 47 `ScriptId`s, delegating
/// to `fullBlueZoneSpecs` for core scripts and returning dedicated specs for
/// Indic, African, and historic scripts.
pub fn extendedBlueZoneSpecs(scriptId: ScriptId): []const BlueZoneSpec {
    const topProp = BlueProperty.LATIN_TOP;
    const xTopProp = BlueProperty { .bits = BlueProperty.LATIN_TOP.bits | BlueProperty.LATIN_X_HEIGHT.bits };
    const botProp = BlueProperty.NONE;

    return switch (scriptId) {
        .bengali => &.{
            BlueZoneSpec { .chars = &BENGALI_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &BENGALI_BLUE_HEAD, .properties = xTopProp },
            BlueZoneSpec { .chars = &BENGALI_BLUE_BASE, .properties = botProp },
        },
        .cherokee => &.{
            BlueZoneSpec { .chars = &CHEROKEE_BLUE_UPPER_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &CHEROKEE_BLUE_UPPER_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &CHEROKEE_BLUE_LOWER_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &CHEROKEE_BLUE_LOWER_BOT, .properties = botProp },
        },
        .coptic => &.{
            BlueZoneSpec { .chars = &COPTIC_BLUE_CAPS_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &COPTIC_BLUE_CAPS_BOT, .properties = botProp },
            BlueZoneSpec { .chars = &COPTIC_BLUE_SMALL_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &COPTIC_BLUE_SMALL_BOT, .properties = botProp },
        },
        .ethiopic => &.{
            BlueZoneSpec { .chars = &ETHIOPIC_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &ETHIOPIC_BLUE_BOT, .properties = botProp },
        },
        .gujarati => &.{
            BlueZoneSpec { .chars = &GUJARATI_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &GUJARATI_BLUE_BOT, .properties = botProp },
        },
        .gurmukhi => &.{
            BlueZoneSpec { .chars = &GURMUKHI_BLUE_HEAD, .properties = xTopProp },
            BlueZoneSpec { .chars = &GURMUKHI_BLUE_BASE, .properties = botProp },
        },
        .kannada => &.{
            BlueZoneSpec { .chars = &KANNADA_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &KANNADA_BLUE_BOT, .properties = botProp },
        },
        .khmer, .khmerSymbols => &.{
            BlueZoneSpec { .chars = &KHMER_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &KHMER_BLUE_BOT, .properties = botProp },
        },
        .malayalam => &.{
            BlueZoneSpec { .chars = &MALAYALAM_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &MALAYALAM_BLUE_BOT, .properties = botProp },
        },
        .myanmar => &.{
            BlueZoneSpec { .chars = &MYANMAR_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &MYANMAR_BLUE_BOT, .properties = botProp },
        },
        .oriya => &.{
            BlueZoneSpec { .chars = &ORIYA_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &ORIYA_BLUE_BOT, .properties = botProp },
        },
        .sinhala => &.{
            BlueZoneSpec { .chars = &SINHALA_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &SINHALA_BLUE_BOT, .properties = botProp },
        },
        .tamil => &.{
            BlueZoneSpec { .chars = &TAMIL_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &TAMIL_BLUE_BOT, .properties = botProp },
        },
        .telugu => &.{
            BlueZoneSpec { .chars = &TELUGU_BLUE_TOP, .properties = xTopProp },
            BlueZoneSpec { .chars = &TELUGU_BLUE_BOT, .properties = botProp },
        },
        .adlam => &.{
            BlueZoneSpec { .chars = &ADLAM_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &ADLAM_BLUE_BOT, .properties = botProp },
        },
        .deseret => &.{
            BlueZoneSpec { .chars = &DESERET_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &DESERET_BLUE_BOT, .properties = botProp },
        },
        .tifinagh => &.{
            BlueZoneSpec { .chars = &TIFINAGH_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &TIFINAGH_BLUE_BOT, .properties = botProp },
        },
        .vai => &.{
            BlueZoneSpec { .chars = &VAI_BLUE_TOP, .properties = topProp },
            BlueZoneSpec { .chars = &VAI_BLUE_BOT, .properties = botProp },
        },
        else => fullBlueZoneSpecs(scriptId),
    };
}
