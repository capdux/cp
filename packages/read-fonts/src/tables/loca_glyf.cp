// TrueType `loca` (Index to Location) and `glyf` (Glyph Data) tables.
//
// Ported from `read_fonts::tables::{loca, glyf}` (crates.io/read-fonts@0.47.0).
// Supports:
// - `Loca` (Short 16-bit * 2 and Long 32-bit formats), `getRaw`, `get`, `getGlyf`
// - `Glyf` table container & `Glyph` (Empty / Simple / Composite)
// - `SimpleGlyph`, `SimpleGlyphFlags`, `PointMarker`, `PointFlags`, `CurvePoint`
// - `readPointsFast`, `PointDecoder` (streaming iterator), `resolveCoordsLen`
// - `CompositeGlyph`, `CompositeGlyphFlags`, `Component`, `ComponentAnchor`,
//   `ComponentTransform`, `ComponentIter`, `ComponentGlyphIdFlagsIter`
// - Contour outline decomposition (`OutlineSegment`, `ContourSegmentDecoder`)
//   for quadratic TrueType curves and cubic TrueType extension curves.

const std = @import("std");
import {
    FontData,
    Cursor,
    ReadError,
    U16Array,
    I16Array,
    U32Array,
    Offset16Array,
    Offset32Array,
    Limits,
    checkedMulUsize,
    checkedAddUsize,
} from "../font_data.cp";
import {
    Tag,
    Fixed,
    F2Dot14,
    FWord,
    UfWord,
    GlyphId,
    GlyphId16,
    NameId,
    Offset16,
    Offset32,
    Version16Dot16,
    MajorMinor,
    BoundingBoxI32,
    PointI32,
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
} from "../../../font-types/src/index.cp";

// ============================================================================
// Constants & Table Tags
// ============================================================================

/// Tag for the `loca` (Index to Location) table.
pub const LOCA_TAG: Tag = Tag.new(['l', 'o', 'c', 'a']);

/// Tag for the `glyf` (Glyph Data) table.
pub const GLYF_TAG: Tag = Tag.new(['g', 'l', 'y', 'f']);

/// Number of "phantom" points appended to the end of a glyph outline.
///
/// These carry horizontal and vertical side bearings and advances so that
/// variation deltas (`gvar`) and the TrueType interpreter can adjust glyph
/// metrics along with the outline:
/// - index 0: left side bearing (horizontal origin)
/// - index 1: right side bearing (horizontal advance)
/// - index 2: top side bearing (vertical origin)
/// - index 3: bottom side bearing (vertical advance)
pub const PHANTOM_POINT_COUNT: usize = 4;

/// Minimum byte size of a TrueType glyph header (`numberOfContours` + bbox).
pub const GLYPH_HEADER_SIZE: usize = 10;

/// Minimum byte size of a simple glyph (header + `instructionLength` u16).
pub const SIMPLE_GLYPH_MIN_SIZE: usize = 12;

/// Minimum byte size of a composite glyph (header only).
pub const COMPOSITE_GLYPH_MIN_SIZE: usize = 10;

// ============================================================================
// Loca Table (`read_fonts::tables::loca`)
// ============================================================================

/// Format of offsets stored in the `loca` table (determined by `head.indexToLocFormat`).
pub enum LocaFormat {
    /// Short offsets: 16-bit unsigned integers divided by 2 (`head.indexToLocFormat == 0`).
    Short,
    /// Long offsets: 32-bit unsigned byte offsets (`head.indexToLocFormat == 1`).
    Long,
}

/// Byte offset range `[start, end)` of a single glyph inside the `glyf` table.
pub struct GlyphByteRange {
    pub start: u32;
    pub end: u32;

    pub static fn new(start: u32, end: u32): GlyphByteRange {
        return GlyphByteRange { start: start, end: end };
    }

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn byteLen(): u32 {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn startUsize(): usize {
        return @as(usize, _.start);
    }

    pub fn endUsize(): usize {
        return @as(usize, _.end);
    }

    pub fn eql(other: GlyphByteRange): bool {
        return _.start == other.start && _.end == other.end;
    }
}

/// The `loca` (Index to Location) table.
///
/// Stores offsets into the `glyf` table for each glyph in the font.
/// Contains `numGlyphs + 1` entries so that glyph `i` occupies the byte range
/// `[offset[i], offset[i + 1])`.
pub struct Loca {
    pub format: LocaFormat;
    pub shortOffsets: U16Array;
    pub longOffsets: U32Array;

    /// Parse a `loca` table from `data`.
    ///
    /// `isLong` is `false` for short (16-bit) offsets (`head.indexToLocFormat == 0`)
    /// and `true` for long (32-bit) offsets (`head.indexToLocFormat == 1`).
    pub static fn read(data: FontData, useLong: bool): Loca! {
        if (useLong) {
            if (data.len() % 4 != 0) {
                return ReadError.MalformedData;
            }
            const count = data.len() / 4;
            const longs = try U32Array.new(data, 0, count);
            return Loca {
                format: LocaFormat.Long,
                shortOffsets: U16Array { data: FontData.EMPTY, count: 0 },
                longOffsets: longs,
            };
        } else {
            if (data.len() % 2 != 0) {
                return ReadError.MalformedData;
            }
            const count = data.len() / 2;
            const shorts = try U16Array.new(data, 0, count);
            return Loca {
                format: LocaFormat.Short,
                shortOffsets: shorts,
                longOffsets: U32Array { data: FontData.EMPTY, count: 0 },
            };
        }
    }

    /// Parse a `loca` table using `head.indexToLocFormat` (0 = Short, 1 = Long).
    pub static fn readFromFormat(data: FontData, indexToLocFormat: i16): Loca! {
        if (indexToLocFormat == 0) {
            return Loca.read(data, false);
        } else if (indexToLocFormat == 1) {
            return Loca.read(data, true);
        }
        return ReadError.InvalidFormat;
    }

    /// Return `true` if this `loca` table uses 32-bit long offsets.
    pub fn isLong(): bool {
        return _.format == LocaFormat.Long;
    }

    /// Return `true` if this `loca` table uses 16-bit short offsets.
    pub fn isShort(): bool {
        return _.format == LocaFormat.Short;
    }

    /// Total number of raw entries in the `loca` table (typically `numGlyphs + 1`).
    pub fn entryCount(): usize {
        if (_.format == LocaFormat.Long) {
            return _.longOffsets.len();
        }
        return _.shortOffsets.len();
    }

    /// Number of glyphs described by this `loca` table (`entryCount.saturatingSub(1)`).
    pub fn len(): usize {
        const entries = _.entryCount();
        if (entries == 0) return 0;
        return entries - 1;
    }

    /// Returns `true` if no glyphs are described.
    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Attempt to return the byte offset into `glyf` for entry index `idx`.
    ///
    /// For `Short` format, the stored 16-bit value is multiplied by 2.
    pub fn getRaw(idx: usize): u32? {
        if (_.format == LocaFormat.Long) {
            return _.longOffsets.get(idx);
        }
        if (v := _.shortOffsets.get(idx)) {
            return @as(u32, v) * 2;
        }
        return null;
    }

    /// Attempt to return the byte offset into `glyf` for a `GlyphId`.
    pub fn getRawForGlyph(gid: GlyphId): u32? {
        return _.getRaw(@as(usize, gid.toU32()));
    }

    /// Return the `[start, end)` byte range inside `glyf` for `gid`, or `null`
    /// if `gid` is out of bounds or the range is inverted (`start > end`).
    pub fn getRange(gid: GlyphId): GlyphByteRange? {
        const idx: usize = @as(usize, gid.toU32());
        const start = _.getRaw(idx) orelse return null;
        const end = _.getRaw(idx + 1) orelse return null;
        if (start > end) return null;
        return GlyphByteRange.new(start, end);
    }

    /// Return `true` if all offsets in the `loca` table are monotonically
    /// non-decreasing (`offset[i] <= offset[i + 1]`).
    pub fn allOffsetsAreAscending(): bool {
        const entries = _.entryCount();
        if (entries <= 1) return true;
        let i: usize = 0;
        while (i + 1 < entries) {
            const a = _.getRaw(i) orelse return false;
            const b = _.getRaw(i + 1) orelse return false;
            if (a > b) return false;
            i += 1;
        }
        return true;
    }

    /// Look up the glyph for `gid` in `glyf`.
    ///
    /// Returns `Glyph.empty()` for empty glyphs (e.g. space, where `start == end`),
    /// `Glyph.simple(...)` or `Glyph.composite(...)` for non-empty glyphs, or
    /// `null` if the entry is out of bounds or unreadable.
    pub fn get(gid: GlyphId, glyf: Glyf): Glyph? {
        const idx: usize = @as(usize, gid.toU32());
        const start = _.getRaw(idx) orelse return null;
        const end = _.getRaw(idx + 1) orelse return null;
        if (start == end) {
            return Glyph.empty();
        }
        if (start > end) {
            return null;
        }
        const sub = glyf.offsetData().sliceRange(@as(usize, start), @as(usize, end)) orelse return null;
        return Glyph.read(sub) catch return null;
    }

    /// Look up the glyph for `gid` in `glyf`, returning `ReadError.OutOfBounds`
    /// if the entry is missing or unreadable.
    ///
    /// Returns `null` when the glyph is empty (`start == end`).
    pub fn getGlyf(gid: GlyphId, glyf: Glyf): Glyph?! {
        const idx: usize = @as(usize, gid.toU32());
        const start = _.getRaw(idx) orelse return ReadError.OutOfBounds;
        const end = _.getRaw(idx + 1) orelse return ReadError.OutOfBounds;
        if (start == end) {
            return null;
        }
        if (start > end) {
            return ReadError.MalformedData;
        }
        const sub = try glyf.offsetData().sliceRangeChecked(@as(usize, start), @as(usize, end));
        return try Glyph.read(sub);
    }

    /// Count how many glyphs have non-empty outlines.
    pub fn nonEmptyGlyphCount(): usize {
        const total = _.len();
        let count: usize = 0;
        let i: usize = 0;
        while (i < total) {
            const start = _.getRaw(i) orelse break;
            const end = _.getRaw(i + 1) orelse break;
            if (end > start) {
                count += 1;
            }
            i += 1;
        }
        return count;
    }

    /// Maximum byte size of any single glyph record in `glyf`.
    pub fn maxGlyphByteLen(): u32 {
        const total = _.len();
        let maxLen: u32 = 0;
        let i: usize = 0;
        while (i < total) {
            const start = _.getRaw(i) orelse break;
            const end = _.getRaw(i + 1) orelse break;
            if (end > start) {
                const sz = end - start;
                if (sz > maxLen) maxLen = sz;
            }
            i += 1;
        }
        return maxLen;
    }
}

// ============================================================================
// Glyf Table Container
// ============================================================================

/// The `glyf` (Glyph Data) table.
///
/// Contains raw TrueType outline descriptions indexed by the `loca` table.
pub struct Glyf {
    pub data: FontData;

    /// Read a `glyf` table from raw `FontData`.
    pub static fn read(data: FontData): Glyf! {
        return Glyf { data: data };
    }

    /// Return the underlying `FontData` buffer.
    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Byte length of the `glyf` table.
    pub fn len(): usize {
        return _.data.len();
    }

    /// Returns `true` if the `glyf` table has zero bytes.
    pub fn isEmpty(): bool {
        return _.data.isEmpty();
    }

    /// Read a glyph directly from a byte range `[start..end)`.
    pub fn glyphAtRange(range: GlyphByteRange): Glyph! {
        if (range.isEmpty()) {
            return Glyph.empty();
        }
        const sub = try _.data.sliceRangeChecked(range.startUsize(), range.endUsize());
        return Glyph.read(sub);
    }

    /// Read a glyph by `GlyphId` using the accompanying `Loca` table.
    pub fn glyphForId(gid: GlyphId, loca: Loca): Glyph! {
        const idx: usize = @as(usize, gid.toU32());
        const start = loca.getRaw(idx) orelse return ReadError.OutOfBounds;
        const end = loca.getRaw(idx + 1) orelse return ReadError.OutOfBounds;
        if (start == end) {
            return Glyph.empty();
        }
        if (start > end) {
            return ReadError.MalformedData;
        }
        const sub = try _.data.sliceRangeChecked(@as(usize, start), @as(usize, end));
        return Glyph.read(sub);
    }
}

// ============================================================================
// Glyph Header & Discriminated Glyph Representation
// ============================================================================

/// Common 10-byte header at the start of every non-empty TrueType glyph.
pub struct GlyphHeader {
    /// If >= 0, this is a simple glyph with this many contours.
    /// If < 0 (typically -1), this is a composite glyph.
    pub numberOfContours: i16;
    /// Minimum x for coordinate data.
    pub xMin: i16;
    /// Minimum y for coordinate data.
    pub yMin: i16;
    /// Maximum x for coordinate data.
    pub xMax: i16;
    /// Maximum y for coordinate data.
    pub yMax: i16;

    pub const EMPTY: GlyphHeader = GlyphHeader {
        numberOfContours: 0,
        xMin: 0,
        yMin: 0,
        xMax: 0,
        yMax: 0,
    };

    /// Parse a 10-byte glyph header from `data`.
    pub static fn read(data: FontData): GlyphHeader! {
        if (data.len() < GLYPH_HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        return GlyphHeader {
            numberOfContours: try data.readI16(0),
            xMin: try data.readI16(2),
            yMin: try data.readI16(4),
            xMax: try data.readI16(6),
            yMax: try data.readI16(8),
        };
    }

    /// Return `true` if `numberOfContours < 0` (composite glyph).
    pub fn isComposite(): bool {
        return _.numberOfContours < 0;
    }

    /// Return `true` if `numberOfContours >= 0` (simple glyph).
    pub fn isSimple(): bool {
        return _.numberOfContours >= 0;
    }

    /// Return the bounding box as a `BoundingBoxI32`.
    pub fn bbox(): BoundingBoxI32 {
        return BoundingBoxI32.new(
            @as(i32, _.xMin),
            @as(i32, _.yMin),
            @as(i32, _.xMax),
            @as(i32, _.yMax),
        );
    }

    /// Width of the glyph bounding box (`xMax - xMin`).
    pub fn width(): i32 {
        return @as(i32, _.xMax) - @as(i32, _.xMin);
    }

    /// Height of the glyph bounding box (`yMax - yMin`).
    pub fn height(): i32 {
        return @as(i32, _.yMax) - @as(i32, _.yMin);
    }

    pub fn eql(other: GlyphHeader): bool {
        return _.numberOfContours == other.numberOfContours &&
            _.xMin == other.xMin &&
            _.yMin == other.yMin &&
            _.xMax == other.xMax &&
            _.yMax == other.yMax;
    }
}

/// Discriminant for `Glyph`.
pub enum GlyphKind {
    /// Glyph has no outline data (zero-length `loca` range).
    Empty,
    /// Simple contour-based glyph (`numberOfContours >= 0`).
    Simple,
    /// Composite glyph referencing other glyphs (`numberOfContours < 0`).
    Composite,
}

/// A parsed glyph from the `glyf` table: `Empty`, `Simple`, or `Composite`.
pub struct Glyph {
    pub kind: GlyphKind;
    pub simple: SimpleGlyph;
    pub composite: CompositeGlyph;

    /// Construct an empty glyph.
    pub static fn empty(): Glyph {
        return Glyph {
            kind: GlyphKind.Empty,
            simple: SimpleGlyph.empty(),
            composite: CompositeGlyph.empty(),
        };
    }

    /// Construct a simple glyph wrapper.
    pub static fn fromSimple(s: SimpleGlyph): Glyph {
        return Glyph {
            kind: GlyphKind.Simple,
            simple: s,
            composite: CompositeGlyph.empty(),
        };
    }

    /// Construct a composite glyph wrapper.
    pub static fn fromComposite(c: CompositeGlyph): Glyph {
        return Glyph {
            kind: GlyphKind.Composite,
            simple: SimpleGlyph.empty(),
            composite: c,
        };
    }

    /// Read a `Glyph` from its raw byte slice in `glyf`.
    pub static fn read(data: FontData): Glyph! {
        if (data.isEmpty()) {
            return Glyph.empty();
        }
        const nContours = try data.readI16(0);
        if (nContours < 0) {
            const comp = try CompositeGlyph.read(data);
            return Glyph.fromComposite(comp);
        }
        const simp = try SimpleGlyph.read(data);
        return Glyph.fromSimple(simp);
    }

    pub fn isEmpty(): bool {
        return _.kind == GlyphKind.Empty;
    }

    pub fn isSimple(): bool {
        return _.kind == GlyphKind.Simple;
    }

    pub fn isComposite(): bool {
        return _.kind == GlyphKind.Composite;
    }

    /// Return the `SimpleGlyph` if this is a simple glyph, otherwise `null`.
    pub fn asSimple(): SimpleGlyph? {
        if (_.kind == GlyphKind.Simple) return _.simple;
        return null;
    }

    /// Return the `CompositeGlyph` if this is a composite glyph, otherwise `null`.
    pub fn asComposite(): CompositeGlyph? {
        if (_.kind == GlyphKind.Composite) return _.composite;
        return null;
    }

    /// Number of contours (`0` for empty, `>= 0` for simple, `< 0` for composite).
    pub fn numberOfContours(): i16 {
        if (_.kind == GlyphKind.Simple) return _.simple.numberOfContours();
        if (_.kind == GlyphKind.Composite) return _.composite.numberOfContours();
        return 0;
    }

    /// Minimum x for coordinate data (`0` for empty glyph).
    pub fn xMin(): i16 {
        if (_.kind == GlyphKind.Simple) return _.simple.xMin();
        if (_.kind == GlyphKind.Composite) return _.composite.xMin();
        return 0;
    }

    /// Minimum y for coordinate data (`0` for empty glyph).
    pub fn yMin(): i16 {
        if (_.kind == GlyphKind.Simple) return _.simple.yMin();
        if (_.kind == GlyphKind.Composite) return _.composite.yMin();
        return 0;
    }

    /// Maximum x for coordinate data (`0` for empty glyph).
    pub fn xMax(): i16 {
        if (_.kind == GlyphKind.Simple) return _.simple.xMax();
        if (_.kind == GlyphKind.Composite) return _.composite.xMax();
        return 0;
    }

    /// Maximum y for coordinate data (`0` for empty glyph).
    pub fn yMax(): i16 {
        if (_.kind == GlyphKind.Simple) return _.simple.yMax();
        if (_.kind == GlyphKind.Composite) return _.composite.yMax();
        return 0;
    }

    /// Bounding box as `BoundingBoxI32`.
    pub fn bbox(): BoundingBoxI32 {
        return BoundingBoxI32.new(
            @as(i32, _.xMin()),
            @as(i32, _.yMin()),
            @as(i32, _.xMax()),
            @as(i32, _.yMax()),
        );
    }

    /// Return the raw bytecode instructions slice, if present.
    pub fn instructions(): ([]const u8)? {
        if (_.kind == GlyphKind.Simple) {
            const ins = _.simple.instructions();
            if (ins.len == 0) return null;
            return ins;
        }
        if (_.kind == GlyphKind.Composite) {
            return _.composite.instructions();
        }
        return null;
    }
}

// ============================================================================
// SimpleGlyphFlags, PointMarker, PointFlags & CurvePoint
// ============================================================================

/// Flags byte for points in a TrueType `SimpleGlyph`.
pub struct SimpleGlyphFlags {
    pub bits: u8;

    /// Bit 0 (0x01): Point is on the curve.
    pub const ON_CURVE_POINT: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x01 };
    /// Bit 1 (0x02): X-coordinate delta is 1 byte long.
    pub const X_SHORT_VECTOR: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x02 };
    /// Bit 2 (0x04): Y-coordinate delta is 1 byte long.
    pub const Y_SHORT_VECTOR: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x04 };
    /// Bit 3 (0x08): Next byte specifies number of additional times this flag repeats.
    pub const REPEAT_FLAG: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x08 };
    /// Bit 4 (0x10): If X_SHORT_VECTOR is set, sign is positive; else delta is 0.
    pub const X_IS_SAME_OR_POSITIVE_X_SHORT_VECTOR: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x10 };
    /// Bit 5 (0x20): If Y_SHORT_VECTOR is set, sign is positive; else delta is 0.
    pub const Y_IS_SAME_OR_POSITIVE_Y_SHORT_VECTOR: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x20 };
    /// Bit 6 (0x40): Contours in the simple glyph may overlap (set on first flag byte).
    pub const OVERLAP_SIMPLE: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x40 };
    /// Bit 7 (0x80): Off-curve point is a cubic Bezier control point (OpenType extension).
    pub const CUBIC: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x80 };

    pub const EMPTY: SimpleGlyphFlags = SimpleGlyphFlags { bits: 0x00 };

    pub static fn empty(): SimpleGlyphFlags {
        return SimpleGlyphFlags { bits: 0 };
    }

    pub static fn fromBits(bits: u8): SimpleGlyphFlags {
        return SimpleGlyphFlags { bits: bits };
    }

    pub fn toBits(): u8 {
        return _.bits;
    }

    pub fn contains(other: SimpleGlyphFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: SimpleGlyphFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn unionWith(other: SimpleGlyphFlags): SimpleGlyphFlags {
        return SimpleGlyphFlags { bits: _.bits | other.bits };
    }

    pub fn isOnCurve(): bool {
        return (_.bits & 0x01) != 0;
    }

    pub fn isXShort(): bool {
        return (_.bits & 0x02) != 0;
    }

    pub fn isYShort(): bool {
        return (_.bits & 0x04) != 0;
    }

    pub fn isRepeat(): bool {
        return (_.bits & 0x08) != 0;
    }

    pub fn isXSameOrPositive(): bool {
        return (_.bits & 0x10) != 0;
    }

    pub fn isYSameOrPositive(): bool {
        return (_.bits & 0x20) != 0;
    }

    pub fn isOverlapSimple(): bool {
        return (_.bits & 0x40) != 0;
    }

    pub fn isCubic(): bool {
        return (_.bits & 0x80) != 0;
    }

    /// Number of bytes occupied by the X delta for a point with this flag (0, 1, or 2).
    pub fn xDeltaByteLen(): usize {
        if (_.isXShort()) return 1;
        if (_.isXSameOrPositive()) return 0;
        return 2;
    }

    /// Number of bytes occupied by the Y delta for a point with this flag (0, 1, or 2).
    pub fn yDeltaByteLen(): usize {
        if (_.isYShort()) return 1;
        if (_.isYSameOrPositive()) return 0;
        return 2;
    }

    pub fn eql(other: SimpleGlyphFlags): bool {
        return _.bits == other.bits;
    }
}

/// Marker bits for `PointFlags` set during variation delta processing and hinting.
pub struct PointMarker {
    pub bits: u8;

    /// Marks this point as a candidate for weak interpolation (autohinter).
    pub const WEAK_INTERPOLATION: PointMarker = PointMarker { bits: 0x02 };
    /// Point has an explicit delta in a glyph variation tuple (`gvar`).
    pub const HAS_DELTA: PointMarker = PointMarker { bits: 0x04 };
    /// Distance to next point is very small (autohinter).
    pub const NEAR: PointMarker = PointMarker { bits: 0x08 };
    /// X coordinate was touched by a TrueType hinting instruction (IUP).
    pub const TOUCHED_X: PointMarker = PointMarker { bits: 0x10 };
    /// Y coordinate was touched by a TrueType hinting instruction (IUP).
    pub const TOUCHED_Y: PointMarker = PointMarker { bits: 0x20 };
    /// Both X and Y coordinates were touched by a TrueType hinting instruction.
    pub const TOUCHED: PointMarker = PointMarker { bits: 0x30 };

    pub static fn fromBits(bits: u8): PointMarker {
        return PointMarker { bits: bits };
    }

    pub fn unionWith(other: PointMarker): PointMarker {
        return PointMarker { bits: _.bits | other.bits };
    }

    pub fn eql(other: PointMarker): bool {
        return _.bits == other.bits;
    }
}

/// Compact per-point flags storing curve type (on-curve / off-curve quad / off-curve cubic)
/// plus transient marker bits used during `gvar` IUP and TrueType hinting.
pub struct PointFlags {
    pub bits: u8;

    pub const ON_CURVE_BIT: u8 = 0x01;
    pub const OFF_CURVE_CUBIC_BIT: u8 = 0x80;
    pub const CURVE_MASK: u8 = 0x81;

    pub static fn onCurve(): PointFlags {
        return PointFlags { bits: ON_CURVE_BIT };
    }

    pub static fn offCurveQuad(): PointFlags {
        return PointFlags { bits: 0 };
    }

    pub static fn offCurveCubic(): PointFlags {
        return PointFlags { bits: OFF_CURVE_CUBIC_BIT };
    }

    /// Construct from raw flag bits, stripping marker bits.
    pub static fn fromBits(bits: u8): PointFlags {
        return PointFlags { bits: bits & CURVE_MASK };
    }

    /// Construct from raw bits preserving all bits (internal / decoder use).
    pub static fn fromRawBits(bits: u8): PointFlags {
        return PointFlags { bits: bits };
    }

    pub fn isOnCurve(): bool {
        return (_.bits & ON_CURVE_BIT) != 0;
    }

    pub fn isOffCurveQuad(): bool {
        return (_.bits & CURVE_MASK) == 0;
    }

    pub fn isOffCurveCubic(): bool {
        return (_.bits & CURVE_MASK) == OFF_CURVE_CUBIC_BIT;
    }

    pub fn isOffCurve(): bool {
        return _.isOffCurveQuad() || _.isOffCurveCubic();
    }

    /// Flip the on-curve flag (`FLIPPT` TrueType instruction).
    pub fn flipOnCurve(*_) {
        _.bits ^= ON_CURVE_BIT;
    }

    /// Set the on-curve flag (`FLIPRGON` TrueType instruction).
    pub fn setOnCurve(*_) {
        _.bits |= ON_CURVE_BIT;
    }

    /// Clear the on-curve flag (`FLIPRGOFF` TrueType instruction).
    pub fn clearOnCurve(*_) {
        _.bits &= ~ON_CURVE_BIT;
    }

    pub fn hasMarker(marker: PointMarker): bool {
        return (_.bits & marker.bits) != 0;
    }

    pub fn setMarker(*_, marker: PointMarker) {
        _.bits |= marker.bits;
    }

    pub fn clearMarker(*_, marker: PointMarker) {
        _.bits &= ~marker.bits;
    }

    pub fn clearAllMarkers(*_) {
        _.bits &= CURVE_MASK;
    }

    pub fn withoutMarkers(): PointFlags {
        return PointFlags { bits: _.bits & CURVE_MASK };
    }

    pub fn toBits(): u8 {
        return _.bits;
    }

    pub fn eql(other: PointFlags): bool {
        return _.bits == other.bits;
    }
}

/// Decoded point with 16-bit coordinates and curve flags from a `SimpleGlyph`.
pub struct CurvePoint {
    pub x: i16;
    pub y: i16;
    pub onCurve: bool;
    pub cubic: bool;

    pub static fn new(x: i16, y: i16, onCurve: bool): CurvePoint {
        return CurvePoint { x: x, y: y, onCurve: onCurve, cubic: false };
    }

    pub static fn onCurvePoint(x: i16, y: i16): CurvePoint {
        return CurvePoint { x: x, y: y, onCurve: true, cubic: false };
    }

    pub static fn offCurvePoint(x: i16, y: i16): CurvePoint {
        return CurvePoint { x: x, y: y, onCurve: false, cubic: false };
    }

    pub static fn offCurveCubic(x: i16, y: i16): CurvePoint {
        return CurvePoint { x: x, y: y, onCurve: false, cubic: true };
    }

    pub fn toPointI32(): PointI32 {
        return PointI32.new(@as(i32, _.x), @as(i32, _.y));
    }

    pub fn toPointFlags(): PointFlags {
        if (_.onCurve) {
            if (_.cubic) {
                return PointFlags { bits: PointFlags.CURVE_MASK };
            }
            return PointFlags.onCurve();
        }
        if (_.cubic) {
            return PointFlags.offCurveCubic();
        }
        return PointFlags.offCurveQuad();
    }

    pub fn eql(other: CurvePoint): bool {
        return _.x == other.x && _.y == other.y &&
            _.onCurve == other.onCurve && _.cubic == other.cubic;
    }
}

/// Byte lengths of the flags, X-coordinate, and Y-coordinate streams in a simple glyph.
pub struct FieldLengths {
    pub flags: u32;
    pub xCoords: u32;
    pub yCoords: u32;

    pub fn total(): u32 {
        return _.flags + _.xCoords + _.yCoords;
    }
}

/// Resolve the byte lengths of the flag, X-coordinate, and Y-coordinate arrays
/// within `simpleGlyph.glyphData()` for `pointsTotal` points.
pub fn resolveCoordsLen(data: []const u8, pointsTotal: u16): FieldLengths! {
    let cursor = FontData.new(data).cursor();
    let flagsLeft: u32 = @as(u32, pointsTotal);
    let xCoordsLen: u32 = 0;
    let yCoordsLen: u32 = 0;

    while (flagsLeft > 0) {
        const rawFlag = try cursor.readU8();
        const flags = SimpleGlyphFlags.fromBits(rawFlag);

        let repeats: u32 = 1;
        if (flags.isRepeat()) {
            const repByte = try cursor.readU8();
            repeats = @as(u32, repByte) + 1;
        }
        if (repeats > flagsLeft) {
            return ReadError.MalformedData;
        }

        if (flags.isXShort()) {
            xCoordsLen += repeats;
        } else if (!flags.isXSameOrPositive()) {
            xCoordsLen += repeats * 2;
        }

        if (flags.isYShort()) {
            yCoordsLen += repeats;
        } else if (!flags.isYSameOrPositive()) {
            yCoordsLen += repeats * 2;
        }

        flagsLeft -= repeats;
    }

    return FieldLengths {
        flags: @as(u32, @intCast(cursor.position())),
        xCoords: xCoordsLen,
        yCoords: yCoordsLen,
    };
}

// ============================================================================
// PointDecoder — Streaming Zero-Allocation Point Iterator for SimpleGlyph
// ============================================================================

/// Streaming iterator over decoded `CurvePoint`s in a `SimpleGlyph`.
pub struct PointDecoder {
    pub flagsCursor: Cursor;
    pub xCursor: Cursor;
    pub yCursor: Cursor;
    pub remainingPoints: usize;
    pub flagRepeats: u16;
    pub curFlags: SimpleGlyphFlags;
    pub curX: i16;
    pub curY: i16;

    pub static fn empty(): PointDecoder {
        return PointDecoder {
            flagsCursor: FontData.EMPTY.cursor(),
            xCursor: FontData.EMPTY.cursor(),
            yCursor: FontData.EMPTY.cursor(),
            remainingPoints: 0,
            flagRepeats: 0,
            curFlags: SimpleGlyphFlags.EMPTY,
            curX: 0,
            curY: 0,
        };
    }

    pub static fn new(flags: []const u8, xCoords: []const u8, yCoords: []const u8, numPoints: usize): PointDecoder {
        return PointDecoder {
            flagsCursor: FontData.new(flags).cursor(),
            xCursor: FontData.new(xCoords).cursor(),
            yCursor: FontData.new(yCoords).cursor(),
            remainingPoints: numPoints,
            flagRepeats: 0,
            curFlags: SimpleGlyphFlags.EMPTY,
            curX: 0,
            curY: 0,
        };
    }

    pub fn remaining(): usize {
        return _.remainingPoints;
    }

    fn advanceFlags(*_): bool {
        if (_.flagRepeats == 0) {
            const rawFlag = _.flagsCursor.readU8() catch return false;
            _.curFlags = SimpleGlyphFlags.fromBits(rawFlag);
            if (_.curFlags.isRepeat()) {
                const rep = _.flagsCursor.readU8() catch 0;
                _.flagRepeats = @as(u16, rep) + 1;
            } else {
                _.flagRepeats = 1;
            }
        }
        _.flagRepeats -= 1;
        return true;
    }

    fn advanceCoords(*_) {
        const xShort = _.curFlags.isXShort();
        const xSameOrPos = _.curFlags.isXSameOrPositive();
        let dx: i16 = 0;
        if (xShort) {
            const b = _.xCursor.readU8() catch 0;
            if (xSameOrPos) {
                dx = @as(i16, b);
            } else {
                dx = -@as(i16, b);
            }
        } else if (!xSameOrPos) {
            dx = _.xCursor.readI16() catch 0;
        }

        const yShort = _.curFlags.isYShort();
        const ySameOrPos = _.curFlags.isYSameOrPositive();
        let dy: i16 = 0;
        if (yShort) {
            const b = _.yCursor.readU8() catch 0;
            if (ySameOrPos) {
                dy = @as(i16, b);
            } else {
                dy = -@as(i16, b);
            }
        } else if (!ySameOrPos) {
            dy = _.yCursor.readI16() catch 0;
        }

        _.curX = _.curX +% dx;
        _.curY = _.curY +% dy;
    }

    /// Decode and return the next `CurvePoint`, or `null` when exhausted.
    pub fn next(*_): CurvePoint? {
        if (_.remainingPoints == 0) return null;
        if (!_.advanceFlags()) {
            _.remainingPoints = 0;
            return null;
        }
        _.advanceCoords();
        _.remainingPoints -= 1;
        return CurvePoint {
            x: _.curX,
            y: _.curY,
            onCurve: _.curFlags.isOnCurve(),
            cubic: _.curFlags.isCubic(),
        };
    }
}

// ============================================================================
// SimpleGlyph
// ============================================================================

/// A simple (contour-based) TrueType glyph from the `glyf` table.
pub struct SimpleGlyph {
    pub data: FontData;
    pub header: GlyphHeader;
    pub endPts: U16Array;
    pub instructionLen: u16;
    pub instructionsOffset: usize;
    pub glyphDataOffset: usize;

    pub static fn empty(): SimpleGlyph {
        return SimpleGlyph {
            data: FontData.EMPTY,
            header: GlyphHeader.EMPTY,
            endPts: U16Array { data: FontData.EMPTY, count: 0 },
            instructionLen: 0,
            instructionsOffset: 0,
            glyphDataOffset: 0,
        };
    }

    /// Parse a `SimpleGlyph` from its raw `FontData` slice.
    pub static fn read(data: FontData): SimpleGlyph! {
        if (data.len() < SIMPLE_GLYPH_MIN_SIZE) {
            return ReadError.OutOfBounds;
        }
        const header = try GlyphHeader.read(data);
        if (header.numberOfContours < 0) {
            return ReadError.MalformedData;
        }
        const nContours: usize = @as(usize, @intCast(header.numberOfContours));
        const endPts = try U16Array.new(data, GLYPH_HEADER_SIZE, nContours);
        const insLenOffset = try checkedAddUsize(GLYPH_HEADER_SIZE, try checkedMulUsize(nContours, 2));
        const insLen = try data.readU16(insLenOffset);
        const insStart = try checkedAddUsize(insLenOffset, 2);
        const glyphDataStart = try checkedAddUsize(insStart, @as(usize, insLen));
        if (glyphDataStart > data.len()) {
            return ReadError.OutOfBounds;
        }
        return SimpleGlyph {
            data: data,
            header: header,
            endPts: endPts,
            instructionLen: insLen,
            instructionsOffset: insStart,
            glyphDataOffset: glyphDataStart,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    pub fn numberOfContours(): i16 {
        return _.header.numberOfContours;
    }

    pub fn contourCount(): usize {
        if (_.header.numberOfContours <= 0) return 0;
        return @as(usize, @intCast(_.header.numberOfContours));
    }

    pub fn xMin(): i16 {
        return _.header.xMin;
    }

    pub fn yMin(): i16 {
        return _.header.yMin;
    }

    pub fn xMax(): i16 {
        return _.header.xMax;
    }

    pub fn yMax(): i16 {
        return _.header.yMax;
    }

    pub fn bbox(): BoundingBoxI32 {
        return _.header.bbox();
    }

    /// Array of point indices for the last point of each contour.
    pub fn endPtsOfContours(): U16Array {
        return _.endPts;
    }

    /// Byte length of the TrueType bytecode instructions.
    pub fn instructionLength(): u16 {
        return _.instructionLen;
    }

    /// Raw slice of TrueType bytecode instructions for this glyph.
    pub fn instructions(): []const u8 {
        if (_.instructionLen == 0) return "";
        const end = _.instructionsOffset + @as(usize, _.instructionLen);
        if (end > _.data.len()) return "";
        return _.data.bytes[_.instructionsOffset..end];
    }

    /// Raw slice containing point flags followed by X and Y coordinate deltas.
    pub fn glyphData(): []const u8 {
        if (_.glyphDataOffset >= _.data.len()) return "";
        return _.data.bytes[_.glyphDataOffset.._.data.len()];
    }

    /// Total number of points across all contours.
    pub fn numPoints(): usize {
        const count = _.endPts.len();
        if (count == 0) return 0;
        const lastEnd = _.endPts.get(count - 1) orelse return 0;
        return @as(usize, lastEnd) + 1;
    }

    /// Returns `true` if the contours in this simple glyph may overlap
    /// (`SimpleGlyphFlags.OVERLAP_SIMPLE` set on the first flag byte).
    pub fn hasOverlappingContours(): bool {
        const gd = _.glyphData();
        if (gd.len == 0) return false;
        return SimpleGlyphFlags.fromBits(gd[0]).isOverlapSimple();
    }

    /// Validate that `endPtsOfContours` is strictly ascending.
    pub fn hasValidContourEndPoints(): bool {
        const count = _.endPts.len();
        if (count == 0) return true;
        let prev: u16 = _.endPts.get(0) orelse return false;
        let i: usize = 1;
        while (i < count) {
            const cur = _.endPts.get(i) orelse return false;
            if (cur <= prev) return false;
            prev = cur;
            i += 1;
        }
        return true;
    }

    /// Return the `[start, end)` point index range for contour `contourIdx`.
    pub fn contourPointRange(contourIdx: usize): ContourRange? {
        if (contourIdx >= _.endPts.len()) return null;
        const endPt = _.endPts.get(contourIdx) orelse return null;
        let startPt: usize = 0;
        if (contourIdx > 0) {
            const prevEnd = _.endPts.get(contourIdx - 1) orelse return null;
            startPt = @as(usize, prevEnd) + 1;
        }
        const endExclusive = @as(usize, endPt) + 1;
        if (startPt > endExclusive) return null;
        return ContourRange { start: startPt, end: endExclusive };
    }

    /// Fast bulk point decoder into caller-provided `points` and `flags` buffers.
    ///
    /// Both `points.len` and `flags.len` must equal `numPoints()`.
    /// On return, `flags` contains only curve type bits (on-curve and cubic),
    /// with all transient markers cleared.
    pub fn readPointsFast(points: *[]PointI32, flags: *[]PointFlags): void! {
        const nPoints = _.numPoints();
        if (points.*.len != nPoints || flags.*.len != nPoints) {
            return ReadError.MalformedData;
        }
        if (nPoints == 0) {
            return;
        }

        const gd = _.glyphData();
        let pos: usize = 0;
        let i: usize = 0;

        // Decode RLE-compressed flag bytes.
        while (i < nPoints) {
            if (pos >= gd.len) {
                return ReadError.OutOfBounds;
            }
            const flagBits = gd[pos];
            pos += 1;
            const flag = SimpleGlyphFlags.fromBits(flagBits);
            if (flag.isRepeat()) {
                if (pos >= gd.len) {
                    return ReadError.OutOfBounds;
                }
                const repByte = gd[pos];
                pos += 1;
                let count: usize = @as(usize, repByte) + 1;
                const rem = nPoints - i;
                if (count > rem) {
                    count = rem;
                }
                let j: usize = 0;
                while (j < count) {
                    flags.*[i + j] = PointFlags.fromRawBits(flagBits);
                    j += 1;
                }
                i += count;
            } else {
                flags.*[i] = PointFlags.fromRawBits(flagBits);
                i += 1;
            }
        }

        // Decode X coordinates.
        let x: i32 = 0;
        i = 0;
        while (i < nPoints) {
            const flag = SimpleGlyphFlags.fromBits(flags.*[i].bits);
            let delta: i32 = 0;
            if (flag.isXShort()) {
                if (pos >= gd.len) return ReadError.OutOfBounds;
                delta = @as(i32, gd[pos]);
                pos += 1;
                if (!flag.isXSameOrPositive()) {
                    delta = -delta;
                }
            } else if (!flag.isXSameOrPositive()) {
                if (pos + 2 > gd.len) return ReadError.OutOfBounds;
                delta = @as(i32, readBeI16([gd[pos], gd[pos + 1]]));
                pos += 2;
            }
            x = x +% delta;
            points.*[i].x = x;
            i += 1;
        }

        // Decode Y coordinates and mask flags down to curve bits.
        let y: i32 = 0;
        i = 0;
        while (i < nPoints) {
            const flag = SimpleGlyphFlags.fromBits(flags.*[i].bits);
            let delta: i32 = 0;
            if (flag.isYShort()) {
                if (pos >= gd.len) return ReadError.OutOfBounds;
                delta = @as(i32, gd[pos]);
                pos += 1;
                if (!flag.isYSameOrPositive()) {
                    delta = -delta;
                }
            } else if (!flag.isYSameOrPositive()) {
                if (pos + 2 > gd.len) return ReadError.OutOfBounds;
                delta = @as(i32, readBeI16([gd[pos], gd[pos + 1]]));
                pos += 2;
            }
            y = y +% delta;
            points.*[i].y = y;
            flags.*[i].bits &= PointFlags.CURVE_MASK;
            i += 1;
        }
    }

    /// Fast bulk point decoder into caller-provided `CurvePoint` buffer.
    pub fn readCurvePointsFast(out: *[]CurvePoint): void! {
        const nPoints = _.numPoints();
        if (out.*.len != nPoints) {
            return ReadError.MalformedData;
        }
        if (nPoints == 0) {
            return;
        }
        const gd = _.glyphData();
        let decoder = _.pointDecoder() orelse return ReadError.MalformedData;
        * = gd;
        let i: usize = 0;
        while (i < nPoints) {
            const pt = decoder.next() orelse return ReadError.OutOfBounds;
            out.*[i] = pt;
            i += 1;
        }
    }

    /// Create a streaming `PointDecoder` for this simple glyph.
    pub fn pointDecoder(): PointDecoder? {
        const nPoints = _.numPoints();
        if (nPoints == 0) {
            return PointDecoder.empty();
        }
        if (nPoints > 0xFFFF) {
            return null;
        }
        const gd = _.glyphData();
        const lens = resolveCoordsLen(gd, @as(u16, @intCast(nPoints))) catch return null;
        const totalLen: usize = @as(usize, lens.total());
        if (gd.len < totalLen) {
            return null;
        }
        const flagsEnd: usize = @as(usize, lens.flags);
        const xEnd: usize = flagsEnd + @as(usize, lens.xCoords);
        const yEnd: usize = xEnd + @as(usize, lens.yCoords);
        return PointDecoder.new(
            gd[0..flagsEnd],
            gd[flagsEnd..xEnd],
            gd[xEnd..yEnd],
            nPoints,
        );
    }

    /// Compute the actual tight bounding box by decoding all points.
    pub fn computeActualBbox(): BoundingBoxI32? {
        let decIter = _.pointDecoder() orelse return null;
        const first = decIter.next() orelse return null;
        let minX: i32 = @as(i32, first.x);
        let minY: i32 = @as(i32, first.y);
        let maxX: i32 = minX;
        let maxY: i32 = minY;
        while (pt := decIter.next()) {
            const px: i32 = @as(i32, pt.x);
            const py: i32 = @as(i32, pt.y);
            if (px < minX) minX = px;
            if (px > maxX) maxX = px;
            if (py < minY) minY = py;
            if (py > maxY) maxY = py;
        }
        return BoundingBoxI32.new(minX, minY, maxX, maxY);
    }

    /// Decode all points and flags into newly allocated slices owned by `allocator`.
    pub fn readPointsAlloc(allocator: std.mem.Allocator): DecodedSimplePoints! {
        const nPoints = _.numPoints();
        let points = allocator.alloc(PointI32, nPoints) catch return ReadError.OutOfMemory;
        errdefer allocator.free(points);
        let flags = allocator.alloc(PointFlags, nPoints) catch return ReadError.OutOfMemory;
        errdefer allocator.free(flags);
        try _.readPointsFast(&points, &flags);
        return DecodedSimplePoints { points: points, flags: flags };
    }
}

/// Inclusive-start, exclusive-end point index range for a single contour.
pub struct ContourRange {
    pub start: usize;
    pub end: usize;

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// Owned pair of decoded points and flags returned by `SimpleGlyph.readPointsAlloc`.
pub struct DecodedSimplePoints {
    pub points: []PointI32;
    pub flags: []PointFlags;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        allocator.free(_.points);
        allocator.free(_.flags);
    }
}

// ============================================================================
// CompositeGlyphFlags, ComponentAnchor, ComponentTransform & Component
// ============================================================================

/// Flags for a component record in a TrueType `CompositeGlyph`.
pub struct CompositeGlyphFlags {
    pub bits: u16;

    /// Bit 0 (0x0001): Arguments 1 and 2 are 16-bit words; otherwise 8-bit bytes.
    pub const ARG_1_AND_2_ARE_WORDS: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0001 };
    /// Bit 1 (0x0002): Arguments are signed xy offsets; otherwise unsigned point indices.
    pub const ARGS_ARE_XY_VALUES: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0002 };
    /// Bit 2 (0x0004): Round xy offsets to the nearest grid line.
    pub const ROUND_XY_TO_GRID: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0004 };
    /// Bit 3 (0x0008): Uniform F2Dot14 scale factor follows.
    pub const WE_HAVE_A_SCALE: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0008 };
    /// Bit 5 (0x0020): At least one more component follows this one.
    pub const MORE_COMPONENTS: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0020 };
    /// Bit 6 (0x0040): Separate X and Y F2Dot14 scale factors follow.
    pub const WE_HAVE_AN_X_AND_Y_SCALE: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0040 };
    /// Bit 7 (0x0080): Full 2x2 F2Dot14 transformation matrix follows.
    pub const WE_HAVE_A_TWO_BY_TWO: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0080 };
    /// Bit 8 (0x0100): Instructions for the composite glyph follow the last component.
    pub const WE_HAVE_INSTRUCTIONS: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0100 };
    /// Bit 9 (0x0200): Use metrics from this component for the compound glyph.
    pub const USE_MY_METRICS: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0200 };
    /// Bit 10 (0x0400): Components of the compound glyph overlap.
    pub const OVERLAP_COMPOUND: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0400 };
    /// Bit 11 (0x0800): Composite is designed to have the component offset scaled.
    pub const SCALED_COMPONENT_OFFSET: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0800 };
    /// Bit 12 (0x1000): Composite is designed not to have the component offset scaled.
    pub const UNSCALED_COMPONENT_OFFSET: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x1000 };
    /// Bit 13 (0x2000): Glyph index is 24-bit instead of 16-bit (beyond-64k extension).
    pub const GID_IS_24_BIT: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x2000 };

    pub const EMPTY: CompositeGlyphFlags = CompositeGlyphFlags { bits: 0x0000 };

    pub static fn empty(): CompositeGlyphFlags {
        return CompositeGlyphFlags { bits: 0 };
    }

    pub static fn fromBits(bits: u16): CompositeGlyphFlags {
        return CompositeGlyphFlags { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn contains(other: CompositeGlyphFlags): bool {
        return (_.bits & other.bits) == other.bits;
    }

    pub fn intersects(other: CompositeGlyphFlags): bool {
        return (_.bits & other.bits) != 0;
    }

    pub fn unionWith(other: CompositeGlyphFlags): CompositeGlyphFlags {
        return CompositeGlyphFlags { bits: _.bits | other.bits };
    }

    pub fn argsAreWords(): bool {
        return (_.bits & 0x0001) != 0;
    }

    pub fn argsAreXyValues(): bool {
        return (_.bits & 0x0002) != 0;
    }

    pub fn roundXyToGrid(): bool {
        return (_.bits & 0x0004) != 0;
    }

    pub fn hasScale(): bool {
        return (_.bits & 0x0008) != 0;
    }

    pub fn hasMoreComponents(): bool {
        return (_.bits & 0x0020) != 0;
    }

    pub fn hasXyScale(): bool {
        return (_.bits & 0x0040) != 0;
    }

    pub fn hasTwoByTwo(): bool {
        return (_.bits & 0x0080) != 0;
    }

    pub fn hasInstructions(): bool {
        return (_.bits & 0x0100) != 0;
    }

    pub fn useMyMetrics(): bool {
        return (_.bits & 0x0200) != 0;
    }

    pub fn isOverlapCompound(): bool {
        return (_.bits & 0x0400) != 0;
    }

    pub fn scaledComponentOffset(): bool {
        return (_.bits & 0x0800) != 0;
    }

    pub fn unscaledComponentOffset(): bool {
        return (_.bits & 0x1000) != 0;
    }

    pub fn isGid24Bit(): bool {
        return (_.bits & 0x2000) != 0;
    }

    /// Number of bytes occupied by the argument fields for this component.
    pub fn argsByteLen(): usize {
        if (_.argsAreWords()) return 4;
        return 2;
    }

    /// Number of bytes occupied by the transform fields for this component.
    pub fn transformByteLen(): usize {
        if (_.hasScale()) return 2;
        if (_.hasXyScale()) return 4;
        if (_.hasTwoByTwo()) return 8;
        return 0;
    }

    pub fn eql(other: CompositeGlyphFlags): bool {
        return _.bits == other.bits;
    }
}

/// Discriminant for `ComponentAnchor`.
pub enum ComponentAnchorKind {
    /// Placement by signed `(x, y)` offset in FUnits.
    Offset,
    /// Placement by matching a point on the base glyph to a point on the component.
    Point,
}

/// Anchor placement specification for a composite glyph component.
pub struct ComponentAnchor {
    pub kind: ComponentAnchorKind;
    /// Signed X offset (valid when `kind == Offset`).
    pub x: i16;
    /// Signed Y offset (valid when `kind == Offset`).
    pub y: i16;
    /// Point index on the parent/compound glyph (valid when `kind == Point`).
    pub base: u16;
    /// Point index on the referenced component glyph (valid when `kind == Point`).
    pub component: u16;

    pub static fn offset(x: i16, y: i16): ComponentAnchor {
        return ComponentAnchor {
            kind: ComponentAnchorKind.Offset,
            x: x,
            y: y,
            base: 0,
            component: 0,
        };
    }

    pub static fn point(base: u16, component: u16): ComponentAnchor {
        return ComponentAnchor {
            kind: ComponentAnchorKind.Point,
            x: 0,
            y: 0,
            base: base,
            component: component,
        };
    }

    pub fn isOffset(): bool {
        return _.kind == ComponentAnchorKind.Offset;
    }

    pub fn isPoint(): bool {
        return _.kind == ComponentAnchorKind.Point;
    }

    pub fn eql(other: ComponentAnchor): bool {
        if (_.kind != other.kind) return false;
        if (_.kind == ComponentAnchorKind.Offset) {
            return _.x == other.x && _.y == other.y;
        }
        return _.base == other.base && _.component == other.component;
    }
}

/// 2x2 linear transformation matrix for a composite glyph component in `F2Dot14`.
pub struct ComponentTransform {
    /// X scale factor.
    pub xx: F2Dot14;
    /// YX skew factor (scale01).
    pub yx: F2Dot14;
    /// XY skew factor (scale10).
    pub xy: F2Dot14;
    /// Y scale factor.
    pub yy: F2Dot14;

    pub const IDENTITY: ComponentTransform = ComponentTransform {
        xx: F2Dot14.ONE,
        yx: F2Dot14.ZERO,
        xy: F2Dot14.ZERO,
        yy: F2Dot14.ONE,
    };

    pub static fn identity(): ComponentTransform {
        return IDENTITY;
    }

    pub static fn uniformScale(scale: F2Dot14): ComponentTransform {
        return ComponentTransform {
            xx: scale,
            yx: F2Dot14.ZERO,
            xy: F2Dot14.ZERO,
            yy: scale,
        };
    }

    pub static fn xyScale(sx: F2Dot14, sy: F2Dot14): ComponentTransform {
        return ComponentTransform {
            xx: sx,
            yx: F2Dot14.ZERO,
            xy: F2Dot14.ZERO,
            yy: sy,
        };
    }

    pub static fn new(xx: F2Dot14, yx: F2Dot14, xy: F2Dot14, yy: F2Dot14): ComponentTransform {
        return ComponentTransform { xx: xx, yx: yx, xy: xy, yy: yy };
    }

    pub fn isIdentity(): bool {
        return _.xx.eql(F2Dot14.ONE) &&
            _.yx.eql(F2Dot14.ZERO) &&
            _.xy.eql(F2Dot14.ZERO) &&
            _.yy.eql(F2Dot14.ONE);
    }

    /// Apply this 2x2 matrix to an integer point `(px, py)` using `f32` precision.
    pub fn transformPointF32(px: f32, py: f32): [2]f32 {
        const nx = px * _.xx.toF32() + py * _.xy.toF32();
        const ny = px * _.yx.toF32() + py * _.yy.toF32();
        return [nx, ny];
    }

    /// Apply this 2x2 matrix to a `PointI32` with rounding to nearest integer.
    pub fn transformPointI32(pt: PointI32): PointI32 {
        const rx: i64 = @as(i64, pt.x) * @as(i64, _.xx.bits) + @as(i64, pt.y) * @as(i64, _.xy.bits);
        const ry: i64 = @as(i64, pt.x) * @as(i64, _.yx.bits) + @as(i64, pt.y) * @as(i64, _.yy.bits);
        const nx: i32 = @as(i32, @truncate((rx + 8192) >> 14));
        const ny: i32 = @as(i32, @truncate((ry + 8192) >> 14));
        return PointI32.new(nx, ny);
    }

    /// Compute the Apple/OpenType scale factor used when `SCALED_COMPONENT_OFFSET` is set.
    ///
    /// Returns `[m, n]` per the OpenType `glyf` specification.
    pub fn scaleFactors(): [2]f32 {
        const a = _.xx.toF32();
        const b = _.yx.toF32();
        const c = _.xy.toF32();
        const d = _.yy.toF32();
        const absA = if (a < 0.0) -a else a;
        const absB = if (b < 0.0) -b else b;
        const absC = if (c < 0.0) -c else c;
        const absD = if (d < 0.0) -d else d;
        const m0 = if (absA > absB) absA else absB;
        const n0 = if (absC > absD) absC else absD;
        const diff1 = if (absA > absC) absA - absC else absC - absA;
        const diff2 = if (absB > absD) absB - absD else absD - absB;
        const m: f32 = if (diff1 <= (33.0 / 65536.0)) m0 * 2.0 else m0;
        const n: f32 = if (diff2 <= (33.0 / 65536.0)) n0 * 2.0 else n0;
        return [m, n];
    }

    pub fn eql(other: ComponentTransform): bool {
        return _.xx.eql(other.xx) && _.yx.eql(other.yx) &&
            _.xy.eql(other.xy) && _.yy.eql(other.yy);
    }
}

/// A single component reference inside a `CompositeGlyph`.
pub struct Component {
    pub flags: CompositeGlyphFlags;
    pub glyph: GlyphId;
    pub anchor: ComponentAnchor;
    pub transform: ComponentTransform;

    pub fn eql(other: Component): bool {
        return _.flags.eql(other.flags) &&
            _.glyph.eql(other.glyph) &&
            _.anchor.eql(other.anchor) &&
            _.transform.eql(other.transform);
    }
}

/// Lightweight `(GlyphId, CompositeGlyphFlags)` pair for fast component scanning.
pub struct ComponentGlyphIdFlags {
    pub glyph: GlyphId;
    pub flags: CompositeGlyphFlags;
}

/// Result of `CompositeGlyph.countAndInstructions()`.
pub struct CompositeCountAndInstructions {
    pub count: usize;
    pub instructions: ([]const u8)?;
}

fn readComponentGlyphId(cursor: *Cursor, flags: CompositeGlyphFlags): GlyphId? {
    if (flags.isGid24Bit()) {
        const g24 = cursor.readGlyphId24() catch return null;
        return g24.toGlyphId();
    }
    const g16 = cursor.readGlyphId16() catch return null;
    return g16.toGlyphId();
}

/// Iterator over full `Component` records in a `CompositeGlyph`.
pub struct ComponentIter {
    pub curFlags: CompositeGlyphFlags;
    pub done: bool;
    pub cursor: Cursor;

    pub static fn new(componentData: []const u8): ComponentIter {
        return ComponentIter {
            curFlags: CompositeGlyphFlags.EMPTY,
            done: componentData.len == 0,
            cursor: FontData.new(componentData).cursor(),
        };
    }

    pub fn next(*_): Component? {
        if (_.done) return null;
        const rawFlags = _.cursor.readU16() catch {
            _.done = true;
            return null;
        };
        const flags = CompositeGlyphFlags.fromBits(rawFlags);
        _.curFlags = flags;

        const glyph = readComponentGlyphId(&_.cursor, flags) orelse {
            _.done = true;
            return null;
        };

        let anchor = ComponentAnchor.offset(0, 0);
        if (flags.argsAreXyValues()) {
            if (flags.argsAreWords()) {
                const x = _.cursor.readI16() catch {
                    _.done = true;
                    return null;
                };
                const y = _.cursor.readI16() catch {
                    _.done = true;
                    return null;
                };
                anchor = ComponentAnchor.offset(x, y);
            } else {
                const x = _.cursor.readI8() catch {
                    _.done = true;
                    return null;
                };
                const y = _.cursor.readI8() catch {
                    _.done = true;
                    return null;
                };
                anchor = ComponentAnchor.offset(@as(i16, x), @as(i16, y));
            }
        } else {
            if (flags.argsAreWords()) {
                const base = _.cursor.readU16() catch {
                    _.done = true;
                    return null;
                };
                const comp = _.cursor.readU16() catch {
                    _.done = true;
                    return null;
                };
                anchor = ComponentAnchor.point(base, comp);
            } else {
                const base = _.cursor.readU8() catch {
                    _.done = true;
                    return null;
                };
                const comp = _.cursor.readU8() catch {
                    _.done = true;
                    return null;
                };
                anchor = ComponentAnchor.point(@as(u16, base), @as(u16, comp));
            }
        }

        let transform = ComponentTransform.identity();
        if (flags.hasScale()) {
            const s = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
            transform.xx = s;
            transform.yy = s;
        } else if (flags.hasXyScale()) {
            transform.xx = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
            transform.yy = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
        } else if (flags.hasTwoByTwo()) {
            transform.xx = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
            transform.yx = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
            transform.xy = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
            transform.yy = _.cursor.readF2Dot14() catch {
                _.done = true;
                return null;
            };
        }

        _.done = !flags.hasMoreComponents();
        return Component {
            flags: flags,
            glyph: glyph,
            anchor: anchor,
            transform: transform,
        };
    }
}

/// Fast iterator yielding only `(GlyphId, CompositeGlyphFlags)` without decoding
/// anchor/transform values.
pub struct ComponentGlyphIdFlagsIter {
    pub curFlags: CompositeGlyphFlags;
    pub done: bool;
    pub cursor: Cursor;

    pub static fn new(componentData: []const u8): ComponentGlyphIdFlagsIter {
        return ComponentGlyphIdFlagsIter {
            curFlags: CompositeGlyphFlags.EMPTY,
            done: componentData.len == 0,
            cursor: FontData.new(componentData).cursor(),
        };
    }

    pub fn next(*_): ComponentGlyphIdFlags? {
        if (_.done) return null;
        const rawFlags = _.cursor.readU16() catch {
            _.done = true;
            return null;
        };
        const flags = CompositeGlyphFlags.fromBits(rawFlags);
        _.curFlags = flags;

        const glyph = readComponentGlyphId(&_.cursor, flags) orelse {
            _.done = true;
            return null;
        };

        const skipBytes = flags.argsByteLen() + flags.transformByteLen();
        _.cursor.advance(skipBytes) catch {
            _.done = true;
            return null;
        };

        _.done = !flags.hasMoreComponents();
        return ComponentGlyphIdFlags {
            glyph: glyph,
            flags: flags,
        };
    }
}

// ============================================================================
// CompositeGlyph
// ============================================================================

/// A composite TrueType glyph referencing one or more component glyphs.
pub struct CompositeGlyph {
    pub data: FontData;
    pub header: GlyphHeader;

    pub static fn empty(): CompositeGlyph {
        return CompositeGlyph {
            data: FontData.EMPTY,
            header: GlyphHeader.EMPTY,
        };
    }

    /// Parse a `CompositeGlyph` from its raw `FontData` slice.
    pub static fn read(data: FontData): CompositeGlyph! {
        if (data.len() < COMPOSITE_GLYPH_MIN_SIZE) {
            return ReadError.OutOfBounds;
        }
        const header = try GlyphHeader.read(data);
        if (header.numberOfContours >= 0) {
            return ReadError.MalformedData;
        }
        return CompositeGlyph {
            data: data,
            header: header,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    pub fn numberOfContours(): i16 {
        return _.header.numberOfContours;
    }

    pub fn xMin(): i16 {
        return _.header.xMin;
    }

    pub fn yMin(): i16 {
        return _.header.yMin;
    }

    pub fn xMax(): i16 {
        return _.header.xMax;
    }

    pub fn yMax(): i16 {
        return _.header.yMax;
    }

    pub fn bbox(): BoundingBoxI32 {
        return _.header.bbox();
    }

    /// Raw component record bytes starting immediately after the 10-byte glyph header.
    pub fn componentData(): []const u8 {
        if (_.data.len() <= GLYPH_HEADER_SIZE) return "";
        return _.data.bytes[GLYPH_HEADER_SIZE.._.data.len()];
    }

    /// Create an iterator over all `Component` records.
    pub fn components(): ComponentIter {
        return ComponentIter.new(_.componentData());
    }

    /// Create a fast iterator over `(GlyphId, CompositeGlyphFlags)` pairs.
    pub fn componentGlyphsAndFlags(): ComponentGlyphIdFlagsIter {
        return ComponentGlyphIdFlagsIter.new(_.componentData());
    }

    /// Count components and extract trailing TrueType instructions in a single pass.
    pub fn countAndInstructions(): CompositeCountAndInstructions {
        let iter = _.componentGlyphsAndFlags();
        let count: usize = 0;
        let hasIns: bool = false;
        while (item := iter.next()) {
            count += 1;
            if (item.flags.hasInstructions()) {
                hasIns = true;
            }
        }
        if (!hasIns) {
            return CompositeCountAndInstructions { count: count, instructions: null };
        }
        const insLen = iter.cursor.readU16() catch {
            return CompositeCountAndInstructions { count: count, instructions: null };
        };
        const insBytes = iter.cursor.readBytes(@as(usize, insLen)) catch {
            return CompositeCountAndInstructions { count: count, instructions: null };
        };
        return CompositeCountAndInstructions {
            count: count,
            instructions: insBytes,
        };
    }

    /// Return the trailing TrueType interpreter instructions, if present.
    pub fn instructions(): ([]const u8)? {
        return _.countAndInstructions().instructions;
    }

    /// Return the total number of components in this composite glyph.
    pub fn componentCount(): usize {
        return _.countAndInstructions().count;
    }

    /// Return `true` if any component sets `OVERLAP_COMPOUND`.
    pub fn hasOverlappingComponents(): bool {
        let iter = _.componentGlyphsAndFlags();
        while (item := iter.next()) {
            if (item.flags.isOverlapCompound()) return true;
        }
        return false;
    }

    /// Return the `GlyphId` of the component with `USE_MY_METRICS` set, if any.
    pub fn metricsComponentGlyph(): GlyphId? {
        let iter = _.componentGlyphsAndFlags();
        while (item := iter.next()) {
            if (item.flags.useMyMetrics()) return item.glyph;
        }
        return null;
    }
}

// ============================================================================
// Contour Outline Segment Decomposition (Quadratic & Cubic TrueType Curves)
// ============================================================================

/// Kind of drawing command produced when decomposing a TrueType contour.
pub enum OutlineSegmentKind {
    MoveTo,
    LineTo,
    QuadTo,
    CurveTo,
    Close,
}

/// A single vector path segment emitted when decomposing a TrueType contour.
pub struct OutlineSegment {
    pub kind: OutlineSegmentKind;
    pub x0: f32;
    pub y0: f32;
    pub x1: f32;
    pub y1: f32;
    pub x2: f32;
    pub y2: f32;

    pub static fn moveTo(x: f32, y: f32): OutlineSegment {
        return OutlineSegment {
            kind: OutlineSegmentKind.MoveTo,
            x0: x,
            y0: y,
            x1: 0.0,
            y1: 0.0,
            x2: 0.0,
            y2: 0.0,
        };
    }

    pub static fn lineTo(x: f32, y: f32): OutlineSegment {
        return OutlineSegment {
            kind: OutlineSegmentKind.LineTo,
            x0: x,
            y0: y,
            x1: 0.0,
            y1: 0.0,
            x2: 0.0,
            y2: 0.0,
        };
    }

    pub static fn quadTo(cx: f32, cy: f32, x: f32, y: f32): OutlineSegment {
        return OutlineSegment {
            kind: OutlineSegmentKind.QuadTo,
            x0: cx,
            y0: cy,
            x1: x,
            y1: y,
            x2: 0.0,
            y2: 0.0,
        };
    }

    pub static fn curveTo(cx0: f32, cy0: f32, cx1: f32, cy1: f32, x: f32, y: f32): OutlineSegment {
        return OutlineSegment {
            kind: OutlineSegmentKind.CurveTo,
            x0: cx0,
            y0: cy0,
            x1: cx1,
            y1: cy1,
            x2: x,
            y2: y,
        };
    }

    pub static fn close(): OutlineSegment {
        return OutlineSegment {
            kind: OutlineSegmentKind.Close,
            x0: 0.0,
            y0: 0.0,
            x1: 0.0,
            y1: 0.0,
            x2: 0.0,
            y2: 0.0,
        };
    }
}

/// Decompose a single TrueType contour (points + flags) into vector path segments
/// (`MoveTo`, `LineTo`, `QuadTo`, `CurveTo`, `Close`) appended to `out`.
///
/// Implements the standard TrueType implied on-curve midpoint rule for
/// consecutive off-curve quadratic control points, as well as the OpenType
/// cubic Bezier (`PointFlags.isOffCurveCubic()`) extension.
pub fn contourToSegments(
    allocator: std.mem.Allocator,
    points: []const PointI32,
    flags: []const PointFlags,
    out: *std.ArrayList(OutlineSegment),
): void! {
    const n = points.len;
    if (n == 0 || flags.len != n) {
        return;
    }

    // Determine starting on-curve point and starting iteration index.
    let startX: f32 = 0.0;
    let startY: f32 = 0.0;
    let firstIdx: usize = 0;

    if (flags[0].isOnCurve()) {
        startX = @as(f32, @floatFromInt(points[0].x));
        startY = @as(f32, @floatFromInt(points[0].y));
        firstIdx = 1;
    } else if (flags[n - 1].isOnCurve()) {
        startX = @as(f32, @floatFromInt(points[n - 1].x));
        startY = @as(f32, @floatFromInt(points[n - 1].y));
        firstIdx = 0;
    } else {
        // Both first and last points are off-curve: implied midpoint between last and first.
        startX = (@as(f32, @floatFromInt(points[n - 1].x)) + @as(f32, @floatFromInt(points[0].x))) * 0.5;
        startY = (@as(f32, @floatFromInt(points[n - 1].y)) + @as(f32, @floatFromInt(points[0].y))) * 0.5;
        firstIdx = 0;
    }

    out.append(allocator, OutlineSegment.moveTo(startX, startY)) catch return ReadError.OutOfMemory;

    let hasQuadCtrl: bool = false;
    let qx: f32 = 0.0;
    let qy: f32 = 0.0;

    let cubicCount: u8 = 0;
    let c0x: f32 = 0.0;
    let c0y: f32 = 0.0;
    let c1x: f32 = 0.0;
    let c1y: f32 = 0.0;

    let limit: usize = if (flags[0].isOnCurve()) n else if (flags[n - 1].isOnCurve()) n - 1 else n;
    let i: usize = firstIdx;

    while (i < limit) {
        const px = @as(f32, @floatFromInt(points[i].x));
        const py = @as(f32, @floatFromInt(points[i].y));
        const fl = flags[i];

        if (fl.isOnCurve()) {
            if (cubicCount == 2) {
                out.append(allocator, OutlineSegment.curveTo(c0x, c0y, c1x, c1y, px, py)) catch return ReadError.OutOfMemory;
                cubicCount = 0;
            } else if (cubicCount == 1) {
                out.append(allocator, OutlineSegment.quadTo(c0x, c0y, px, py)) catch return ReadError.OutOfMemory;
                cubicCount = 0;
            } else if (hasQuadCtrl) {
                out.append(allocator, OutlineSegment.quadTo(qx, qy, px, py)) catch return ReadError.OutOfMemory;
                hasQuadCtrl = false;
            } else {
                out.append(allocator, OutlineSegment.lineTo(px, py)) catch return ReadError.OutOfMemory;
            }
        } else if (fl.isOffCurveCubic()) {
            if (hasQuadCtrl) {
                // Flush pending quad control before cubic.
                const mx = (qx + px) * 0.5;
                const my = (qy + py) * 0.5;
                out.append(allocator, OutlineSegment.quadTo(qx, qy, mx, my)) catch return ReadError.OutOfMemory;
                hasQuadCtrl = false;
            }
            if (cubicCount == 0) {
                c0x = px;
                c0y = py;
                cubicCount = 1;
            } else if (cubicCount == 1) {
                c1x = px;
                c1y = py;
                cubicCount = 2;
            } else {
                // Implied on-curve midpoint between consecutive cubic control points.
                const mx = (c1x + px) * 0.5;
                const my = (c1y + py) * 0.5;
                out.append(allocator, OutlineSegment.curveTo(c0x, c0y, c1x, c1y, mx, my)) catch return ReadError.OutOfMemory;
                c0x = px;
                c0y = py;
                cubicCount = 1;
            }
        } else {
            // Off-curve quadratic control point.
            if (cubicCount == 2) {
                const mx = (c1x + px) * 0.5;
                const my = (c1y + py) * 0.5;
                out.append(allocator, OutlineSegment.curveTo(c0x, c0y, c1x, c1y, mx, my)) catch return ReadError.OutOfMemory;
                cubicCount = 0;
                qx = px;
                qy = py;
                hasQuadCtrl = true;
            } else if (hasQuadCtrl) {
                const mx = (qx + px) * 0.5;
                const my = (qy + py) * 0.5;
                out.append(allocator, OutlineSegment.quadTo(qx, qy, mx, my)) catch return ReadError.OutOfMemory;
                qx = px;
                qy = py;
            } else {
                qx = px;
                qy = py;
                hasQuadCtrl = true;
            }
        }

        i += 1;
    }

    // Close the contour back to `(startX, startY)`.
    if (cubicCount == 2) {
        out.append(allocator, OutlineSegment.curveTo(c0x, c0y, c1x, c1y, startX, startY)) catch return ReadError.OutOfMemory;
    } else if (cubicCount == 1) {
        out.append(allocator, OutlineSegment.quadTo(c0x, c0y, startX, startY)) catch return ReadError.OutOfMemory;
    } else if (hasQuadCtrl) {
        out.append(allocator, OutlineSegment.quadTo(qx, qy, startX, startY)) catch return ReadError.OutOfMemory;
    }

    out.append(allocator, OutlineSegment.close()) catch return ReadError.OutOfMemory;
}

/// Decompose all contours of a `SimpleGlyph` into `OutlineSegment`s.
pub fn simpleGlyphToSegments(
    allocator: std.mem.Allocator,
    glyph: SimpleGlyph,
    out: *std.ArrayList(OutlineSegment),
): void! {
    const nContours = glyph.contourCount();
    if (nContours == 0) return;

    let decoded = try glyph.readPointsAlloc(allocator);
    defer decoded.deinit(allocator);

    let c: usize = 0;
    while (c < nContours) {
        const range = glyph.contourPointRange(c) orelse return ReadError.MalformedData;
        if (range.end > decoded.points.len) return ReadError.MalformedData;
        if (!range.isEmpty()) {
            try contourToSegments(
                allocator,
                decoded.points[range.start..range.end],
                decoded.flags[range.start..range.end],
                out,
            );
        }
        c += 1;
    }
}

/// Helper for computing the 4 TrueType phantom points of a glyph.
pub struct PhantomPoints {
    /// Left side bearing point `(xMin - lsb, 0)`.
    pub left: PointI32;
    /// Right side bearing point `(left.x + advanceWidth, 0)`.
    pub right: PointI32;
    /// Top side bearing point `(0, yMax + tsb)`.
    pub top: PointI32;
    /// Bottom side bearing point `(0, top.y - advanceHeight)`.
    pub bottom: PointI32;

    pub static fn compute(
        xMin: i16,
        yMax: i16,
        lsb: i16,
        advanceWidth: u16,
        tsb: i16,
        advanceHeight: u16,
    ): PhantomPoints {
        const lx: i32 = @as(i32, xMin) - @as(i32, lsb);
        const rx: i32 = lx + @as(i32, advanceWidth);
        const ty: i32 = @as(i32, yMax) + @as(i32, tsb);
        const by: i32 = ty - @as(i32, advanceHeight);
        return PhantomPoints {
            left: PointI32.new(lx, 0),
            right: PointI32.new(rx, 0),
            top: PointI32.new(0, ty),
            bottom: PointI32.new(0, by),
        };
    }

    pub fn toArray(): [4]PointI32 {
        return [_.left, _.right, _.top, _.bottom];
    }
}
