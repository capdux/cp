// Glyph identifiers (`GlyphId`, `GlyphId16`, `GlyphId24`), OpenType `NameId`
// constants, and table version types (`Version16Dot16`, `MajorMinor`).
//
// Ported 1:1 from `font_types::{glyph_id, name_id, version}`
// (crates.io/font-types@0.12.7).

const std = @import("std");
import { readBeU16, writeBeU16, readBeU32, writeBeU32 } from "./raw.cp";
import { Uint24 } from "./scalars.cp";

/// Error returned when narrowing a 32-bit `GlyphId` into `GlyphId16` or `GlyphId24` overflows.
pub err TryFromGlyphIdError {
    GlyphIdTooLarge,
}

/// A 16-bit glyph identifier.
pub struct GlyphId16 {
    pub raw: u16;
    pub const RAW_BYTE_LEN: usize = 2;

    /// The identifier reserved for unknown glyphs (`0`).
    pub const NOTDEF: GlyphId16 = GlyphId16 { raw: 0 };

    pub static fn new(raw: u16): GlyphId16 {
        return GlyphId16 { raw: raw };
    }

    pub fn toU16(): u16 {
        return _.raw;
    }

    pub fn toU32(): u32 {
        return @as(u32, _.raw);
    }

    pub fn toUsize(): usize {
        return @as(usize, _.raw);
    }

    pub fn toGlyphId(): GlyphId {
        return GlyphId { raw: @as(u32, _.raw) };
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeU16(_.raw);
    }

    pub static fn fromBeBytes(bytes: [2]u8): GlyphId16 {
        return GlyphId16 { raw: readBeU16(bytes) };
    }

    pub static fn read(slice: []const u8): GlyphId16? {
        if (slice.len != 2) return null;
        return GlyphId16.fromBeBytes([slice[0], slice[1]]);
    }

    pub fn eql(other: GlyphId16): bool {
        return _.raw == other.raw;
    }

    pub fn eqlGlyphId(other: GlyphId): bool {
        return @as(u32, _.raw) == other.raw;
    }
}

/// A 24-bit glyph identifier.
pub struct GlyphId24 {
    pub raw: Uint24;
    pub const RAW_BYTE_LEN: usize = 3;

    /// The identifier reserved for unknown glyphs (`0`).
    pub const NOTDEF: GlyphId24 = GlyphId24 { raw: Uint24.MIN };

    /// Construct a new `GlyphId24`, saturating on overflow.
    pub static fn new(val: u32): GlyphId24 {
        return GlyphId24 { raw: Uint24.new(val) };
    }

    /// Construct a new `GlyphId24`, returning `null` on overflow.
    pub static fn checkedNew(val: u32): GlyphId24? {
        if (u := Uint24.checkedNew(val)) {
            return GlyphId24 { raw: u };
        }
        return null;
    }

    pub fn toU32(): u32 {
        return _.raw.toU32();
    }

    pub fn toUsize(): usize {
        return _.raw.toUsize();
    }

    pub fn toGlyphId(): GlyphId {
        return GlyphId { raw: _.raw.toU32() };
    }

    pub fn toBeBytes(): [3]u8 {
        return _.raw.toBeBytes();
    }

    pub static fn fromBeBytes(bytes: [3]u8): GlyphId24 {
        return GlyphId24 { raw: Uint24.fromBeBytes(bytes) };
    }

    pub static fn read(slice: []const u8): GlyphId24? {
        if (slice.len != 3) return null;
        return GlyphId24.fromBeBytes([slice[0], slice[1], slice[2]]);
    }

    pub fn eql(other: GlyphId24): bool {
        return _.raw.eql(other.raw);
    }
}

/// A 32-bit glyph identifier.
pub struct GlyphId {
    pub raw: u32;

    /// The identifier reserved for unknown glyphs (`0`).
    pub const NOTDEF: GlyphId = GlyphId { raw: 0 };

    pub static fn new(raw: u32): GlyphId {
        return GlyphId { raw: raw };
    }

    pub static fn fromU16(val: u16): GlyphId {
        return GlyphId { raw: @as(u32, val) };
    }

    pub fn toU32(): u32 {
        return _.raw;
    }

    pub fn tryToGlyphId16(): GlyphId16! {
        if (_.raw > 0xFFFF) return TryFromGlyphIdError.GlyphIdTooLarge;
        return GlyphId16 { raw: @as(u16, @intCast(_.raw)) };
    }

    pub fn tryToGlyphId24(): GlyphId24! {
        if (g := GlyphId24.checkedNew(_.raw)) {
            return g;
        }
        return TryFromGlyphIdError.GlyphIdTooLarge;
    }

    pub fn eql(other: GlyphId): bool {
        return _.raw == other.raw;
    }

    pub fn eqlGlyphId16(other: GlyphId16): bool {
        return _.raw == @as(u32, other.raw);
    }
}

/// Identifier for an informational string in the OpenType `name` table.
///
/// IDs `0..=25` (excluding 15) are predefined standard names.
/// IDs `26..=255` are reserved for future standard names.
/// IDs `256..=32767` are available for font-specific names.
pub struct NameId {
    pub raw: u16;
    pub const RAW_BYTE_LEN: usize = 2;

    /// Copyright notice (ID 0).
    pub const COPYRIGHT_NOTICE: NameId = NameId { raw: 0 };
    /// Font family name (ID 1).
    pub const FAMILY_NAME: NameId = NameId { raw: 1 };
    /// Font subfamily name (ID 2).
    pub const SUBFAMILY_NAME: NameId = NameId { raw: 2 };
    /// Unique font identifier (ID 3).
    pub const UNIQUE_ID: NameId = NameId { raw: 3 };
    /// Full font name (ID 4).
    pub const FULL_NAME: NameId = NameId { raw: 4 };
    /// Version string (ID 5).
    pub const VERSION_STRING: NameId = NameId { raw: 5 };
    /// PostScript name for the font (ID 6).
    pub const POSTSCRIPT_NAME: NameId = NameId { raw: 6 };
    /// Trademark notice (ID 7).
    pub const TRADEMARK: NameId = NameId { raw: 7 };
    /// Manufacturer name (ID 8).
    pub const MANUFACTURER: NameId = NameId { raw: 8 };
    /// Designer name (ID 9).
    pub const DESIGNER: NameId = NameId { raw: 9 };
    /// Description of the typeface (ID 10).
    pub const DESCRIPTION: NameId = NameId { raw: 10 };
    /// URL of font vendor (ID 11).
    pub const VENDOR_URL: NameId = NameId { raw: 11 };
    /// URL of typeface designer (ID 12).
    pub const DESIGNER_URL: NameId = NameId { raw: 12 };
    /// License description (ID 13).
    pub const LICENSE_DESCRIPTION: NameId = NameId { raw: 13 };
    /// License info URL (ID 14).
    pub const LICENSE_URL: NameId = NameId { raw: 14 };
    /// Typographic family name (ID 16).
    pub const TYPOGRAPHIC_FAMILY_NAME: NameId = NameId { raw: 16 };
    /// Typographic subfamily name (ID 17).
    pub const TYPOGRAPHIC_SUBFAMILY_NAME: NameId = NameId { raw: 17 };
    /// Compatible full name, Macintosh only (ID 18).
    pub const COMPATIBLE_FULL_NAME: NameId = NameId { raw: 18 };
    /// Sample text (ID 19).
    pub const SAMPLE_TEXT: NameId = NameId { raw: 19 };
    /// PostScript CID findfont name (ID 20).
    pub const POSTSCRIPT_CID_NAME: NameId = NameId { raw: 20 };
    /// WWS family name (ID 21).
    pub const WWS_FAMILY_NAME: NameId = NameId { raw: 21 };
    /// WWS subfamily name (ID 22).
    pub const WWS_SUBFAMILY_NAME: NameId = NameId { raw: 22 };
    /// Light background palette (ID 23).
    pub const LIGHT_BACKGROUND_PALETTE: NameId = NameId { raw: 23 };
    /// Dark background palette (ID 24).
    pub const DARK_BACKGROUND_PALETTE: NameId = NameId { raw: 24 };
    /// Variations PostScript name prefix (ID 25).
    pub const VARIATIONS_POSTSCRIPT_NAME_PREFIX: NameId = NameId { raw: 25 };
    /// Last explicitly reserved standard name ID (255).
    pub const LAST_RESERVED_NAME_ID: NameId = NameId { raw: 255 };
    /// Last allowed font-specific name ID (32767).
    pub const LAST_ALLOWED_NAME_ID: NameId = NameId { raw: 32767 };

    /// Default placeholder NameId (`0xFFFF`).
    pub static fn defaultId(): NameId {
        return NameId { raw: 0xFFFF };
    }

    pub static fn new(raw: u16): NameId {
        return NameId { raw: raw };
    }

    pub fn toU16(): u16 {
        return _.raw;
    }

    /// Returns `true` if this ID is in `0..=255` (reserved for standard names).
    pub fn isReserved(): bool {
        return _.raw <= 255;
    }

    /// Returns a new `NameId` by adding `rhs`, or `null` if it exceeds `LAST_ALLOWED_NAME_ID`.
    pub fn checkedAdd(rhs: u16): NameId? {
        const res = _.raw +| rhs;
        if (res > 32767) return null;
        return NameId { raw: res };
    }

    pub fn toBeBytes(): [2]u8 {
        return writeBeU16(_.raw);
    }

    pub static fn fromBeBytes(bytes: [2]u8): NameId {
        return NameId { raw: readBeU16(bytes) };
    }

    pub static fn read(slice: []const u8): NameId? {
        if (slice.len != 2) return null;
        return NameId.fromBeBytes([slice[0], slice[1]]);
    }

    /// Return the canonical OpenType name for predefined IDs, or `null` for non-predefined IDs.
    pub fn predefinedName(): ([]const u8)? {
        if (_.raw == 0) return "COPYRIGHT_NOTICE";
        if (_.raw == 1) return "FAMILY_NAME";
        if (_.raw == 2) return "SUBFAMILY_NAME";
        if (_.raw == 3) return "UNIQUE_ID";
        if (_.raw == 4) return "FULL_NAME";
        if (_.raw == 5) return "VERSION_STRING";
        if (_.raw == 6) return "POSTSCRIPT_NAME";
        if (_.raw == 7) return "TRADEMARK";
        if (_.raw == 8) return "MANUFACTURER";
        if (_.raw == 9) return "DESIGNER";
        if (_.raw == 10) return "DESCRIPTION";
        if (_.raw == 11) return "VENDOR_URL";
        if (_.raw == 12) return "DESIGNER_URL";
        if (_.raw == 13) return "LICENSE_DESCRIPTION";
        if (_.raw == 14) return "LICENSE_URL";
        if (_.raw == 16) return "TYPOGRAPHIC_FAMILY_NAME";
        if (_.raw == 17) return "TYPOGRAPHIC_SUBFAMILY_NAME";
        if (_.raw == 18) return "COMPATIBLE_FULL_NAME";
        if (_.raw == 19) return "SAMPLE_TEXT";
        if (_.raw == 20) return "POSTSCRIPT_CID_NAME";
        if (_.raw == 21) return "WWS_FAMILY_NAME";
        if (_.raw == 22) return "WWS_SUBFAMILY_NAME";
        if (_.raw == 23) return "LIGHT_BACKGROUND_PALETTE";
        if (_.raw == 24) return "DARK_BACKGROUND_PALETTE";
        if (_.raw == 25) return "VARIATIONS_POSTSCRIPT_NAME_PREFIX";
        return null;
    }

    pub fn eql(other: NameId): bool {
        return _.raw == other.raw;
    }
}

/// All 25 predefined OpenType `NameId` values (0..14 and 16..25).
pub const PREDEFINED_NAME_IDS: [25]NameId = [
    NameId.COPYRIGHT_NOTICE,
    NameId.FAMILY_NAME,
    NameId.SUBFAMILY_NAME,
    NameId.UNIQUE_ID,
    NameId.FULL_NAME,
    NameId.VERSION_STRING,
    NameId.POSTSCRIPT_NAME,
    NameId.TRADEMARK,
    NameId.MANUFACTURER,
    NameId.DESIGNER,
    NameId.DESCRIPTION,
    NameId.VENDOR_URL,
    NameId.DESIGNER_URL,
    NameId.LICENSE_DESCRIPTION,
    NameId.LICENSE_URL,
    NameId.TYPOGRAPHIC_FAMILY_NAME,
    NameId.TYPOGRAPHIC_SUBFAMILY_NAME,
    NameId.COMPATIBLE_FULL_NAME,
    NameId.SAMPLE_TEXT,
    NameId.POSTSCRIPT_CID_NAME,
    NameId.WWS_FAMILY_NAME,
    NameId.WWS_SUBFAMILY_NAME,
    NameId.LIGHT_BACKGROUND_PALETTE,
    NameId.DARK_BACKGROUND_PALETTE,
    NameId.VARIATIONS_POSTSCRIPT_NAME_PREFIX,
];

/// A `(major, minor)` pair decoded from a version type.
pub struct VersionPair {
    pub major: u16;
    pub minor: u16;
}

/// Legacy 16.16 packed table version number (`major << 16 | minor << 12`).
pub struct Version16Dot16 {
    pub raw: u32;
    pub const RAW_BYTE_LEN: usize = 4;

    pub const VERSION_0_5: Version16Dot16 = Version16Dot16 { raw: 0x00005000 };
    pub const VERSION_1_0: Version16Dot16 = Version16Dot16 { raw: 0x00010000 };
    pub const VERSION_1_1: Version16Dot16 = Version16Dot16 { raw: 0x00011000 };
    pub const VERSION_2_0: Version16Dot16 = Version16Dot16 { raw: 0x00020000 };
    pub const VERSION_2_5: Version16Dot16 = Version16Dot16 { raw: 0x00025000 };
    pub const VERSION_3_0: Version16Dot16 = Version16Dot16 { raw: 0x00030000 };

    /// Create a new version with major and minor parts (minor clamped to `0..=9`).
    pub static fn new(major: u16, minor: u16): Version16Dot16 {
        const clampedMinor: u16 = if (minor > 9) 9 else minor;
        const v: u32 = (@as(u32, major) << 16) | (@as(u32, clampedMinor) << 12);
        return Version16Dot16 { raw: v };
    }

    pub static fn fromBits(raw: u32): Version16Dot16 {
        return Version16Dot16 { raw: raw };
    }

    pub fn toMajorMinor(): VersionPair {
        const major: u16 = @as(u16, @truncate(_.raw >> 16));
        const minor: u16 = @as(u16, @truncate((_.raw & 0xFFFF) >> 12));
        return VersionPair { major: major, minor: minor };
    }

    /// Return `true` if `self` is field-compatible with `other` (same major, minor >= other.minor).
    pub fn compatible(other: Version16Dot16): bool {
        const a = _.toMajorMinor();
        const b = other.toMajorMinor();
        return a.major == b.major && a.minor >= b.minor;
    }

    pub fn compatiblePair(major: u16, minor: u16): bool {
        return _.compatible(Version16Dot16.new(major, minor));
    }

    pub fn toBeBytes(): [4]u8 {
        return writeBeU32(_.raw);
    }

    pub static fn fromBeBytes(bytes: [4]u8): Version16Dot16 {
        return Version16Dot16 { raw: readBeU32(bytes) };
    }

    pub static fn read(slice: []const u8): Version16Dot16? {
        if (slice.len != 4) return null;
        return Version16Dot16.fromBeBytes([slice[0], slice[1], slice[2], slice[3]]);
    }

    pub fn eql(other: Version16Dot16): bool {
        return _.raw == other.raw;
    }
}

/// A `(major, minor)` version pair stored as two big-endian `u16` fields.
pub struct MajorMinor {
    pub major: u16;
    pub minor: u16;
    pub const RAW_BYTE_LEN: usize = 4;

    pub const VERSION_1_0: MajorMinor = MajorMinor { major: 1, minor: 0 };
    pub const VERSION_1_1: MajorMinor = MajorMinor { major: 1, minor: 1 };
    pub const VERSION_1_2: MajorMinor = MajorMinor { major: 1, minor: 2 };
    pub const VERSION_1_3: MajorMinor = MajorMinor { major: 1, minor: 3 };
    pub const VERSION_2_0: MajorMinor = MajorMinor { major: 2, minor: 0 };

    pub static fn new(major: u16, minor: u16): MajorMinor {
        return MajorMinor { major: major, minor: minor };
    }

    pub fn compatible(other: MajorMinor): bool {
        return _.major == other.major && _.minor >= other.minor;
    }

    pub fn compatiblePair(major: u16, minor: u16): bool {
        return _.compatible(MajorMinor.new(major, minor));
    }

    pub fn toBeBytes(): [4]u8 {
        const a = writeBeU16(_.major);
        const b = writeBeU16(_.minor);
        return [a[0], a[1], b[0], b[1]];
    }

    pub static fn fromBeBytes(bytes: [4]u8): MajorMinor {
        return MajorMinor {
            major: readBeU16([bytes[0], bytes[1]]),
            minor: readBeU16([bytes[2], bytes[3]]),
        };
    }

    pub static fn read(slice: []const u8): MajorMinor? {
        if (slice.len != 4) return null;
        return MajorMinor.fromBeBytes([slice[0], slice[1], slice[2], slice[3]]);
    }

    pub fn eql(other: MajorMinor): bool {
        return _.major == other.major && _.minor == other.minor;
    }
}
