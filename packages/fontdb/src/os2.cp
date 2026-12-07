// OpenType `OS/2`, `post`, and `head` table parsers.
// Mirrors `src/ttf_parser/os2.rs` and metadata helpers in `src/lib.rs`.

import { readI16At, readU16At, readU32At } from "./parser.cp";

/// OpenType `OS/2` `usWeightClass` mapped to standard weight categories.
pub enum Os2Weight {
    Thin,
    ExtraLight,
    Light,
    Normal,
    Medium,
    SemiBold,
    Bold,
    ExtraBold,
    Black,
    Other,

    pub static fn fromU16(v: u16): Os2Weight {
        return switch (v) {
            100 => .Thin,
            200 => .ExtraLight,
            300 => .Light,
            400 => .Normal,
            500 => .Medium,
            600 => .SemiBold,
            700 => .Bold,
            800 => .ExtraBold,
            900 => .Black,
            else => .Other,
        };
    }

    pub fn toNumber(raw: u16): u16 {
        return switch (_) {
            .Thin => 100,
            .ExtraLight => 200,
            .Light => 300,
            .Normal => 400,
            .Medium => 500,
            .SemiBold => 600,
            .Bold => 700,
            .ExtraBold => 800,
            .Black => 900,
            .Other => raw,
        };
    }
}

/// OpenType `OS/2` `usWidthClass` (1..=9).
pub enum Os2Width {
    UltraCondensed,
    ExtraCondensed,
    Condensed,
    SemiCondensed,
    Normal,
    SemiExpanded,
    Expanded,
    ExtraExpanded,
    UltraExpanded,

    pub static fn fromU16(v: u16): Os2Width {
        return switch (v) {
            1 => .UltraCondensed,
            2 => .ExtraCondensed,
            3 => .Condensed,
            4 => .SemiCondensed,
            5 => .Normal,
            6 => .SemiExpanded,
            7 => .Expanded,
            8 => .ExtraExpanded,
            9 => .UltraExpanded,
            else => .Normal,
        };
    }

    pub fn toNumber(): u16 {
        return switch (_) {
            .UltraCondensed => 1,
            .ExtraCondensed => 2,
            .Condensed => 3,
            .SemiCondensed => 4,
            .Normal => 5,
            .SemiExpanded => 6,
            .Expanded => 7,
            .ExtraExpanded => 8,
            .UltraExpanded => 9,
        };
    }
}

/// OpenType `OS/2` `fsSelection` style classification.
pub enum Os2Style {
    Normal,
    Italic,
    Oblique,
}

/// Parsed OpenType `OS/2` table (version 0..=5).
pub struct Os2Table {
    pub version: u16,
    pub x_avg_char_width: i16,
    pub weight_raw: u16,
    pub width_raw: u16,
    pub fs_type: u16,
    pub fs_selection: u16,
    pub s_typo_ascender: i16,
    pub s_typo_descender: i16,
    pub s_typo_line_gap: i16,
    pub us_win_ascent: u16,
    pub us_win_descent: u16,

    /// Parse an `OS/2` table from raw table bytes (minimum 78 bytes for version 0).
    pub static fn parse(data: []const u8): Os2Table? {
        if (data.len < 78) {
            return null;
        }
        const version = readU16At(data, 0) orelse return null;
        const x_avg = readI16At(data, 2) orelse return null;
        const weight_raw = readU16At(data, 4) orelse return null;
        const width_raw = readU16At(data, 6) orelse return null;
        const fs_type = readU16At(data, 8) orelse return null;
        const fs_selection = readU16At(data, 62) orelse return null;
        const typo_asc = readI16At(data, 68) orelse return null;
        const typo_desc = readI16At(data, 70) orelse return null;
        const typo_gap = readI16At(data, 72) orelse return null;
        const win_asc = readU16At(data, 74) orelse return null;
        const win_desc = readU16At(data, 76) orelse return null;

        return Os2Table {
            version: version,
            x_avg_char_width: x_avg,
            weight_raw: weight_raw,
            width_raw: width_raw,
            fs_type: fs_type,
            fs_selection: fs_selection,
            s_typo_ascender: typo_asc,
            s_typo_descender: typo_desc,
            s_typo_line_gap: typo_gap,
            us_win_ascent: win_asc,
            us_win_descent: win_desc,
        };
    }

    /// Return the normalized numeric weight (clamped to 1..=1000, defaulting 0 -> 400).
    pub fn weightNumber(): u16 {
        if (_.weight_raw == 0) {
            return 400;
        }
        if (_.weight_raw > 1000) {
            return 1000;
        }
        return _.weight_raw;
    }

    /// Return the `Os2Width` enum.
    pub fn width(): Os2Width {
        return Os2Width.fromU16(_.width_raw);
    }

    /// Return true if bit 0 (ITALIC) of `fsSelection` is set.
    pub fn isItalic(): bool {
        return (_.fs_selection & 0x0001) != 0;
    }

    /// Return true if bit 5 (BOLD) of `fsSelection` is set.
    pub fn isBold(): bool {
        return (_.fs_selection & 0x0020) != 0;
    }

    /// Return true if bit 6 (REGULAR) of `fsSelection` is set.
    pub fn isRegular(): bool {
        return (_.fs_selection & 0x0040) != 0;
    }

    /// Return true if bit 9 (OBLIQUE) of `fsSelection` is set (version >= 4).
    pub fn isOblique(): bool {
        return _.version >= 4 && (_.fs_selection & 0x0200) != 0;
    }

    /// Resolve `Os2Style` according to OpenType `fsSelection` priority.
    pub fn style(): Os2Style {
        if (_.isOblique()) {
            return .Oblique;
        }
        if (_.isItalic()) {
            return .Italic;
        }
        return .Normal;
    }
}

/// Parsed subset of the OpenType `post` table (italic angle & monospace flag).
pub struct PostTable {
    pub format: u32,
    pub italic_angle_fixed: u32,
    pub is_fixed_pitch: bool,

    pub static fn parse(data: []const u8): PostTable? {
        if (data.len < 16) {
            return null;
        }
        const fmt = readU32At(data, 0) orelse return null;
        const italic = readU32At(data, 4) orelse return null;
        const fixed_pitch = readU32At(data, 12) orelse return null;
        return PostTable {
            format: fmt,
            italic_angle_fixed: italic,
            is_fixed_pitch: fixed_pitch != 0,
        };
    }

    pub fn isMonospaced(): bool {
        return _.is_fixed_pitch;
    }
}

/// Parsed subset of the OpenType `head` table (`macStyle` bold/italic fallback).
pub struct HeadTable {
    pub units_per_em: u16,
    pub mac_style: u16,

    pub static fn parse(data: []const u8): HeadTable? {
        if (data.len < 46) {
            return null;
        }
        const upem = readU16At(data, 18) orelse return null;
        const mac_style = readU16At(data, 44) orelse return null;
        return HeadTable {
            units_per_em: upem,
            mac_style: mac_style,
        };
    }

    pub fn isBold(): bool {
        return (_.mac_style & 0x0001) != 0;
    }

    pub fn isItalic(): bool {
        return (_.mac_style & 0x0002) != 0;
    }
}
