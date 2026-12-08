// OpenType `fvar` (Font Variations), `avar` (Axis Variations, v1 & v2),
// and `STAT` (Style Attributes) tables.
//
// Ported from `read_fonts::tables::{fvar, avar, stat, instance_record}`
// (crates.io/read-fonts@0.47.0).
// Supports:
// - `Fvar`, `VariationAxisRecord`, `VariationAxisFlags`, `InstanceRecord`,
//   `UserCoordinate`, `userToNormalized` (with full `avar` v1 & v2 support)
// - `Avar`, `SegmentMaps`, `AxisValueMap`, `normalizeCoordinate`, `Avar2`
//   (`axisIndexMap`, `varStore`, `applyAvar2`)
// - `Stat`, `AxisRecord`, `AxisValueFlags`, `AxisValue`, `AxisValueKind`,
//   `AxisValueFormat1`, `AxisValueFormat2`, `AxisValueFormat3`,
//   `AxisValueFormat4`, `AxisValueRecord`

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
import {
    ItemVariationStore,
    DeltaSetIndexMap,
    DeltaSetIndex,
    FloatItemDelta,
} from "./variations.cp";

// ============================================================================
// Table Tags & Constants
// ============================================================================

/// Tag for the `fvar` (Font Variations) table.
pub const FVAR_TAG: Tag = Tag.new(['f', 'v', 'a', 'r']);

/// Tag for the `avar` (Axis Variations) table.
pub const AVAR_TAG: Tag = Tag.new(['a', 'v', 'a', 'r']);

/// Tag for the `STAT` (Style Attributes) table.
pub const STAT_TAG: Tag = Tag.new(['S', 'T', 'A', 'T']);

/// Standard registered OpenType variation axis tags.
pub const AXIS_WGHT: Tag = Tag.new(['w', 'g', 'h', 't']);
pub const AXIS_WDTH: Tag = Tag.new(['w', 'd', 't', 'h']);
pub const AXIS_SLNT: Tag = Tag.new(['s', 'l', 'n', 't']);
pub const AXIS_ITAL: Tag = Tag.new(['i', 't', 'a', 'l']);
pub const AXIS_OPSZ: Tag = Tag.new(['o', 'p', 's', 'z']);

// ============================================================================
// Internal Fixed-Point Helpers
// ============================================================================

fn clampFixed(v: Fixed, lo: Fixed, hi: Fixed): Fixed {
    if (v.bits < lo.bits) return lo;
    if (v.bits > hi.bits) return hi;
    return v;
}

fn roundF64ToI32(value: f64): i32 {
    if (value >= 0.0) {
        return @as(i32, @intFromFloat(value + 0.5));
    }
    return @as(i32, @intFromFloat(value - 0.5));
}

fn applyAvar2Delta(coord: Fixed, delta2Dot14: f64): Fixed {
    // HarfBuzz keeps the avar1 result in 16.16 through the avar2 add, and
    // converts the avar2 delta from 2.14 units by multiplying by 4.
    const deltaBits = roundF64ToI32(delta2Dot14 * 4.0);
    return Fixed.fromBits(coord.bits +% deltaBits);
}

// ============================================================================
// Fvar Table (`VariationAxisRecord`, `InstanceRecord`, `Fvar`)
// ============================================================================

/// A `(Tag, Fixed)` user-space variation coordinate setting (e.g. `('wght', 700.0)`).
pub struct UserCoordinate {
    pub tag: Tag;
    pub value: Fixed;

    pub static fn new(tag: Tag, value: Fixed): UserCoordinate {
        return UserCoordinate { tag: tag, value: value };
    }

    pub static fn fromF64(tag: Tag, value: f64): UserCoordinate {
        return UserCoordinate { tag: tag, value: Fixed.fromF64(value) };
    }
}

/// Axis flags in `VariationAxisRecord`.
pub struct VariationAxisFlags {
    pub bits: u16;

    /// Bit 0 (0x0001): Axis should not be exposed directly in user interfaces.
    pub const HIDDEN_AXIS: u16 = 0x0001;

    pub static fn fromBits(bits: u16): VariationAxisFlags {
        return VariationAxisFlags { bits: bits };
    }

    pub fn isHidden(): bool {
        return (_.bits & HIDDEN_AXIS) != 0;
    }

    pub fn toBits(): u16 {
        return _.bits;
    }
}

/// A 20-byte `VariationAxisRecord` from the `fvar` table.
pub struct VariationAxisRecord {
    /// 4-character axis tag (e.g. `wght`, `wdth`, `opsz`).
    pub axisTag: Tag;
    /// Minimum coordinate value for the axis in user space.
    pub minValue: Fixed;
    /// Default coordinate value for the axis in user space.
    pub defaultValue: Fixed;
    /// Maximum coordinate value for the axis in user space.
    pub maxValue: Fixed;
    /// Axis qualifiers (bit 0 = `HIDDEN_AXIS`).
    pub flags: u16;
    /// `name` table ID for the display name of this axis.
    pub axisNameId: NameId;

    pub const RAW_BYTE_LEN: usize = 20;

    /// Parse a `VariationAxisRecord` at `offset` in `data`.
    pub static fn read(data: FontData, offset: usize): VariationAxisRecord! {
        if (offset + RAW_BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return VariationAxisRecord {
            axisTag: try data.readTag(offset),
            minValue: try data.readFixed(offset + 4),
            defaultValue: try data.readFixed(offset + 8),
            maxValue: try data.readFixed(offset + 12),
            flags: try data.readU16(offset + 16),
            axisNameId: try data.readNameId(offset + 18),
        };
    }

    pub fn isHidden(): bool {
        return (_.flags & VariationAxisFlags.HIDDEN_AXIS) != 0;
    }

    /// Normalize a user-space coordinate `value` into `[-1.0, 1.0]` as 16.16 `Fixed`.
    ///
    /// Matches OpenType `fvar` normalization and `read-fonts::VariationAxisRecord::normalize`.
    pub fn normalize(value: Fixed): Fixed {
        const minVal = _.minValue;
        const defVal = _.defaultValue;
        const maxVal = if (_.maxValue.bits >= minVal.bits) _.maxValue else minVal;
        const clamped = clampFixed(value, minVal, maxVal);

        let result: Fixed = Fixed.ZERO;
        if (clamped.bits < defVal.bits) {
            const num = defVal.saturatingSub(clamped);
            const den = defVal.saturatingSub(minVal);
            result = num.div(den).neg();
        } else if (clamped.bits > defVal.bits) {
            const num = clamped.saturatingSub(defVal);
            const den = maxVal.saturatingSub(defVal);
            result = num.div(den);
        }
        return clampFixed(result, Fixed.NEG_ONE, Fixed.ONE);
    }

    /// Normalize a user-space coordinate directly to `F2Dot14`.
    pub fn normalizeToF2Dot14(value: Fixed): F2Dot14 {
        return _.normalize(value).toF2Dot14();
    }

    pub fn eql(other: VariationAxisRecord): bool {
        return _.axisTag.eql(other.axisTag) &&
            _.minValue.eql(other.minValue) &&
            _.defaultValue.eql(other.defaultValue) &&
            _.maxValue.eql(other.maxValue) &&
            _.flags == other.flags &&
            _.axisNameId.eql(other.axisNameId);
    }
}

/// Zero-copy array of big-endian `Fixed` coordinates inside an `InstanceRecord`.
pub struct FixedArray {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): FixedArray! {
        const byteLen = try checkedMulUsize(count, 4);
        const sub = try data.readSubData(offset, byteLen);
        return FixedArray { data: sub, count: count };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): Fixed? {
        if (index >= _.count) return null;
        return _.data.readFixed(index * 4) catch return null;
    }
}

/// Named style instance record from the `fvar` table.
pub struct InstanceRecord {
    /// `name` table ID for the subfamily name of this instance.
    pub subfamilyNameId: NameId;
    /// Reserved flags (0).
    pub flags: u16;
    /// User-space coordinates for each variation axis (`axisCount` entries).
    pub coordinates: FixedArray;
    /// Optional `name` table ID for the PostScript name of this instance
    /// (`null` if omitted or `0xFFFF`).
    pub postScriptNameId: NameId?;

    /// Parse an `InstanceRecord` from `data` with known `numAxes` and `instanceSize`.
    pub static fn read(data: FontData, numAxes: u16, instanceSize: u16): InstanceRecord! {
        const axesLen: usize = @as(usize, numAxes);
        const instSize: usize = @as(usize, instanceSize);
        const commonLen = try checkedAddUsize(4, try checkedMulUsize(axesLen, 4));
        if (instSize < commonLen || data.len() < commonLen) {
            return ReadError.OutOfBounds;
        }
        const subNameId = try data.readNameId(0);
        const rawFlags = try data.readU16(2);
        const coords = try FixedArray.new(data, 4, axesLen);

        let psNameId: NameId? = null;
        if (instSize >= commonLen + 2 && data.len() >= commonLen + 2) {
            const candidate = try data.readNameId(commonLen);
            if (candidate.raw != 0xFFFF) {
                psNameId = candidate;
            }
        }

        return InstanceRecord {
            subfamilyNameId: subNameId,
            flags: rawFlags,
            coordinates: coords,
            postScriptNameId: psNameId,
        };
    }

    pub fn axisCount(): usize {
        return _.coordinates.len();
    }

    pub fn coordinate(axisIndex: usize): Fixed? {
        return _.coordinates.get(axisIndex);
    }
}

/// The OpenType `fvar` (Font Variations) table.
pub struct Fvar {
    pub data: FontData;
    pub version: MajorMinor;
    pub axesArrayOffset: Offset16;
    pub axisCount: u16;
    pub axisSize: u16;
    pub instanceCount: u16;
    pub instanceSize: u16;

    pub const HEADER_SIZE: usize = 16;

    /// Parse an `fvar` table from `data`.
    pub static fn read(data: FontData): Fvar! {
        if (data.len() < HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        const version = try data.readMajorMinor(0);
        const axesArrayOffset = try data.readOffset16(4);
        // offset 6..8 is reserved (must be 2 per spec, tolerated on read)
        const axisCount = try data.readU16(8);
        const axisSize = try data.readU16(10);
        const instanceCount = try data.readU16(12);
        const instanceSize = try data.readU16(14);

        if (axisSize < VariationAxisRecord.RAW_BYTE_LEN) {
            return ReadError.MalformedData;
        }
        const axesOff = axesArrayOffset.toUsize();
        const axesTotal = try checkedMulUsize(@as(usize, axisCount), @as(usize, axisSize));
        const instStart = try checkedAddUsize(axesOff, axesTotal);
        if (instStart > data.len()) {
            return ReadError.OutOfBounds;
        }
        const instTotal = try checkedMulUsize(@as(usize, instanceCount), @as(usize, instanceSize));
        const totalEnd = try checkedAddUsize(instStart, instTotal);
        if (totalEnd > data.len()) {
            return ReadError.OutOfBounds;
        }

        return Fvar {
            data: data,
            version: version,
            axesArrayOffset: axesArrayOffset,
            axisCount: axisCount,
            axisSize: axisSize,
            instanceCount: instanceCount,
            instanceSize: instanceSize,
        };
    }

    /// Number of variation axes defined in the font.
    pub fn numAxes(): usize {
        return @as(usize, _.axisCount);
    }

    /// Number of named instances defined in the font.
    pub fn numInstances(): usize {
        return @as(usize, _.instanceCount);
    }

    /// Read the `VariationAxisRecord` at `index`.
    pub fn axis(index: usize): VariationAxisRecord! {
        if (index >= @as(usize, _.axisCount)) {
            return ReadError.OutOfBounds;
        }
        const off = _.axesArrayOffset.toUsize() + index * @as(usize, _.axisSize);
        return VariationAxisRecord.read(_.data, off);
    }

    /// Find the first `VariationAxisRecord` matching `tag`, if any.
    pub fn findAxis(tag: Tag): VariationAxisRecord? {
        const n = _.numAxes();
        let i: usize = 0;
        while (i < n) {
            const ax = _.axis(i) catch return null;
            if (ax.axisTag.eql(tag)) return ax;
            i += 1;
        }
        return null;
    }

    /// Find the index of the first axis matching `tag`, if any.
    pub fn findAxisIndex(tag: Tag): usize? {
        const n = _.numAxes();
        let i: usize = 0;
        while (i < n) {
            const ax = _.axis(i) catch return null;
            if (ax.axisTag.eql(tag)) return i;
            i += 1;
        }
        return null;
    }

    /// Read the `InstanceRecord` at `index`.
    pub fn instance(index: usize): InstanceRecord! {
        if (index >= @as(usize, _.instanceCount)) {
            return ReadError.OutOfBounds;
        }
        const axesTotal = @as(usize, _.axisCount) * @as(usize, _.axisSize);
        const instStart = _.axesArrayOffset.toUsize() + axesTotal;
        const off = instStart + index * @as(usize, _.instanceSize);
        const sub = try _.data.readSubData(off, @as(usize, _.instanceSize));
        return InstanceRecord.read(sub, _.axisCount, _.instanceSize);
    }

    /// Convert unordered user-space coordinates into normalized `F2Dot14` coordinates
    /// in axis order, applying optional `avar` v1 segment maps and `avar` v2
    /// multi-axis `ItemVariationStore` remapping.
    pub fn userToNormalized(
        avar: Avar?,
        userCoords: []const UserCoordinate,
        normalizedCoords: *[]F2Dot14,
    ) {
        let idx: usize = 0;
        while (idx < normalizedCoords.*.len) {
            normalizedCoords.*[idx] = F2Dot14.ZERO;
            idx += 1;
        }

        const nAxes = _.numAxes();
        const actualLen = if (nAxes < normalizedCoords.*.len) nAxes else normalizedCoords.*.len;
        if (actualLen == 0) return;

        // Stack scratch buffer for up to 128 axes (covers 99.99% of variable fonts).
        let fixedBuf: [128]Fixed = undefined;
        const capLen = if (actualLen < 128) actualLen else 128;
        let i: usize = 0;
        while (i < capLen) {
            fixedBuf[i] = Fixed.ZERO;
            i += 1;
        }

        // Step 1: Normalize each user coordinate against all matching axes.
        let u: usize = 0;
        while (u < userCoords.len) {
            const uc = userCoords[u];
            i = 0;
            while (i < capLen) {
                const ax = _.axis(i) catch {
                    i += 1;
                    continue;
                };
                if (ax.axisTag.eql(uc.tag)) {
                    fixedBuf[i] = ax.normalize(uc.value);
                }
                i += 1;
            }
            u += 1;
        }

        // Step 2: Apply avar v1 piecewise linear segment maps if present.
        if (av := avar) {
            i = 0;
            while (i < capLen) {
                if (seg := av.segmentMap(i)) {
                    fixedBuf[i] = seg.apply(fixedBuf[i]);
                }
                i += 1;
            }

            // Step 3: Apply avar v2 ItemVariationStore if version >= 2.0.
            if (av.isAvar2()) {
                let coords2Dot14: [128]F2Dot14 = undefined;
                i = 0;
                while (i < capLen) {
                    coords2Dot14[i] = fixedBuf[i].toF2Dot14();
                    i += 1;
                }
                const maybeStore = av.varStore() catch null;
                const maybeMap = av.axisIndexMap() catch null;
                if (store := maybeStore) {
                    i = 0;
                    while (i < capLen) {
                        let varIdx = DeltaSetIndex.new(0, @as(u16, @truncate(i)));
                        if (idxMap := maybeMap) {
                            varIdx = idxMap.get(@as(u32, @intCast(i))) catch {
                                i += 1;
                                continue;
                            };
                        }
                        if (delta := store.computeDelta(varIdx, coords2Dot14[0..capLen])) {
                            fixedBuf[i] = clampFixed(
                                applyAvar2Delta(fixedBuf[i], delta.toF64()),
                                Fixed.NEG_ONE,
                                Fixed.ONE,
                            );
                        }
                        i += 1;
                    }
                }
            }
        }

        // Step 4: Convert final 16.16 Fixed coordinates to 2.14 F2Dot14.
        i = 0;
        while (i < capLen) {
            normalizedCoords.*[i] = fixedBuf[i].toF2Dot14();
            i += 1;
        }
    }
}

// ============================================================================
// Avar Table (`AxisValueMap`, `SegmentMaps`, `Avar`, `Avar2`)
// ============================================================================

/// A single `(fromCoordinate, toCoordinate)` correspondence pair in `avar`.
pub struct AxisValueMap {
    pub fromCoordinate: F2Dot14;
    pub toCoordinate: F2Dot14;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn new(fromCoord: F2Dot14, toCoord: F2Dot14): AxisValueMap {
        return AxisValueMap {
            fromCoordinate: fromCoord,
            toCoordinate: toCoord,
        };
    }

    pub static fn read(data: FontData, offset: usize): AxisValueMap! {
        return AxisValueMap {
            fromCoordinate: try data.readF2Dot14(offset),
            toCoordinate: try data.readF2Dot14(offset + 2),
        };
    }

    pub fn eql(other: AxisValueMap): bool {
        return _.fromCoordinate.eql(other.fromCoordinate) &&
            _.toCoordinate.eql(other.toCoordinate);
    }
}

/// Piecewise linear segment map for one variation axis in the `avar` table.
pub struct SegmentMaps {
    pub data: FontData;
    pub positionMapCount: u16;

    pub static fn read(data: FontData): SegmentMaps! {
        const count = try data.readU16(0);
        const mapsBytes = try checkedMulUsize(@as(usize, count), AxisValueMap.RAW_BYTE_LEN);
        const total = try checkedAddUsize(2, mapsBytes);
        const sub = try data.readSubData(0, total);
        return SegmentMaps {
            data: sub,
            positionMapCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.positionMapCount);
    }

    pub fn isEmpty(): bool {
        return _.positionMapCount == 0;
    }

    pub fn byteLen(): usize {
        return 2 + @as(usize, _.positionMapCount) * AxisValueMap.RAW_BYTE_LEN;
    }

    pub fn get(index: usize): AxisValueMap? {
        if (index >= @as(usize, _.positionMapCount)) return null;
        return AxisValueMap.read(_.data, 2 + index * AxisValueMap.RAW_BYTE_LEN) catch return null;
    }

    /// Apply the piecewise linear `avar` mapping to `coord` (16.16 `Fixed`),
    /// matching HarfBuzz's extended `avar` behavior (duplicate cap trimming,
    /// multiple identical `from` tie-breaking, and out-of-range shift).
    pub fn apply(coord: Fixed): Fixed {
        const count = _.len();
        if (count == 0) return coord;
        if (count == 1) {
            const m0 = _.get(0) orelse return coord;
            return coord.wrappingSub(m0.fromCoordinate.toFixed()).wrappingAdd(m0.toCoordinate.toFixed());
        }

        const neg1 = Fixed.NEG_ONE;
        const pos1 = Fixed.ONE;
        let start: usize = 0;
        let end: usize = count;

        // Trim leading duplicate (-1, -1) cap if present.
        const firstM = _.get(0) orelse return coord;
        const secondM = _.get(1) orelse return coord;
        if (firstM.fromCoordinate.toFixed().eql(neg1) &&
            firstM.toCoordinate.toFixed().eql(neg1) &&
            secondM.fromCoordinate.toFixed().eql(neg1))
        {
            start = 1;
        }

        // Trim trailing duplicate (1, 1) cap if present.
        if (end - start >= 2) {
            const lastM = _.get(end - 1) orelse return coord;
            const prevM = _.get(end - 2) orelse return coord;
            if (lastM.fromCoordinate.toFixed().eql(pos1) &&
                lastM.toCoordinate.toFixed().eql(pos1) &&
                prevM.fromCoordinate.toFixed().eql(pos1))
            {
                end -= 1;
            }
        }

        // Search for exact match on `fromCoordinate`.
        let i: usize = start;
        while (i < end) {
            const m = _.get(i) orelse break;
            if (coord.eql(m.fromCoordinate.toFixed())) break;
            i += 1;
        }

        if (i < end) {
            let j: usize = i;
            while (j + 1 < end) {
                const mn = _.get(j + 1) orelse break;
                if (!coord.eql(mn.fromCoordinate.toFixed())) break;
                j += 1;
            }
            if (i == j) {
                const m = _.get(i) orelse return coord;
                return m.toCoordinate.toFixed();
            }
            if (i + 2 == j) {
                const m = _.get(i + 1) orelse return coord;
                return m.toCoordinate.toFixed();
            }
            if (coord.bits < 0) {
                const mj = _.get(j) orelse return coord;
                return mj.toCoordinate.toFixed();
            }
            if (coord.bits > 0) {
                const mi = _.get(i) orelse return coord;
                return mi.toCoordinate.toFixed();
            }
            const mi = _.get(i) orelse return coord;
            const mj = _.get(j) orelse return coord;
            const ti = mi.toCoordinate.toFixed();
            const tj = mj.toCoordinate.toFixed();
            return if (ti.abs().bits < tj.abs().bits) ti else tj;
        }

        // Not an exact match: find bounding segment `[k - 1, k]`.
        let k: usize = start;
        while (k < end) {
            const m = _.get(k) orelse break;
            if (coord.bits < m.fromCoordinate.toFixed().bits) break;
            k += 1;
        }

        if (k == start) {
            const ms = _.get(start) orelse return coord;
            return coord.wrappingSub(ms.fromCoordinate.toFixed()).wrappingAdd(ms.toCoordinate.toFixed());
        }
        if (k == end) {
            const me = _.get(end - 1) orelse return coord;
            return coord.wrappingSub(me.fromCoordinate.toFixed()).wrappingAdd(me.toCoordinate.toFixed());
        }

        const before = _.get(k - 1) orelse return coord;
        const after = _.get(k) orelse return coord;
        const bf = before.fromCoordinate.toFixed();
        const bt = before.toCoordinate.toFixed();
        const af = after.fromCoordinate.toFixed();
        const at = after.toCoordinate.toFixed();
        const denom = af.wrappingSub(bf);
        if (denom.bits == 0) return bt;
        return bt.wrappingAdd(at.wrappingSub(bt).mulDiv(coord.wrappingSub(bf), denom));
    }
}

/// Top-level helper to normalize a single coordinate through an `VariationAxisRecord`
/// and an optional `SegmentMaps`.
pub fn normalizeCoordinate(axisRec: VariationAxisRecord, segMap: SegmentMaps?, userValue: Fixed): F2Dot14 {
    let norm = axisRec.normalize(userValue);
    if (sm := segMap) {
        norm = sm.apply(norm);
    }
    return clampFixed(norm, Fixed.NEG_ONE, Fixed.ONE).toF2Dot14();
}

/// The OpenType `avar` (Axis Variations) table, supporting both Version 1.0 and Version 2.0 (`avar2`).
pub struct Avar {
    pub data: FontData;
    pub version: MajorMinor;
    pub axisCount: u16;
    /// Byte offset where the `axisSegmentMaps` variable-length array ends.
    pub segmentMapsEndOffset: usize;
    /// `avar` v2 nullable offset to `DeltaSetIndexMap` (0 for v1.0).
    pub axisIndexMapOffset: Offset32;
    /// `avar` v2 nullable offset to `ItemVariationStore` (0 for v1.0).
    pub varStoreOffset: Offset32;

    pub const HEADER_SIZE: usize = 8;

    /// Parse an `avar` table (v1.0 or v2.0) from `data`.
    pub static fn read(data: FontData): Avar! {
        if (data.len() < HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        const version = try data.readMajorMinor(0);
        // offset 4..6 is reserved
        const axisCount = try data.readU16(6);

        // Walk the variable-length `axisSegmentMaps` array to validate bounds and
        // locate the `avar` v2 fields that immediately follow.
        let pos: usize = HEADER_SIZE;
        let i: usize = 0;
        while (i < @as(usize, axisCount)) {
            const sub = try data.splitOffChecked(pos);
            const seg = try SegmentMaps.read(sub);
            pos = try checkedAddUsize(pos, seg.byteLen());
            i += 1;
        }

        let idxMapOff = Offset32.new(0);
        let storeOff = Offset32.new(0);
        if (version.major >= 2) {
            if (pos + 8 > data.len()) {
                return ReadError.OutOfBounds;
            }
            idxMapOff = try data.readOffset32(pos);
            storeOff = try data.readOffset32(pos + 4);
        }

        return Avar {
            data: data,
            version: version,
            axisCount: axisCount,
            segmentMapsEndOffset: pos,
            axisIndexMapOffset: idxMapOff,
            varStoreOffset: storeOff,
        };
    }

    pub fn isAvar2(): bool {
        return _.version.major >= 2;
    }

    pub fn numAxes(): usize {
        return @as(usize, _.axisCount);
    }

    /// Read the `SegmentMaps` for axis `axisIndex`, or `null` if out of bounds.
    pub fn segmentMap(axisIndex: usize): SegmentMaps? {
        if (axisIndex >= @as(usize, _.axisCount)) return null;
        let pos: usize = HEADER_SIZE;
        let i: usize = 0;
        while (i <= axisIndex) {
            const sub = _.data.splitOff(pos) orelse return null;
            const seg = SegmentMaps.read(sub) catch return null;
            if (i == axisIndex) return seg;
            pos += seg.byteLen();
            i += 1;
        }
        return null;
    }

    /// Resolve the `avar` v2 `DeltaSetIndexMap`, if present.
    pub fn axisIndexMap(): DeltaSetIndexMap?! {
        if (!_.isAvar2() || _.axisIndexMapOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.axisIndexMapOffset);
        return try DeltaSetIndexMap.read(sub);
    }

    /// Resolve the `avar` v2 `ItemVariationStore`, if present.
    pub fn varStore(): ItemVariationStore?! {
        if (!_.isAvar2() || _.varStoreOffset.isNull()) return null;
        const sub = try _.data.resolveOffset32(_.varStoreOffset);
        return try ItemVariationStore.read(sub);
    }
}

// ============================================================================
// STAT Table (`AxisRecord`, `AxisValueFlags`, `AxisValueFormat1..4`, `Stat`)
// ============================================================================

/// An 8-byte design axis record from the `STAT` table.
pub struct AxisRecord {
    pub axisTag: Tag;
    pub axisNameId: NameId;
    pub axisOrdering: u16;

    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): AxisRecord! {
        if (offset + RAW_BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return AxisRecord {
            axisTag: try data.readTag(offset),
            axisNameId: try data.readNameId(offset + 4),
            axisOrdering: try data.readU16(offset + 6),
        };
    }

    pub fn eql(other: AxisRecord): bool {
        return _.axisTag.eql(other.axisTag) &&
            _.axisNameId.eql(other.axisNameId) &&
            _.axisOrdering == other.axisOrdering;
    }
}

/// Bitfield flags for `STAT` Axis Value tables.
pub struct AxisValueFlags {
    pub bits: u16;

    /// Bit 0 (0x0001): Axis value represents an older sibling font attribute.
    pub const OLDER_SIBLING_FONT_ATTRIBUTE: u16 = 0x0001;
    /// Bit 1 (0x0002): Name may be elided when forming style names.
    pub const ELIDABLE_AXIS_VALUE_NAME: u16 = 0x0002;

    pub static fn fromBits(bits: u16): AxisValueFlags {
        return AxisValueFlags { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isOlderSiblingFontAttribute(): bool {
        return (_.bits & OLDER_SIBLING_FONT_ATTRIBUTE) != 0;
    }

    pub fn isElidable(): bool {
        return (_.bits & ELIDABLE_AXIS_VALUE_NAME) != 0;
    }

    pub fn eql(other: AxisValueFlags): bool {
        return _.bits == other.bits;
    }
}

/// `STAT` Axis Value Table Format 1 (single discrete axis value).
pub struct AxisValueFormat1 {
    pub axisIndex: u16;
    pub flags: AxisValueFlags;
    pub valueNameId: NameId;
    pub value: Fixed;

    pub const MIN_SIZE: usize = 12;

    pub static fn read(data: FontData): AxisValueFormat1! {
        if (data.len() < MIN_SIZE) return ReadError.OutOfBounds;
        const fmt = try data.readU16(0);
        if (fmt != 1) return ReadError.InvalidFormat;
        return AxisValueFormat1 {
            axisIndex: try data.readU16(2),
            flags: AxisValueFlags.fromBits(try data.readU16(4)),
            valueNameId: try data.readNameId(6),
            value: try data.readFixed(8),
        };
    }
}

/// `STAT` Axis Value Table Format 2 (nominal value with `[rangeMinValue, rangeMaxValue]`).
pub struct AxisValueFormat2 {
    pub axisIndex: u16;
    pub flags: AxisValueFlags;
    pub valueNameId: NameId;
    pub nominalValue: Fixed;
    pub rangeMinValue: Fixed;
    pub rangeMaxValue: Fixed;

    pub const MIN_SIZE: usize = 20;

    pub static fn read(data: FontData): AxisValueFormat2! {
        if (data.len() < MIN_SIZE) return ReadError.OutOfBounds;
        const fmt = try data.readU16(0);
        if (fmt != 2) return ReadError.InvalidFormat;
        return AxisValueFormat2 {
            axisIndex: try data.readU16(2),
            flags: AxisValueFlags.fromBits(try data.readU16(4)),
            valueNameId: try data.readNameId(6),
            nominalValue: try data.readFixed(8),
            rangeMinValue: try data.readFixed(12),
            rangeMaxValue: try data.readFixed(16),
        };
    }

    pub fn containsValue(v: Fixed): bool {
        return v.bits >= _.rangeMinValue.bits && v.bits <= _.rangeMaxValue.bits;
    }
}

/// `STAT` Axis Value Table Format 3 (axis value with style-linked value, e.g. Regular -> Bold).
pub struct AxisValueFormat3 {
    pub axisIndex: u16;
    pub flags: AxisValueFlags;
    pub valueNameId: NameId;
    pub value: Fixed;
    pub linkedValue: Fixed;

    pub const MIN_SIZE: usize = 16;

    pub static fn read(data: FontData): AxisValueFormat3! {
        if (data.len() < MIN_SIZE) return ReadError.OutOfBounds;
        const fmt = try data.readU16(0);
        if (fmt != 3) return ReadError.InvalidFormat;
        return AxisValueFormat3 {
            axisIndex: try data.readU16(2),
            flags: AxisValueFlags.fromBits(try data.readU16(4)),
            valueNameId: try data.readNameId(6),
            value: try data.readFixed(8),
            linkedValue: try data.readFixed(12),
        };
    }
}

/// Single `(axisIndex, value)` pair inside a `STAT` `AxisValueFormat4`.
pub struct AxisValueRecord {
    pub axisIndex: u16;
    pub value: Fixed;

    pub const RAW_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): AxisValueRecord! {
        return AxisValueRecord {
            axisIndex: try data.readU16(offset),
            value: try data.readFixed(offset + 2),
        };
    }
}

/// `STAT` Axis Value Table Format 4 (multi-axis combination).
pub struct AxisValueFormat4 {
    pub data: FontData;
    pub axisCount: u16;
    pub flags: AxisValueFlags;
    pub valueNameId: NameId;

    pub const MIN_SIZE: usize = 8;

    pub static fn read(data: FontData): AxisValueFormat4! {
        if (data.len() < MIN_SIZE) return ReadError.OutOfBounds;
        const fmt = try data.readU16(0);
        if (fmt != 4) return ReadError.InvalidFormat;
        const axisCount = try data.readU16(2);
        const rawFlags = try data.readU16(4);
        const nameId = try data.readNameId(6);
        const recsBytes = try checkedMulUsize(@as(usize, axisCount), AxisValueRecord.RAW_BYTE_LEN);
        const total = try checkedAddUsize(MIN_SIZE, recsBytes);
        if (total > data.len()) return ReadError.OutOfBounds;
        return AxisValueFormat4 {
            data: try data.readSubData(0, total),
            axisCount: axisCount,
            flags: AxisValueFlags.fromBits(rawFlags),
            valueNameId: nameId,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.axisCount);
    }

    pub fn getRecord(index: usize): AxisValueRecord? {
        if (index >= @as(usize, _.axisCount)) return null;
        return AxisValueRecord.read(_.data, MIN_SIZE + index * AxisValueRecord.RAW_BYTE_LEN) catch return null;
    }
}

/// Discriminant for `AxisValue`.
pub enum AxisValueKind {
    Format1,
    Format2,
    Format3,
    Format4,
}

/// Unified `STAT` Axis Value table covering Formats 1, 2, 3, and 4.
pub struct AxisValue {
    pub kind: AxisValueKind;
    pub format1: AxisValueFormat1;
    pub format2: AxisValueFormat2;
    pub format3: AxisValueFormat3;
    pub format4: AxisValueFormat4;

    const EMPTY_F1: AxisValueFormat1 = AxisValueFormat1 {
        axisIndex: 0,
        flags: AxisValueFlags { bits: 0 },
        valueNameId: NameId.new(0),
        value: Fixed.ZERO,
    };
    const EMPTY_F2: AxisValueFormat2 = AxisValueFormat2 {
        axisIndex: 0,
        flags: AxisValueFlags { bits: 0 },
        valueNameId: NameId.new(0),
        nominalValue: Fixed.ZERO,
        rangeMinValue: Fixed.ZERO,
        rangeMaxValue: Fixed.ZERO,
    };
    const EMPTY_F3: AxisValueFormat3 = AxisValueFormat3 {
        axisIndex: 0,
        flags: AxisValueFlags { bits: 0 },
        valueNameId: NameId.new(0),
        value: Fixed.ZERO,
        linkedValue: Fixed.ZERO,
    };
    const EMPTY_F4: AxisValueFormat4 = AxisValueFormat4 {
        data: FontData.EMPTY,
        axisCount: 0,
        flags: AxisValueFlags { bits: 0 },
        valueNameId: NameId.new(0),
    };

    /// Parse an `AxisValue` (Format 1, 2, 3, or 4) from `data`.
    pub static fn read(data: FontData): AxisValue! {
        const fmt = try data.readU16(0);
        if (fmt == 1) {
            return AxisValue {
                kind: AxisValueKind.Format1,
                format1: try AxisValueFormat1.read(data),
                format2: EMPTY_F2,
                format3: EMPTY_F3,
                format4: EMPTY_F4,
            };
        } else if (fmt == 2) {
            return AxisValue {
                kind: AxisValueKind.Format2,
                format1: EMPTY_F1,
                format2: try AxisValueFormat2.read(data),
                format3: EMPTY_F3,
                format4: EMPTY_F4,
            };
        } else if (fmt == 3) {
            return AxisValue {
                kind: AxisValueKind.Format3,
                format1: EMPTY_F1,
                format2: EMPTY_F2,
                format3: try AxisValueFormat3.read(data),
                format4: EMPTY_F4,
            };
        } else if (fmt == 4) {
            return AxisValue {
                kind: AxisValueKind.Format4,
                format1: EMPTY_F1,
                format2: EMPTY_F2,
                format3: EMPTY_F3,
                format4: try AxisValueFormat4.read(data),
            };
        }
        return ReadError.InvalidFormat;
    }

    pub fn flags(): AxisValueFlags {
        if (_.kind == AxisValueKind.Format1) return _.format1.flags;
        if (_.kind == AxisValueKind.Format2) return _.format2.flags;
        if (_.kind == AxisValueKind.Format3) return _.format3.flags;
        return _.format4.flags;
    }

    pub fn valueNameId(): NameId {
        if (_.kind == AxisValueKind.Format1) return _.format1.valueNameId;
        if (_.kind == AxisValueKind.Format2) return _.format2.valueNameId;
        if (_.kind == AxisValueKind.Format3) return _.format3.valueNameId;
        return _.format4.valueNameId;
    }

    /// Return the primary axis value for Formats 1, 2 (nominalValue), and 3; `null` for Format 4.
    pub fn value(): Fixed? {
        if (_.kind == AxisValueKind.Format1) return _.format1.value;
        if (_.kind == AxisValueKind.Format2) return _.format2.nominalValue;
        if (_.kind == AxisValueKind.Format3) return _.format3.value;
        return null;
    }

    /// Return the linked value for Format 3, or `null` for other formats.
    pub fn linkedValue(): Fixed? {
        if (_.kind == AxisValueKind.Format3) return _.format3.linkedValue;
        return null;
    }

    /// Return the single axis index for Formats 1, 2, and 3; `null` for Format 4.
    pub fn axisIndex(): u16? {
        if (_.kind == AxisValueKind.Format1) return _.format1.axisIndex;
        if (_.kind == AxisValueKind.Format2) return _.format2.axisIndex;
        if (_.kind == AxisValueKind.Format3) return _.format3.axisIndex;
        return null;
    }
}

/// The OpenType `STAT` (Style Attributes) table (Versions 1.0, 1.1, and 1.2).
pub struct Stat {
    pub data: FontData;
    pub version: MajorMinor;
    pub designAxisSize: u16;
    pub designAxisCount: u16;
    pub designAxesOffset: Offset32;
    pub axisValueCount: u16;
    pub offsetToAxisValueOffsets: Offset32;
    pub elidedFallbackNameId: NameId?;

    pub const MIN_SIZE_V1_0: usize = 18;
    pub const MIN_SIZE_V1_1: usize = 20;

    /// Parse a `STAT` table from `data`.
    pub static fn read(data: FontData): Stat! {
        if (data.len() < MIN_SIZE_V1_0) {
            return ReadError.OutOfBounds;
        }
        const version = try data.readMajorMinor(0);
        const designAxisSize = try data.readU16(4);
        const designAxisCount = try data.readU16(6);
        const designAxesOffset = try data.readOffset32(8);
        const axisValueCount = try data.readU16(12);
        const offsetToAxisValues = try data.readOffset32(14);

        if (designAxisCount > 0 && designAxisSize < AxisRecord.RAW_BYTE_LEN) {
            return ReadError.MalformedData;
        }

        let fallbackId: NameId? = null;
        if (version.compatiblePair(1, 1)) {
            if (data.len() < MIN_SIZE_V1_1) return ReadError.OutOfBounds;
            fallbackId = try data.readNameId(18);
        }

        return Stat {
            data: data,
            version: version,
            designAxisSize: designAxisSize,
            designAxisCount: designAxisCount,
            designAxesOffset: designAxesOffset,
            axisValueCount: axisValueCount,
            offsetToAxisValueOffsets: offsetToAxisValues,
            elidedFallbackNameId: fallbackId,
        };
    }

    pub fn numDesignAxes(): usize {
        return @as(usize, _.designAxisCount);
    }

    pub fn numAxisValues(): usize {
        return @as(usize, _.axisValueCount);
    }

    /// Read the `AxisRecord` at `index`.
    pub fn designAxis(index: usize): AxisRecord! {
        if (index >= @as(usize, _.designAxisCount)) {
            return ReadError.OutOfBounds;
        }
        const base = try _.data.resolveOffset32(_.designAxesOffset);
        const off = try checkedMulUsize(index, @as(usize, _.designAxisSize));
        return AxisRecord.read(base, off);
    }

    /// Resolve the `Offset16Array` of axis value table offsets, if present.
    pub fn axisValueOffsets(): Offset16Array?! {
        if (_.axisValueCount == 0 || _.offsetToAxisValueOffsets.isNull()) {
            return null;
        }
        const arrData = try _.data.resolveOffset32(_.offsetToAxisValueOffsets);
        return try Offset16Array.new(arrData, 0, @as(usize, _.axisValueCount));
    }

    /// Read and parse the `AxisValue` table at `index`.
    pub fn axisValue(index: usize): AxisValue! {
        const maybeArr = try _.axisValueOffsets();
        const arr = maybeArr orelse return ReadError.OutOfBounds;
        const sub = try arr.resolve(index);
        return AxisValue.read(sub);
    }
}
