// Source: crates.io/read-fonts@0.47.0 (https://github.com/googlefonts/fontations, MIT OR Apache-2.0)
//
// High-level font model types:
// - `NormalizedCoord`, `Size`, `LocationRef`, `Location` (`model/instance.rs`)
// - `Stretch`, `Style`, `StyleKind`, `Weight`, `FontAttributes` (`model/attribute.rs`)
// - `CharmapSource`, `Charmap`, `CharmapMappings` (`model/charmap.rs`)
// - `DecorationMetrics`, `Metrics`, `GlyphMetrics` (`model/metrics.rs`)
// - `StringIdModel`, `LocalizedString`, `LocalizedStrings` (`model/name.rs`)
// - `Setting`, `Axis`, `AxisCollection`, `NamedInstance`, `NamedInstanceCollection`,
//   `VariationSpace` (`model/variation.rs`)

const std = @import("std");

import {
    Tag,
    Fixed,
    F2Dot14,
    FWord,
    UfWord,
    GlyphId,
    GlyphId16,
    NameId,
    PREDEFINED_NAME_IDS,
    BoundingBoxF32,
    BoundingBoxI32,
} from "../../../font-types/src/index.cp";

import {
    FontData,
    ReadError,
} from "../font_data.cp";

import {
    Head,
    Maxp,
    MacStyle,
} from "../tables/head_maxp.cp";

import {
    Hhea,
    Hmtx,
    Vhea,
    Vmtx,
} from "../tables/metrics_tables.cp";

import {
    Name,
    NameRecord,
    NameString,
    NameCharIter,
    NameEncoding,
    Post,
    PlatformId,
} from "../tables/name_post.cp";

import {
    Os2,
    SelectionFlags,
} from "../tables/os2.cp";

import {
    Cmap,
    CmapSubtable,
    Cmap14,
    CmapSubtableIter,
    CmapIterLimits,
    CmapMapping,
    MapVariant,
    MapVariantKind,
    BestCmapSubtable,
    UvsCmapSubtable,
    CmapSubtableFormat,
} from "../tables/cmap.cp";

import {
    Fvar,
    Avar,
    VariationAxisRecord,
    InstanceRecord,
    UserCoordinate,
    SegmentMaps,
    normalizeCoordinate,
    AXIS_WGHT,
    AXIS_WDTH,
    AXIS_SLNT,
    AXIS_ITAL,
    AXIS_OPSZ,
} from "../tables/fvar_avar_stat.cp";

import {
    Hvar,
    Vvar,
    Mvar,
    MvarTags,
} from "../tables/gvar_hvar_vvar_mvar.cp";

import {
    Loca,
    Glyf,
    Glyph,
} from "../tables/loca_glyf.cp";

import {
    FloatItemDelta,
} from "../tables/variations.cp";

// ============================================================================
// Internal Numeric & String Helpers
// ============================================================================

fn clampF32(v: f32, lo: f32, hi: f32): f32 {
    if (v < lo) return lo;
    if (v > hi) return hi;
    return v;
}

fn absF32(v: f32): f32 {
    return if (v < 0.0) -v else v;
}

fn roundF32ToI32(v: f32): i32 {
    if (v >= 0.0) {
        return @intFromFloat(v + 0.5);
    }
    return @intFromFloat(v - 0.5);
}

fn asciiLowerByte(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') {
        return b + 32;
    }
    return b;
}

fn asciiEqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLowerByte(a[i]) != asciiLowerByte(b[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn asciiStartsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    let i: usize = 0;
    while (i < prefix.len) {
        if (asciiLowerByte(haystack[i]) != asciiLowerByte(prefix[i])) {
            return false;
        }
        i += 1;
    }
    return true;
}

fn fixedToF32(v: Fixed): f32 {
    return @as(f32, @floatFromInt(v.bits)) / 65536.0;
}

fn f32ToFixed(v: f32): Fixed {
    const clamped = clampF32(v, -32768.0, 32767.99998);
    const scaled: f64 = @as(f64, clamped) * 65536.0;
    const rounded: i32 = if (scaled >= 0.0) @intFromFloat(scaled + 0.5) else @intFromFloat(scaled - 0.5);
    return Fixed.fromBits(rounded);
}

fn f2Dot14ToF32(v: F2Dot14): f32 {
    return @as(f32, @floatFromInt(v.bits)) / 16384.0;
}

fn f32ToF2Dot14(v: f32): F2Dot14 {
    const clamped = clampF32(v, -1.0, 1.0);
    const scaled: f32 = clamped * 16384.0;
    const rounded: i32 = roundF32ToI32(scaled);
    const clampedI16: i16 = if (rounded < -16384) -16384 else if (rounded > 16384) 16384 else @intCast(rounded);
    return F2Dot14.fromBits(clampedI16);
}

fn deltaToF32(deltaOpt: FloatItemDelta?): f32 {
    if (d := deltaOpt) {
        return @floatCast(d.toF64());
    }
    return 0.0;
}

fn mvarDeltaF32(mvarOpt: Mvar?, tag: Tag, loc: LocationRef): f32 {
    if (loc.isDefault()) return 0.0;
    const mvar = mvarOpt orelse return 0.0;
    return deltaToF32(mvar.metricDeltaExact(tag, loc.asSlice()));
}

// ============================================================================
// Section 1: Instance Parameters (`NormalizedCoord`, `Size`, `LocationRef`, `Location`)
// ============================================================================

/// A normalized variation coordinate in the range `[-1.0, 1.0]` backed by `F2Dot14`.
pub struct NormalizedCoord {
    pub raw: F2Dot14;

    pub const ZERO: NormalizedCoord = NormalizedCoord { raw: F2Dot14.ZERO };
    pub const ONE: NormalizedCoord = NormalizedCoord { raw: F2Dot14.ONE };
    pub const NEG_ONE: NormalizedCoord = NormalizedCoord { raw: F2Dot14.NEG_ONE };

    pub static fn fromF2Dot14(val: F2Dot14): NormalizedCoord {
        return NormalizedCoord { raw: val };
    }

    pub static fn fromBits(bits: i16): NormalizedCoord {
        return NormalizedCoord { raw: F2Dot14.fromBits(bits) };
    }

    pub static fn fromF32(val: f32): NormalizedCoord {
        return NormalizedCoord { raw: f32ToF2Dot14(val) };
    }

    pub fn toF2Dot14(): F2Dot14 {
        return _.raw;
    }

    pub fn toBits(): i16 {
        return _.raw.bits;
    }

    pub fn toF32(): f32 {
        return f2Dot14ToF32(_.raw);
    }

    pub fn toFixed(): Fixed {
        return Fixed.fromBits(@as(i32, _.raw.bits) << 2);
    }

    pub fn isDefault(): bool {
        return _.raw.bits == 0;
    }

    pub fn eql(other: NormalizedCoord): bool {
        return _.raw.bits == other.raw.bits;
    }
}

/// Font size in pixels per em (ppem), or unscaled font design units.
///
/// Matches `read-fonts::model::Size` / `skrifa::instance::Size`.
pub struct Size {
    pub ppemOpt: f32?;

    /// Unscaled size (metrics remain in font design units).
    pub static fn unscaled(): Size {
        return Size { ppemOpt: null };
    }

    /// Scaled size at the given pixels-per-em (`ppem`).
    /// Non-positive values are clamped to `0.0`.
    pub static fn new(ppemVal: f32): Size {
        const clamped = if (ppemVal > 0.0) ppemVal else 0.0;
        return Size { ppemOpt: clamped };
    }

    /// Returns the ppem value if scaled, or `null` if unscaled.
    pub fn ppem(): f32? {
        return _.ppemOpt;
    }

    /// Returns `true` if this size represents unscaled design units.
    pub fn isUnscaled(): bool {
        return _.ppemOpt == null;
    }

    /// Returns `true` if this size represents a scaled ppem size.
    pub fn isScaled(): bool {
        return _.ppemOpt != null;
    }

    /// Computes the linear scale factor (`ppem / unitsPerEm`), or `1.0` when unscaled.
    pub fn linearScale(unitsPerEm: u16): f32 {
        const p = _.ppemOpt orelse return 1.0;
        if (unitsPerEm == 0) return 0.0;
        return p / @as(f32, @floatFromInt(unitsPerEm));
    }

    /// Alias for `linearScale(unitsPerEm)` matching `Size::scale`.
    pub fn scale(unitsPerEm: u16): f32 {
        return _.linearScale(unitsPerEm);
    }

    /// Computes the linear scale factor as a 16.16 `Fixed`.
    pub fn fixedLinearScale(unitsPerEm: u16): Fixed {
        return f32ToFixed(_.linearScale(unitsPerEm));
    }

    /// Scales a floating-point design-unit value by this size.
    pub fn scaleF32(val: f32, unitsPerEm: u16): f32 {
        return val * _.linearScale(unitsPerEm);
    }

    /// Scales a signed integer design-unit value by this size.
    pub fn scaleI32(val: i32, unitsPerEm: u16): f32 {
        return @as(f32, @floatFromInt(val)) * _.linearScale(unitsPerEm);
    }

    /// Scales a `BoundingBoxF32` by this size.
    pub fn scaleBbox(bbox: BoundingBoxF32, unitsPerEm: u16): BoundingBoxF32 {
        const s = _.linearScale(unitsPerEm);
        return BoundingBoxF32.new(
            bbox.xMin * s,
            bbox.yMin * s,
            bbox.xMax * s,
            bbox.yMax * s,
        );
    }

    pub fn eql(other: Size): bool {
        if (a := _.ppemOpt) {
            if (b := other.ppemOpt) {
                return a == b;
            }
            return false;
        }
        return other.ppemOpt == null;
    }
}

/// Borrowed reference to a slice of normalized variation coordinates (`F2Dot14`).
///
/// Matches `read-fonts::model::LocationRef` / `skrifa::instance::LocationRef`.
pub struct LocationRef {
    pub coordsSlice: []const F2Dot14;

    pub const EMPTY: LocationRef = LocationRef { coordsSlice: &.{} };

    pub static fn new(coordsVal: []const F2Dot14): LocationRef {
        return LocationRef { coordsSlice: coordsVal };
    }

    pub static fn defaultLocation(): LocationRef {
        return LocationRef.EMPTY;
    }

    /// Returns the underlying slice of normalized `F2Dot14` coordinates.
    pub fn coords(): []const F2Dot14 {
        return _.coordsSlice;
    }

    /// Alias for `coords()`.
    pub fn asSlice(): []const F2Dot14 {
        return _.coordsSlice;
    }

    /// Number of coordinates in this location.
    pub fn len(): usize {
        return _.coordsSlice.len;
    }

    /// Returns `true` if no coordinates are present.
    pub fn isEmpty(): bool {
        return _.coordsSlice.len == 0;
    }

    /// Returns `true` if all coordinates are zero (or empty).
    pub fn isDefault(): bool {
        let i: usize = 0;
        while (i < _.coordsSlice.len) {
            if (_.coordsSlice[i].bits != 0) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns the coordinate at `axisIdx`, or `F2Dot14.ZERO` if out of bounds.
    pub fn getOrDefault(axisIdx: usize): F2Dot14 {
        if (axisIdx >= _.coordsSlice.len) return F2Dot14.ZERO;
        return _.coordsSlice[axisIdx];
    }

    /// Returns the coordinate at `axisIdx`, or `null` if out of bounds.
    pub fn get(axisIdx: usize): F2Dot14? {
        if (axisIdx >= _.coordsSlice.len) return null;
        return _.coordsSlice[axisIdx];
    }

    /// Returns the slice trimmed of trailing zero coordinates, or empty if default.
    pub fn effectiveCoords(): []const F2Dot14 {
        let end = _.coordsSlice.len;
        while (end > 0 && _.coordsSlice[end - 1].bits == 0) {
            end -= 1;
        }
        return _.coordsSlice[0..end];
    }

    pub fn eql(other: LocationRef): bool {
        const a = _.effectiveCoords();
        const b = other.effectiveCoords();
        if (a.len != b.len) return false;
        let i: usize = 0;
        while (i < a.len) {
            if (a[i].bits != b[i].bits) return false;
            i += 1;
        }
        return true;
    }
}

/// Fixed-capacity stack-owned variation location (supports up to 64 axes without heap allocation).
pub struct Location {
    pub buf: [64]F2Dot14;
    pub count: usize;

    pub const MAX_AXES: usize = 64;

    pub static fn new(): Location {
        let b: [64]F2Dot14 = undefined;
        let i: usize = 0;
        while (i < MAX_AXES) {
            b[i] = F2Dot14.ZERO;
            i += 1;
        }
        return Location { buf: b, count: 0 };
    }

    pub static fn withAxisCount(axisCount: usize): Location {
        let loc = Location.new();
        loc.count = if (axisCount < MAX_AXES) axisCount else MAX_AXES;
        return loc;
    }

    pub static fn fromSlice(coords: []const F2Dot14): Location {
        let loc = Location.new();
        const n = if (coords.len < MAX_AXES) coords.len else MAX_AXES;
        let i: usize = 0;
        while (i < n) {
            loc.buf[i] = coords[i];
            i += 1;
        }
        loc.count = n;
        return loc;
    }

    pub fn asSlice(): []const F2Dot14 {
        return _.buf[0.._.count];
    }

    pub fn asMutSlice(*_): []F2Dot14 {
        return _.buf[0.._.count];
    }

    pub fn asRef(): LocationRef {
        return LocationRef.new(_.buf[0.._.count]);
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn isDefault(): bool {
        return _.asRef().isDefault();
    }

    pub fn get(axisIdx: usize): F2Dot14? {
        if (axisIdx >= _.count) return null;
        return _.buf[axisIdx];
    }

    pub fn set(*_, axisIdx: usize, val: F2Dot14): bool {
        if (axisIdx >= MAX_AXES) return false;
        _.buf[axisIdx] = val;
        if (axisIdx >= _.count) {
            _.count = axisIdx + 1;
        }
        return true;
    }

    pub fn eql(other: Location): bool {
        return _.asRef().eql(other.asRef());
    }
}

// ============================================================================
// Section 2: Font Attributes (`Stretch`, `Style`, `Weight`, `FontAttributes`)
// ============================================================================

/// Visual width (stretch) of a font expressed as a percentage of normal width
/// (e.g., `100.0` is normal, `50.0` is ultra-condensed, `200.0` is ultra-expanded).
///
/// Matches `read-fonts::model::Stretch` / `skrifa::attribute::Stretch`.
pub struct Stretch {
    pub raw: f32;

    pub const ULTRA_CONDENSED: Stretch = Stretch { raw: 50.0 };
    pub const EXTRA_CONDENSED: Stretch = Stretch { raw: 62.5 };
    pub const CONDENSED: Stretch = Stretch { raw: 75.0 };
    pub const SEMI_CONDENSED: Stretch = Stretch { raw: 87.5 };
    pub const NORMAL: Stretch = Stretch { raw: 100.0 };
    pub const SEMI_EXPANDED: Stretch = Stretch { raw: 112.5 };
    pub const EXPANDED: Stretch = Stretch { raw: 125.0 };
    pub const EXTRA_EXPANDED: Stretch = Stretch { raw: 150.0 };
    pub const ULTRA_EXPANDED: Stretch = Stretch { raw: 200.0 };

    /// Creates a `Stretch` from a percentage value (clamped to `[50.0, 200.0]`).
    pub static fn new(percentageVal: f32): Stretch {
        return Stretch { raw: clampF32(percentageVal, 50.0, 200.0) };
    }

    /// Creates a `Stretch` from a ratio where `1.0` equals `100%` (normal).
    pub static fn fromRatio(ratioVal: f32): Stretch {
        return Stretch.new(ratioVal * 100.0);
    }

    /// Creates a `Stretch` from an OpenType `OS/2.usWidthClass` integer (`1..=9`).
    pub static fn fromOs2WidthClass(widthClass: u16): Stretch {
        return switch (widthClass) {
            1 => Stretch.ULTRA_CONDENSED,
            2 => Stretch.EXTRA_CONDENSED,
            3 => Stretch.CONDENSED,
            4 => Stretch.SEMI_CONDENSED,
            5 => Stretch.NORMAL,
            6 => Stretch.SEMI_EXPANDED,
            7 => Stretch.EXPANDED,
            8 => Stretch.EXTRA_EXPANDED,
            9 => Stretch.ULTRA_EXPANDED,
            else => if (widthClass < 1) Stretch.ULTRA_CONDENSED else Stretch.ULTRA_EXPANDED,
        };
    }

    /// Returns the stretch percentage (e.g. `100.0` for normal).
    pub fn percentage(): f32 {
        return _.raw;
    }

    /// Returns the stretch as a ratio where `1.0` equals normal (`100%`).
    pub fn toRatio(): f32 {
        return _.raw / 100.0;
    }

    /// Alias for `toRatio()`.
    pub fn ratio(): f32 {
        return _.raw / 100.0;
    }

    /// Maps this stretch to the nearest OpenType `OS/2.usWidthClass` (`1..=9`).
    pub fn toOs2WidthClass(): u16 {
        if (_.raw <= 56.25) return 1;
        if (_.raw <= 68.75) return 2;
        if (_.raw <= 81.25) return 3;
        if (_.raw <= 93.75) return 4;
        if (_.raw <= 106.25) return 5;
        if (_.raw <= 118.75) return 6;
        if (_.raw <= 137.5) return 7;
        if (_.raw <= 175.0) return 8;
        return 9;
    }

    pub fn isNormal(): bool {
        return absF32(_.raw - 100.0) < 0.001;
    }

    pub fn isCondensed(): bool {
        return _.raw < 99.999;
    }

    pub fn isExpanded(): bool {
        return _.raw > 100.001;
    }

    pub fn name(): []const u8 {
        return switch (_.toOs2WidthClass()) {
            1 => "UltraCondensed",
            2 => "ExtraCondensed",
            3 => "Condensed",
            4 => "SemiCondensed",
            5 => "Normal",
            6 => "SemiExpanded",
            7 => "Expanded",
            8 => "ExtraExpanded",
            else => "UltraExpanded",
        };
    }

    pub fn eql(other: Stretch): bool {
        return _.raw == other.raw;
    }

    pub fn cmp(other: Stretch): i32 {
        if (_.raw < other.raw) return -1;
        if (_.raw > other.raw) return 1;
        return 0;
    }
}

/// Discriminant for `Style`.
pub enum StyleKind {
    Normal,
    Italic,
    Oblique,
}

/// Visual slant/posture of a font: `Normal`, `Italic`, or `Oblique(angle)`.
///
/// Matches `read-fonts::model::Style` / `skrifa::attribute::Style`.
pub struct Style {
    pub kind: StyleKind;
    pub obliqueAngle: f32?;

    pub const DEFAULT_OBLIQUE_ANGLE: f32 = 14.0;
    pub const NORMAL: Style = Style { kind: StyleKind.Normal, obliqueAngle: null };
    pub const ITALIC: Style = Style { kind: StyleKind.Italic, obliqueAngle: null };
    pub const OBLIQUE: Style = Style { kind: StyleKind.Oblique, obliqueAngle: null };

    /// Creates an oblique style with an optional slant angle in degrees (`[-90.0, 90.0]`).
    pub static fn oblique(angleDeg: f32?): Style {
        if (a := angleDeg) {
            return Style {
                kind: StyleKind.Oblique,
                obliqueAngle: clampF32(a, -90.0, 90.0),
            };
        }
        return Style.OBLIQUE;
    }

    /// Creates an oblique style from a `Fixed` angle in degrees.
    pub static fn fromObliqueFixed(angleVal: Fixed): Style {
        return Style.oblique(fixedToF32(angleVal));
    }

    /// Returns the slant angle in degrees (`0.0` for normal, `14.0` default for italic/unspecified oblique).
    pub fn angleDegrees(): f32 {
        return switch (_.kind) {
            .Normal => 0.0,
            .Italic => Style.DEFAULT_OBLIQUE_ANGLE,
            .Oblique => _.obliqueAngle orelse Style.DEFAULT_OBLIQUE_ANGLE,
        };
    }

    /// Returns the explicit oblique angle if present.
    pub fn explicitObliqueAngle(): f32? {
        if (_.kind != StyleKind.Oblique) return null;
        return _.obliqueAngle;
    }

    pub fn isNormal(): bool {
        return _.kind == StyleKind.Normal;
    }

    pub fn isItalic(): bool {
        return _.kind == StyleKind.Italic;
    }

    pub fn isOblique(): bool {
        return _.kind == StyleKind.Oblique;
    }

    pub fn name(): []const u8 {
        return switch (_.kind) {
            .Normal => "Normal",
            .Italic => "Italic",
            .Oblique => "Oblique",
        };
    }

    pub fn eql(other: Style): bool {
        if (_.kind != other.kind) return false;
        if (_.kind != StyleKind.Oblique) return true;
        if (a := _.obliqueAngle) {
            if (b := other.obliqueAngle) {
                return a == b;
            }
            return false;
        }
        return other.obliqueAngle == null;
    }
}

/// Visual weight (stroke thickness) of a font on the CSS/OpenType `1.0..=1000.0` scale.
///
/// Matches `read-fonts::model::Weight` / `skrifa::attribute::Weight`.
pub struct Weight {
    pub raw: f32;

    pub const THIN: Weight = Weight { raw: 100.0 };
    pub const EXTRA_LIGHT: Weight = Weight { raw: 200.0 };
    pub const LIGHT: Weight = Weight { raw: 300.0 };
    pub const SEMI_LIGHT: Weight = Weight { raw: 350.0 };
    pub const NORMAL: Weight = Weight { raw: 400.0 };
    pub const MEDIUM: Weight = Weight { raw: 500.0 };
    pub const SEMI_BOLD: Weight = Weight { raw: 600.0 };
    pub const BOLD: Weight = Weight { raw: 700.0 };
    pub const EXTRA_BOLD: Weight = Weight { raw: 800.0 };
    pub const BLACK: Weight = Weight { raw: 900.0 };
    pub const EXTRA_BLACK: Weight = Weight { raw: 950.0 };

    /// Creates a `Weight` clamped to the CSS Fonts 4 range `[1.0, 1000.0]`.
    pub static fn new(val: f32): Weight {
        return Weight { raw: clampF32(val, 1.0, 1000.0) };
    }

    /// Creates a `Weight` from an OpenType `OS/2.usWeightClass` value.
    /// Values `1..=9` (legacy GDI style) are multiplied by `100`.
    pub static fn fromOs2WeightClass(weightClass: u16): Weight {
        if (weightClass >= 1 && weightClass <= 9) {
            return Weight.new(@as(f32, @floatFromInt(weightClass)) * 100.0);
        }
        if (weightClass == 0) {
            return Weight.NORMAL;
        }
        return Weight.new(@as(f32, @floatFromInt(weightClass)));
    }

    /// Returns the numeric weight value (`1.0..=1000.0`).
    pub fn value(): f32 {
        return _.raw;
    }

    /// Converts to the nearest `OS/2.usWeightClass` integer (`1..=1000`).
    pub fn toOs2WeightClass(): u16 {
        const r = roundF32ToI32(_.raw);
        if (r < 1) return 1;
        if (r > 1000) return 1000;
        return @intCast(r);
    }

    pub fn isNormal(): bool {
        return absF32(_.raw - 400.0) < 0.001;
    }

    pub fn isBold(): bool {
        return _.raw >= 600.0;
    }

    pub fn isLight(): bool {
        return _.raw <= 350.0;
    }

    pub fn name(): []const u8 {
        if (_.raw < 150.0) return "Thin";
        if (_.raw < 250.0) return "ExtraLight";
        if (_.raw < 350.0) return "Light";
        if (_.raw < 450.0) return "Normal";
        if (_.raw < 550.0) return "Medium";
        if (_.raw < 650.0) return "SemiBold";
        if (_.raw < 750.0) return "Bold";
        if (_.raw < 850.0) return "ExtraBold";
        return "Black";
    }

    pub fn eql(other: Weight): bool {
        return _.raw == other.raw;
    }

    pub fn cmp(other: Weight): i32 {
        if (_.raw < other.raw) return -1;
        if (_.raw > other.raw) return 1;
        return 0;
    }
}

/// Primary visual classification attributes of a font (`stretch`, `style`, `weight`).
///
/// Matches `read-fonts::model::Attributes` / `skrifa::attribute::Attributes`.
pub struct FontAttributes {
    pub stretch: Stretch;
    pub style: Style;
    pub weight: Weight;

    pub static fn new(stretchVal: Stretch, styleVal: Style, weightVal: Weight): FontAttributes {
        return FontAttributes {
            stretch: stretchVal,
            style: styleVal,
            weight: weightVal,
        };
    }

    pub static fn defaultAttributes(): FontAttributes {
        return FontAttributes {
            stretch: Stretch.NORMAL,
            style: Style.NORMAL,
            weight: Weight.NORMAL,
        };
    }

    /// Extracts primary font attributes from `OS/2`, `head`, `post`, and optional `fvar` tables,
    /// following the same precedence rules as `skrifa::attribute::Attributes::new`.
    pub static fn fromTables(os2Opt: Os2?, headOpt: Head?, postOpt: Post?, fvarOpt: Fvar?): FontAttributes {
        let stretchVal = Stretch.NORMAL;
        let styleVal = Style.NORMAL;
        let weightVal = Weight.NORMAL;

        if (os2 := os2Opt) {
            const flags = os2.fsSelection();
            if (flags.isOblique()) {
                styleVal = Style.OBLIQUE;
            } else if (flags.isItalic()) {
                styleVal = Style.ITALIC;
            }
            stretchVal = Stretch.fromOs2WidthClass(os2.usWidthClass());
            weightVal = Weight.fromOs2WeightClass(os2.usWeightClass());
        } else if (head := headOpt) {
            const mac = head.macStyle();
            if (mac.isItalic()) {
                styleVal = Style.ITALIC;
            }
            if (mac.isBold()) {
                weightVal = Weight.BOLD;
            }
            if (mac.isCondensed()) {
                stretchVal = Stretch.CONDENSED;
            } else if (mac.isExtended()) {
                stretchVal = Stretch.EXPANDED;
            }
        }

        // Refine oblique angle from `post.italicAngle` if style is oblique and angle is non-zero.
        if (styleVal.isOblique()) {
            if (post := postOpt) {
                const ang = fixedToF32(post.italicAngle());
                if (absF32(ang) > 0.001) {
                    styleVal = Style.oblique(-ang);
                }
            }
        }

        // For variable fonts, default axis values in `fvar` take precedence when present.
        if (fvar := fvarOpt) {
            if (wghtAxis := fvar.findAxis(AXIS_WGHT)) {
                weightVal = Weight.new(fixedToF32(wghtAxis.defaultValue));
            }
            if (wdthAxis := fvar.findAxis(AXIS_WDTH)) {
                stretchVal = Stretch.new(fixedToF32(wdthAxis.defaultValue));
            }
            if (italAxis := fvar.findAxis(AXIS_ITAL)) {
                if (fixedToF32(italAxis.defaultValue) >= 0.5) {
                    styleVal = Style.ITALIC;
                }
            }
            if (slntAxis := fvar.findAxis(AXIS_SLNT)) {
                const defSlant = fixedToF32(slntAxis.defaultValue);
                if (absF32(defSlant) > 0.001 && !styleVal.isItalic()) {
                    styleVal = Style.oblique(-defSlant);
                }
            }
        }

        return FontAttributes {
            stretch: stretchVal,
            style: styleVal,
            weight: weightVal,
        };
    }

    pub fn withStretch(val: Stretch): FontAttributes {
        return FontAttributes { stretch: val, style: _.style, weight: _.weight };
    }

    pub fn withStyle(val: Style): FontAttributes {
        return FontAttributes { stretch: _.stretch, style: val, weight: _.weight };
    }

    pub fn withWeight(val: Weight): FontAttributes {
        return FontAttributes { stretch: _.stretch, style: _.style, weight: val };
    }

    pub fn eql(other: FontAttributes): bool {
        return _.stretch.eql(other.stretch) && _.style.eql(other.style) && _.weight.eql(other.weight);
    }
}

// ============================================================================
// Section 3: Character Map (`CharmapSource`, `Charmap`, `CharmapMappings`)
// ============================================================================

/// Identifies the encoding category of the selected `cmap` subtable.
pub enum CharmapSource {
    /// No usable `cmap` subtable was found.
    None,
    /// Standard Unicode BMP or Full repertoire subtable.
    Unicode,
    /// Windows Symbol encoding (platform 3, encoding 0) with PUA `0xF000` fallback.
    Symbol,
    /// Legacy Macintosh Roman subtable (platform 1, encoding 0).
    MacRoman,
}

/// Iterator over `(codepoint, GlyphId)` mappings in a `Charmap`.
pub struct CharmapMappings {
    pub inner: CmapSubtableIter?;
    pub symbolMode: bool;

    pub static fn empty(): CharmapMappings {
        return CharmapMappings { inner: null, symbolMode: false };
    }

    pub fn next(*_): CmapMapping? {
        if (_.inner == null) return null;
        let it = _.inner orelse return null;
        const nextItem = it.next();
        _.inner = it;
        return nextItem;
    }
}

/// High-level character-to-glyph map wrapping a `Cmap` table's best subtable
/// and optional Unicode Variation Sequence (Format 14) subtable.
///
/// Matches `read-fonts::model::Charmap` / `skrifa::charmap::Charmap`.
pub struct Charmap {
    pub cmapTable: Cmap?;
    pub primarySubtable: CmapSubtable?;
    pub uvsSubtableOpt: Cmap14?;
    pub sourceKind: CharmapSource;
    pub symbolFlag: bool;
    pub selectedIndex: u16?;
    pub selectedPlatformId: u16;
    pub selectedEncodingId: u16;

    /// Returns an empty `Charmap` that maps every codepoint to `null`.
    pub static fn empty(): Charmap {
        return Charmap {
            cmapTable: null,
            primarySubtable: null,
            uvsSubtableOpt: null,
            sourceKind: CharmapSource.None,
            symbolFlag: false,
            selectedIndex: null,
            selectedPlatformId: 0,
            selectedEncodingId: 0,
        };
    }

    /// Constructs a `Charmap` from a parsed `Cmap` table, selecting the highest-priority
    /// encoding subtable and optional Format 14 UVS subtable.
    pub static fn fromCmap(cmap: Cmap): Charmap {
        let bestSub: CmapSubtable? = null;
        let selIdx: u16? = null;
        let platId: u16 = 0;
        let encId: u16 = 0;
        let srcKind = CharmapSource.None;
        let isSym = false;

        if (best := cmap.bestSubtable()) {
            bestSub = best.subtable;
            selIdx = best.index;
            platId = best.record.platformId;
            encId = best.record.encodingId;
            if (platId == 3 && encId == 0) {
                srcKind = CharmapSource.Symbol;
                isSym = true;
            } else if (platId == 1 && encId == 0) {
                srcKind = CharmapSource.MacRoman;
            } else {
                srcKind = CharmapSource.Unicode;
            }
        }

        let uvsOpt: Cmap14? = null;
        if (uvsRes := cmap.uvsSubtable()) {
            uvsOpt = uvsRes.subtable;
        }

        return Charmap {
            cmapTable: cmap,
            primarySubtable: bestSub,
            uvsSubtableOpt: uvsOpt,
            sourceKind: srcKind,
            symbolFlag: isSym,
            selectedIndex: selIdx,
            selectedPlatformId: platId,
            selectedEncodingId: encId,
        };
    }

    /// Constructs a `Charmap` directly from a specific `CmapSubtable` and optional `Cmap14`.
    pub static fn fromSubtable(
        subtable: CmapSubtable,
        uvs: Cmap14?,
        src: CharmapSource,
    ): Charmap {
        return Charmap {
            cmapTable: null,
            primarySubtable: subtable,
            uvsSubtableOpt: uvs,
            sourceKind: src,
            symbolFlag: src == CharmapSource.Symbol,
            selectedIndex: null,
            selectedPlatformId: 0,
            selectedEncodingId: 0,
        };
    }

    /// Returns `true` if a usable primary mapping subtable was selected.
    pub fn hasMapping(): bool {
        return _.primarySubtable != null;
    }

    /// Returns `true` if this charmap uses a Windows Symbol subtable (platform 3, encoding 0).
    pub fn isSymbol(): bool {
        return _.symbolFlag;
    }

    /// Returns the `CharmapSource` classification of the selected subtable.
    pub fn source(): CharmapSource {
        return _.sourceKind;
    }

    /// Returns `true` if a Format 14 Unicode Variation Sequences subtable is present.
    pub fn hasUvs(): bool {
        return _.uvsSubtableOpt != null;
    }

    /// Returns the selected primary `CmapSubtable`, if any.
    pub fn activeSubtable(): CmapSubtable? {
        return _.primarySubtable;
    }

    /// Returns the Format 14 UVS subtable, if present.
    pub fn uvsSubtable(): Cmap14? {
        return _.uvsSubtableOpt;
    }

    /// Returns the index of the selected encoding record in the `cmap` table, if known.
    pub fn subtableIndex(): u16? {
        return _.selectedIndex;
    }

    /// Returns the platform ID of the selected encoding record.
    pub fn platformId(): u16 {
        return _.selectedPlatformId;
    }

    /// Returns the encoding ID of the selected encoding record.
    pub fn encodingId(): u16 {
        return _.selectedEncodingId;
    }

    /// Maps a Unicode scalar value `codepoint` to its nominal `GlyphId`.
    ///
    /// For Windows Symbol subtables, codepoints in `0x0000..=0x00FF` automatically
    /// fall back to the Private Use Area range `0xF000..=0xF0FF` when not directly mapped.
    pub fn map(codepoint: u32): GlyphId? {
        const sub = _.primarySubtable orelse return null;
        if (gid := sub.mapCodepoint(codepoint)) {
            return gid;
        }
        if (_.symbolFlag && codepoint <= 0x00FF) {
            return sub.mapCodepoint(codepoint + 0xF000);
        }
        return null;
    }

    /// Maps a `(codepoint, selector)` Unicode variation sequence via the Format 14 subtable.
    pub fn mapVariant(codepoint: u32, selector: u32): MapVariant? {
        const uvs = _.uvsSubtableOpt orelse return null;
        return uvs.mapVariant(codepoint, selector);
    }

    /// Resolves a `(codepoint, selector)` variation sequence directly to a `GlyphId`:
    /// - `UseDefault` delegates to `_.map(codepoint)`
    /// - `Variant(gid)` returns `gid`
    /// - Unmapped sequences return `null`.
    pub fn resolveVariantGlyph(codepoint: u32, selector: u32): GlyphId? {
        const mv = _.mapVariant(codepoint, selector) orelse return null;
        return switch (mv.kind) {
            .UseDefault => _.map(codepoint),
            .Variant => mv.glyphId,
        };
    }

    /// Returns an iterator over all `(codepoint, GlyphId)` mappings in the active subtable.
    pub fn mappings(): CharmapMappings {
        const sub = _.primarySubtable orelse return CharmapMappings.empty();
        return CharmapMappings {
            inner: sub.iter(),
            symbolMode: _.symbolFlag,
        };
    }

    /// Returns an iterator bounded by `limits` (useful for huge Format 12/13 subtables).
    pub fn mappingsWithLimits(limits: CmapIterLimits): CharmapMappings {
        const sub = _.primarySubtable orelse return CharmapMappings.empty();
        return CharmapMappings {
            inner: sub.iterWithLimits(limits),
            symbolMode: _.symbolFlag,
        };
    }
}

// ============================================================================
// Section 4: Global & Per-Glyph Metrics (`DecorationMetrics`, `Metrics`, `GlyphMetrics`)
// ============================================================================

/// Position offset and stroke thickness for underline or strikeout decorations.
pub struct DecorationMetrics {
    /// Offset from the baseline (positive = above baseline, negative = below baseline).
    pub offset: f32;
    /// Stroke thickness of the decoration line.
    pub thickness: f32;

    pub static fn new(offsetVal: f32, thicknessVal: f32): DecorationMetrics {
        return DecorationMetrics {
            offset: offsetVal,
            thickness: thicknessVal,
        };
    }

    pub fn scale(factor: f32): DecorationMetrics {
        return DecorationMetrics {
            offset: _.offset * factor,
            thickness: _.thickness * factor,
        };
    }

    pub fn eql(other: DecorationMetrics): bool {
        return _.offset == other.offset && _.thickness == other.thickness;
    }
}

/// Global typographic metrics for a font at a specific `Size` and variation `LocationRef`.
///
/// Matches `read-fonts::model::Metrics` / `skrifa::metrics::Metrics`.
pub struct Metrics {
    /// Number of font design units per em square (`head.unitsPerEm`).
    pub unitsPerEm: u16;
    /// Number of glyphs in the font (`maxp.numGlyphs`).
    pub glyphCount: u16;
    /// Union bounding box of all glyphs in the font (`head.{xMin,yMin,xMax,yMax}`).
    pub bounds: BoundingBoxF32?;
    /// Average width of all non-zero-width glyphs (`OS/2.xAvgCharWidth`).
    pub averageWidth: f32?;
    /// Height of flat capital letters (`OS/2.sCapHeight` + `MVAR.cpht`).
    pub capHeight: f32?;
    /// Height of flat lowercase letters (`OS/2.sxHeight` + `MVAR.xhgt`).
    pub xHeight: f32?;
    /// Typographic ascender (positive above baseline).
    pub ascent: f32;
    /// Typographic descender (typically negative below baseline).
    pub descent: f32;
    /// Recommended extra line gap between lines.
    pub leading: f32;
    /// Maximum horizontal advance width (`hhea.advanceWidthMax`).
    pub maxWidth: f32?;
    /// Underline position and thickness (`post` + `MVAR.{undo,unds}`).
    pub underlineMetrics: DecorationMetrics?;
    /// Strikeout position and thickness (`OS/2` + `MVAR.{stro,strs}`).
    pub strikeoutMetrics: DecorationMetrics?;
    /// Italic angle in counter-clockwise degrees from vertical (`post.italicAngle`).
    pub italicAngle: f32;
    /// Whether the font is flagged as monospace/fixed-pitch (`post.isFixedPitch` or `OS/2.panose`).
    pub isMonospace: bool;

    /// Computes global `Metrics` from font tables at the requested `size` and variation `loc`.
    pub static fn compute(
        head: Head,
        maxp: Maxp,
        hheaOpt: Hhea?,
        os2Opt: Os2?,
        postOpt: Post?,
        mvarOpt: Mvar?,
        size: Size,
        loc: LocationRef,
    ): Metrics {
        const upem = head.unitsPerEm();
        const scaleFactor = size.linearScale(upem);
        const numGlyphs = maxp.numGlyphs();

        // Global bounding box from `head`
        const rawBounds = BoundingBoxF32.new(
            @as(f32, @floatFromInt(head.xMin())),
            @as(f32, @floatFromInt(head.yMin())),
            @as(f32, @floatFromInt(head.xMax())),
            @as(f32, @floatFromInt(head.yMax())),
        );
        const scaledBounds = BoundingBoxF32.new(
            rawBounds.xMin * scaleFactor,
            rawBounds.yMin * scaleFactor,
            rawBounds.xMax * scaleFactor,
            rawBounds.yMax * scaleFactor,
        );

        let ascentVal: f32 = 0.0;
        let descentVal: f32 = 0.0;
        let leadingVal: f32 = 0.0;
        let avgWidthOpt: f32? = null;
        let capHeightOpt: f32? = null;
        let xHeightOpt: f32? = null;
        let maxWidthOpt: f32? = null;
        let underlineOpt: DecorationMetrics? = null;
        let strikeoutOpt: DecorationMetrics? = null;
        let italicAngleVal: f32 = 0.0;
        let monospaceFlag = false;

        let usedTypoMetrics = false;

        if (os2 := os2Opt) {
            avgWidthOpt = @as(f32, @floatFromInt(os2.xAvgCharWidth())) * scaleFactor;

            if (cap := os2.sCapHeight()) {
                const capDelta = mvarDeltaF32(mvarOpt, MvarTags.CPHT, loc);
                capHeightOpt = (@as(f32, @floatFromInt(cap)) + capDelta) * scaleFactor;
            }
            if (xh := os2.sxHeight()) {
                const xhDelta = mvarDeltaF32(mvarOpt, MvarTags.XHGT, loc);
                xHeightOpt = (@as(f32, @floatFromInt(xh)) + xhDelta) * scaleFactor;
            }

            const strOffDelta = mvarDeltaF32(mvarOpt, MvarTags.STRO, loc);
            const strSizeDelta = mvarDeltaF32(mvarOpt, MvarTags.STRS, loc);
            strikeoutOpt = DecorationMetrics.new(
                (@as(f32, @floatFromInt(os2.yStrikeoutPosition())) + strOffDelta) * scaleFactor,
                (@as(f32, @floatFromInt(os2.yStrikeoutSize())) + strSizeDelta) * scaleFactor,
            );

            if (os2.panose().isMonospace()) {
                monospaceFlag = true;
            }

            if (os2.fsSelection().useTypoMetrics()) {
                const hascDelta = mvarDeltaF32(mvarOpt, MvarTags.HASC, loc);
                const hdscDelta = mvarDeltaF32(mvarOpt, MvarTags.HDSC, loc);
                const hlgpDelta = mvarDeltaF32(mvarOpt, MvarTags.HLGP, loc);
                ascentVal = (@as(f32, @floatFromInt(os2.sTypoAscender())) + hascDelta) * scaleFactor;
                descentVal = (@as(f32, @floatFromInt(os2.sTypoDescender())) + hdscDelta) * scaleFactor;
                leadingVal = (@as(f32, @floatFromInt(os2.sTypoLineGap())) + hlgpDelta) * scaleFactor;
                usedTypoMetrics = true;
            }
        }

        if (hhea := hheaOpt) {
            maxWidthOpt = @as(f32, @floatFromInt(hhea.advanceWidthMax().raw)) * scaleFactor;
            if (!usedTypoMetrics) {
                const hascDelta = mvarDeltaF32(mvarOpt, MvarTags.HASC, loc);
                const hdscDelta = mvarDeltaF32(mvarOpt, MvarTags.HDSC, loc);
                const hlgpDelta = mvarDeltaF32(mvarOpt, MvarTags.HLGP, loc);
                const hheaAsc = @as(f32, @floatFromInt(hhea.ascender().raw));
                const hheaDesc = @as(f32, @floatFromInt(hhea.descender().raw));
                const hheaGap = @as(f32, @floatFromInt(hhea.lineGap().raw));
                if (hheaAsc != 0.0 || hheaDesc != 0.0) {
                    ascentVal = (hheaAsc + hascDelta) * scaleFactor;
                    descentVal = (hheaDesc + hdscDelta) * scaleFactor;
                    leadingVal = (hheaGap + hlgpDelta) * scaleFactor;
                } else if (os2 := os2Opt) {
                    const hclaDelta = mvarDeltaF32(mvarOpt, MvarTags.HCLA, loc);
                    const hcldDelta = mvarDeltaF32(mvarOpt, MvarTags.HCLD, loc);
                    ascentVal = (@as(f32, @floatFromInt(os2.usWinAscent())) + hclaDelta) * scaleFactor;
                    descentVal = -(@as(f32, @floatFromInt(os2.usWinDescent())) + hcldDelta) * scaleFactor;
                    leadingVal = 0.0;
                }
            }
        } else if (!usedTypoMetrics) {
            if (os2 := os2Opt) {
                const hclaDelta = mvarDeltaF32(mvarOpt, MvarTags.HCLA, loc);
                const hcldDelta = mvarDeltaF32(mvarOpt, MvarTags.HCLD, loc);
                ascentVal = (@as(f32, @floatFromInt(os2.usWinAscent())) + hclaDelta) * scaleFactor;
                descentVal = -(@as(f32, @floatFromInt(os2.usWinDescent())) + hcldDelta) * scaleFactor;
            }
        }

        if (post := postOpt) {
            italicAngleVal = fixedToF32(post.italicAngle());
            if (post.isMonospace()) {
                monospaceFlag = true;
            }
            const undoDelta = mvarDeltaF32(mvarOpt, MvarTags.UNDO, loc);
            const undsDelta = mvarDeltaF32(mvarOpt, MvarTags.UNDS, loc);
            underlineOpt = DecorationMetrics.new(
                (@as(f32, @floatFromInt(post.underlinePosition().raw)) + undoDelta) * scaleFactor,
                (@as(f32, @floatFromInt(post.underlineThickness().raw)) + undsDelta) * scaleFactor,
            );
        }

        return Metrics {
            unitsPerEm: upem,
            glyphCount: numGlyphs,
            bounds: scaledBounds,
            averageWidth: avgWidthOpt,
            capHeight: capHeightOpt,
            xHeight: xHeightOpt,
            ascent: ascentVal,
            descent: descentVal,
            leading: leadingVal,
            maxWidth: maxWidthOpt,
            underlineMetrics: underlineOpt,
            strikeoutMetrics: strikeoutOpt,
            italicAngle: italicAngleVal,
            isMonospace: monospaceFlag,
        };
    }

    /// Convenience constructor for unscaled metrics at the default variation location.
    pub static fn fromTables(
        head: Head,
        maxp: Maxp,
        hheaOpt: Hhea?,
        os2Opt: Os2?,
        postOpt: Post?,
        mvarOpt: Mvar?,
    ): Metrics {
        return Metrics.compute(
            head,
            maxp,
            hheaOpt,
            os2Opt,
            postOpt,
            mvarOpt,
            Size.unscaled(),
            LocationRef.defaultLocation(),
        );
    }

    /// Recommended total line height (`ascent - descent + leading`).
    pub fn lineHeight(): f32 {
        return _.ascent - _.descent + _.leading;
    }

    /// Scales an unscaled `Metrics` instance to a target `Size`.
    pub fn scaleToSize(size: Size): Metrics {
        const s = size.linearScale(_.unitsPerEm);
        return Metrics {
            unitsPerEm: _.unitsPerEm,
            glyphCount: _.glyphCount,
            bounds: if (b := _.bounds) b.scale(s) else null,
            averageWidth: if (aw := _.averageWidth) aw * s else null,
            capHeight: if (ch := _.capHeight) ch * s else null,
            xHeight: if (xh := _.xHeight) xh * s else null,
            ascent: _.ascent * s,
            descent: _.descent * s,
            leading: _.leading * s,
            maxWidth: if (mw := _.maxWidth) mw * s else null,
            underlineMetrics: if (ul := _.underlineMetrics) ul.scale(s) else null,
            strikeoutMetrics: if (st := _.strikeoutMetrics) st.scale(s) else null,
            italicAngle: _.italicAngle,
            isMonospace: _.isMonospace,
        };
    }
}

/// Per-glyph metric evaluator supporting horizontal/vertical advances, side bearings,
/// variation deltas (`HVAR`/`VVAR`), outline bounding boxes (`loca`/`glyf`), and `Size` scaling.
///
/// Matches `read-fonts::model::GlyphMetrics` / `skrifa::metrics::GlyphMetrics`.
pub struct GlyphMetrics {
    pub unitsPerEm: u16;
    pub glyphCount: u16;
    pub scaleFactor: f32;
    pub isScaledSize: bool;
    pub loc: LocationRef;
    pub hmtx: Hmtx?;
    pub vmtx: Vmtx?;
    pub hvar: Hvar?;
    pub vvar: Vvar?;
    pub loca: Loca?;
    pub glyf: Glyf?;
    pub hhea: Hhea?;
    pub vhea: Vhea?;
    pub os2: Os2?;

    /// Constructs a `GlyphMetrics` instance for the given tables, `size`, and variation `loc`.
    pub static fn new(
        head: Head,
        maxp: Maxp,
        hmtxOpt: Hmtx?,
        vmtxOpt: Vmtx?,
        hvarOpt: Hvar?,
        vvarOpt: Vvar?,
        locaOpt: Loca?,
        glyfOpt: Glyf?,
        hheaOpt: Hhea?,
        vheaOpt: Vhea?,
        os2Opt: Os2?,
        size: Size,
        locRef: LocationRef,
    ): GlyphMetrics {
        const upem = head.unitsPerEm();
        return GlyphMetrics {
            unitsPerEm: upem,
            glyphCount: maxp.numGlyphs(),
            scaleFactor: size.linearScale(upem),
            isScaledSize: size.isScaled(),
            loc: locRef,
            hmtx: hmtxOpt,
            vmtx: vmtxOpt,
            hvar: hvarOpt,
            vvar: vvarOpt,
            loca: locaOpt,
            glyf: glyfOpt,
            hhea: hheaOpt,
            vhea: vheaOpt,
            os2: os2Opt,
        };
    }

    /// Returns `true` if `gid` is within `0..glyphCount`.
    pub fn isValidGlyph(gid: GlyphId): bool {
        return gid.toU32() < @as(u32, _.glyphCount);
    }

    /// Computes the horizontal advance width of `gid` with `HVAR` variation delta and scaling.
    pub fn advanceWidth(gid: GlyphId): f32? {
        if (!_.isValidGlyph(gid)) return null;
        const hmtxTbl = _.hmtx orelse return null;
        const baseAdv = hmtxTbl.advance(gid) orelse return null;
        let adv: f32 = @as(f32, @floatFromInt(baseAdv));
        if (!_.loc.isDefault()) {
            if (hvarTbl := _.hvar) {
                adv += deltaToF32(hvarTbl.advanceWidthDelta(gid, _.loc.asSlice()));
            }
        }
        return adv * _.scaleFactor;
    }

    /// Computes the left side bearing (LSB) of `gid` with `HVAR` variation delta and scaling.
    pub fn leftSideBearing(gid: GlyphId): f32? {
        if (!_.isValidGlyph(gid)) return null;
        const hmtxTbl = _.hmtx orelse return null;
        const baseLsb = hmtxTbl.sideBearing(gid) orelse return null;
        let lsb: f32 = @as(f32, @floatFromInt(baseLsb));
        if (!_.loc.isDefault()) {
            if (hvarTbl := _.hvar) {
                lsb += deltaToF32(hvarTbl.lsbDelta(gid, _.loc.asSlice()));
            }
        }
        return lsb * _.scaleFactor;
    }

    /// Computes the right side bearing (RSB) of `gid` when advance, LSB, and glyph bounds exist:
    /// `rsb = advanceWidth - (leftSideBearing + (xMax - xMin))`.
    pub fn rightSideBearing(gid: GlyphId): f32? {
        const adv = _.advanceWidth(gid) orelse return null;
        const lsb = _.leftSideBearing(gid) orelse return null;
        const bb = _.bounds(gid) orelse return null;
        return adv - (lsb + (bb.xMax - bb.xMin));
    }

    /// Computes the vertical advance height of `gid` with `VVAR` variation delta and scaling.
    /// Falls back to synthesized vertical advance from `hhea`/`OS/2` if `vmtx` is absent.
    pub fn advanceHeight(gid: GlyphId): f32? {
        if (!_.isValidGlyph(gid)) return null;
        if (vmtxTbl := _.vmtx) {
            if (baseAdv := vmtxTbl.advance(gid)) {
                let adv: f32 = @as(f32, @floatFromInt(baseAdv));
                if (!_.loc.isDefault()) {
                    if (vvarTbl := _.vvar) {
                        adv += deltaToF32(vvarTbl.advanceHeightDelta(gid, _.loc.asSlice()));
                    }
                }
                return adv * _.scaleFactor;
            }
        }
        // Fallback: synthesize from `OS/2` typo metrics or `hhea` ascender - descender.
        if (os2Tbl := _.os2) {
            const synth = @as(f32, @floatFromInt(@as(i32, os2Tbl.sTypoAscender()) - @as(i32, os2Tbl.sTypoDescender())));
            if (synth > 0.0) {
                return synth * _.scaleFactor;
            }
        }
        if (hheaTbl := _.hhea) {
            const synth = @as(f32, @floatFromInt(@as(i32, hheaTbl.ascender().raw) - @as(i32, hheaTbl.descender().raw)));
            if (synth > 0.0) {
                return synth * _.scaleFactor;
            }
        }
        return @as(f32, @floatFromInt(_.unitsPerEm)) * _.scaleFactor;
    }

    /// Computes the top side bearing (TSB) of `gid` with `VVAR` variation delta and scaling.
    pub fn topSideBearing(gid: GlyphId): f32? {
        if (!_.isValidGlyph(gid)) return null;
        const vmtxTbl = _.vmtx orelse return null;
        const baseTsb = vmtxTbl.sideBearing(gid) orelse return null;
        let tsb: f32 = @as(f32, @floatFromInt(baseTsb));
        if (!_.loc.isDefault()) {
            if (vvarTbl := _.vvar) {
                tsb += deltaToF32(vvarTbl.tsbDelta(gid, _.loc.asSlice()));
            }
        }
        return tsb * _.scaleFactor;
    }

    /// Computes the scaled outline bounding box of `gid` from `loca` + `glyf`.
    /// Empty glyphs (e.g. space) return a zero-area box `(0, 0, 0, 0)`.
    pub fn bounds(gid: GlyphId): BoundingBoxF32? {
        if (!_.isValidGlyph(gid)) return null;
        const locaTbl = _.loca orelse return null;
        const glyfTbl = _.glyf orelse return null;
        const glyph = locaTbl.get(gid, glyfTbl) orelse return BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0);
        if (glyph.isEmpty()) {
            return BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0);
        }
        const bb: BoundingBoxI32 = glyph.bbox();
        return BoundingBoxF32.new(
            @as(f32, @floatFromInt(bb.xMin)) * _.scaleFactor,
            @as(f32, @floatFromInt(bb.yMin)) * _.scaleFactor,
            @as(f32, @floatFromInt(bb.xMax)) * _.scaleFactor,
            @as(f32, @floatFromInt(bb.yMax)) * _.scaleFactor,
        );
    }

    pub fn hasVerticalMetrics(): bool {
        return _.vmtx != null;
    }

    pub fn hasOutlineBounds(): bool {
        return _.loca != null && _.glyf != null;
    }

    pub fn hasHorizontalVariations(): bool {
        return _.hvar != null;
    }

    pub fn hasVerticalVariations(): bool {
        return _.vvar != null;
    }
}

// ============================================================================
// Section 5: Localized Strings & BCP-47 Language Resolution (`model/name.rs`)
// ============================================================================

/// High-level wrapper around OpenType `NameId` with standard predefined ID constants.
pub struct StringIdModel {
    pub id: NameId;

    pub const COPYRIGHT_NOTICE: StringIdModel = StringIdModel { id: NameId.new(0) };
    pub const FAMILY_NAME: StringIdModel = StringIdModel { id: NameId.new(1) };
    pub const SUBFAMILY_NAME: StringIdModel = StringIdModel { id: NameId.new(2) };
    pub const UNIQUE_ID: StringIdModel = StringIdModel { id: NameId.new(3) };
    pub const FULL_NAME: StringIdModel = StringIdModel { id: NameId.new(4) };
    pub const VERSION_STRING: StringIdModel = StringIdModel { id: NameId.new(5) };
    pub const POSTSCRIPT_NAME: StringIdModel = StringIdModel { id: NameId.new(6) };
    pub const TRADEMARK: StringIdModel = StringIdModel { id: NameId.new(7) };
    pub const MANUFACTURER: StringIdModel = StringIdModel { id: NameId.new(8) };
    pub const DESIGNER: StringIdModel = StringIdModel { id: NameId.new(9) };
    pub const DESCRIPTION: StringIdModel = StringIdModel { id: NameId.new(10) };
    pub const VENDOR_URL: StringIdModel = StringIdModel { id: NameId.new(11) };
    pub const DESIGNER_URL: StringIdModel = StringIdModel { id: NameId.new(12) };
    pub const LICENSE_DESCRIPTION: StringIdModel = StringIdModel { id: NameId.new(13) };
    pub const LICENSE_URL: StringIdModel = StringIdModel { id: NameId.new(14) };
    pub const TYPOGRAPHIC_FAMILY_NAME: StringIdModel = StringIdModel { id: NameId.new(16) };
    pub const TYPOGRAPHIC_SUBFAMILY_NAME: StringIdModel = StringIdModel { id: NameId.new(17) };
    pub const COMPATIBLE_FULL_NAME: StringIdModel = StringIdModel { id: NameId.new(18) };
    pub const SAMPLE_TEXT: StringIdModel = StringIdModel { id: NameId.new(19) };
    pub const POSTSCRIPT_CID_NAME: StringIdModel = StringIdModel { id: NameId.new(20) };
    pub const WWS_FAMILY_NAME: StringIdModel = StringIdModel { id: NameId.new(21) };
    pub const WWS_SUBFAMILY_NAME: StringIdModel = StringIdModel { id: NameId.new(22) };
    pub const LIGHT_BACKGROUND_PALETTE: StringIdModel = StringIdModel { id: NameId.new(23) };
    pub const DARK_BACKGROUND_PALETTE: StringIdModel = StringIdModel { id: NameId.new(24) };
    pub const VARIATIONS_POSTSCRIPT_NAME_PREFIX: StringIdModel = StringIdModel { id: NameId.new(25) };

    pub static fn new(rawVal: u16): StringIdModel {
        return StringIdModel { id: NameId.new(rawVal) };
    }

    pub static fn fromNameId(nid: NameId): StringIdModel {
        return StringIdModel { id: nid };
    }

    pub fn toNameId(): NameId {
        return _.id;
    }

    pub fn toU16(): u16 {
        return _.id.raw;
    }

    pub fn isPredefined(): bool {
        return _.id.raw <= 25;
    }

    pub fn isFontSpecific(): bool {
        return _.id.raw >= 256;
    }

    pub fn eql(other: StringIdModel): bool {
        return _.id.raw == other.id.raw;
    }
}

/// Entry mapping a platform language ID to a BCP-47 language tag.
pub struct LangIdMapping {
    pub langId: u16;
    pub tag: []const u8;
}

/// Sorted table mapping Windows LCIDs (platform 3) to BCP-47 language tags.
pub const WINDOWS_LCID_TO_BCP47: [148]LangIdMapping = [
    .{ .langId = 0x0401, .tag = "ar-SA" }, .{ .langId = 0x0402, .tag = "bg-BG" }, .{ .langId = 0x0403, .tag = "ca-ES" }, .{ .langId = 0x0404, .tag = "zh-TW" },
    .{ .langId = 0x0405, .tag = "cs-CZ" }, .{ .langId = 0x0406, .tag = "da-DK" }, .{ .langId = 0x0407, .tag = "de-DE" }, .{ .langId = 0x0408, .tag = "el-GR" },
    .{ .langId = 0x0409, .tag = "en-US" }, .{ .langId = 0x040A, .tag = "es-ES" }, .{ .langId = 0x040B, .tag = "fi-FI" }, .{ .langId = 0x040C, .tag = "fr-FR" },
    .{ .langId = 0x040D, .tag = "he-IL" }, .{ .langId = 0x040E, .tag = "hu-HU" }, .{ .langId = 0x040F, .tag = "is-IS" }, .{ .langId = 0x0410, .tag = "it-IT" },
    .{ .langId = 0x0411, .tag = "ja-JP" }, .{ .langId = 0x0412, .tag = "ko-KR" }, .{ .langId = 0x0413, .tag = "nl-NL" }, .{ .langId = 0x0414, .tag = "nb-NO" },
    .{ .langId = 0x0415, .tag = "pl-PL" }, .{ .langId = 0x0416, .tag = "pt-BR" }, .{ .langId = 0x0417, .tag = "rm-CH" }, .{ .langId = 0x0418, .tag = "ro-RO" },
    .{ .langId = 0x0419, .tag = "ru-RU" }, .{ .langId = 0x041A, .tag = "hr-HR" }, .{ .langId = 0x041B, .tag = "sk-SK" }, .{ .langId = 0x041C, .tag = "sq-AL" },
    .{ .langId = 0x041D, .tag = "sv-SE" }, .{ .langId = 0x041E, .tag = "th-TH" }, .{ .langId = 0x041F, .tag = "tr-TR" }, .{ .langId = 0x0420, .tag = "ur-PK" },
    .{ .langId = 0x0421, .tag = "id-ID" }, .{ .langId = 0x0422, .tag = "uk-UA" }, .{ .langId = 0x0423, .tag = "be-BY" }, .{ .langId = 0x0424, .tag = "sl-SI" },
    .{ .langId = 0x0425, .tag = "et-EE" }, .{ .langId = 0x0426, .tag = "lv-LV" }, .{ .langId = 0x0427, .tag = "lt-LT" }, .{ .langId = 0x0428, .tag = "tg-Cyrl-TJ" },
    .{ .langId = 0x0429, .tag = "fa-IR" }, .{ .langId = 0x042A, .tag = "vi-VN" }, .{ .langId = 0x042B, .tag = "hy-AM" }, .{ .langId = 0x042C, .tag = "az-Latn-AZ" },
    .{ .langId = 0x042D, .tag = "eu-ES" }, .{ .langId = 0x042E, .tag = "hsb-DE" }, .{ .langId = 0x042F, .tag = "mk-MK" }, .{ .langId = 0x0432, .tag = "tn-ZA" },
    .{ .langId = 0x0434, .tag = "xh-ZA" }, .{ .langId = 0x0435, .tag = "zu-ZA" }, .{ .langId = 0x0436, .tag = "af-ZA" }, .{ .langId = 0x0437, .tag = "ka-GE" },
    .{ .langId = 0x0438, .tag = "fo-FO" }, .{ .langId = 0x0439, .tag = "hi-IN" }, .{ .langId = 0x043A, .tag = "mt-MT" }, .{ .langId = 0x043B, .tag = "se-NO" },
    .{ .langId = 0x043E, .tag = "ms-MY" }, .{ .langId = 0x043F, .tag = "kk-KZ" }, .{ .langId = 0x0440, .tag = "ky-KG" }, .{ .langId = 0x0441, .tag = "sw-KE" },
    .{ .langId = 0x0442, .tag = "tk-TM" }, .{ .langId = 0x0443, .tag = "uz-Latn-UZ" }, .{ .langId = 0x0444, .tag = "tt-RU" }, .{ .langId = 0x0445, .tag = "bn-IN" },
    .{ .langId = 0x0446, .tag = "pa-IN" }, .{ .langId = 0x0447, .tag = "gu-IN" }, .{ .langId = 0x0448, .tag = "or-IN" }, .{ .langId = 0x0449, .tag = "ta-IN" },
    .{ .langId = 0x044A, .tag = "te-IN" }, .{ .langId = 0x044B, .tag = "kn-IN" }, .{ .langId = 0x044C, .tag = "ml-IN" }, .{ .langId = 0x044D, .tag = "as-IN" },
    .{ .langId = 0x044E, .tag = "mr-IN" }, .{ .langId = 0x044F, .tag = "sa-IN" }, .{ .langId = 0x0450, .tag = "mn-MN" }, .{ .langId = 0x0451, .tag = "bo-CN" },
    .{ .langId = 0x0452, .tag = "cy-GB" }, .{ .langId = 0x0453, .tag = "km-KH" }, .{ .langId = 0x0454, .tag = "lo-LA" }, .{ .langId = 0x0456, .tag = "gl-ES" },
    .{ .langId = 0x0457, .tag = "kok-IN" }, .{ .langId = 0x045A, .tag = "syr-SY" }, .{ .langId = 0x045B, .tag = "si-LK" }, .{ .langId = 0x045D, .tag = "iu-Cans-CA" },
    .{ .langId = 0x045E, .tag = "am-ET" }, .{ .langId = 0x0461, .tag = "ne-NP" }, .{ .langId = 0x0462, .tag = "fy-NL" }, .{ .langId = 0x0463, .tag = "ps-AF" },
    .{ .langId = 0x0464, .tag = "fil-PH" }, .{ .langId = 0x0465, .tag = "dv-MV" }, .{ .langId = 0x0468, .tag = "ha-Latn-NG" }, .{ .langId = 0x046A, .tag = "yo-NG" },
    .{ .langId = 0x046B, .tag = "quz-BO" }, .{ .langId = 0x046C, .tag = "nso-ZA" }, .{ .langId = 0x046D, .tag = "ba-RU" }, .{ .langId = 0x046E, .tag = "lb-LU" },
    .{ .langId = 0x046F, .tag = "kl-GL" }, .{ .langId = 0x0470, .tag = "ig-NG" }, .{ .langId = 0x0478, .tag = "ii-CN" }, .{ .langId = 0x047A, .tag = "arn-CL" },
    .{ .langId = 0x047C, .tag = "moh-CA" }, .{ .langId = 0x047E, .tag = "br-FR" }, .{ .langId = 0x0480, .tag = "ug-CN" }, .{ .langId = 0x0481, .tag = "mi-NZ" },
    .{ .langId = 0x0482, .tag = "oc-FR" }, .{ .langId = 0x0483, .tag = "co-FR" }, .{ .langId = 0x0484, .tag = "gsw-FR" }, .{ .langId = 0x0485, .tag = "sah-RU" },
    .{ .langId = 0x0486, .tag = "qut-GT" }, .{ .langId = 0x0487, .tag = "rw-RW" }, .{ .langId = 0x0488, .tag = "wo-SN" }, .{ .langId = 0x048C, .tag = "prs-AF" },
    .{ .langId = 0x0491, .tag = "gd-GB" }, .{ .langId = 0x0801, .tag = "ar-IQ" }, .{ .langId = 0x0804, .tag = "zh-CN" }, .{ .langId = 0x0807, .tag = "de-CH" },
    .{ .langId = 0x0809, .tag = "en-GB" }, .{ .langId = 0x080A, .tag = "es-MX" }, .{ .langId = 0x080C, .tag = "fr-BE" }, .{ .langId = 0x0810, .tag = "it-CH" },
    .{ .langId = 0x0813, .tag = "nl-BE" }, .{ .langId = 0x0814, .tag = "nn-NO" }, .{ .langId = 0x0816, .tag = "pt-PT" }, .{ .langId = 0x081A, .tag = "sr-Latn-CS" },
    .{ .langId = 0x081D, .tag = "sv-FI" }, .{ .langId = 0x082C, .tag = "az-Cyrl-AZ" }, .{ .langId = 0x083C, .tag = "ga-IE" }, .{ .langId = 0x083E, .tag = "ms-BN" },
    .{ .langId = 0x0843, .tag = "uz-Cyrl-UZ" }, .{ .langId = 0x0845, .tag = "bn-BD" }, .{ .langId = 0x0C01, .tag = "ar-EG" }, .{ .langId = 0x0C04, .tag = "zh-HK" },
    .{ .langId = 0x0C07, .tag = "de-AT" }, .{ .langId = 0x0C09, .tag = "en-AU" }, .{ .langId = 0x0C0A, .tag = "es-ES" }, .{ .langId = 0x0C0C, .tag = "fr-CA" },
    .{ .langId = 0x0C1A, .tag = "sr-Cyrl-CS" }, .{ .langId = 0x1004, .tag = "zh-SG" }, .{ .langId = 0x1009, .tag = "en-CA" }, .{ .langId = 0x100C, .tag = "fr-CH" },
    .{ .langId = 0x1404, .tag = "zh-MO" }, .{ .langId = 0x1409, .tag = "en-NZ" }, .{ .langId = 0x1809, .tag = "en-IE" }, .{ .langId = 0x1C09, .tag = "en-ZA" },
    .{ .langId = 0x2009, .tag = "en-JM" }, .{ .langId = 0x2C0A, .tag = "es-AR" }, .{ .langId = 0x4009, .tag = "en-IN" }, .{ .langId = 0x4809, .tag = "en-SG" },
];

/// Sorted table mapping classic Macintosh language IDs (platform 1) to BCP-47 language tags.
pub const MAC_LANG_TO_BCP47: [96]LangIdMapping = [
    .{ .langId = 0, .tag = "en" }, .{ .langId = 1, .tag = "fr" }, .{ .langId = 2, .tag = "de" }, .{ .langId = 3, .tag = "it" },
    .{ .langId = 4, .tag = "nl" }, .{ .langId = 5, .tag = "sv" }, .{ .langId = 6, .tag = "es" }, .{ .langId = 7, .tag = "da" },
    .{ .langId = 8, .tag = "pt" }, .{ .langId = 9, .tag = "no" }, .{ .langId = 10, .tag = "he" }, .{ .langId = 11, .tag = "ja" },
    .{ .langId = 12, .tag = "ar" }, .{ .langId = 13, .tag = "fi" }, .{ .langId = 14, .tag = "el" }, .{ .langId = 15, .tag = "is" },
    .{ .langId = 16, .tag = "mt" }, .{ .langId = 17, .tag = "tr" }, .{ .langId = 18, .tag = "hr" }, .{ .langId = 19, .tag = "zh-Hant" },
    .{ .langId = 20, .tag = "ur" }, .{ .langId = 21, .tag = "hi" }, .{ .langId = 22, .tag = "th" }, .{ .langId = 23, .tag = "ko" },
    .{ .langId = 24, .tag = "lt" }, .{ .langId = 25, .tag = "pl" }, .{ .langId = 26, .tag = "hu" }, .{ .langId = 27, .tag = "et" },
    .{ .langId = 28, .tag = "lv" }, .{ .langId = 29, .tag = "se" }, .{ .langId = 30, .tag = "fo" }, .{ .langId = 31, .tag = "fa" },
    .{ .langId = 32, .tag = "ru" }, .{ .langId = 33, .tag = "zh-Hans" }, .{ .langId = 34, .tag = "nl-BE" }, .{ .langId = 35, .tag = "ga" },
    .{ .langId = 36, .tag = "sq" }, .{ .langId = 37, .tag = "ro" }, .{ .langId = 38, .tag = "cs" }, .{ .langId = 39, .tag = "sk" },
    .{ .langId = 40, .tag = "sl" }, .{ .langId = 41, .tag = "yi" }, .{ .langId = 42, .tag = "sr" }, .{ .langId = 43, .tag = "mk" },
    .{ .langId = 44, .tag = "bg" }, .{ .langId = 45, .tag = "uk" }, .{ .langId = 46, .tag = "be" }, .{ .langId = 47, .tag = "uz" },
    .{ .langId = 48, .tag = "kk" }, .{ .langId = 49, .tag = "az-Cyrl" }, .{ .langId = 50, .tag = "az-Arab" }, .{ .langId = 51, .tag = "hy" },
    .{ .langId = 52, .tag = "ka" }, .{ .langId = 53, .tag = "mo" }, .{ .langId = 54, .tag = "ky" }, .{ .langId = 55, .tag = "tg" },
    .{ .langId = 56, .tag = "tk" }, .{ .langId = 57, .tag = "mn-Mong" }, .{ .langId = 58, .tag = "mn-Cyrl" }, .{ .langId = 59, .tag = "ps" },
    .{ .langId = 60, .tag = "ku" }, .{ .langId = 61, .tag = "ks" }, .{ .langId = 62, .tag = "sd" }, .{ .langId = 63, .tag = "bo" },
    .{ .langId = 64, .tag = "ne" }, .{ .langId = 65, .tag = "sa" }, .{ .langId = 66, .tag = "mr" }, .{ .langId = 67, .tag = "bn" },
    .{ .langId = 68, .tag = "as" }, .{ .langId = 69, .tag = "gu" }, .{ .langId = 70, .tag = "pa" }, .{ .langId = 71, .tag = "or" },
    .{ .langId = 72, .tag = "ml" }, .{ .langId = 73, .tag = "kn" }, .{ .langId = 74, .tag = "ta" }, .{ .langId = 75, .tag = "te" },
    .{ .langId = 76, .tag = "si" }, .{ .langId = 77, .tag = "my" }, .{ .langId = 78, .tag = "km" }, .{ .langId = 79, .tag = "lo" },
    .{ .langId = 80, .tag = "vi" }, .{ .langId = 81, .tag = "id" }, .{ .langId = 82, .tag = "tl" }, .{ .langId = 83, .tag = "ms-Latn" },
    .{ .langId = 84, .tag = "ms-Arab" }, .{ .langId = 85, .tag = "am" }, .{ .langId = 86, .tag = "ti" }, .{ .langId = 87, .tag = "om" },
    .{ .langId = 88, .tag = "so" }, .{ .langId = 89, .tag = "sw" }, .{ .langId = 90, .tag = "rw" }, .{ .langId = 91, .tag = "rn" },
    .{ .langId = 92, .tag = "ny" }, .{ .langId = 93, .tag = "mg" }, .{ .langId = 94, .tag = "eo" }, .{ .langId = 128, .tag = "cy" },
];

fn binarySearchLangTable(table: []const LangIdMapping, target: u16): ([]const u8)? {
    let lo: usize = 0;
    let hi: usize = table.len;
    while (lo < hi) {
        const mid = lo + (hi - lo) / 2;
        const entry = table[mid];
        if (entry.langId == target) {
            return entry.tag;
        }
        if (entry.langId < target) {
            lo = mid + 1;
        } else {
            hi = mid;
        }
    }
    return null;
}

/// Maps a Windows platform LCID (`platformId == 3`) to a BCP-47 language tag.
pub fn windowsLcidToBcp47(lcid: u16): ([]const u8)? {
    return binarySearchLangTable(&WINDOWS_LCID_TO_BCP47, lcid);
}

/// Maps a Macintosh platform language ID (`platformId == 1`) to a BCP-47 language tag.
pub fn macLangToBcp47(langId: u16): ([]const u8)? {
    return binarySearchLangTable(&MAC_LANG_TO_BCP47, langId);
}

/// A single localized string entry from the OpenType `name` table.
///
/// Matches `read-fonts::model::LocalizedString` / `skrifa::string::LocalizedString`.
pub struct LocalizedString {
    pub nameTable: Name;
    pub record: NameRecord;
    pub strData: FontData;

    /// Returns the OpenType `NameId` of this string.
    pub fn nameId(): NameId {
        return _.record.nameId;
    }

    /// Returns the typed `PlatformId` of this record.
    pub fn platformId(): PlatformId {
        return _.record.platformId();
    }

    /// Returns the raw platform ID.
    pub fn platformIdRaw(): u16 {
        return _.record.platformIdRaw;
    }

    /// Returns the encoding ID of this record.
    pub fn encodingId(): u16 {
        return _.record.encodingId;
    }

    /// Returns the raw language ID of this record.
    pub fn languageId(): u16 {
        return _.record.languageId;
    }

    /// Returns the resolved `NameEncoding` for this record.
    pub fn encoding(): NameEncoding {
        return _.record.encoding();
    }

    /// Returns `true` if this record uses a Format 1 dynamic language-tag record (`>= 0x8000`).
    pub fn usesLangTag(): bool {
        return _.record.usesLangTag();
    }

    /// Resolves the static BCP-47 language tag for Windows or Macintosh language IDs.
    /// Returns `null` for Format 1 dynamic language tags (use `languageTagString()` or `languageToUtf8()`).
    pub fn language(): ([]const u8)? {
        if (_.record.usesLangTag()) return null;
        if (_.record.platformIdRaw == 3) {
            return windowsLcidToBcp47(_.record.languageId);
        }
        if (_.record.platformIdRaw == 1) {
            return macLangToBcp47(_.record.languageId);
        }
        if (_.record.platformIdRaw == 0 && _.record.languageId == 0) {
            return "en";
        }
        return null;
    }

    /// Resolves the Format 1 `LangTagRecord` as a `NameString` when `usesLangTag()` is `true`.
    pub fn languageTagString(): NameString? {
        const tagIdx = _.record.langTagIndex() orelse return null;
        const langRec = _.nameTable.langTagRecord(tagIdx) orelse return null;
        return langRec.langTag(_.strData) catch return null;
    }

    /// Resolves the BCP-47 language tag into an allocated UTF-8 string (works for both
    /// static platform language IDs and Format 1 `LangTagRecord` entries).
    pub fn languageToUtf8(allocator: std.mem.Allocator): ([]u8)?! {
        if (staticTag := _.language()) {
            const copy = try allocator.dupe(u8, staticTag);
            return copy;
        }
        if (tagStr := _.languageTagString()) {
            return try tagStr.toUtf8(allocator);
        }
        return null;
    }

    /// Returns `true` if this localized string's language is English (e.g. `en`, `en-US`, `en-GB`).
    pub fn isEnglish(): bool {
        if (staticTag := _.language()) {
            if (asciiEqlIgnoreCase(staticTag, "en")) return true;
            if (staticTag.len >= 3 && asciiStartsWithIgnoreCase(staticTag, "en-")) return true;
            return false;
        }
        if (tagStr := _.languageTagString()) {
            if (tagStr.eqlAscii("en") || tagStr.eqlAscii("en-US") || tagStr.eqlAscii("en-GB")) {
                return true;
            }
        }
        return false;
    }

    /// Checks whether this entry's language matches a requested BCP-47 tag (case-insensitive).
    pub fn matchesLanguage(bcp47: []const u8): bool {
        if (staticTag := _.language()) {
            if (asciiEqlIgnoreCase(staticTag, bcp47)) return true;
            // Prefix match on primary subtag (e.g., "en" matches "en-US").
            if (staticTag.len > bcp47.len && staticTag[bcp47.len] == '-' && asciiStartsWithIgnoreCase(staticTag, bcp47)) {
                return true;
            }
            return false;
        }
        if (tagStr := _.languageTagString()) {
            return tagStr.eqlAscii(bcp47);
        }
        return false;
    }

    /// Decodes the underlying `NameString` from the `name` table storage area.
    pub fn string(): NameString? {
        return _.record.string(_.strData) catch return null;
    }

    /// Returns a Unicode scalar iterator over the decoded string.
    pub fn chars(): NameCharIter? {
        const ns = _.string() orelse return null;
        return ns.chars();
    }

    /// Compares the decoded string against an ASCII byte slice without allocation.
    pub fn eqlAscii(expected: []const u8): bool {
        const ns = _.string() orelse return false;
        return ns.eqlAscii(expected);
    }

    /// Decodes the string into a newly allocated UTF-8 byte slice.
    pub fn toUtf8(allocator: std.mem.Allocator): ([]u8)! {
        const ns = _.string() orelse return ReadError.OutOfBounds;
        return ns.toUtf8(allocator);
    }
}

/// Iterator over all `LocalizedString` entries matching a specific `NameId` in a `Name` table.
///
/// Matches `read-fonts::model::LocalizedStrings` / `skrifa::string::LocalizedStrings`.
pub struct LocalizedStrings {
    pub nameTable: Name?;
    pub strData: FontData;
    pub targetId: NameId;
    pub cursorIndex: usize;

    /// Creates a `LocalizedStrings` iterator for `targetId` over an optional `Name` table.
    pub static fn new(nameOpt: Name?, targetId: NameId): LocalizedStrings {
        const sdata = if (tbl := nameOpt) tbl.stringData() else FontData.EMPTY;
        return LocalizedStrings {
            nameTable: nameOpt,
            strData: sdata,
            targetId: targetId,
            cursorIndex: 0,
        };
    }

    /// Creates an empty `LocalizedStrings` iterator.
    pub static fn empty(targetId: NameId): LocalizedStrings {
        return LocalizedStrings {
            nameTable: null,
            strData: FontData.EMPTY,
            targetId: targetId,
            cursorIndex: 0,
        };
    }

    /// Resets iteration back to the first matching record.
    pub fn reset(*_) {
        _.cursorIndex = 0;
    }

    /// Yields the next matching `LocalizedString` with a supported encoding.
    pub fn next(*_): LocalizedString? {
        const tbl = _.nameTable orelse return null;
        const total = @as(usize, tbl.count());
        while (_.cursorIndex < total) {
            const idx = _.cursorIndex;
            _.cursorIndex += 1;
            const rec = tbl.nameRecord(idx) orelse continue;
            if (!rec.nameId.eql(_.targetId)) continue;
            const enc = rec.encoding();
            if (enc == NameEncoding.Unknown) continue;
            return LocalizedString {
                nameTable: tbl,
                record: rec,
                strData: _.strData,
            };
        }
        return null;
    }

    /// Returns the best English string (preferring Unicode `en-US`, then any English,
    /// then the first supported string).
    pub fn englishOrFirst(): LocalizedString? {
        let iter = LocalizedStrings {
            nameTable: _.nameTable,
            strData: _.strData,
            targetId: _.targetId,
            cursorIndex: 0,
        };
        let firstFallback: LocalizedString? = null;
        let englishFallback: LocalizedString? = null;
        while (item := iter.next()) {
            if (firstFallback == null) {
                firstFallback = item;
            }
            if (item.isEnglish()) {
                if (item.record.isUnicode() && item.record.languageId == 0x0409) {
                    return item;
                }
                if (englishFallback == null) {
                    englishFallback = item;
                } else if (item.record.isUnicode()) {
                    if (ef := englishFallback) {
                        if (!ef.record.isUnicode()) {
                            englishFallback = item;
                        }
                    }
                }
            }
        }
        if (ef := englishFallback) return ef;
        return firstFallback;
    }

    /// Finds the best localized string matching a BCP-47 language tag (e.g. `"en-US"`, `"ja"`, `"fr-FR"`).
    /// Prefers Unicode-encoded records over MacRoman.
    pub fn forLanguage(bcp47: []const u8): LocalizedString? {
        let iter = LocalizedStrings {
            nameTable: _.nameTable,
            strData: _.strData,
            targetId: _.targetId,
            cursorIndex: 0,
        };
        let fallback: LocalizedString? = null;
        while (item := iter.next()) {
            if (item.matchesLanguage(bcp47)) {
                if (item.record.isUnicode()) {
                    return item;
                }
                if (fallback == null) {
                    fallback = item;
                }
            }
        }
        return fallback;
    }

    /// Counts the total number of supported localized strings matching `targetId`.
    pub fn countMatching(): usize {
        let iter = LocalizedStrings {
            nameTable: _.nameTable,
            strData: _.strData,
            targetId: _.targetId,
            cursorIndex: 0,
        };
        let n: usize = 0;
        while (iter.next() != null) {
            n += 1;
        }
        return n;
    }
}

// ============================================================================
// Section 6: Variation Space (`Setting`, `Axis`, `AxisCollection`,
//            `NamedInstance`, `NamedInstanceCollection`, `VariationSpace`)
// ============================================================================

/// A user-space variation axis setting pairing a 4-byte `Tag` with an `f32` value
/// (e.g., `Setting.new(AXIS_WGHT, 700.0)`).
///
/// Matches `read-fonts::model::Setting<f32>` / `skrifa::setting::VariationSetting`.
pub struct Setting {
    pub selector: Tag;
    pub value: f32;

    pub static fn new(selectorTag: Tag, val: f32): Setting {
        return Setting {
            selector: selectorTag,
            value: val,
        };
    }

    /// Converts this `Setting` into an `fvar`-compatible `UserCoordinate`.
    pub fn toUserCoordinate(): UserCoordinate {
        return UserCoordinate {
            tag: _.selector,
            value: f32ToFixed(_.value),
        };
    }

    pub fn eql(other: Setting): bool {
        return _.selector.eql(other.selector) && _.value == other.value;
    }
}

/// High-level description of a single variation axis from the `fvar` table.
///
/// Matches `read-fonts::model::Axis` / `skrifa::variation::Axis`.
pub struct Axis {
    /// Zero-based index of this axis in the `fvar` table.
    pub index: usize;
    /// 4-byte axis tag (e.g. `wght`, `wdth`, `opsz`, `slnt`, `ital`).
    pub tag: Tag;
    /// `name` table ID for the localized display name of this axis.
    pub nameId: NameId;
    /// Minimum user-space value.
    pub minValue: f32;
    /// Default user-space value.
    pub defaultValue: f32;
    /// Maximum user-space value.
    pub maxValue: f32;
    /// Whether the axis is flagged as hidden in user interfaces (`HIDDEN_AXIS`).
    pub isHidden: bool;
    /// Underlying raw `VariationAxisRecord`.
    pub rawRecord: VariationAxisRecord;

    pub static fn fromRecord(axisIndex: usize, rec: VariationAxisRecord): Axis {
        return Axis {
            index: axisIndex,
            tag: rec.axisTag,
            nameId: rec.axisNameId,
            minValue: fixedToF32(rec.minValue),
            defaultValue: fixedToF32(rec.defaultValue),
            maxValue: fixedToF32(rec.maxValue),
            isHidden: rec.isHidden(),
            rawRecord: rec,
        };
    }

    /// Clamps a user-space value to `[minValue, maxValue]`.
    pub fn clamp(userVal: f32): f32 {
        return clampF32(userVal, _.minValue, _.maxValue);
    }

    /// Normalizes a user-space value into `[-1.0, 1.0]` as `F2Dot14` (without `avar`).
    pub fn normalize(userVal: f32): F2Dot14 {
        return _.rawRecord.normalizeToF2Dot14(f32ToFixed(userVal));
    }

    /// Normalizes a user-space value into `[-1.0, 1.0]` applying an optional `avar` `SegmentMaps`.
    pub fn normalizeWithAvar(userVal: f32, segMap: SegmentMaps?): F2Dot14 {
        return normalizeCoordinate(_.rawRecord, segMap, f32ToFixed(userVal));
    }

    /// Returns `true` if `userVal` equals this axis's default value.
    pub fn isDefault(userVal: f32): bool {
        return absF32(userVal - _.defaultValue) < 0.0001;
    }

    pub fn eql(other: Axis): bool {
        return _.index == other.index &&
            _.tag.eql(other.tag) &&
            _.nameId.raw == other.nameId.raw &&
            _.minValue == other.minValue &&
            _.defaultValue == other.defaultValue &&
            _.maxValue == other.maxValue &&
            _.isHidden == other.isHidden;
    }
}

/// Iterator over all `Axis` entries in an `AxisCollection`.
pub struct AxisIter {
    pub fvarOpt: Fvar?;
    pub cursor: usize;
    pub total: usize;

    pub fn next(*_): Axis? {
        const fvar = _.fvarOpt orelse return null;
        if (_.cursor >= _.total) return null;
        const idx = _.cursor;
        _.cursor += 1;
        const rec = fvar.axis(idx) catch return null;
        return Axis.fromRecord(idx, rec);
    }
}

/// Collection of variation axes defined in a font's `fvar` table.
///
/// Matches `read-fonts::model::AxisCollection` / `skrifa::variation::AxisCollection`.
pub struct AxisCollection {
    pub fvarOpt: Fvar?;

    pub static fn new(fvarOpt: Fvar?): AxisCollection {
        return AxisCollection { fvarOpt: fvarOpt };
    }

    pub static fn empty(): AxisCollection {
        return AxisCollection { fvarOpt: null };
    }

    /// Number of variation axes.
    pub fn len(): usize {
        const fvar = _.fvarOpt orelse return 0;
        return fvar.numAxes();
    }

    /// Returns `true` if the font has no variation axes.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the `Axis` at `index`, or `null` if out of bounds.
    pub fn get(index: usize): Axis? {
        const fvar = _.fvarOpt orelse return null;
        const rec = fvar.axis(index) catch return null;
        return Axis.fromRecord(index, rec);
    }

    /// Finds the first `Axis` matching `tag`.
    pub fn getByTag(tag: Tag): Axis? {
        const fvar = _.fvarOpt orelse return null;
        const idx = fvar.findAxisIndex(tag) orelse return null;
        const rec = fvar.axis(idx) catch return null;
        return Axis.fromRecord(idx, rec);
    }

    /// Finds the zero-based index of the first axis matching `tag`.
    pub fn indexByTag(tag: Tag): usize? {
        const fvar = _.fvarOpt orelse return null;
        return fvar.findAxisIndex(tag);
    }

    /// Returns an iterator over all axes in declaration order.
    pub fn iter(): AxisIter {
        return AxisIter {
            fvarOpt: _.fvarOpt,
            cursor: 0,
            total: _.len(),
        };
    }
}

/// A named style instance defined in the `fvar` table (e.g. "Bold Condensed").
///
/// Matches `read-fonts::model::NamedInstance` / `skrifa::variation::NamedInstance`.
pub struct NamedInstance {
    /// Zero-based index of this named instance in the `fvar` table.
    pub index: usize;
    /// `name` table ID for the subfamily display name.
    pub subfamilyNameId: NameId;
    /// Optional `name` table ID for the PostScript name.
    pub postScriptNameId: NameId?;
    /// Raw `InstanceRecord` from `fvar`.
    pub record: InstanceRecord;
    /// Parent `Fvar` table for coordinate normalization.
    pub fvar: Fvar;
    /// Optional `Avar` table for non-linear axis remapping.
    pub avarOpt: Avar?;

    /// Number of axis coordinates stored in this instance.
    pub fn axisCount(): usize {
        return _.record.axisCount();
    }

    /// Returns the user-space coordinate for `axisIdx` as `f32`, or `null` if out of bounds.
    pub fn userCoord(axisIdx: usize): f32? {
        const fx = _.record.coordinate(axisIdx) orelse return null;
        return fixedToF32(fx);
    }

    /// Returns the user-space coordinate for `axisIdx` as `Fixed`, or `null` if out of bounds.
    pub fn userCoordFixed(axisIdx: usize): Fixed? {
        return _.record.coordinate(axisIdx);
    }

    /// Computes the normalized `Location` for this named instance using `fvar` + `avar`.
    pub fn location(): Location {
        let loc = Location.withAxisCount(_.fvar.numAxes());
        let slice = loc.asMutSlice();
        * = _.writeLocation(&slice);
        return loc;
    }

    /// Writes the normalized `F2Dot14` coordinates for this named instance into `out`.
    /// Returns the number of coordinates written.
    pub fn writeLocation(out: *[]F2Dot14): usize {
        const nAxes = _.fvar.numAxes();
        const capLen = if (nAxes < out.*.len) nAxes else out.*.len;
        if (capLen == 0) return 0;

        let ucoords: [64]UserCoordinate = undefined;
        const maxU = if (capLen < 64) capLen else 64;
        let i: usize = 0;
        let writtenU: usize = 0;
        while (i < maxU) {
            const ax = _.fvar.axis(i) catch {
                i += 1;
                continue;
            };
            const val = _.record.coordinate(i) orelse ax.defaultValue;
            ucoords[writtenU] = UserCoordinate {
                tag: ax.axisTag,
                value: val,
            };
            writtenU += 1;
            i += 1;
        }
        let sub = out.*[0..capLen];
        _.fvar.userToNormalized(_.avarOpt, ucoords[0..writtenU], &sub);
        return capLen;
    }
}

/// Iterator over all `NamedInstance` entries in a `NamedInstanceCollection`.
pub struct NamedInstanceIter {
    pub fvarOpt: Fvar?;
    pub avarOpt: Avar?;
    pub cursor: usize;
    pub total: usize;

    pub fn next(*_): NamedInstance? {
        const fvar = _.fvarOpt orelse return null;
        if (_.cursor >= _.total) return null;
        const idx = _.cursor;
        _.cursor += 1;
        const rec = fvar.instance(idx) catch return null;
        return NamedInstance {
            index: idx,
            subfamilyNameId: rec.subfamilyNameId,
            postScriptNameId: rec.postScriptNameId,
            record: rec,
            fvar: fvar,
            avarOpt: _.avarOpt,
        };
    }
}

/// Collection of named style instances from a font's `fvar` table.
///
/// Matches `read-fonts::model::NamedInstanceCollection`.
pub struct NamedInstanceCollection {
    pub fvarOpt: Fvar?;
    pub avarOpt: Avar?;

    pub static fn new(fvarOpt: Fvar?, avarOpt: Avar?): NamedInstanceCollection {
        return NamedInstanceCollection {
            fvarOpt: fvarOpt,
            avarOpt: avarOpt,
        };
    }

    pub static fn empty(): NamedInstanceCollection {
        return NamedInstanceCollection {
            fvarOpt: null,
            avarOpt: null,
        };
    }

    /// Number of named instances.
    pub fn len(): usize {
        const fvar = _.fvarOpt orelse return 0;
        return fvar.numInstances();
    }

    /// Returns `true` if no named instances are defined.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Returns the `NamedInstance` at `index`, or `null` if out of bounds.
    pub fn get(index: usize): NamedInstance? {
        const fvar = _.fvarOpt orelse return null;
        const rec = fvar.instance(index) catch return null;
        return NamedInstance {
            index: index,
            subfamilyNameId: rec.subfamilyNameId,
            postScriptNameId: rec.postScriptNameId,
            record: rec,
            fvar: fvar,
            avarOpt: _.avarOpt,
        };
    }

    /// Returns an iterator over all named instances.
    pub fn iter(): NamedInstanceIter {
        return NamedInstanceIter {
            fvarOpt: _.fvarOpt,
            avarOpt: _.avarOpt,
            cursor: 0,
            total: _.len(),
        };
    }
}

/// Unified variation coordinate space backed by `fvar` and optional `avar` (v1 & v2).
///
/// Converts user-space `Setting` slices or positional axis values into normalized
/// `Location` / `F2Dot14` coordinates ready for `HVAR`, `VVAR`, `MVAR`, `gvar`, and `CFF2`.
pub struct VariationSpace {
    pub fvarOpt: Fvar?;
    pub avarOpt: Avar?;

    pub static fn new(fvarOpt: Fvar?, avarOpt: Avar?): VariationSpace {
        return VariationSpace {
            fvarOpt: fvarOpt,
            avarOpt: avarOpt,
        };
    }

    pub static fn empty(): VariationSpace {
        return VariationSpace {
            fvarOpt: null,
            avarOpt: null,
        };
    }

    /// Returns `true` if the font has at least one variation axis.
    pub fn isVariable(): bool {
        return _.axisCount() > 0;
    }

    /// Returns the number of variation axes (`0` for static fonts).
    pub fn axisCount(): usize {
        const fvar = _.fvarOpt orelse return 0;
        return fvar.numAxes();
    }

    /// Returns `true` if an `avar` table is present.
    pub fn hasAvar(): bool {
        return _.avarOpt != null;
    }

    /// Returns `true` if an `avar` v2 multi-axis remapping table is present.
    pub fn isAvar2(): bool {
        const avar = _.avarOpt orelse return false;
        return avar.isAvar2();
    }

    /// Returns the `AxisCollection` for this variation space.
    pub fn axes(): AxisCollection {
        return AxisCollection.new(_.fvarOpt);
    }

    /// Returns the `NamedInstanceCollection` for this variation space.
    pub fn namedInstances(): NamedInstanceCollection {
        return NamedInstanceCollection.new(_.fvarOpt, _.avarOpt);
    }

    /// Returns the default (all-zero) `Location` sized to the font's axis count.
    pub fn defaultLocation(): Location {
        return Location.withAxisCount(_.axisCount());
    }

    /// Normalizes a slice of tag-value `Setting`s into a stack-owned `Location` via `fvar` + `avar`.
    pub fn location(settings: []const Setting): Location {
        let loc = Location.withAxisCount(_.axisCount());
        let slice = loc.asMutSlice();
        * = _.locationInto(settings, &slice);
        return loc;
    }

    /// Normalizes a slice of tag-value `Setting`s directly into `out`, returning the axis count written.
    pub fn locationInto(settings: []const Setting, out: *[]F2Dot14): usize {
        const fvar = _.fvarOpt orelse return 0;
        const nAxes = fvar.numAxes();
        const capLen = if (nAxes < out.*.len) nAxes else out.*.len;
        if (capLen == 0) return 0;

        let ucoords: [64]UserCoordinate = undefined;
        const count = if (settings.len < 64) settings.len else 64;
        let i: usize = 0;
        while (i < count) {
            ucoords[i] = settings[i].toUserCoordinate();
            i += 1;
        }
        let sub = out.*[0..capLen];
        fvar.userToNormalized(_.avarOpt, ucoords[0..count], &sub);
        return capLen;
    }

    /// Normalizes a slice of `UserCoordinate`s into a `Location` via `fvar` + `avar`.
    pub fn locationFromCoords(userCoords: []const UserCoordinate): Location {
        let loc = Location.withAxisCount(_.axisCount());
        const fvar = _.fvarOpt orelse return loc;
        let slice = loc.asMutSlice();
        fvar.userToNormalized(_.avarOpt, userCoords, &slice);
        return loc;
    }

    /// Normalizes positional user-space axis values (in `fvar` axis order) into a `Location`.
    pub fn locationFromAxisValues(values: []const f32): Location {
        let loc = Location.withAxisCount(_.axisCount());
        const fvar = _.fvarOpt orelse return loc;
        const nAxes = fvar.numAxes();
        const limit = if (values.len < nAxes) values.len else nAxes;
        const cap = if (limit < 64) limit else 64;

        let ucoords: [64]UserCoordinate = undefined;
        let i: usize = 0;
        let written: usize = 0;
        while (i < cap) {
            const ax = fvar.axis(i) catch {
                i += 1;
                continue;
            };
            ucoords[written] = UserCoordinate {
                tag: ax.axisTag,
                value: f32ToFixed(values[i]),
            };
            written += 1;
            i += 1;
        }
        let slice = loc.asMutSlice();
        fvar.userToNormalized(_.avarOpt, ucoords[0..written], &slice);
        return loc;
    }

    /// Normalizes a single axis value at `axisIndex` using `fvar` and optional `avar` v1 segment map.
    pub fn normalizeAxis(axisIndex: usize, userValue: f32): F2Dot14 {
        const fvar = _.fvarOpt orelse return F2Dot14.ZERO;
        const axRec = fvar.axis(axisIndex) catch return F2Dot14.ZERO;
        const segMap: SegmentMaps? = if (avar := _.avarOpt) avar.segmentMap(axisIndex) else null;
        return normalizeCoordinate(axRec, segMap, f32ToFixed(userValue));
    }
}
