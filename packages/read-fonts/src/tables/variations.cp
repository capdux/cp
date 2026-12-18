// OpenType Font Variations Common Formats.
//
// Ported from `read_fonts::tables::variations` (crates.io/read-fonts@0.47.0).
// Supports:
// - `ItemVariationStore`, `VariationRegionList`, `VariationRegion`,
//   `RegionAxisCoordinates`, `ItemVariationData`, `ItemDeltaIter`
// - `DeltaSetIndexMap` (Format 0 & Format 1), `EntryFormat`, `DeltaSetIndex`
// - `Tuple`, `TupleIndex`, `TupleVariationCount`, `TupleVariationHeader`,
//   `TupleVariationHeaderIter`, `TupleVariationData`, `TupleVariation`,
//   `TupleVariationIter`, `ActiveTupleVariation`, `ActiveTupleVariationIter`
// - `TupleDelta`, `TupleDeltaIter`, `PackedDeltas`, `DeltaRunType`,
//   `DeltaRunIter`, `PackedDeltaFetcher`, `PackedPointNumbers`,
//   `PackedPointNumbersIter`
// - `computeScalar`, `computeDelta`, `FloatItemDelta`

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
    F48Dot16,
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
// Constants & Sentinels
// ============================================================================

/// Sentinel delta-set index indicating that no variation applies (`0xFFFFFFFF`).
pub const NO_VARIATION_INDEX: u32 = 0xFFFFFFFF;

/// Marks a cached shared-tuple scalar that has not been computed yet.
///
/// No valid scalar can equal `Fixed.MAX` because every region scalar is in `[0.0, 1.0]`.
pub const NOT_COMPUTED: Fixed = Fixed.MAX;

/// Packed delta control byte flag: run contains all-zero deltas (0 bytes per value).
pub const DELTAS_ARE_ZERO: u8 = 0x80;

/// Packed delta control byte flag: run contains 16-bit signed words (or 32-bit when
/// combined with `DELTAS_ARE_ZERO`).
pub const DELTAS_ARE_WORDS: u8 = 0x40;

/// Mask for the low 6 bits of a packed delta control byte (`runCount - 1`).
pub const DELTA_RUN_COUNT_MASK: u8 = 0x3F;

// ============================================================================
// FloatItemDelta — High-Precision Variation Delta Wrapper
// ============================================================================

/// High-precision item variation delta computed from an `ItemVariationStore`.
///
/// Stores the exact 48.16 fixed-point accumulator (`F48Dot16`) as well as
/// convenient conversions to `f64`, `f32`, `Fixed`, and rounded `i32`.
pub struct FloatItemDelta {
    /// Exact 48.16 fixed-point sum of `scalar * rawDelta` across all regions.
    pub raw: F48Dot16;

    pub const ZERO: FloatItemDelta = FloatItemDelta { raw: F48Dot16.ZERO };

    pub static fn zero(): FloatItemDelta {
        return ZERO;
    }

    pub static fn fromF48Dot16(v: F48Dot16): FloatItemDelta {
        return FloatItemDelta { raw: v };
    }

    pub static fn fromI32(v: i32): FloatItemDelta {
        return FloatItemDelta { raw: F48Dot16.fromI32(v) };
    }

    pub static fn fromF64(v: f64): FloatItemDelta {
        return FloatItemDelta { raw: F48Dot16.fromF64(v) };
    }

    pub static fn fromF32(v: f32): FloatItemDelta {
        return FloatItemDelta { raw: F48Dot16.fromF64(@as(f64, v)) };
    }

    pub fn toF48Dot16(): F48Dot16 {
        return _.raw;
    }

    /// Round to the nearest integer design-unit delta.
    pub fn toI32(): i32 {
        return _.raw.toI32();
    }

    /// Convert to 64-bit floating point.
    pub fn toF64(): f64 {
        return _.raw.toF64();
    }

    /// Convert to 32-bit floating point.
    pub fn toF32(): f32 {
        return _.raw.toF64() as f32;
    }

    /// Convert to 16.16 `Fixed` (saturating / truncating to 32-bit).
    pub fn toFixed(): Fixed {
        return Fixed.fromBits(@as(i32, @truncate(_.raw.bits)));
    }

    /// Returns `true` if the delta is exactly zero.
    pub fn isZero(): bool {
        return _.raw.bits == 0;
    }

    /// Add another `FloatItemDelta`.
    pub fn add(other: FloatItemDelta): FloatItemDelta {
        return FloatItemDelta { raw: F48Dot16 { bits: _.raw.bits +% other.raw.bits } };
    }

    /// Negate this delta.
    pub fn neg(): FloatItemDelta {
        return FloatItemDelta { raw: F48Dot16 { bits: 0 -% _.raw.bits } };
    }

    /// Apply this delta to an `f32` base value.
    pub fn applyToF32(base: f32): f32 {
        return base + _.toF32();
    }

    /// Apply this delta to an `i32` base value with standard rounding.
    pub fn applyToI32(base: i32): i32 {
        return base +% _.toI32();
    }

    pub fn eql(other: FloatItemDelta): bool {
        return _.raw.bits == other.raw.bits;
    }
}

// ============================================================================
// DeltaSetIndex & EntryFormat & DeltaSetIndexMap (Format 0 & Format 1)
// ============================================================================

/// Outer and inner indices into an `ItemVariationStore`.
pub struct DeltaSetIndex {
    /// Index into `ItemVariationStore.itemVariationDataOffsets`.
    pub outer: u16;
    /// Row index into the selected `ItemVariationData` subtable.
    pub inner: u16;

    pub const NO_VARIATION: DeltaSetIndex = DeltaSetIndex {
        outer: 0xFFFF,
        inner: 0xFFFF,
    };

    pub static fn new(outer: u16, inner: u16): DeltaSetIndex {
        return DeltaSetIndex { outer: outer, inner: inner };
    }

    pub static fn fromU32(rawVal: u32): DeltaSetIndex {
        return DeltaSetIndex {
            outer: @as(u16, @truncate(rawVal >> 16)),
            inner: @as(u16, @truncate(rawVal & 0xFFFF)),
        };
    }

    pub fn toU32(): u32 {
        return (@as(u32, _.outer) << 16) | @as(u32, _.inner);
    }

    pub fn isNoVariation(): bool {
        return _.outer == 0xFFFF && _.inner == 0xFFFF;
    }

    pub fn eql(other: DeltaSetIndex): bool {
        return _.outer == other.outer && _.inner == other.inner;
    }
}

/// Bitfield format descriptor for `DeltaSetIndexMap` entries.
pub struct EntryFormat {
    pub bits: u8;

    /// Low 4 bits (0x0F): count of bits used for inner index, minus 1 (1..=16).
    pub const INNER_INDEX_BIT_COUNT_MASK: u8 = 0x0F;
    /// Bits 4..5 (0x30): byte size of each map entry, minus 1 (1..=4).
    pub const MAP_ENTRY_SIZE_MASK: u8 = 0x30;

    pub static fn fromBits(bits: u8): EntryFormat {
        return EntryFormat { bits: bits };
    }

    pub fn toBits(): u8 {
        return _.bits;
    }

    /// Number of bytes per entry in `mapData` (`1..=4`).
    pub fn entrySize(): u8 {
        return ((_.bits & MAP_ENTRY_SIZE_MASK) >> 4) + 1;
    }

    /// Number of low bits holding the inner index (`1..=16`).
    pub fn bitCount(): u8 {
        return (_.bits & INNER_INDEX_BIT_COUNT_MASK) + 1;
    }

    /// Total byte length required for `mapCount` entries.
    pub fn mapByteLen(mapCount: u32): usize! {
        return checkedMulUsize(@as(usize, _.entrySize()), @as(usize, mapCount));
    }

    pub fn eql(other: EntryFormat): bool {
        return _.bits == other.bits;
    }
}

/// Format discriminant for `DeltaSetIndexMap`.
pub enum DeltaSetIndexMapFormat {
    /// Format 0: 16-bit `mapCount`.
    Format0,
    /// Format 1: 32-bit `mapCount`.
    Format1,
}

/// Maps logical item indices (e.g. glyph IDs) to `(outer, inner)` `DeltaSetIndex` pairs.
pub struct DeltaSetIndexMap {
    pub format: DeltaSetIndexMapFormat;
    pub entryFormat: EntryFormat;
    pub mapCount: u32;
    pub mapData: FontData;

    /// Parse a `DeltaSetIndexMap` (Format 0 or Format 1) from `data`.
    pub static fn read(data: FontData): DeltaSetIndexMap! {
        const fmtByte = try data.readU8(0);
        const entryFmtByte = try data.readU8(1);
        const entryFmt = EntryFormat.fromBits(entryFmtByte);

        if (fmtByte == 0) {
            const count16 = try data.readU16(2);
            const count: u32 = @as(u32, count16);
            const byteLen = try entryFmt.mapByteLen(count);
            const mapSlice = try data.readSubData(4, byteLen);
            return DeltaSetIndexMap {
                format: DeltaSetIndexMapFormat.Format0,
                entryFormat: entryFmt,
                mapCount: count,
                mapData: mapSlice,
            };
        } else if (fmtByte == 1) {
            const count = try data.readU32(2);
            const byteLen = try entryFmt.mapByteLen(count);
            const mapSlice = try data.readSubData(6, byteLen);
            return DeltaSetIndexMap {
                format: DeltaSetIndexMapFormat.Format1,
                entryFormat: entryFmt,
                mapCount: count,
                mapData: mapSlice,
            };
        }
        return ReadError.InvalidFormat;
    }

    pub fn isFormat0(): bool {
        return _.format == DeltaSetIndexMapFormat.Format0;
    }

    pub fn isFormat1(): bool {
        return _.format == DeltaSetIndexMapFormat.Format1;
    }

    pub fn len(): u32 {
        return _.mapCount;
    }

    pub fn isEmpty(): bool {
        return _.mapCount == 0;
    }

    /// Look up the `DeltaSetIndex` for `index`.
    ///
    /// Per the OpenType specification:
    /// - If `mapCount == 0`, returns `(index >> 16, index & 0xFFFF)`.
    /// - If `index >= mapCount`, clamps to `mapCount - 1`.
    pub fn get(index: u32): DeltaSetIndex! {
        if (_.mapCount == 0) {
            return DeltaSetIndex.fromU32(index);
        }
        const clamped: u32 = if (index >= _.mapCount) _.mapCount - 1 else index;
        const entrySize: usize = @as(usize, _.entryFormat.entrySize());
        const offset: usize = @as(usize, clamped) * entrySize;

        let entry: u32 = 0;
        if (entrySize == 1) {
            entry = @as(u32, try _.mapData.readU8(offset));
        } else if (entrySize == 2) {
            entry = @as(u32, try _.mapData.readU16(offset));
        } else if (entrySize == 3) {
            const u24Val = try _.mapData.readUint24(offset);
            entry = u24Val.toU32();
        } else if (entrySize == 4) {
            entry = try _.mapData.readU32(offset);
        } else {
            return ReadError.MalformedData;
        }

        const bitCount: u8 = _.entryFormat.bitCount();
        const shift: u5 = @as(u5, @intCast(bitCount));
        const innerMask: u32 = (@as(u32, 1) << shift) - 1;
        return DeltaSetIndex {
            outer: @as(u16, @truncate(entry >> shift)),
            inner: @as(u16, @truncate(entry & innerMask)),
        };
    }
}

// ============================================================================
// RegionAxisCoordinates, VariationRegion & VariationRegionList
// ============================================================================

/// Start, peak, and end normalized coordinates (in `F2Dot14`) for a single axis
/// within a `VariationRegion`.
pub struct RegionAxisCoordinates {
    pub startCoord: F2Dot14;
    pub peakCoord: F2Dot14;
    pub endCoord: F2Dot14;

    pub const RAW_BYTE_LEN: usize = 6;

    pub static fn new(startCoord: F2Dot14, peakCoord: F2Dot14, endCoord: F2Dot14): RegionAxisCoordinates {
        return RegionAxisCoordinates {
            startCoord: startCoord,
            peakCoord: peakCoord,
            endCoord: endCoord,
        };
    }

    pub static fn read(data: FontData, offset: usize): RegionAxisCoordinates! {
        return RegionAxisCoordinates {
            startCoord: try data.readF2Dot14(offset),
            peakCoord: try data.readF2Dot14(offset + 2),
            endCoord: try data.readF2Dot14(offset + 4),
        };
    }

    /// Returns `true` if the region axis coordinates are structurally valid
    /// (`start <= peak <= end`, and does not straddle zero when `peak != 0`).
    pub fn isValid(): bool {
        if (_.startCoord.bits > _.peakCoord.bits || _.peakCoord.bits > _.endCoord.bits) {
            return false;
        }
        if (_.startCoord.bits < 0 && _.endCoord.bits > 0 && _.peakCoord.bits != 0) {
            return false;
        }
        return true;
    }

    pub fn eql(other: RegionAxisCoordinates): bool {
        return _.startCoord.eql(other.startCoord) &&
            _.peakCoord.eql(other.peakCoord) &&
            _.endCoord.eql(other.endCoord);
    }
}

/// A single N-dimensional region in normalized variation space (`axisCount` axes).
pub struct VariationRegion {
    pub data: FontData;
    pub axisCount: u16;

    pub static fn new(data: FontData, axisCount: u16): VariationRegion! {
        const expected = try checkedMulUsize(@as(usize, axisCount), RegionAxisCoordinates.RAW_BYTE_LEN);
        if (data.len() < expected) {
            return ReadError.OutOfBounds;
        }
        return VariationRegion {
            data: try data.readSubData(0, expected),
            axisCount: axisCount,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.axisCount);
    }

    /// Read the `RegionAxisCoordinates` for axis `axisIndex`.
    pub fn getAxis(axisIndex: usize): RegionAxisCoordinates? {
        if (axisIndex >= @as(usize, _.axisCount)) return null;
        return RegionAxisCoordinates.read(_.data, axisIndex * RegionAxisCoordinates.RAW_BYTE_LEN) catch return null;
    }

    /// Compute the 16.16 `Fixed` scalar for this region at normalized coordinates `coords`.
    ///
    /// Matches OpenType Variation Region evaluation and `read-fonts::VariationRegion::compute_scalar`.
    pub fn computeScalar(coords: []const F2Dot14): Fixed {
        let scalar: Fixed = Fixed.ONE;
        const nAxes: usize = @as(usize, _.axisCount);
        let i: usize = 0;
        while (i < nAxes) {
            const axis = _.getAxis(i) orelse return Fixed.ZERO;
            const peakRaw = axis.peakCoord;
            if (peakRaw.bits == 0) {
                i += 1;
                continue;
            }
            const rawCoord: F2Dot14 = if (i < coords.len) coords[i] else F2Dot14.ZERO;
            if (rawCoord.bits == peakRaw.bits) {
                i += 1;
                continue;
            }
            const startFix = axis.startCoord.toFixed();
            const peakFix = peakRaw.toFixed();
            const endFix = axis.endCoord.toFixed();
            if (startFix.bits > peakFix.bits || peakFix.bits > endFix.bits ||
                (startFix.bits < 0 && endFix.bits > 0))
            {
                i += 1;
                continue;
            }
            const coordFix = rawCoord.toFixed();
            if (coordFix.bits < startFix.bits || coordFix.bits > endFix.bits) {
                return Fixed.ZERO;
            } else if (coordFix.bits < peakFix.bits) {
                scalar = scalar.mulDiv(
                    coordFix.wrappingSub(startFix),
                    peakFix.wrappingSub(startFix),
                );
            } else {
                scalar = scalar.mulDiv(
                    endFix.wrappingSub(coordFix),
                    endFix.wrappingSub(peakFix),
                );
            }
            i += 1;
        }
        return scalar;
    }

    /// Compute the `f32` scalar for this region at normalized coordinates `coords`.
    pub fn computeScalarF32(coords: []const F2Dot14): f32 {
        return _.computeScalar(coords).toF32();
    }
}

/// List of all `VariationRegion`s referenced by an `ItemVariationStore`.
pub struct VariationRegionList {
    pub data: FontData;
    pub axisCount: u16;
    pub regionCount: u16;

    pub const MIN_SIZE: usize = 4;

    pub static fn read(data: FontData): VariationRegionList! {
        if (data.len() < MIN_SIZE) {
            return ReadError.OutOfBounds;
        }
        const axisCount = try data.readU16(0);
        const regionCount = try data.readU16(2);
        const regStride = try checkedMulUsize(@as(usize, axisCount), RegionAxisCoordinates.RAW_BYTE_LEN);
        const totalRegionsBytes = try checkedMulUsize(@as(usize, regionCount), regStride);
        const totalBytes = try checkedAddUsize(MIN_SIZE, totalRegionsBytes);
        if (totalBytes > data.len()) {
            return ReadError.OutOfBounds;
        }
        return VariationRegionList {
            data: data,
            axisCount: axisCount,
            regionCount: regionCount,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.regionCount);
    }

    pub fn isEmpty(): bool {
        return _.regionCount == 0;
    }

    /// Byte size of a single `VariationRegion` in this list.
    pub fn regionByteLen(): usize {
        return @as(usize, _.axisCount) * RegionAxisCoordinates.RAW_BYTE_LEN;
    }

    /// Retrieve the `VariationRegion` at `regionIndex`.
    pub fn getRegion(regionIndex: usize): VariationRegion! {
        if (regionIndex >= @as(usize, _.regionCount)) {
            return ReadError.OutOfBounds;
        }
        const stride = _.regionByteLen();
        const off = MIN_SIZE + regionIndex * stride;
        const sub = try _.data.readSubData(off, stride);
        return VariationRegion {
            data: sub,
            axisCount: _.axisCount,
        };
    }
}

// ============================================================================
// ItemVariationData & ItemDeltaIter
// ============================================================================

/// Iterator over the per-region signed integer deltas for a single inner row of `ItemVariationData`.
pub struct ItemDeltaIter {
    pub bytes: []const u8;
    pub bytePos: usize;
    pub wordDeltaCount: u16;
    pub longWords: bool;
    pub regionCount: u16;
    pub index: u16;

    pub fn remaining(): usize {
        if (_.index >= _.regionCount) return 0;
        return @as(usize, _.regionCount - _.index);
    }

    pub fn next(*_): i32? {
        if (_.index >= _.regionCount) return null;
        const cur = _.index;
        _.index += 1;

        const isShortSection = cur >= _.wordDeltaCount;
        if (!isShortSection && _.longWords) {
            // 32-bit signed big-endian delta
            if (_.bytePos + 4 > _.bytes.len) return null;
            const v = readBeI32([
                _.bytes[_.bytePos],
                _.bytes[_.bytePos + 1],
                _.bytes[_.bytePos + 2],
                _.bytes[_.bytePos + 3],
            ]);
            _.bytePos += 4;
            return v;
        } else if (isShortSection && !_.longWords) {
            // 8-bit signed delta
            if (_.bytePos >= _.bytes.len) return null;
            const raw = _.bytes[_.bytePos];
            _.bytePos += 1;
            return @as(i32, @as(i8, @bitCast(raw)));
        } else {
            // 16-bit signed big-endian delta
            if (_.bytePos + 2 > _.bytes.len) return null;
            const v = readBeI16([_.bytes[_.bytePos], _.bytes[_.bytePos + 1]]);
            _.bytePos += 2;
            return @as(i32, v);
        }
    }
}

/// A single `ItemVariationData` subtable inside an `ItemVariationStore`.
pub struct ItemVariationData {
    pub data: FontData;
    pub itemCount: u16;
    /// Raw `wordDeltaCount` field (bit 15 = `LONG_WORDS`, bits 0..14 = word delta count).
    pub rawWordDeltaCount: u16;
    pub regionIndexCount: u16;
    pub regionIndexes: U16Array;
    pub deltaSetsData: FontData;

    pub const MIN_SIZE: usize = 6;
    pub const LONG_WORDS_FLAG: u16 = 0x8000;
    pub const WORD_DELTA_COUNT_MASK: u16 = 0x7FFF;

    /// Compute the byte length of one delta set row.
    pub static fn deltaRowLen(rawWordDeltaCount: u16, regionIndexCount: u16): usize {
        const regCount: usize = @as(usize, regionIndexCount);
        const longWords: bool = (rawWordDeltaCount & LONG_WORDS_FLAG) != 0;
        const wordSize: usize = if (longWords) 4 else 2;
        const smallSize: usize = if (longWords) 2 else 1;
        const longCount: usize = @as(usize, rawWordDeltaCount & WORD_DELTA_COUNT_MASK);
        const shortCount: usize = if (regCount > longCount) regCount - longCount else 0;
        return longCount * wordSize + shortCount * smallSize;
    }

    /// Compute total byte length of the `deltaSets` array.
    pub static fn deltaSetsLen(itemCount: u16, rawWordDeltaCount: u16, regionIndexCount: u16): usize! {
        const rowLen = ItemVariationData.deltaRowLen(rawWordDeltaCount, regionIndexCount);
        return checkedMulUsize(rowLen, @as(usize, itemCount));
    }

    /// Parse an `ItemVariationData` subtable from `data`.
    pub static fn read(data: FontData): ItemVariationData! {
        if (data.len() < MIN_SIZE) {
            return ReadError.OutOfBounds;
        }
        const itemCount = try data.readU16(0);
        const rawWordDeltaCount = try data.readU16(2);
        const regionIndexCount = try data.readU16(4);
        const regionIndexes = try U16Array.new(data, MIN_SIZE, @as(usize, regionIndexCount));
        const deltaSetsOff = try checkedAddUsize(MIN_SIZE, try checkedMulUsize(@as(usize, regionIndexCount), 2));
        const deltaBytes = try ItemVariationData.deltaSetsLen(itemCount, rawWordDeltaCount, regionIndexCount);
        const deltaSetsData = try data.readSubData(deltaSetsOff, deltaBytes);
        return ItemVariationData {
            data: data,
            itemCount: itemCount,
            rawWordDeltaCount: rawWordDeltaCount,
            regionIndexCount: regionIndexCount,
            regionIndexes: regionIndexes,
            deltaSetsData: deltaSetsData,
        };
    }

    pub fn hasLongWords(): bool {
        return (_.rawWordDeltaCount & LONG_WORDS_FLAG) != 0;
    }

    pub fn wordDeltaCount(): u16 {
        return _.rawWordDeltaCount & WORD_DELTA_COUNT_MASK;
    }

    pub fn getDeltaRowLen(): usize {
        return ItemVariationData.deltaRowLen(_.rawWordDeltaCount, _.regionIndexCount);
    }

    /// Return an iterator over the per-region signed deltas for `innerIndex`.
    pub fn deltaSet(innerIndex: u16): ItemDeltaIter {
        const rowLen = _.getDeltaRowLen();
        const off = rowLen * @as(usize, innerIndex);
        let slice: []const u8 = "";
        if (off < _.deltaSetsData.len()) {
            slice = _.deltaSetsData.bytes[off.._.deltaSetsData.len()];
        }
        return ItemDeltaIter {
            bytes: slice,
            bytePos: 0,
            wordDeltaCount: _.wordDeltaCount(),
            longWords: _.hasLongWords(),
            regionCount: _.regionIndexCount,
            index: 0,
        };
    }
}

// ============================================================================
// ItemVariationStore
// ============================================================================

/// The OpenType `ItemVariationStore` table shared by `HVAR`, `VVAR`, `MVAR`,
/// `GDEF`, `COLR`, `BASE`, `avar` v2, etc.
pub struct ItemVariationStore {
    pub data: FontData;
    pub format: u16;
    pub regionListOffset: Offset32;
    pub itemVariationDataCount: u16;
    pub itemVariationDataOffsets: Offset32Array;

    pub const MIN_SIZE: usize = 8;

    /// Parse an `ItemVariationStore` from `data`.
    pub static fn read(data: FontData): ItemVariationStore! {
        if (data.len() < MIN_SIZE) {
            return ReadError.OutOfBounds;
        }
        const format = try data.readU16(0);
        if (format != 1) {
            return ReadError.InvalidFormat;
        }
        const regionListOffset = try data.readOffset32(2);
        const dataCount = try data.readU16(6);
        const offsets = try Offset32Array.new(data, MIN_SIZE, @as(usize, dataCount));
        return ItemVariationStore {
            data: data,
            format: format,
            regionListOffset: regionListOffset,
            itemVariationDataCount: dataCount,
            itemVariationDataOffsets: offsets,
        };
    }

    /// Resolve and parse the `VariationRegionList`.
    pub fn variationRegionList(): VariationRegionList! {
        const sub = try _.data.resolveOffset32(_.regionListOffset);
        return VariationRegionList.read(sub);
    }

    /// Resolve and parse the `ItemVariationData` subtable at `outerIndex`.
    /// Returns `null` if the offset at `outerIndex` is null (0).
    pub fn itemVariationData(outerIndex: usize): ItemVariationData?! {
        if (outerIndex >= _.itemVariationDataOffsets.len()) {
            return null;
        }
        const maybeSub = try _.itemVariationDataOffsets.resolveNullable(outerIndex);
        if (sub := maybeSub) {
            return try ItemVariationData.read(sub);
        }
        return null;
    }

    /// Precompute region scalars for all regions at `coords` into `out`.
    /// Returns the number of scalars written (`min(out.len, regionCount)`).
    pub fn computeScalars(coords: []const F2Dot14, out: *[]Fixed): usize {
        const regionList = _.variationRegionList() catch return 0;
        const count = if (out.*.len < regionList.len()) out.*.len else regionList.len();
        let i: usize = 0;
        while (i < count) {
            const region = regionList.getRegion(i) catch return i;
            out.*[i] = region.computeScalar(coords);
            i += 1;
        }
        return count;
    }

    /// Compute the high-precision `FloatItemDelta` for `index` at `coords`,
    /// optionally reusing precomputed region `scalars`.
    pub fn computeDeltaWithScalars(
        index: DeltaSetIndex,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        if (coords.len == 0 || index.isNoVariation()) {
            return FloatItemDelta.ZERO;
        }
        const maybeData = _.itemVariationData(@as(usize, index.outer)) catch return null;
        const ivData = maybeData orelse return FloatItemDelta.ZERO;

        let regionListOpt: VariationRegionList? = null;
        let accumBits: i64 = 0;
        let deltas = ivData.deltaSet(index.inner);

        const regCount = ivData.regionIndexes.len();
        let i: usize = 0;
        while (i < regCount) {
            const regIdxU16 = ivData.regionIndexes.get(i) orelse return null;
            const regIdx: usize = @as(usize, regIdxU16);
            const regionDelta = deltas.next() orelse break;

            let scalar: Fixed = Fixed.ZERO;
            if (regIdx < scalars.len) {
                scalar = scalars[regIdx];
            } else {
                if (regionListOpt == null) {
                    regionListOpt = _.variationRegionList() catch return null;
                }
                const rl = regionListOpt orelse return null;
                const region = rl.getRegion(regIdx) catch return null;
                if (regionDelta == 0) {
                    i += 1;
                    continue;
                }
                scalar = region.computeScalar(coords);
            }

            accumBits = accumBits +% (@as(i64, scalar.bits) *% @as(i64, regionDelta));
            i += 1;
        }

        return FloatItemDelta.fromF48Dot16(F48Dot16 { bits: accumBits });
    }

    /// Compute the high-precision `FloatItemDelta` for `index` at `coords`.
    pub fn computeDelta(index: DeltaSetIndex, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.computeDeltaWithScalars(index, coords, &emptyScalars);
    }

    /// Compute the rounded integer delta for `index` at `coords`.
    pub fn computeDeltaI32(index: DeltaSetIndex, coords: []const F2Dot14): i32! {
        const d = _.computeDelta(index, coords) orelse return ReadError.InvalidVariation;
        return d.toI32();
    }
}

/// Top-level helper mirroring `ItemVariationStore.computeDelta`.
pub fn computeDelta(
    store: ItemVariationStore,
    index: DeltaSetIndex,
    coords: []const F2Dot14,
): FloatItemDelta? {
    return store.computeDelta(index, coords);
}

// ============================================================================
// Tuple, TupleIndex, TupleVariationCount & TupleVariationHeader
// ============================================================================

/// A tuple of `axisCount` `F2Dot14` normalized coordinates.
pub struct Tuple {
    pub data: FontData;
    pub axisCount: u16;

    pub const EMPTY: Tuple = Tuple { data: FontData.EMPTY, axisCount: 0 };

    pub static fn new(data: FontData, axisCount: u16): Tuple! {
        const byteLen = try checkedMulUsize(@as(usize, axisCount), 2);
        const sub = try data.readSubData(0, byteLen);
        return Tuple { data: sub, axisCount: axisCount };
    }

    pub fn len(): usize {
        return @as(usize, _.axisCount);
    }

    pub fn isEmpty(): bool {
        return _.axisCount == 0;
    }

    pub fn get(axisIndex: usize): F2Dot14? {
        if (axisIndex >= @as(usize, _.axisCount)) return null;
        return _.data.readF2Dot14(axisIndex * 2) catch return null;
    }
}

/// Zero-copy array of shared `Tuple`s (used by `gvar`).
pub struct SharedTuples {
    pub data: FontData;
    pub count: usize;
    pub axisCount: u16;

    pub const EMPTY: SharedTuples = SharedTuples {
        data: FontData.EMPTY,
        count: 0,
        axisCount: 0,
    };

    pub static fn new(data: FontData, count: usize, axisCount: u16): SharedTuples! {
        const tupleBytes = try checkedMulUsize(@as(usize, axisCount), 2);
        const totalBytes = try checkedMulUsize(count, tupleBytes);
        const sub = try data.readSubData(0, totalBytes);
        return SharedTuples {
            data: sub,
            count: count,
            axisCount: axisCount,
        };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn get(index: usize): Tuple? {
        if (index >= _.count) return null;
        const stride = @as(usize, _.axisCount) * 2;
        const off = index * stride;
        const sub = _.data.readSubData(off, stride) catch return null;
        return Tuple { data: sub, axisCount: _.axisCount };
    }
}

/// Bitfield flags and shared tuple index in a `TupleVariationHeader`.
pub struct TupleIndex {
    pub bits: u16;

    /// Bit 15 (0x8000): Header includes an embedded peak tuple.
    pub const EMBEDDED_PEAK_TUPLE: u16 = 0x8000;
    /// Bit 14 (0x4000): Header includes intermediate start and end tuple records.
    pub const INTERMEDIATE_REGION: u16 = 0x4000;
    /// Bit 13 (0x2000): Serialized variation data begins with private packed point numbers.
    pub const PRIVATE_POINT_NUMBERS: u16 = 0x2000;
    /// Bits 0..11 (0x0FFF): Index into the shared tuples array (when `EMBEDDED_PEAK_TUPLE` is clear).
    pub const TUPLE_INDEX_MASK: u16 = 0x0FFF;

    pub static fn fromBits(bits: u16): TupleIndex {
        return TupleIndex { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn embeddedPeakTuple(): bool {
        return (_.bits & EMBEDDED_PEAK_TUPLE) != 0;
    }

    pub fn intermediateRegion(): bool {
        return (_.bits & INTERMEDIATE_REGION) != 0;
    }

    pub fn privatePointNumbers(): bool {
        return (_.bits & PRIVATE_POINT_NUMBERS) != 0;
    }

    /// Return the shared tuple index if `EMBEDDED_PEAK_TUPLE` is not set.
    pub fn tupleRecordsIndex(): u16? {
        if (_.embeddedPeakTuple()) return null;
        return _.bits & TUPLE_INDEX_MASK;
    }
}

/// Packed count + `SHARED_POINT_NUMBERS` flag in a Tuple Variation Store Header.
pub struct TupleVariationCount {
    pub bits: u16;

    /// Bit 15 (0x8000): Serialized data begins with shared packed point numbers.
    pub const SHARED_POINT_NUMBERS: u16 = 0x8000;
    /// Bits 0..11 (0x0FFF): Number of tuple variation tables (`0..=4095`).
    pub const COUNT_MASK: u16 = 0x0FFF;

    pub static fn fromBits(bits: u16): TupleVariationCount {
        return TupleVariationCount { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn hasSharedPointNumbers(): bool {
        return (_.bits & SHARED_POINT_NUMBERS) != 0;
    }

    pub fn count(): u16 {
        return _.bits & COUNT_MASK;
    }
}

/// Header for a single tuple variation table inside `gvar` or `cvar`.
pub struct TupleVariationHeader {
    pub data: FontData;
    pub axisCount: u16;
    pub variationDataSize: u16;
    pub tupleIndex: TupleIndex;
    pub headerByteLen: usize;

    pub const FIXED_LEN: usize = 4;

    /// Parse a `TupleVariationHeader` from the front of `data`.
    pub static fn read(data: FontData, axisCount: u16): TupleVariationHeader! {
        if (data.len() < FIXED_LEN) {
            return ReadError.OutOfBounds;
        }
        const varDataSize = try data.readU16(0);
        const rawTupleIdx = try data.readU16(2);
        const tupleIdx = TupleIndex.fromBits(rawTupleIdx);
        const tupleBytes = try checkedMulUsize(@as(usize, axisCount), 2);

        let totalLen: usize = FIXED_LEN;
        if (tupleIdx.embeddedPeakTuple()) {
            totalLen = try checkedAddUsize(totalLen, tupleBytes);
        }
        if (tupleIdx.intermediateRegion()) {
            totalLen = try checkedAddUsize(totalLen, try checkedMulUsize(tupleBytes, 2));
        }
        if (totalLen > data.len()) {
            return ReadError.OutOfBounds;
        }

        return TupleVariationHeader {
            data: try data.readSubData(0, totalLen),
            axisCount: axisCount,
            variationDataSize: varDataSize,
            tupleIndex: tupleIdx,
            headerByteLen: totalLen,
        };
    }

    pub fn byteLen(): usize {
        return _.headerByteLen;
    }

    /// Embedded peak tuple, if `TupleIndex.EMBEDDED_PEAK_TUPLE` is set.
    pub fn peakTuple(): Tuple? {
        if (!_.tupleIndex.embeddedPeakTuple()) return null;
        const tupleBytes = @as(usize, _.axisCount) * 2;
        const sub = _.data.readSubData(FIXED_LEN, tupleBytes) catch return null;
        return Tuple { data: sub, axisCount: _.axisCount };
    }

    /// Intermediate start tuple, if `TupleIndex.INTERMEDIATE_REGION` is set.
    pub fn intermediateStartTuple(): Tuple? {
        if (!_.tupleIndex.intermediateRegion()) return null;
        const tupleBytes = @as(usize, _.axisCount) * 2;
        const startOff = FIXED_LEN + (if (_.tupleIndex.embeddedPeakTuple()) tupleBytes else 0);
        const sub = _.data.readSubData(startOff, tupleBytes) catch return null;
        return Tuple { data: sub, axisCount: _.axisCount };
    }

    /// Intermediate end tuple, if `TupleIndex.INTERMEDIATE_REGION` is set.
    pub fn intermediateEndTuple(): Tuple? {
        if (!_.tupleIndex.intermediateRegion()) return null;
        const tupleBytes = @as(usize, _.axisCount) * 2;
        const startOff = FIXED_LEN + (if (_.tupleIndex.embeddedPeakTuple()) tupleBytes else 0);
        const endOff = startOff + tupleBytes;
        const sub = _.data.readSubData(endOff, tupleBytes) catch return null;
        return Tuple { data: sub, axisCount: _.axisCount };
    }
}

/// Compute the 16.16 `Fixed` scalar for a peak tuple (with optional intermediate
/// start/end tuples) at normalized coordinates `coords`.
///
/// Returns `null` if the tuple does not apply (scalar == 0).
pub fn computeScalar(
    peak: Tuple,
    interStart: Tuple?,
    interEnd: Tuple?,
    coords: []const F2Dot14,
): Fixed? {
    let scalar: Fixed = Fixed.ONE;
    const nAxes = peak.len();
    let i: usize = 0;
    while (i < nAxes) {
        const peakVal = peak.get(i) orelse F2Dot14.ZERO;
        if (peakVal.bits == 0) {
            i += 1;
            continue;
        }
        const coord: F2Dot14 = if (i < coords.len) coords[i] else F2Dot14.ZERO;
        if (coord.bits == 0) {
            return null;
        }
        if (peakVal.bits == coord.bits) {
            i += 1;
            continue;
        }
        if (sTuple := interStart) {
            if (eTuple := interEnd) {
                const startVal = sTuple.get(i) orelse F2Dot14.ZERO;
                const endVal = eTuple.get(i) orelse F2Dot14.ZERO;
                if (startVal.bits > peakVal.bits || peakVal.bits > endVal.bits ||
                    (startVal.bits < 0 && endVal.bits > 0))
                {
                    i += 1;
                    continue;
                }
                if (coord.bits <= startVal.bits || coord.bits >= endVal.bits) {
                    return null;
                }
                const coordFix = coord.toFixed();
                const peakFix = peakVal.toFixed();
                if (coordFix.bits < peakFix.bits) {
                    const startFix = startVal.toFixed();
                    scalar = scalar.mulDiv(
                        coordFix.wrappingSub(startFix),
                        peakFix.wrappingSub(startFix),
                    );
                } else {
                    const endFix = endVal.toFixed();
                    scalar = scalar.mulDiv(
                        endFix.wrappingSub(coordFix),
                        endFix.wrappingSub(peakFix),
                    );
                }
                i += 1;
                continue;
            }
        }
        const minBound: i16 = if (peakVal.bits < 0) peakVal.bits else 0;
        const maxBound: i16 = if (peakVal.bits > 0) peakVal.bits else 0;
        if (coord.bits < minBound || coord.bits > maxBound) {
            return null;
        }
        scalar = scalar.mulDiv(coord.toFixed(), peakVal.toFixed());
        i += 1;
    }
    if (scalar.bits == 0) return null;
    return scalar;
}

/// Compute the scalar for a `TupleVariationHeader` using optional `sharedTuples`
/// and optional cached shared-tuple `scalars`.
pub fn computeHeaderScalar(
    header: TupleVariationHeader,
    sharedTuples: SharedTuples?,
    coords: []const F2Dot14,
    cachedScalars: []const Fixed,
): Fixed? {
    const interStart = header.intermediateStartTuple();
    const interEnd = header.intermediateEndTuple();
    let peak = Tuple.EMPTY;

    if (sharedIdx := header.tupleIndex.tupleRecordsIndex()) {
        if (interStart == null && @as(usize, sharedIdx) < cachedScalars.len) {
            const cached = cachedScalars[@as(usize, sharedIdx)];
            if (!cached.eql(NOT_COMPUTED)) {
                if (cached.bits == 0) return null;
                return cached;
            }
        }
        const st = sharedTuples orelse return null;
        peak = st.get(@as(usize, sharedIdx)) orelse return null;
    } else {
        peak = header.peakTuple() orelse return null;
    }

    if (peak.len() != @as(usize, header.axisCount)) {
        return null;
    }
    return computeScalar(peak, interStart, interEnd, coords);
}

// ============================================================================
// PackedPointNumbers & PackedPointNumbersIter
// ============================================================================

/// Result of splitting packed point numbers from the front of serialized tuple data.
pub struct SplitPointNumbers {
    pub points: PackedPointNumbers;
    pub remainder: FontData;
}

/// Count and header byte width decoded from the front of `PackedPointNumbers`.
struct PointCountHeader {
    count: u16;
    headerBytes: usize;
}

/// Control byte decoded from a packed point run.
struct PointRunControl {
    count: u8;
    twoBytes: bool;
}

fn readPointRunControl(cursor: *Cursor): PointRunControl? {
    const ctrl = cursor.readU8() catch return null;
    return PointRunControl {
        count: (ctrl & 0x7F) + 1,
        twoBytes: (ctrl & 0x80) != 0,
    };
}

/// OpenType Packed Point Numbers (used by `gvar` and `cvar`).
///
/// A `count == 0` indicates "all points in the glyph / CVT".
pub struct PackedPointNumbers {
    pub data: FontData;

    pub const EMPTY: PackedPointNumbers = PackedPointNumbers { data: FontData.EMPTY };

    pub static fn new(data: FontData): PackedPointNumbers {
        return PackedPointNumbers { data: data };
    }

    /// Split packed point numbers off the front of `data`, returning both the
    /// `PackedPointNumbers` view and the remaining serialized delta data.
    pub static fn splitOffFront(data: FontData): SplitPointNumbers {
        const pts = PackedPointNumbers { data: data };
        const byteLen = pts.totalByteLen();
        const rem = data.splitOff(byteLen) orelse FontData.EMPTY;
        return SplitPointNumbers { points: pts, remainder: rem };
    }

    fn countHeader(): PointCountHeader {
        const first = _.data.readU8(0) catch return PointCountHeader { count: 0, headerBytes: 0 };
        if (first == 0) {
            return PointCountHeader { count: 0, headerBytes: 1 };
        }
        if (first <= 127) {
            return PointCountHeader { count: @as(u16, first), headerBytes: 1 };
        }
        const raw16 = _.data.readU16(0) catch return PointCountHeader { count: 0, headerBytes: 2 };
        const masked: u16 = raw16 & 0x7FFF;
        return PointCountHeader { count: masked, headerBytes: 2 };
    }

    /// Number of explicitly listed points (`0` means "all points").
    pub fn count(): u16 {
        return _.countHeader().count;
    }

    /// Returns `true` if this encodes "all points" (`count == 0`).
    pub fn isAllPoints(): bool {
        return _.count() == 0;
    }

    /// Total encoded byte length of this packed point numbers section.
    pub fn totalByteLen(): usize {
        const hdr = _.countHeader();
        const nPoints = hdr.count;
        let nBytes = hdr.headerBytes;
        if (nPoints == 0) {
            return nBytes;
        }
        let cursor = _.data.cursor();
        cursor.advance(nBytes) catch return nBytes;

        let seen: u32 = 0;
        while (seen < @as(u32, nPoints)) {
            const ctrl = readPointRunControl(&cursor) orelse return nBytes;
            const elemSize: usize = if (ctrl.twoBytes) 2 else 1;
            const runBytes: usize = elemSize * @as(usize, ctrl.count);
            nBytes += 1 + runBytes;
            cursor.advance(runBytes) catch return nBytes;
            seen += @as(u32, ctrl.count);
        }
        return nBytes;
    }

    /// Create an iterator over the decoded point indices.
    pub fn iter(): PackedPointNumbersIter {
        const hdr = _.countHeader();
        let cursor = _.data.cursor();
        cursor.advance(hdr.headerBytes) catch {};
        return PackedPointNumbersIter {
            totalCount: hdr.count,
            seen: 0,
            lastVal: 0,
            runRemaining: 0,
            runTwoBytes: false,
            cursor: cursor,
        };
    }
}

/// Iterator over point indices encoded in `PackedPointNumbers`.
///
/// When `totalCount == 0` ("all points"), yields `0, 1, 2, ...` up to `u16.max`.
pub struct PackedPointNumbersIter {
    pub totalCount: u16;
    pub seen: u16;
    pub lastVal: u16;
    pub runRemaining: u8;
    pub runTwoBytes: bool;
    pub cursor: Cursor;

    pub fn next(*_): u16? {
        if (_.totalCount == 0) {
            const res = _.lastVal;
            const addRes = @addWithOverflow(_.lastVal, @as(u16, 1));
            if (addRes[1] != 0) return null;
            _.lastVal = addRes[0];
            return res;
        }
        if (_.seen >= _.totalCount) {
            return null;
        }
        while (_.runRemaining == 0) {
            const ctrl = readPointRunControl(&_.cursor) orelse return null;
            _.runRemaining = ctrl.count;
            _.runTwoBytes = ctrl.twoBytes;
        }
        _.runRemaining -= 1;
        let delta: u16 = 0;
        if (_.runTwoBytes) {
            delta = _.cursor.readU16() catch return null;
        } else {
            delta = @as(u16, _.cursor.readU8() catch return null);
        }
        const sumRes = @addWithOverflow(_.lastVal, delta);
        if (sumRes[1] != 0) return null;
        _.lastVal = sumRes[0];
        _.seen += 1;
        return _.lastVal;
    }
}

// ============================================================================
// PackedDeltas, DeltaRunType, DeltaRunIter & PackedDeltaFetcher
// ============================================================================

/// Element storage width for a run inside `PackedDeltas`.
pub enum DeltaRunType {
    /// All deltas in the run are 0 (0 bytes per value).
    Zero,
    /// Signed 8-bit deltas (1 byte per value).
    I8,
    /// Signed 16-bit big-endian deltas (2 bytes per value).
    I16,
    /// Signed 32-bit big-endian deltas (4 bytes per value, VARC extension).
    I32,
}

/// Decode `DeltaRunType` from a packed delta control byte.
pub fn deltaRunTypeFromControl(control: u8): DeltaRunType {
    const isZero = (control & DELTAS_ARE_ZERO) != 0;
    const isWords = (control & DELTAS_ARE_WORDS) != 0;
    if (!isZero && !isWords) return DeltaRunType.I8;
    if (!isZero && isWords) return DeltaRunType.I16;
    if (isZero && !isWords) return DeltaRunType.Zero;
    return DeltaRunType.I32;
}

/// Return byte width per element for a `DeltaRunType` (0, 1, 2, or 4).
pub fn deltaRunTypeByteWidth(rt: DeltaRunType): usize {
    if (rt == DeltaRunType.Zero) return 0;
    if (rt == DeltaRunType.I8) return 1;
    if (rt == DeltaRunType.I16) return 2;
    return 4;
}

/// Count all deltas encoded in `data` by scanning control bytes.
pub fn countAllPackedDeltas(data: FontData): usize {
    let total: usize = 0;
    let offset: usize = 0;
    while (offset < data.len()) {
        const control = data.bytes[offset];
        const runCount: usize = @as(usize, control & DELTA_RUN_COUNT_MASK) + 1;
        const width = deltaRunTypeByteWidth(deltaRunTypeFromControl(control));
        total += runCount;
        offset += 1 + runCount * width;
    }
    return total;
}

/// OpenType Packed Deltas stream (used by `gvar`, `cvar`, and `VARC`).
pub struct PackedDeltas {
    pub data: FontData;
    pub expectedCount: usize?;

    pub static fn new(data: FontData, expectedCount: usize): PackedDeltas {
        return PackedDeltas { data: data, expectedCount: expectedCount };
    }

    /// Construct an unbounded `PackedDeltas` view that consumes all runs in `data`.
    pub static fn consumeAll(data: FontData): PackedDeltas {
        return PackedDeltas { data: data, expectedCount: null };
    }

    pub fn countOrCompute(): usize {
        if (c := _.expectedCount) return c;
        return countAllPackedDeltas(_.data);
    }

    pub fn iter(): DeltaRunIter {
        return DeltaRunIter.new(_.data.cursor(), _.expectedCount);
    }

    pub fn fetcher(): PackedDeltaFetcher {
        return PackedDeltaFetcher.new(_.data.asBytes(), _.expectedCount);
    }

    /// Iterator over the first half (X deltas) of a 2D point delta stream.
    pub fn xDeltas(): DeltaRunIter {
        const half = _.countOrCompute() / 2;
        return DeltaRunIter.new(_.data.cursor(), half);
    }

    /// Iterator over the second half (Y deltas) of a 2D point delta stream.
    pub fn yDeltas(): DeltaRunIter {
        const total = _.countOrCompute();
        let it = DeltaRunIter.new(_.data.cursor(), total);
        it.skipFast(total / 2);
        return it;
    }
}

/// Streaming iterator over signed 32-bit deltas decoded from `PackedDeltas`.
pub struct DeltaRunIter {
    pub limit: usize?;
    pub remainingInRun: u8;
    pub valueType: DeltaRunType;
    pub cursor: Cursor;

    pub static fn new(cursor: Cursor, limit: usize?): DeltaRunIter {
        return DeltaRunIter {
            limit: limit,
            remainingInRun: 0,
            valueType: DeltaRunType.I8,
            cursor: cursor,
        };
    }

    fn readNextControl(*_): bool {
        _.remainingInRun = 0;
        const control = _.cursor.readU8() catch return false;
        _.valueType = deltaRunTypeFromControl(control);
        _.remainingInRun = (control & DELTA_RUN_COUNT_MASK) + 1;
        return true;
    }

    /// Fast-forward past `n` delta values without decoding individual elements.
    pub fn skipFast(*_, n: usize) {
        let wanted = n;
        while (wanted > 0) {
            const rem: usize = @as(usize, _.remainingInRun);
            const width = deltaRunTypeByteWidth(_.valueType);
            if (wanted > rem) {
                _.cursor.advance(rem * width) catch {
                    _.remainingInRun = 0;
                    _.limit = 0;
                    return;
                };
                wanted -= rem;
                if (!_.readNextControl()) {
                    _.limit = 0;
                    return;
                }
            } else {
                _.remainingInRun -= @as(u8, @intCast(wanted));
                _.cursor.advance(wanted * width) catch {
                    _.remainingInRun = 0;
                    _.limit = 0;
                    return;
                };
                if (lim := _.limit) {
                    _.limit = if (lim > n) lim - n else 0;
                }
                return;
            }
        }
    }

    pub fn next(*_): i32? {
        if (lim := _.limit) {
            if (lim == 0) return null;
            _.limit = lim - 1;
        }
        if (_.remainingInRun == 0) {
            if (!_.readNextControl()) return null;
        }
        _.remainingInRun -= 1;
        if (_.valueType == DeltaRunType.Zero) {
            return 0;
        }
        if (_.valueType == DeltaRunType.I8) {
            const v = _.cursor.readI8() catch return null;
            return @as(i32, v);
        }
        if (_.valueType == DeltaRunType.I16) {
            const v = _.cursor.readI16() catch return null;
            return @as(i32, v);
        }
        return _.cursor.readI32() catch return null;
    }
}

/// Bulk decoding helper that accumulates scaled packed deltas directly into output slices.
pub struct PackedDeltaFetcher {
    pub data: []const u8;
    pub pos: usize;
    pub runCount: usize;
    pub valueType: DeltaRunType;
    pub remainingTotal: usize?;

    pub static fn new(data: []const u8, count: usize?): PackedDeltaFetcher {
        return PackedDeltaFetcher {
            data: data,
            pos: 0,
            runCount: 0,
            valueType: DeltaRunType.I8,
            remainingTotal: count,
        };
    }

    fn ensureRun(*_): void! {
        if (_.runCount > 0) return;
        if (_.pos >= _.data.len) return ReadError.OutOfBounds;
        const control = _.data[_.pos];
        _.pos += 1;
        _.runCount = @as(usize, control & DELTA_RUN_COUNT_MASK) + 1;
        _.valueType = deltaRunTypeFromControl(control);
        const width = deltaRunTypeByteWidth(_.valueType);
        const needed = _.runCount * width;
        if (_.pos + needed > _.data.len) return ReadError.OutOfBounds;
    }

    /// Skip `n` delta values.
    pub fn skip(*_, n: usize): void! {
        let left = n;
        if (remTot := _.remainingTotal) {
            if (left > remTot) return ReadError.OutOfBounds;
            _.remainingTotal = remTot - left;
        }
        while (left > 0) {
            try _.ensureRun();
            const take = if (left < _.runCount) left else _.runCount;
            const width = deltaRunTypeByteWidth(_.valueType);
            _.pos += take * width;
            _.runCount -= take;
            left -= take;
        }
    }

    /// Accumulate `out.len` scaled `f32` deltas into `out`.
    pub fn addToF32Scaled(*_, out: *[]f32, scale: f32): void! {
        let remaining = out.*.len;
        if (remTot := _.remainingTotal) {
            if (remaining > remTot) return ReadError.OutOfBounds;
            _.remainingTotal = remTot - remaining;
        }
        let idx: usize = 0;
        while (remaining > 0) {
            try _.ensureRun();
            const take = if (remaining < _.runCount) remaining else _.runCount;
            if (_.valueType == DeltaRunType.Zero) {
                idx += take;
            } else if (_.valueType == DeltaRunType.I8) {
                let k: usize = 0;
                while (k < take) {
                    const v = @as(i32, @as(i8, @bitCast(_.data[_.pos + k])));
                    out.*[idx] += @as(f32, @floatFromInt(v)) * scale;
                    idx += 1;
                    k += 1;
                }
                _.pos += take;
            } else if (_.valueType == DeltaRunType.I16) {
                let k: usize = 0;
                while (k < take) {
                    const off = _.pos + k * 2;
                    const v = @as(i32, readBeI16([_.data[off], _.data[off + 1]]));
                    out.*[idx] += @as(f32, @floatFromInt(v)) * scale;
                    idx += 1;
                    k += 1;
                }
                _.pos += take * 2;
            } else {
                let k: usize = 0;
                while (k < take) {
                    const off = _.pos + k * 4;
                    const v = readBeI32([
                        _.data[off],
                        _.data[off + 1],
                        _.data[off + 2],
                        _.data[off + 3],
                    ]);
                    out.*[idx] += @as(f32, @floatFromInt(v)) * scale;
                    idx += 1;
                    k += 1;
                }
                _.pos += take * 4;
            }
            _.runCount -= take;
            remaining -= take;
        }
    }
}

// ============================================================================
// TupleDelta, TupleVariation & TupleVariationData
// ============================================================================

/// A single decoded delta from a `TupleVariation` (2D point delta or 1D scalar delta).
pub struct TupleDelta {
    /// Point index (for `gvar`) or CVT index (for `cvar`).
    pub position: u16;
    /// X coordinate delta (or scalar delta when 1D).
    pub x: i32;
    /// Y coordinate delta (`0` when 1D).
    pub y: i32;

    pub static fn new(position: u16, x: i32, y: i32): TupleDelta {
        return TupleDelta { position: position, x: x, y: y };
    }

    pub static fn scalar(position: u16, delta: i32): TupleDelta {
        return TupleDelta { position: position, x: delta, y: 0 };
    }

    /// Apply a 16.16 `Fixed` scalar to `(x, y)` and return rounded `PointI32`.
    pub fn applyScalar(scalarVal: Fixed): PointI32 {
        const sx = Fixed.fromI32(_.x).mul(scalarVal).toI32();
        const sy = Fixed.fromI32(_.y).mul(scalarVal).toI32();
        return PointI32.new(sx, sy);
    }

    pub fn eql(other: TupleDelta): bool {
        return _.position == other.position && _.x == other.x && _.y == other.y;
    }
}

/// Iterator over `TupleDelta`s in a `TupleVariation`.
pub struct TupleDeltaIter {
    pub cur: usize;
    pub isPoint: bool;
    pub hasSparsePoints: bool;
    pub pointsIter: PackedPointNumbersIter;
    pub nextPoint: usize;
    pub xIter: DeltaRunIter;
    pub yIter: DeltaRunIter;

    pub static fn new(points: PackedPointNumbers, deltas: PackedDeltas, isPoint: bool): TupleDeltaIter {
        let pIter = points.iter();
        let hasSparse = !points.isAllPoints();
        let nextPt: usize = 0;
        if (hasSparse) {
            if (first := pIter.next()) {
                nextPt = @as(usize, first);
            } else {
                hasSparse = false;
            }
        }
        if (isPoint) {
            return TupleDeltaIter {
                cur: 0,
                isPoint: true,
                hasSparsePoints: hasSparse,
                pointsIter: pIter,
                nextPoint: nextPt,
                xIter: deltas.xDeltas(),
                yIter: deltas.yDeltas(),
            };
        }
        return TupleDeltaIter {
            cur: 0,
            isPoint: false,
            hasSparsePoints: hasSparse,
            pointsIter: pIter,
            nextPoint: nextPt,
            xIter: deltas.iter(),
            yIter: DeltaRunIter.new(FontData.EMPTY.cursor(), 0),
        };
    }

    pub fn next(*_): TupleDelta? {
        while (true) {
            let targetPos: usize = _.cur;
            if (_.hasSparsePoints) {
                if (_.cur > _.nextPoint) {
                    const nxt = _.pointsIter.next() orelse return null;
                    _.nextPoint = @as(usize, nxt);
                }
                targetPos = _.nextPoint;
            }
            if (targetPos == _.cur) {
                const dx = _.xIter.next() orelse return null;
                let dy: i32 = 0;
                if (_.isPoint) {
                    dy = _.yIter.next() orelse return null;
                }
                _.cur += 1;
                return TupleDelta.new(@as(u16, @truncate(targetPos)), dx, dy);
            }
            _.cur += 1;
        }
    }
}

/// Pair of `(PackedPointNumbers, FontData)` extracted from a `TupleVariation`.
pub struct TuplePointAndDeltaData {
    pub pointNumbers: PackedPointNumbers;
    pub packedDeltas: FontData;
}

/// A single tuple variation table within `TupleVariationData`.
pub struct TupleVariation {
    pub axisCount: u16;
    pub header: TupleVariationHeader;
    pub sharedTuples: SharedTuples?;
    pub serializedData: FontData;
    pub sharedPointNumbers: PackedPointNumbers?;

    /// Returns `true` if this tuple provides deltas for all points (dense).
    pub fn hasDeltasForAllPoints(): bool {
        if (_.header.tupleIndex.privatePointNumbers()) {
            return PackedPointNumbers.new(_.serializedData).isAllPoints();
        }
        if (shared := _.sharedPointNumbers) {
            return shared.isAllPoints();
        }
        return false;
    }

    /// Return the peak `Tuple` (from shared tuples or embedded header).
    pub fn peak(): Tuple {
        if (sharedIdx := _.header.tupleIndex.tupleRecordsIndex()) {
            if (st := _.sharedTuples) {
                if (t := st.get(@as(usize, sharedIdx))) return t;
            }
        }
        if (emb := _.header.peakTuple()) return emb;
        return Tuple.EMPTY;
    }

    pub fn intermediateStart(): Tuple? {
        return _.header.intermediateStartTuple();
    }

    pub fn intermediateEnd(): Tuple? {
        return _.header.intermediateEndTuple();
    }

    /// Compute the 16.16 `Fixed` scalar for this tuple at `coords`, or `null` if inactive.
    pub fn computeScalarAt(coords: []const F2Dot14): Fixed? {
        const emptyScalars: [0]Fixed = [];
        return computeHeaderScalar(_.header, _.sharedTuples, coords, &emptyScalars);
    }

    /// Extract the point numbers and raw packed deltas buffer for this tuple.
    pub fn pointNumbersAndPackedDeltas(): TuplePointAndDeltaData {
        if (_.header.tupleIndex.privatePointNumbers()) {
            const split = PackedPointNumbers.splitOffFront(_.serializedData);
            return TuplePointAndDeltaData {
                pointNumbers: split.points,
                packedDeltas: split.remainder,
            };
        }
        const shared = _.sharedPointNumbers orelse PackedPointNumbers.EMPTY;
        return TuplePointAndDeltaData {
            pointNumbers: shared,
            packedDeltas: _.serializedData,
        };
    }

    /// Iterate over decoded `TupleDelta`s (`isPoint = true` for 2D `gvar`, `false` for 1D `cvar`).
    pub fn deltas(isPoint: bool): TupleDeltaIter {
        const pd = _.pointNumbersAndPackedDeltas();
        const cnt: usize = @as(usize, pd.pointNumbers.count());
        let packedData = PackedDeltas.consumeAll(pd.packedDeltas);
        if (cnt > 0) {
            packedData = PackedDeltas.new(pd.packedDeltas, if (isPoint) cnt * 2 else cnt);
        }
        return TupleDeltaIter.new(pd.pointNumbers, packedData, isPoint);
    }
}

/// Iterator over `TupleVariationHeader`s in a `TupleVariationData`.
pub struct TupleVariationHeaderIter {
    pub data: FontData;
    pub totalHeaders: usize;
    pub current: usize;
    pub axisCount: u16;

    pub static fn new(data: FontData, totalHeaders: usize, axisCount: u16): TupleVariationHeaderIter {
        return TupleVariationHeaderIter {
            data: data,
            totalHeaders: totalHeaders,
            current: 0,
            axisCount: axisCount,
        };
    }

    pub fn next(*_): TupleVariationHeader?! {
        if (_.current >= _.totalHeaders) return null;
        _.current += 1;
        const hdr = try TupleVariationHeader.read(_.data, _.axisCount);
        _.data = _.data.splitOff(hdr.byteLen()) orelse FontData.EMPTY;
        return hdr;
    }
}

/// Active tuple variation paired with its non-zero 16.16 `Fixed` scalar.
pub struct ActiveTupleVariation {
    pub tuple: TupleVariation;
    pub scalar: Fixed;
}

/// Container for a Tuple Variation Store (`gvar` glyph variation data or `cvar`).
pub struct TupleVariationData {
    pub axisCount: u16;
    pub sharedTuples: SharedTuples?;
    pub sharedPointNumbers: PackedPointNumbers?;
    pub tupleCount: TupleVariationCount;
    pub headerData: FontData;
    pub serializedData: FontData;

    /// Parse a `TupleVariationData` store from `data`.
    pub static fn read(
        data: FontData,
        axisCount: u16,
        sharedTuples: SharedTuples?,
    ): TupleVariationData! {
        if (data.len() < 4) {
            return ReadError.OutOfBounds;
        }
        const rawCount = try data.readU16(0);
        const tupleCount = TupleVariationCount.fromBits(rawCount);
        const dataOffset = try data.readU16(2);
        const dataOffUsize: usize = @as(usize, dataOffset);
        if (dataOffUsize > data.len() || dataOffUsize < 4) {
            return ReadError.OutOfBounds;
        }

        const headerSlice = try data.sliceRangeChecked(4, dataOffUsize);
        let serializedSlice = try data.splitOffChecked(dataOffUsize);
        let sharedPts: PackedPointNumbers? = null;
        if (tupleCount.hasSharedPointNumbers()) {
            const split = PackedPointNumbers.splitOffFront(serializedSlice);
            sharedPts = split.points;
            serializedSlice = split.remainder;
        }

        return TupleVariationData {
            axisCount: axisCount,
            sharedTuples: sharedTuples,
            sharedPointNumbers: sharedPts,
            tupleCount: tupleCount,
            headerData: headerSlice,
            serializedData: serializedSlice,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.tupleCount.count());
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }

    /// Create an iterator over all `TupleVariation`s in this store.
    pub fn tuples(): TupleVariationIter {
        return TupleVariationIter {
            parent: _.*,
            headerIter: TupleVariationHeaderIter.new(_.headerData, _.len(), _.axisCount),
            dataOffset: 0,
        };
    }

    /// Create an iterator over only active `(TupleVariation, Fixed)` pairs at `coords`.
    pub fn activeTuplesAt(coords: []const F2Dot14, cachedScalars: []const Fixed): ActiveTupleVariationIter {
        return ActiveTupleVariationIter {
            parent: _.*,
            headerIter: TupleVariationHeaderIter.new(_.headerData, _.len(), _.axisCount),
            coords: coords,
            cachedScalars: cachedScalars,
            dataOffset: 0,
        };
    }
}

/// Iterator over all `TupleVariation`s in a `TupleVariationData`.
pub struct TupleVariationIter {
    pub parent: TupleVariationData;
    pub headerIter: TupleVariationHeaderIter;
    pub dataOffset: usize;

    pub fn next(*_): TupleVariation? {
        const maybeHdr = _.headerIter.next() catch return null;
        const hdr = maybeHdr orelse return null;
        const dataLen: usize = @as(usize, hdr.variationDataSize);
        const endOff = _.dataOffset + dataLen;
        if (endOff > _.parent.serializedData.len()) return null;
        const varSlice = _.parent.serializedData.sliceRange(_.dataOffset, endOff) orelse return null;
        _.dataOffset = endOff;
        return TupleVariation {
            axisCount: _.parent.axisCount,
            header: hdr,
            sharedTuples: _.parent.sharedTuples,
            serializedData: varSlice,
            sharedPointNumbers: _.parent.sharedPointNumbers,
        };
    }
}

/// Iterator over active `(TupleVariation, Fixed)` pairs at given variation coordinates.
pub struct ActiveTupleVariationIter {
    pub parent: TupleVariationData;
    pub headerIter: TupleVariationHeaderIter;
    pub coords: []const F2Dot14;
    pub cachedScalars: []const Fixed;
    pub dataOffset: usize;

    pub fn next(*_): ActiveTupleVariation? {
        while (true) {
            const maybeHdr = _.headerIter.next() catch return null;
            const hdr = maybeHdr orelse return null;
            const dataLen: usize = @as(usize, hdr.variationDataSize);
            const startOff = _.dataOffset;
            const endOff = startOff + dataLen;
            if (endOff > _.parent.serializedData.len()) return null;
            _.dataOffset = endOff;

            if (scalar := computeHeaderScalar(hdr, _.parent.sharedTuples, _.coords, _.cachedScalars)) {
                const varSlice = _.parent.serializedData.sliceRange(startOff, endOff) orelse return null;
                return ActiveTupleVariation {
                    tuple: TupleVariation {
                        axisCount: _.parent.axisCount,
                        header: hdr,
                        sharedTuples: _.parent.sharedTuples,
                        serializedData: varSlice,
                        sharedPointNumbers: _.parent.sharedPointNumbers,
                    },
                    scalar: scalar,
                };
            }
        }
    }
}
