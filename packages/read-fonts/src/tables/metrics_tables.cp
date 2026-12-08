// OpenType horizontal, vertical, and CVT variation metrics tables:
// `hhea`, `hmtx`, `vhea`, `vmtx`, `VORG`, and `cvar`.
//
// Ported from `read_fonts::tables::{hhea, hmtx, vhea, vmtx, vorg, cvar}`
// (crates.io/read-fonts@0.47.0).

const std = @import("std");
import {
    FontData,
    Cursor,
    ReadError,
    U16Array,
    I16Array,
    U32Array,
    GlyphId16Array,
    Offset16Array,
    Offset32Array,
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
    LongDateTime,
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
} from "../../../font-types/src/index.cp";

// ============================================================================
// Shared `LongMetric` Record (`hmtx` / `vmtx`)
// ============================================================================

/// A 4-byte paired advance width/height and left/top side bearing record
/// shared by `hmtx` (`longHorMetric`) and `vmtx` (`longVerMetric`).
pub struct LongMetric {
    /// Advance width (`hmtx`) or advance height (`vmtx`) in font design units.
    pub advance: u16;
    /// Left side bearing (`hmtx`) or top side bearing (`vmtx`) in font design units.
    pub sideBearing: i16;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn new(adv: u16, sb: i16): LongMetric {
        return LongMetric {
            advance: adv,
            sideBearing: sb,
        };
    }

    pub static fn readAt(data: FontData, offset: usize): LongMetric! {
        const adv = try data.readU16(offset);
        const sb = try data.readI16(offset + 2);
        return LongMetric {
            advance: adv,
            sideBearing: sb,
        };
    }

    pub fn eql(other: LongMetric): bool {
        return _.advance == other.advance && _.sideBearing == other.sideBearing;
    }
}

/// Zero-copy view over a contiguous big-endian array of `LongMetric` records.
pub struct LongMetricArray {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): LongMetricArray! {
        const byteLen = try checkedMulUsize(count, LongMetric.RAW_BYTE_LEN);
        const sub = try data.readSubData(offset, byteLen);
        return LongMetricArray { data: sub, count: count };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): LongMetric? {
        if (index >= _.count) return null;
        return LongMetric.readAt(_.data, index * LongMetric.RAW_BYTE_LEN) catch return null;
    }

    pub fn last(): LongMetric? {
        if (_.count == 0) return null;
        return _.get(_.count - 1);
    }

    pub fn iter(): LongMetricIter {
        return LongMetricIter { arr: _, index: 0 };
    }
}

/// Iterator over a `LongMetricArray`.
pub struct LongMetricIter {
    pub arr: LongMetricArray;
    pub index: usize;

    pub fn next(*_): LongMetric? {
        const item = _.arr.get(_.index) orelse return null;
        _.index += 1;
        return item;
    }
}

// ============================================================================
// `hhea` — Horizontal Header Table
// ============================================================================

/// Fixed byte length of the `hhea` table (36 bytes).
pub const HHEA_BYTE_LEN: usize = 36;

/// The OpenType [`hhea`](https://learn.microsoft.com/en-us/typography/opentype/spec/hhea) table.
///
/// Contains global horizontal layout metrics (ascender, descender, line gap,
/// caret slope/offset, and `numberOfHMetrics`).
pub struct Hhea {
    pub data: FontData;

    pub const VERSION_OFFSET: usize = 0;
    pub const ASCENDER_OFFSET: usize = 4;
    pub const DESCENDER_OFFSET: usize = 6;
    pub const LINE_GAP_OFFSET: usize = 8;
    pub const ADVANCE_WIDTH_MAX_OFFSET: usize = 10;
    pub const MIN_LEFT_SIDE_BEARING_OFFSET: usize = 12;
    pub const MIN_RIGHT_SIDE_BEARING_OFFSET: usize = 14;
    pub const X_MAX_EXTENT_OFFSET: usize = 16;
    pub const CARET_SLOPE_RISE_OFFSET: usize = 18;
    pub const CARET_SLOPE_RUN_OFFSET: usize = 20;
    pub const CARET_OFFSET_OFFSET: usize = 22;
    pub const RESERVED0_OFFSET: usize = 24;
    pub const RESERVED1_OFFSET: usize = 26;
    pub const RESERVED2_OFFSET: usize = 28;
    pub const RESERVED3_OFFSET: usize = 30;
    pub const METRIC_DATA_FORMAT_OFFSET: usize = 32;
    pub const NUMBER_OF_HMETRICS_OFFSET: usize = 34;

    pub static fn read(data: FontData): Hhea! {
        if (data.len() < HHEA_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(Hhea.VERSION_OFFSET);
        if (!ver.compatible(MajorMinor.VERSION_1_0)) {
            return ReadError.InvalidVersion;
        }
        return Hhea { data: data };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Major/minor version of the horizontal header table (`1.0`).
    pub fn version(): MajorMinor {
        return _.data.readMajorMinor(Hhea.VERSION_OFFSET) catch return MajorMinor.VERSION_1_0;
    }

    /// Typographic ascent (`FWord`).
    pub fn ascender(): FWord {
        return _.data.readFWord(Hhea.ASCENDER_OFFSET) catch return FWord.new(0);
    }

    /// Typographic descent (`FWord`).
    pub fn descender(): FWord {
        return _.data.readFWord(Hhea.DESCENDER_OFFSET) catch return FWord.new(0);
    }

    /// Typographic line gap (`FWord`).
    pub fn lineGap(): FWord {
        return _.data.readFWord(Hhea.LINE_GAP_OFFSET) catch return FWord.new(0);
    }

    /// Maximum advance width value in `hmtx` table (`UfWord`).
    pub fn advanceWidthMax(): UfWord {
        return _.data.readUfWord(Hhea.ADVANCE_WIDTH_MAX_OFFSET) catch return UfWord.new(0);
    }

    /// Minimum left sidebearing value in `hmtx` table (`FWord`).
    pub fn minLeftSideBearing(): FWord {
        return _.data.readFWord(Hhea.MIN_LEFT_SIDE_BEARING_OFFSET) catch return FWord.new(0);
    }

    /// Minimum right sidebearing value (`Min(aw - (lsb + xMax - xMin))`).
    pub fn minRightSideBearing(): FWord {
        return _.data.readFWord(Hhea.MIN_RIGHT_SIDE_BEARING_OFFSET) catch return FWord.new(0);
    }

    /// `Max(lsb + (xMax - xMin))`.
    pub fn xMaxExtent(): FWord {
        return _.data.readFWord(Hhea.X_MAX_EXTENT_OFFSET) catch return FWord.new(0);
    }

    /// Used to calculate the slope of the cursor (rise/run); 1 for vertical.
    pub fn caretSlopeRise(): i16 {
        return _.data.readI16(Hhea.CARET_SLOPE_RISE_OFFSET) catch return 1;
    }

    /// 0 for vertical caret.
    pub fn caretSlopeRun(): i16 {
        return _.data.readI16(Hhea.CARET_SLOPE_RUN_OFFSET) catch return 0;
    }

    /// Amount by which a slanted highlight on a glyph needs to be shifted.
    pub fn caretOffset(): i16 {
        return _.data.readI16(Hhea.CARET_OFFSET_OFFSET) catch return 0;
    }

    /// 0 for current format.
    pub fn metricDataFormat(): i16 {
        return _.data.readI16(Hhea.METRIC_DATA_FORMAT_OFFSET) catch return 0;
    }

    /// Number of `hMetric` entries in the `hmtx` table.
    pub fn numberOfHMetrics(): u16 {
        return _.data.readU16(Hhea.NUMBER_OF_HMETRICS_OFFSET) catch return 0;
    }

    /// Total recommended line height (`ascender - descender + lineGap`).
    pub fn lineHeight(): i32 {
        return @as(i32, _.ascender().toI16()) - @as(i32, _.descender().toI16()) + @as(i32, _.lineGap().toI16());
    }

    /// Returns `true` if the caret is upright (`caretSlopeRun == 0`).
    pub fn isUprightCaret(): bool {
        return _.caretSlopeRun() == 0;
    }
}

// ============================================================================
// `hmtx` — Horizontal Metrics Table
// ============================================================================

/// The OpenType [`hmtx`](https://learn.microsoft.com/en-us/typography/opentype/spec/hmtx) table.
///
/// Stores per-glyph advance widths and left side bearings. Glyphs with IDs
/// `>= numberOfHMetrics` reuse the advance width of the last `LongMetric` entry
/// and store only their left side bearing in `leftSideBearings`.
pub struct Hmtx {
    pub data: FontData;
    pub metrics: LongMetricArray;
    pub lsbs: I16Array;

    /// Parse an `hmtx` table using `numberOfHMetrics` from `hhea`.
    pub static fn read(data: FontData, numberOfHMetrics: u16): Hmtx! {
        const numMetrics = @as(usize, numberOfHMetrics);
        const metricsArr = try LongMetricArray.new(data, 0, numMetrics);
        const metricsBytes = numMetrics * LongMetric.RAW_BYTE_LEN;
        const remaining = data.len() - metricsBytes;
        const lsbCount = remaining / 2;
        const lsbArr = try I16Array.new(data, metricsBytes, lsbCount);
        return Hmtx {
            data: data,
            metrics: metricsArr,
            lsbs: lsbArr,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Full `LongMetric` array (`len == numberOfHMetrics`).
    pub fn hMetrics(): LongMetricArray {
        return _.metrics;
    }

    /// Trailing left side bearings for monospaced tail glyphs.
    pub fn leftSideBearings(): I16Array {
        return _.lsbs;
    }

    /// Total number of glyphs covered by this table (`hMetrics.len + leftSideBearings.len`).
    pub fn glyphCount(): usize {
        return _.metrics.len() + _.lsbs.len();
    }

    /// Returns the advance width for `gid`, clamping to the last `LongMetric`
    /// entry for glyphs beyond `numberOfHMetrics`.
    pub fn advance(gid: GlyphId): u16? {
        const ix = @as(usize, gid.toU32());
        if (m := _.metrics.get(ix)) {
            return m.advance;
        }
        if (lastMetric := _.metrics.last()) {
            return lastMetric.advance;
        }
        return null;
    }

    /// Returns the advance width for a 16-bit glyph ID.
    pub fn advance16(gid: GlyphId16): u16? {
        return _.advance(gid.toGlyphId());
    }

    /// Returns the left side bearing for `gid`, or `null` if out of bounds.
    pub fn sideBearing(gid: GlyphId): i16? {
        const ix = @as(usize, gid.toU32());
        if (m := _.metrics.get(ix)) {
            return m.sideBearing;
        }
        const mLen = _.metrics.len();
        if (ix >= mLen) {
            return _.lsbs.get(ix - mLen);
        }
        return null;
    }

    /// Returns the left side bearing for a 16-bit glyph ID.
    pub fn sideBearing16(gid: GlyphId16): i16? {
        return _.sideBearing(gid.toGlyphId());
    }

    /// Returns both advance width and left side bearing as a `LongMetric`.
    pub fn metric(gid: GlyphId): LongMetric? {
        const adv = _.advance(gid) orelse return null;
        const lsb = _.sideBearing(gid) orelse return null;
        return LongMetric.new(adv, lsb);
    }

    pub fn iter(): HmtxIter {
        return HmtxIter { hmtx: _, index: 0, total: _.glyphCount() };
    }
}

/// Iterator yielding resolved `LongMetric` for every glyph in `Hmtx`.
pub struct HmtxIter {
    pub hmtx: Hmtx;
    pub index: usize;
    pub total: usize;

    pub fn next(*_): LongMetric? {
        if (_.index >= _.total) return null;
        const gid = GlyphId.new(@as(u32, @intCast(_.index)));
        _.index += 1;
        return _.hmtx.metric(gid);
    }
}

// ============================================================================
// `vhea` — Vertical Header Table
// ============================================================================

/// Fixed byte length of the `vhea` table (36 bytes).
pub const VHEA_BYTE_LEN: usize = 36;

/// The OpenType [`vhea`](https://learn.microsoft.com/en-us/typography/opentype/spec/vhea) table.
///
/// Supports both Version 1.0 (`0x00010000`) and Version 1.1 (`0x00011000`).
pub struct Vhea {
    pub data: FontData;

    pub const VERSION_OFFSET: usize = 0;
    pub const ASCENDER_OFFSET: usize = 4;
    pub const DESCENDER_OFFSET: usize = 6;
    pub const LINE_GAP_OFFSET: usize = 8;
    pub const ADVANCE_HEIGHT_MAX_OFFSET: usize = 10;
    pub const MIN_TOP_SIDE_BEARING_OFFSET: usize = 12;
    pub const MIN_BOTTOM_SIDE_BEARING_OFFSET: usize = 14;
    pub const Y_MAX_EXTENT_OFFSET: usize = 16;
    pub const CARET_SLOPE_RISE_OFFSET: usize = 18;
    pub const CARET_SLOPE_RUN_OFFSET: usize = 20;
    pub const CARET_OFFSET_OFFSET: usize = 22;
    pub const METRIC_DATA_FORMAT_OFFSET: usize = 32;
    pub const NUMBER_OF_LONG_VER_METRICS_OFFSET: usize = 34;

    pub static fn read(data: FontData): Vhea! {
        if (data.len() < VHEA_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = Version16Dot16.fromBits(try data.readU32(Vhea.VERSION_OFFSET));
        if (!ver.eql(Version16Dot16.VERSION_1_0) && !ver.eql(Version16Dot16.VERSION_1_1)) {
            return ReadError.InvalidVersion;
        }
        return Vhea { data: data };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Version number of the vertical header table (`1.0` or `1.1`).
    pub fn version(): Version16Dot16 {
        return Version16Dot16.fromBits(_.data.readU32(Vhea.VERSION_OFFSET) catch return Version16Dot16.VERSION_1_0.raw);
    }

    /// Vertical typographic ascender (`FWord`).
    pub fn ascender(): FWord {
        return _.data.readFWord(Vhea.ASCENDER_OFFSET) catch return FWord.new(0);
    }

    /// Vertical typographic descender (`FWord`).
    pub fn descender(): FWord {
        return _.data.readFWord(Vhea.DESCENDER_OFFSET) catch return FWord.new(0);
    }

    /// Vertical typographic line gap (`FWord`).
    pub fn lineGap(): FWord {
        return _.data.readFWord(Vhea.LINE_GAP_OFFSET) catch return FWord.new(0);
    }

    /// Maximum advance height value in `vmtx` table (`UfWord`).
    pub fn advanceHeightMax(): UfWord {
        return _.data.readUfWord(Vhea.ADVANCE_HEIGHT_MAX_OFFSET) catch return UfWord.new(0);
    }

    /// Minimum top sidebearing value in `vmtx` table (`FWord`).
    pub fn minTopSideBearing(): FWord {
        return _.data.readFWord(Vhea.MIN_TOP_SIDE_BEARING_OFFSET) catch return FWord.new(0);
    }

    /// Minimum bottom sidebearing value (`FWord`).
    pub fn minBottomSideBearing(): FWord {
        return _.data.readFWord(Vhea.MIN_BOTTOM_SIDE_BEARING_OFFSET) catch return FWord.new(0);
    }

    /// Defined as `yMaxExtent = max(tsb + (yMax - yMin))`.
    pub fn yMaxExtent(): FWord {
        return _.data.readFWord(Vhea.Y_MAX_EXTENT_OFFSET) catch return FWord.new(0);
    }

    /// Used to calculate the slope of the caret (rise/run); 0 for horizontal caret.
    pub fn caretSlopeRise(): i16 {
        return _.data.readI16(Vhea.CARET_SLOPE_RISE_OFFSET) catch return 0;
    }

    /// 1 for horizontal caret.
    pub fn caretSlopeRun(): i16 {
        return _.data.readI16(Vhea.CARET_SLOPE_RUN_OFFSET) catch return 1;
    }

    /// Amount by which a slanted highlight needs to be shifted.
    pub fn caretOffset(): i16 {
        return _.data.readI16(Vhea.CARET_OFFSET_OFFSET) catch return 0;
    }

    /// 0 for current format.
    pub fn metricDataFormat(): i16 {
        return _.data.readI16(Vhea.METRIC_DATA_FORMAT_OFFSET) catch return 0;
    }

    /// Number of `vMetric` entries in the `vmtx` table.
    pub fn numberOfLongVerMetrics(): u16 {
        return _.data.readU16(Vhea.NUMBER_OF_LONG_VER_METRICS_OFFSET) catch return 0;
    }
}

// ============================================================================
// `vmtx` — Vertical Metrics Table
// ============================================================================

/// The OpenType [`vmtx`](https://learn.microsoft.com/en-us/typography/opentype/spec/vmtx) table.
///
/// Stores per-glyph advance heights and top side bearings.
pub struct Vmtx {
    pub data: FontData;
    pub metrics: LongMetricArray;
    pub tsbs: I16Array;

    /// Parse a `vmtx` table using `numberOfLongVerMetrics` from `vhea`.
    pub static fn read(data: FontData, numberOfLongVerMetrics: u16): Vmtx! {
        const numMetrics = @as(usize, numberOfLongVerMetrics);
        const metricsArr = try LongMetricArray.new(data, 0, numMetrics);
        const metricsBytes = numMetrics * LongMetric.RAW_BYTE_LEN;
        const remaining = data.len() - metricsBytes;
        const tsbCount = remaining / 2;
        const tsbArr = try I16Array.new(data, metricsBytes, tsbCount);
        return Vmtx {
            data: data,
            metrics: metricsArr,
            tsbs: tsbArr,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Full `LongMetric` array (`len == numberOfLongVerMetrics`).
    pub fn vMetrics(): LongMetricArray {
        return _.metrics;
    }

    /// Trailing top side bearings for glyphs beyond `numberOfLongVerMetrics`.
    pub fn topSideBearings(): I16Array {
        return _.tsbs;
    }

    /// Total number of glyphs covered by this table.
    pub fn glyphCount(): usize {
        return _.metrics.len() + _.tsbs.len();
    }

    /// Returns the advance height for `gid`.
    pub fn advance(gid: GlyphId): u16? {
        const ix = @as(usize, gid.toU32());
        if (m := _.metrics.get(ix)) {
            return m.advance;
        }
        if (lastMetric := _.metrics.last()) {
            return lastMetric.advance;
        }
        return null;
    }

    /// Returns the advance height for a 16-bit glyph ID.
    pub fn advance16(gid: GlyphId16): u16? {
        return _.advance(gid.toGlyphId());
    }

    /// Returns the top side bearing for `gid`, or `null` if out of bounds.
    pub fn sideBearing(gid: GlyphId): i16? {
        const ix = @as(usize, gid.toU32());
        if (m := _.metrics.get(ix)) {
            return m.sideBearing;
        }
        const mLen = _.metrics.len();
        if (ix >= mLen) {
            return _.tsbs.get(ix - mLen);
        }
        return null;
    }

    /// Returns the top side bearing for a 16-bit glyph ID.
    pub fn sideBearing16(gid: GlyphId16): i16? {
        return _.sideBearing(gid.toGlyphId());
    }

    /// Returns both advance height and top side bearing as a `LongMetric`.
    pub fn metric(gid: GlyphId): LongMetric? {
        const adv = _.advance(gid) orelse return null;
        const tsb = _.sideBearing(gid) orelse return null;
        return LongMetric.new(adv, tsb);
    }

    pub fn iter(): VmtxIter {
        return VmtxIter { vmtx: _, index: 0, total: _.glyphCount() };
    }
}

/// Iterator yielding resolved `LongMetric` for every glyph in `Vmtx`.
pub struct VmtxIter {
    pub vmtx: Vmtx;
    pub index: usize;
    pub total: usize;

    pub fn next(*_): LongMetric? {
        if (_.index >= _.total) return null;
        const gid = GlyphId.new(@as(u32, @intCast(_.index)));
        _.index += 1;
        return _.vmtx.metric(gid);
    }
}

// ============================================================================
// `VORG` — Vertical Origin Table
// ============================================================================

/// A single 4-byte vertical origin override record in the `VORG` table.
pub struct VertOriginYMetrics {
    /// Glyph index.
    pub glyphIndex: GlyphId16;
    /// Y coordinate, in the font's design coordinate system, of the vertical origin.
    pub vertOriginY: i16;

    pub const RAW_BYTE_LEN: usize = 4;

    pub fn eql(other: VertOriginYMetrics): bool {
        return _.glyphIndex.eql(other.glyphIndex) && _.vertOriginY == other.vertOriginY;
    }
}

/// The OpenType [`VORG`](https://learn.microsoft.com/en-us/typography/opentype/spec/vorg) table.
///
/// Specifies the y-coordinate of the vertical origin for CFF/CFF2 glyphs.
pub struct Vorg {
    pub data: FontData;
    pub ver: MajorMinor;
    pub defaultY: i16;
    pub numEntries: u16;

    pub const HEADER_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): Vorg! {
        if (data.len() < Vorg.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(0);
        if (!ver.compatible(MajorMinor.VERSION_1_0)) {
            return ReadError.InvalidVersion;
        }
        const defY = try data.readI16(4);
        const count = try data.readU16(6);
        const entriesBytes = try checkedMulUsize(@as(usize, count), VertOriginYMetrics.RAW_BYTE_LEN);
        const totalBytes = try checkedAddUsize(Vorg.HEADER_BYTE_LEN, entriesBytes);
        if (data.len() < totalBytes) {
            return ReadError.OutOfBounds;
        }
        return Vorg {
            data: data,
            ver: ver,
            defaultY: defY,
            numEntries: count,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Major/minor version (`1.0`).
    pub fn version(): MajorMinor {
        return _.ver;
    }

    /// Default y-coordinate of a glyph's vertical origin for glyphs not listed in `metrics`.
    pub fn defaultVertOriginY(): i16 {
        return _.defaultY;
    }

    /// Number of `VertOriginYMetrics` override entries.
    pub fn numVertOriginYMetrics(): u16 {
        return _.numEntries;
    }

    /// Read the `VertOriginYMetrics` entry at `index`.
    pub fn metricAt(index: usize): VertOriginYMetrics? {
        if (index >= @as(usize, _.numEntries)) return null;
        const off = Vorg.HEADER_BYTE_LEN + index * VertOriginYMetrics.RAW_BYTE_LEN;
        const gid = _.data.readGlyphId16(off) catch return null;
        const y = _.data.readI16(off + 2) catch return null;
        return VertOriginYMetrics {
            glyphIndex: gid,
            vertOriginY: y,
        };
    }

    /// Binary search for the vertical origin y-coordinate of `gid`.
    /// Falls back to `defaultVertOriginY()` when no override entry exists.
    pub fn verticalOriginY(gid: GlyphId): i16 {
        const target = gid.toU32();
        if (target > 0xFFFF) {
            return _.defaultY;
        }
        const target16 = @as(u16, @intCast(target));
        let lo: usize = 0;
        let hi: usize = @as(usize, _.numEntries);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const entry = _.metricAt(mid) orelse break;
            const cur = entry.glyphIndex.toU16();
            if (cur == target16) {
                return entry.vertOriginY;
            } else if (cur < target16) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return _.defaultY;
    }

    pub fn verticalOriginY16(gid: GlyphId16): i16 {
        return _.verticalOriginY(gid.toGlyphId());
    }

    pub fn iter(): VorgIter {
        return VorgIter { vorg: _, index: 0 };
    }
}

/// Iterator over `VertOriginYMetrics` entries in a `Vorg` table.
pub struct VorgIter {
    pub vorg: Vorg;
    pub index: usize;

    pub fn next(*_): VertOriginYMetrics? {
        const item = _.vorg.metricAt(_.index) orelse return null;
        _.index += 1;
        return item;
    }
}

// ============================================================================
// `cvar` — CVT Variations Table (Header + Tuple Variation Data Accessor)
// ============================================================================

/// Packed `tupleVariationCount` bitfield used in `cvar` and `gvar` tables.
pub struct CvarTupleVariationCount {
    pub raw: u16;

    /// Flag indicating that shared point numbers precede the per-tuple serialized data.
    pub const SHARED_POINT_NUMBERS: u16 = 0x8000;
    /// Mask for the low 12 bits holding the number of tuple variation tables.
    pub const COUNT_MASK: u16 = 0x0FFF;

    pub static fn fromBits(raw: u16): CvarTupleVariationCount {
        return CvarTupleVariationCount { raw: raw };
    }

    pub fn toBits(): u16 {
        return _.raw;
    }

    pub fn sharedPointNumbers(): bool {
        return (_.raw & CvarTupleVariationCount.SHARED_POINT_NUMBERS) != 0;
    }

    pub fn count(): u16 {
        return _.raw & CvarTupleVariationCount.COUNT_MASK;
    }
}

/// Packed `tupleIndex` bitfield in a `TupleVariationHeader`.
pub struct CvarTupleIndex {
    pub raw: u16;

    /// Flag indicating that this tuple variation header includes an embedded peak tuple.
    pub const EMBEDDED_PEAK_TUPLE: u16 = 0x8000;
    /// Flag indicating that this tuple variation header includes intermediate start/end tuples.
    pub const INTERMEDIATE_REGION: u16 = 0x4000;
    /// Flag indicating that this tuple variation table has private point numbers.
    pub const PRIVATE_POINT_NUMBERS: u16 = 0x2000;
    /// Mask for the shared tuple records index (unused in `cvar` since `cvar` has no shared tuples).
    pub const TUPLE_INDEX_MASK: u16 = 0x0FFF;

    pub static fn fromBits(raw: u16): CvarTupleIndex {
        return CvarTupleIndex { raw: raw };
    }

    pub fn hasEmbeddedPeakTuple(): bool {
        return (_.raw & CvarTupleIndex.EMBEDDED_PEAK_TUPLE) != 0;
    }

    pub fn hasIntermediateRegion(): bool {
        return (_.raw & CvarTupleIndex.INTERMEDIATE_REGION) != 0;
    }

    pub fn hasPrivatePointNumbers(): bool {
        return (_.raw & CvarTupleIndex.PRIVATE_POINT_NUMBERS) != 0;
    }

    pub fn sharedTupleIndex(): u16 {
        return _.raw & CvarTupleIndex.TUPLE_INDEX_MASK;
    }
}

/// A parsed `TupleVariationHeader` inside a `cvar` table.
pub struct CvarTupleVariationHeader {
    /// Size in bytes of the serialized delta/point data for this tuple.
    pub variationDataSize: u16;
    /// Packed `tupleIndex` flags.
    pub tupleIndex: CvarTupleIndex;
    /// Slice of `FontData` holding the embedded peak tuple (`axisCount` `F2Dot14`s), if present.
    pub peakTupleData: FontData;
    /// Slice of `FontData` holding the intermediate start tuple (`axisCount` `F2Dot14`s), if present.
    pub intermediateStartData: FontData;
    /// Slice of `FontData` holding the intermediate end tuple (`axisCount` `F2Dot14`s), if present.
    pub intermediateEndData: FontData;
    /// Slice of `FontData` holding this tuple's serialized point numbers + packed deltas.
    pub serializedData: FontData;
    /// Axis count from `fvar`.
    pub axisCount: u16;

    /// Read the peak coordinate for `axisIndex`, or `null` if unavailable.
    pub fn peakCoord(axisIndex: usize): F2Dot14? {
        if (!_.tupleIndex.hasEmbeddedPeakTuple()) return null;
        if (axisIndex >= @as(usize, _.axisCount)) return null;
        return _.peakTupleData.readF2Dot14(axisIndex * 2) catch return null;
    }

    /// Read the intermediate start coordinate for `axisIndex`, or `null` if no intermediate region.
    pub fn intermediateStartCoord(axisIndex: usize): F2Dot14? {
        if (!_.tupleIndex.hasIntermediateRegion()) return null;
        if (axisIndex >= @as(usize, _.axisCount)) return null;
        return _.intermediateStartData.readF2Dot14(axisIndex * 2) catch return null;
    }

    /// Read the intermediate end coordinate for `axisIndex`, or `null` if no intermediate region.
    pub fn intermediateEndCoord(axisIndex: usize): F2Dot14? {
        if (!_.tupleIndex.hasIntermediateRegion()) return null;
        if (axisIndex >= @as(usize, _.axisCount)) return null;
        return _.intermediateEndData.readF2Dot14(axisIndex * 2) catch return null;
    }

    /// Compute the 16.16 `Fixed` variation scalar for this tuple at normalized `coords`.
    /// Returns `Fixed.ZERO` when the tuple does not apply at `coords`.
    pub fn computeScalar(coords: []const F2Dot14): Fixed {
        if (!_.tupleIndex.hasEmbeddedPeakTuple()) {
            return Fixed.ZERO;
        }
        let scalar = Fixed.ONE;
        let axis: usize = 0;
        const nAxes = @as(usize, _.axisCount);
        const hasInter = _.tupleIndex.hasIntermediateRegion();
        while (axis < nAxes) {
            const peak = _.peakCoord(axis) orelse return Fixed.ZERO;
            const peakBits = peak.toBits();
            if (peakBits == 0) {
                axis += 1;
                continue;
            }
            const coordBits: i16 = if (axis < coords.len) coords[axis].toBits() else 0;
            if (coordBits == peakBits) {
                axis += 1;
                continue;
            }
            if (hasInter) {
                const startBits = (_.intermediateStartCoord(axis) orelse return Fixed.ZERO).toBits();
                const endBits = (_.intermediateEndCoord(axis) orelse return Fixed.ZERO).toBits();
                if (startBits > peakBits || peakBits > endBits) {
                    axis += 1;
                    continue;
                }
                if (startBits < 0 && endBits > 0 && peakBits != 0) {
                    axis += 1;
                    continue;
                }
                if (coordBits < startBits || coordBits > endBits) {
                    return Fixed.ZERO;
                }
                if (coordBits < peakBits) {
                    const num = Fixed.fromBits(@as(i32, coordBits) - @as(i32, startBits));
                    const den = Fixed.fromBits(@as(i32, peakBits) - @as(i32, startBits));
                    if (den.toBits() == 0) return Fixed.ZERO;
                    scalar = scalar.mulDiv(num, den);
                } else {
                    const num = Fixed.fromBits(@as(i32, endBits) - @as(i32, coordBits));
                    const den = Fixed.fromBits(@as(i32, endBits) - @as(i32, peakBits));
                    if (den.toBits() == 0) return Fixed.ZERO;
                    scalar = scalar.mulDiv(num, den);
                }
            } else {
                if (coordBits == 0) {
                    return Fixed.ZERO;
                }
                if ((coordBits < 0 && peakBits > 0) || (coordBits > 0 && peakBits < 0)) {
                    return Fixed.ZERO;
                }
                const absCoord: i32 = if (coordBits < 0) -@as(i32, coordBits) else @as(i32, coordBits);
                const absPeak: i32 = if (peakBits < 0) -@as(i32, peakBits) else @as(i32, peakBits);
                if (absCoord > absPeak) {
                    return Fixed.ZERO;
                }
                scalar = scalar.mulDiv(Fixed.fromBits(absCoord), Fixed.fromBits(absPeak));
            }
            axis += 1;
        }
        return scalar;
    }
}

/// Decoded CVT delta entry (position in `cvt` table and unscaled integer delta).
pub struct CvtDelta {
    /// Index in the Control Value Table (`cvt`).
    pub position: u16;
    /// Unscaled delta value.
    pub value: i32;

    /// Apply a 16.16 `Fixed` tuple scalar to this delta.
    pub fn applyScalar(scalar: Fixed): Fixed {
        return Fixed.fromI32(_.value).mul(scalar);
    }
}

/// Result of splitting packed point numbers from the front of a `FontData` buffer.
pub struct SplitPointNumbers {
    pub pointData: FontData;
    pub remainder: FontData;
    /// Total count of explicit points (0 means "all points").
    pub pointCount: u16;
}

/// Packed point numbers reader for `cvar` / `gvar` tuple variation data.
pub struct CvarPackedPointNumbers {
    pub data: FontData;
    pub totalCount: u16;

    /// Split packed point numbers off the front of `buf`.
    pub static fn splitOffFront(buf: FontData): SplitPointNumbers! {
        if (buf.len() == 0) {
            return SplitPointNumbers {
                pointData: FontData.EMPTY,
                remainder: FontData.EMPTY,
                pointCount: 0,
            };
        }
        const b0 = try buf.readU8(0);
        if (b0 == 0) {
            return SplitPointNumbers {
                pointData: try buf.sliceRangeChecked(0, 1),
                remainder: try buf.splitOffChecked(1),
                pointCount: 0,
            };
        }
        let pos: usize = 1;
        let total: u16 = @as(u16, b0);
        if ((b0 & 0x80) != 0) {
            const b1 = try buf.readU8(1);
            total = (@as(u16, b0 & 0x7F) << 8) | @as(u16, b1);
            pos = 2;
        }
        let remaining: usize = @as(usize, total);
        while (remaining > 0) {
            const ctrl = try buf.readU8(pos);
            pos += 1;
            const runLen: usize = @as(usize, ctrl & 0x7F) + 1;
            const elemSize: usize = if ((ctrl & 0x80) != 0) 2 else 1;
            const runBytes = try checkedMulUsize(runLen, elemSize);
            pos = try checkedAddUsize(pos, runBytes);
            if (pos > buf.len()) {
                return ReadError.OutOfBounds;
            }
            if (runLen >= remaining) {
                remaining = 0;
            } else {
                remaining -= runLen;
            }
        }
        return SplitPointNumbers {
            pointData: try buf.sliceRangeChecked(0, pos),
            remainder: try buf.splitOffChecked(pos),
            pointCount: total,
        };
    }

    pub fn isAllPoints(): bool {
        return _.totalCount == 0;
    }

    pub fn iter(): CvarPointNumberIter {
        let startPos: usize = 0;
        if (_.data.len() > 0) {
            const b0 = _.data.readU8(0) catch 0;
            if (b0 == 0) {
                startPos = _.data.len();
            } else if ((b0 & 0x80) != 0) {
                startPos = 2;
            } else {
                startPos = 1;
            }
        }
        return CvarPointNumberIter {
            data: _.data,
            pos: startPos,
            remainingTotal: _.totalCount,
            runRemaining: 0,
            isU16: false,
            prevPoint: 0,
        };
    }
}

/// Iterator decoding delta-encoded point indices from `CvarPackedPointNumbers`.
pub struct CvarPointNumberIter {
    pub data: FontData;
    pub pos: usize;
    pub remainingTotal: u16;
    pub runRemaining: u8;
    pub isU16: bool;
    pub prevPoint: u16;

    pub fn next(*_): u16? {
        if (_.remainingTotal == 0) return null;
        if (_.runRemaining == 0) {
            const ctrl = _.data.readU8(_.pos) catch return null;
            _.pos += 1;
            _.isU16 = (ctrl & 0x80) != 0;
            _.runRemaining = (ctrl & 0x7F) + 1;
        }
        let delta: u16 = 0;
        if (_.isU16) {
            delta = _.data.readU16(_.pos) catch return null;
            _.pos += 2;
        } else {
            const b = _.data.readU8(_.pos) catch return null;
            delta = @as(u16, b);
            _.pos += 1;
        }
        _.prevPoint = _.prevPoint +% delta;
        _.runRemaining -= 1;
        _.remainingTotal -= 1;
        return _.prevPoint;
    }
}

/// Iterator decoding OpenType packed deltas (zeros / i8 / i16 runs) from `FontData`.
pub struct CvarPackedDeltaIter {
    pub data: FontData;
    pub pos: usize;
    pub runRemaining: u8;
    /// 0 = zero run, 1 = i8 run, 2 = i16 run.
    pub runKind: u8;

    pub static fn new(data: FontData): CvarPackedDeltaIter {
        return CvarPackedDeltaIter {
            data: data,
            pos: 0,
            runRemaining: 0,
            runKind: 0,
        };
    }

    pub fn next(*_): i32? {
        if (_.runRemaining == 0) {
            if (_.pos >= _.data.len()) return null;
            const ctrl = _.data.readU8(_.pos) catch return null;
            _.pos += 1;
            _.runRemaining = (ctrl & 0x3F) + 1;
            if ((ctrl & 0x80) != 0) {
                _.runKind = 0;
            } else if ((ctrl & 0x40) != 0) {
                _.runKind = 2;
            } else {
                _.runKind = 1;
            }
        }
        _.runRemaining -= 1;
        if (_.runKind == 0) {
            return 0;
        }
        if (_.runKind == 1) {
            const v = _.data.readI8(_.pos) catch return null;
            _.pos += 1;
            return @as(i32, v);
        }
        const v16 = _.data.readI16(_.pos) catch return null;
        _.pos += 2;
        return @as(i32, v16);
    }
}

/// Accessor over all tuple variations in a `cvar` table.
pub struct CvarVariationData {
    pub tupleCount: CvarTupleVariationCount;
    pub axisCount: u16;
    pub hasSharedPoints: bool;
    pub sharedPointNumbers: CvarPackedPointNumbers;
    pub headerData: FontData;
    pub serializedData: FontData;

    /// Number of tuple variation records.
    pub fn len(): usize {
        return @as(usize, _.tupleCount.count());
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Create an iterator over every `CvarTupleVariationHeader`.
    pub fn tupleHeaders(): CvarTupleHeaderIter {
        return CvarTupleHeaderIter {
            headerData: _.headerData,
            serializedData: _.serializedData,
            headerPos: 0,
            dataPos: 0,
            remaining: _.tupleCount.count(),
            axisCount: _.axisCount,
        };
    }

    /// Accumulate scaled 16.16 `Fixed` deltas into `outDeltas` (indexed by CVT index)
    /// at normalized variation `coords`.
    pub fn accumulateDeltas(coords: []const F2Dot14, outDeltas: *[]i32) {
        let iter = _.tupleHeaders();
        while (hdr := iter.next()) {
            const scalar = hdr.computeScalar(coords);
            if (scalar.toBits() == 0) {
                continue;
            }
            let deltaBuf = hdr.serializedData;
            let useExplicitPoints = false;
            let explicitPoints = CvarPackedPointNumbers { data: FontData.EMPTY, totalCount: 0 };

            if (hdr.tupleIndex.hasPrivatePointNumbers()) {
                const split = CvarPackedPointNumbers.splitOffFront(deltaBuf) catch continue;
                deltaBuf = split.remainder;
                if (split.pointCount > 0) {
                    useExplicitPoints = true;
                    explicitPoints = CvarPackedPointNumbers {
                        data: split.pointData,
                        totalCount: split.pointCount,
                    };
                }
            } else if (_.hasSharedPoints && !_.sharedPointNumbers.isAllPoints()) {
                useExplicitPoints = true;
                explicitPoints = _.sharedPointNumbers;
            }

            let deltaIter = CvarPackedDeltaIter.new(deltaBuf);
            if (useExplicitPoints) {
                let ptIter = explicitPoints.iter();
                while (pt := ptIter.next()) {
                    const dv = deltaIter.next() orelse break;
                    const idx = @as(usize, pt);
                    if (idx < outDeltas.*.len) {
                        const cvtDelta = CvtDelta { position: pt, value: dv };
                        outDeltas.*[idx] = outDeltas.*[idx] +% cvtDelta.applyScalar(scalar).toBits();
                    }
                }
            } else {
                let idx: usize = 0;
                while (idx < outDeltas.*.len) {
                    const dv = deltaIter.next() orelse break;
                    const cvtDelta = CvtDelta { position: @as(u16, @intCast(idx)), value: dv };
                    outDeltas.*[idx] = outDeltas.*[idx] +% cvtDelta.applyScalar(scalar).toBits();
                    idx += 1;
                }
            }
        }
    }
}

/// Iterator over `CvarTupleVariationHeader` records in `CvarVariationData`.
pub struct CvarTupleHeaderIter {
    pub headerData: FontData;
    pub serializedData: FontData;
    pub headerPos: usize;
    pub dataPos: usize;
    pub remaining: u16;
    pub axisCount: u16;

    pub fn next(*_): CvarTupleVariationHeader? {
        if (_.remaining == 0) return null;
        const varDataSize = _.headerData.readU16(_.headerPos) catch return null;
        const rawIdx = _.headerData.readU16(_.headerPos + 2) catch return null;
        const tupleIdx = CvarTupleIndex.fromBits(rawIdx);
        let pos = _.headerPos + 4;
        const tupleBytes = @as(usize, _.axisCount) * 2;

        let peakData = FontData.EMPTY;
        if (tupleIdx.hasEmbeddedPeakTuple()) {
            peakData = _.headerData.readSubData(pos, tupleBytes) catch return null;
            pos += tupleBytes;
        }

        let interStart = FontData.EMPTY;
        let interEnd = FontData.EMPTY;
        if (tupleIdx.hasIntermediateRegion()) {
            interStart = _.headerData.readSubData(pos, tupleBytes) catch return null;
            pos += tupleBytes;
            interEnd = _.headerData.readSubData(pos, tupleBytes) catch return null;
            pos += tupleBytes;
        }

        const serSlice = _.serializedData.readSubData(_.dataPos, @as(usize, varDataSize)) catch return null;
        _.headerPos = pos;
        _.dataPos += @as(usize, varDataSize);
        _.remaining -= 1;

        return CvarTupleVariationHeader {
            variationDataSize: varDataSize,
            tupleIndex: tupleIdx,
            peakTupleData: peakData,
            intermediateStartData: interStart,
            intermediateEndData: interEnd,
            serializedData: serSlice,
            axisCount: _.axisCount,
        };
    }
}

/// The OpenType [`cvar`](https://learn.microsoft.com/en-us/typography/opentype/spec/cvar) table.
///
/// Provides Control Value Table (`cvt`) deltas for variable TrueType fonts.
pub struct Cvar {
    pub data: FontData;
    pub ver: MajorMinor;
    pub rawTupleCount: CvarTupleVariationCount;
    pub rawDataOffset: Offset16;

    pub const HEADER_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData): Cvar! {
        if (data.len() < Cvar.HEADER_BYTE_LEN) {
            return ReadError.OutOfBounds;
        }
        const ver = try data.readMajorMinor(0);
        if (!ver.compatible(MajorMinor.VERSION_1_0)) {
            return ReadError.InvalidVersion;
        }
        const tvc = CvarTupleVariationCount.fromBits(try data.readU16(4));
        const dataOff = try data.readOffset16(6);
        if (dataOff.toUsize() > data.len()) {
            return ReadError.OutOfBounds;
        }
        return Cvar {
            data: data,
            ver: ver,
            rawTupleCount: tvc,
            rawDataOffset: dataOff,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Major/minor version (`1.0`).
    pub fn version(): MajorMinor {
        return _.ver;
    }

    /// Packed `tupleVariationCount` field.
    pub fn tupleVariationCount(): CvarTupleVariationCount {
        return _.rawTupleCount;
    }

    /// Offset from the start of the `cvar` table to the serialized variation data.
    pub fn dataOffset(): Offset16 {
        return _.rawDataOffset;
    }

    /// Raw slice containing the `TupleVariationHeader` array.
    pub fn rawTupleHeaderData(): FontData {
        const end = _.rawDataOffset.toUsize();
        if (end < Cvar.HEADER_BYTE_LEN || end > _.data.len()) {
            return FontData.EMPTY;
        }
        return _.data.sliceRange(Cvar.HEADER_BYTE_LEN, end) orelse FontData.EMPTY;
    }

    /// Raw slice containing the serialized data section (starting at `dataOffset`).
    pub fn rawSerializedData(): FontData! {
        return _.data.splitOffChecked(_.rawDataOffset.toUsize());
    }

    /// Construct a `CvarVariationData` accessor given `axisCount` (from `fvar`).
    pub fn variationData(axisCount: u16): CvarVariationData! {
        const rawSer = try _.rawSerializedData();
        const hdrData = _.rawTupleHeaderData();
        if (_.rawTupleCount.sharedPointNumbers()) {
            const split = try CvarPackedPointNumbers.splitOffFront(rawSer);
            return CvarVariationData {
                tupleCount: _.rawTupleCount,
                axisCount: axisCount,
                hasSharedPoints: true,
                sharedPointNumbers: CvarPackedPointNumbers {
                    data: split.pointData,
                    totalCount: split.pointCount,
                },
                headerData: hdrData,
                serializedData: split.remainder,
            };
        }
        return CvarVariationData {
            tupleCount: _.rawTupleCount,
            axisCount: axisCount,
            hasSharedPoints: false,
            sharedPointNumbers: CvarPackedPointNumbers {
                data: FontData.EMPTY,
                totalCount: 0,
            },
            headerData: hdrData,
            serializedData: rawSer,
        };
    }

    /// Compute and accumulate scaled 16.16 CVT deltas into `outDeltas` at `coords`.
    pub fn computeDeltas(axisCount: u16, coords: []const F2Dot14, outDeltas: *[]i32): void! {
        const vd = try _.variationData(axisCount);
        vd.accumulateDeltas(coords, outDeltas);
    }
}
