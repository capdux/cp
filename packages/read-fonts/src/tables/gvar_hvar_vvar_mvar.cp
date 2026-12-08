// OpenType `gvar` (Glyph Variations), `HVAR` (Horizontal Metrics Variations),
// `VVAR` (Vertical Metrics Variations), and `MVAR` (Metrics Variations) tables,
// plus TrueType IUP (`IupInterpolator`) inferred delta interpolation.
//
// Ported from `read_fonts::tables::{gvar, hvar, vvar, mvar}`
// (crates.io/read-fonts@0.47.0).
// Supports:
// - `Gvar`, `GvarFlags`, `GlyphVariationData`, `GlyphDelta`, `IupInterpolator`
// - `Hvar` (`advanceWidthDelta`, `lsbDelta`, `rsbDelta`, `computeScalars`)
// - `Vvar` (`advanceHeightDelta`, `tsbDelta`, `bsbDelta`, `vOrgDelta`, `computeScalars`)
// - `Mvar`, `MvarInstance`, `ValueRecordMvar`, `MvarTags` (all standard MVAR
//   metric tags), `metricDelta`, `metricDeltaExact`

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
    Tuple,
    SharedTuples,
    TupleVariationHeader,
    TupleVariationData,
    TupleVariation,
    TupleDelta,
    PackedDeltas,
    PackedPointNumbers,
    FloatItemDelta,
    computeScalar,
    NOT_COMPUTED,
} from "./variations.cp";

// ============================================================================
// Table Tags
// ============================================================================

/// Tag for the `gvar` (Glyph Variations) table.
pub const GVAR_TAG: Tag = Tag.new(['g', 'v', 'a', 'r']);

/// Tag for the `HVAR` (Horizontal Metrics Variations) table.
pub const HVAR_TAG: Tag = Tag.new(['H', 'V', 'A', 'R']);

/// Tag for the `VVAR` (Vertical Metrics Variations) table.
pub const VVAR_TAG: Tag = Tag.new(['V', 'V', 'A', 'R']);

/// Tag for the `MVAR` (Metrics Variations) table.
pub const MVAR_TAG: Tag = Tag.new(['M', 'V', 'A', 'R']);

// ============================================================================
// Gvar Table (`GvarFlags`, `GlyphVariationData`, `Gvar`)
// ============================================================================

/// Flags field of the `gvar` table header.
pub struct GvarFlags {
    pub bits: u16;

    /// Bit 0 (0x0001): If set, `glyphVariationDataOffsets` are 32-bit `u32` values;
    /// if clear, they are 16-bit `u16` values divided by 2.
    pub const LONG_OFFSETS: u16 = 0x0001;

    pub static fn fromBits(bits: u16): GvarFlags {
        return GvarFlags { bits: bits };
    }

    pub fn toBits(): u16 {
        return _.bits;
    }

    pub fn isLongOffsets(): bool {
        return (_.bits & LONG_OFFSETS) != 0;
    }

    pub fn eql(other: GvarFlags): bool {
        return _.bits == other.bits;
    }
}

/// Byte range `[start, end)` of a glyph's variation data within `gvar`.
pub struct GvarDataRange {
    pub start: usize;
    pub end: usize;

    pub fn isEmpty(): bool {
        return _.start >= _.end;
    }

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }
}

/// Glyph-level variation data decoded from a `gvar` entry (wraps `TupleVariationData`).
pub struct GlyphVariationData {
    pub inner: TupleVariationData;

    /// Parse `GlyphVariationData` from the raw glyph slice in `gvar`.
    pub static fn read(
        data: FontData,
        numAxes: u16,
        sharedTuples: SharedTuples,
    ): GlyphVariationData! {
        const tvd = try TupleVariationData.read(data, numAxes, sharedTuples);
        return GlyphVariationData { inner: tvd };
    }

    pub fn tupleCount(): usize {
        return _.inner.len();
    }

    pub fn isEmpty(): bool {
        return _.inner.isEmpty();
    }

    pub fn axisCount(): u16 {
        return _.inner.axisCount;
    }

    /// Accumulate 2D point deltas for a simple glyph into `outDeltas` (which must
    /// have length `numPoints + 4` to include the 4 phantom points), running
    /// TrueType IUP interpolation for sparse tuples.
    ///
    /// `origPoints` are the unvaried glyph points + 4 phantom points.
    /// `contourEnds` are the `endPtsOfContours` indices of the simple glyph.
    /// `iupScratch` and `touchedScratch` are caller-provided scratch buffers
    /// of length `origPoints.len`.
    pub fn computeSimpleDeltas(
        coords: []const F2Dot14,
        cachedScalars: []const Fixed,
        origPoints: []const PointI32,
        contourEnds: []const u16,
        outDeltas: *[]PointI32,
        iupScratch: *[]PointI32,
        touchedScratch: *[]bool,
    ): void! {
        const n = origPoints.len;
        if (outDeltas.*.len < n || iupScratch.*.len < n || touchedScratch.*.len < n) {
            return ReadError.MalformedData;
        }
        let i: usize = 0;
        while (i < n) {
            outDeltas.*[i] = PointI32.new(0, 0);
            i += 1;
        }

        let iter = _.inner.activeTuplesAt(coords, cachedScalars);
        while (active := iter.next()) {
            const tuple = active.tuple;
            const scalar = active.scalar;

            if (tuple.hasDeltasForAllPoints()) {
                // Dense tuple: every point has an explicit delta; accumulate directly.
                let deltaIter = tuple.deltas(true);
                while (d := deltaIter.next()) {
                    const idx: usize = @as(usize, d.position);
                    if (idx < n) {
                        const scaled = d.applyScalar(scalar);
                        outDeltas.*[idx].x = outDeltas.*[idx].x +% scaled.x;
                        outDeltas.*[idx].y = outDeltas.*[idx].y +% scaled.y;
                    }
                }
            } else {
                // Sparse tuple: collect explicit deltas, run IUP per contour, then accumulate.
                i = 0;
                while (i < n) {
                    iupScratch.*[i] = PointI32.new(0, 0);
                    touchedScratch.*[i] = false;
                    i += 1;
                }
                let deltaIter = tuple.deltas(true);
                while (d := deltaIter.next()) {
                    const idx: usize = @as(usize, d.position);
                    if (idx < n) {
                        iupScratch.*[idx] = d.applyScalar(scalar);
                        touchedScratch.*[idx] = true;
                    }
                }
                let iupSub = iupScratch.*[0..n];
                IupInterpolator.interpolateContours(
                    origPoints,
                    contourEnds,
                    touchedScratch.*[0..n],
                    &iupSub,
                );
                i = 0;
                while (i < n) {
                    outDeltas.*[i].x = outDeltas.*[i].x +% iupScratch.*[i].x;
                    outDeltas.*[i].y = outDeltas.*[i].y +% iupScratch.*[i].y;
                    i += 1;
                }
            }
        }
    }

    /// Accumulate 2D component-offset deltas for a composite glyph into `outDeltas`
    /// (`numComponents + 4` entries, including the 4 phantom points).
    ///
    /// Composite glyphs do not use IUP interpolation.
    pub fn computeCompositeDeltas(
        coords: []const F2Dot14,
        cachedScalars: []const Fixed,
        outDeltas: *[]PointI32,
    ) {
        let i: usize = 0;
        while (i < outDeltas.*.len) {
            outDeltas.*[i] = PointI32.new(0, 0);
            i += 1;
        }
        let iter = _.inner.activeTuplesAt(coords, cachedScalars);
        while (active := iter.next()) {
            let deltaIter = active.tuple.deltas(true);
            while (d := deltaIter.next()) {
                const idx: usize = @as(usize, d.position);
                if (idx < outDeltas.*.len) {
                    const scaled = d.applyScalar(active.scalar);
                    outDeltas.*[idx].x = outDeltas.*[idx].x +% scaled.x;
                    outDeltas.*[idx].y = outDeltas.*[idx].y +% scaled.y;
                }
            }
        }
    }
}

/// The OpenType `gvar` (Glyph Variations) table.
pub struct Gvar {
    pub data: FontData;
    pub version: MajorMinor;
    pub axisCount: u16;
    pub sharedTupleCount: u16;
    pub sharedTuplesOffset: Offset32;
    pub glyphCount: u16;
    pub flags: GvarFlags;
    pub glyphVariationDataArrayOffset: u32;

    pub const HEADER_SIZE: usize = 20;

    /// Parse a `gvar` table from `data`.
    pub static fn read(data: FontData): Gvar! {
        if (data.len() < HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        const version = try data.readMajorMinor(0);
        const axisCount = try data.readU16(4);
        const sharedTupleCount = try data.readU16(6);
        const sharedTuplesOffset = try data.readOffset32(8);
        const glyphCount = try data.readU16(12);
        const rawFlags = try data.readU16(14);
        const flags = GvarFlags.fromBits(rawFlags);
        const dataArrayOff = try data.readU32(16);

        const offsetEntrySize: usize = if (flags.isLongOffsets()) 4 else 2;
        const offsetCount: usize = @as(usize, glyphCount) + 1;
        const offsetsBytes = try checkedMulUsize(offsetCount, offsetEntrySize);
        const offsetsEnd = try checkedAddUsize(HEADER_SIZE, offsetsBytes);
        if (offsetsEnd > data.len()) {
            return ReadError.OutOfBounds;
        }

        return Gvar {
            data: data,
            version: version,
            axisCount: axisCount,
            sharedTupleCount: sharedTupleCount,
            sharedTuplesOffset: sharedTuplesOffset,
            glyphCount: glyphCount,
            flags: flags,
            glyphVariationDataArrayOffset: dataArrayOff,
        };
    }

    pub fn offsetData(): FontData {
        return _.data;
    }

    /// Resolve the shared tuples array (returns empty `SharedTuples` if count == 0 and offset == 0).
    pub fn sharedTuples(): SharedTuples! {
        if (_.sharedTupleCount == 0 && _.sharedTuplesOffset.isNull()) {
            return SharedTuples.EMPTY;
        }
        const sub = try _.data.resolveOffset32(_.sharedTuplesOffset);
        return SharedTuples.new(sub, @as(usize, _.sharedTupleCount), _.axisCount);
    }

    /// Read raw glyph variation data offset entry `idx` (`0..=glyphCount`).
    pub fn rawGlyphOffset(idx: usize): u32! {
        if (idx > @as(usize, _.glyphCount)) {
            return ReadError.OutOfBounds;
        }
        if (_.flags.isLongOffsets()) {
            return _.data.readU32(HEADER_SIZE + idx * 4);
        }
        const shortVal = try _.data.readU16(HEADER_SIZE + idx * 2);
        return @as(u32, shortVal) * 2;
    }

    /// Compute the byte range `[start, end)` in `gvar` for `gid`.
    pub fn dataRangeForGid(gid: GlyphId): GvarDataRange! {
        const idx: usize = @as(usize, gid.toU32());
        const relStart = try _.rawGlyphOffset(idx);
        const relEnd = try _.rawGlyphOffset(idx + 1);
        const base: usize = @as(usize, _.glyphVariationDataArrayOffset);
        const start = try checkedAddUsize(base, @as(usize, relStart));
        const end = try checkedAddUsize(base, @as(usize, relEnd));
        if (start > end || end > _.data.len()) {
            return ReadError.OutOfBounds;
        }
        return GvarDataRange { start: start, end: end };
    }

    /// Return the raw `FontData` slice for `gid`, or `null` if the glyph has no variations.
    pub fn dataForGid(gid: GlyphId): FontData?! {
        const range = try _.dataRangeForGid(gid);
        if (range.isEmpty()) return null;
        return try _.data.sliceRangeChecked(range.start, range.end);
    }

    /// Parse the `GlyphVariationData` for `gid`, or `null` if the glyph has no variations.
    pub fn glyphVariationData(gid: GlyphId): GlyphVariationData?! {
        const st = try _.sharedTuples();
        const maybeData = try _.dataForGid(gid);
        if (sub := maybeData) {
            return try GlyphVariationData.read(sub, _.axisCount, st);
        }
        return null;
    }

    /// Precompute scalars for all shared tuples at `coords` into `out`.
    /// Returns how many entries were written; remaining tail entries are set to `NOT_COMPUTED`.
    pub fn computeScalars(coords: []const F2Dot14, out: *[]Fixed): usize {
        const st = _.sharedTuples() catch {
            let k: usize = 0;
            while (k < out.*.len) {
                out.*[k] = NOT_COMPUTED;
                k += 1;
            }
            return 0;
        };
        const stLen = st.len();
        const count = if (out.*.len < stLen) out.*.len else stLen;
        let i: usize = 0;
        while (i < count) {
            const t = st.get(i) orelse {
                let k = i;
                while (k < out.*.len) {
                    out.*[k] = NOT_COMPUTED;
                    k += 1;
                }
                return i;
            };
            if (s := computeScalar(t, null, null, coords)) {
                out.*[i] = s;
            } else {
                out.*[i] = Fixed.ZERO;
            }
            i += 1;
        }
        let k = count;
        while (k < out.*.len) {
            out.*[k] = NOT_COMPUTED;
            k += 1;
        }
        return count;
    }
}

// ============================================================================
// IupInterpolator — TrueType IUP Delta Interpolation for Sparse `gvar` Tuples
// ============================================================================

/// Implements OpenType `gvar` Inferred Deltas for Un-referenced Point Numbers
/// (equivalent to TrueType `IUP[x]` and `IUP[y]` interpolation).
pub struct IupInterpolator {
    /// Interpolate a single scalar coordinate `c` given two reference points
    /// `(c1, d1)` and `(c2, d2)`.
    pub static fn interpolateCoord(c: i32, c1: i32, c2: i32, d1: i32, d2: i32): i32 {
        if (c1 == c2) {
            return if (d1 == d2) d1 else 0;
        }
        if (c1 < c2) {
            if (c <= c1) return d1;
            if (c >= c2) return d2;
        } else {
            if (c <= c2) return d2;
            if (c >= c1) return d1;
        }
        // Linear interpolation with round-half-away-from-zero in 64-bit integer arithmetic.
        const num: i64 = @as(i64, c - c1) * @as(i64, d2 - d1);
        const den: i64 = @as(i64, c2 - c1);
        const scaled: f64 = @as(f64, @floatFromInt(num)) / @as(f64, @floatFromInt(den));
        const rounded: i32 = if (scaled >= 0.0) @as(i32, @intFromFloat(scaled + 0.5)) else @as(i32, @intFromFloat(scaled - 0.5));
        return d1 +% rounded;
    }

    /// Interpolate untouched points strictly between `p1` and `p2` in a single contour
    /// slice `[contourStart..contourEnd]` (where `p1` and `p2` are relative indices
    /// within the contour, wrapping around if `p2 < p1`).
    pub static fn interpolateBetween(
        origPoints: []const PointI32,
        deltas: *[]PointI32,
        contourStart: usize,
        contourLen: usize,
        p1Rel: usize,
        p2Rel: usize,
    ) {
        if (contourLen <= 1) return;
        const abs1 = contourStart + p1Rel;
        const abs2 = contourStart + p2Rel;
        const orig1 = origPoints[abs1];
        const orig2 = origPoints[abs2];
        const d1 = deltas.*[abs1];
        const d2 = deltas.*[abs2];

        let cur = (p1Rel + 1) % contourLen;
        while (cur != p2Rel) {
            const absCur = contourStart + cur;
            const origCur = origPoints[absCur];
            deltas.*[absCur].x = IupInterpolator.interpolateCoord(origCur.x, orig1.x, orig2.x, d1.x, d2.x);
            deltas.*[absCur].y = IupInterpolator.interpolateCoord(origCur.y, orig1.y, orig2.y, d1.y, d2.y);
            cur = (cur + 1) % contourLen;
        }
    }

    /// Interpolate all untouched points within a single contour `[contourStart..contourEnd)`.
    pub static fn interpolateContour(
        origPoints: []const PointI32,
        touched: []const bool,
        deltas: *[]PointI32,
        contourStart: usize,
        contourEnd: usize,
    ) {
        if (contourEnd <= contourStart || contourEnd > origPoints.len) return;
        const contourLen = contourEnd - contourStart;

        // Find the first touched point in this contour.
        let firstTouched: usize? = null;
        let i: usize = 0;
        while (i < contourLen) {
            if (touched[contourStart + i]) {
                firstTouched = i;
                break;
            }
            i += 1;
        }

        const first = firstTouched orelse return;

        // Walk subsequent touched points and interpolate each interval.
        let prev = first;
        let touchedCount: usize = 1;
        i = first + 1;
        while (i < contourLen) {
            if (touched[contourStart + i]) {
                IupInterpolator.interpolateBetween(origPoints, deltas, contourStart, contourLen, prev, i);
                prev = i;
                touchedCount += 1;
            }
            i += 1;
        }

        if (touchedCount == 1) {
            // Only one touched point in the contour: shift all points in the contour by its delta.
            const shift = deltas.*[contourStart + first];
            let k: usize = 0;
            while (k < contourLen) {
                if (k != first) {
                    deltas.*[contourStart + k] = shift;
                }
                k += 1;
            }
        } else {
            // Wrap-around segment from last touched point back to first touched point.
            IupInterpolator.interpolateBetween(origPoints, deltas, contourStart, contourLen, prev, first);
        }
    }

    /// Run IUP interpolation over all contours of a simple glyph.
    pub static fn interpolateContours(
        origPoints: []const PointI32,
        contourEnds: []const u16,
        touched: []const bool,
        deltas: *[]PointI32,
    ) {
        let start: usize = 0;
        let c: usize = 0;
        while (c < contourEnds.len) {
            const endExclusive: usize = @as(usize, contourEnds[c]) + 1;
            if (endExclusive > origPoints.len || endExclusive < start) break;
            IupInterpolator.interpolateContour(origPoints, touched, deltas, start, endExclusive);
            start = endExclusive;
            c += 1;
        }
    }
}

// ============================================================================
// Internal Shared Metric-Delta Helper (for HVAR & VVAR)
// ============================================================================

fn resolveAdvanceDelta(
    store: ItemVariationStore,
    mapping: DeltaSetIndexMap?,
    gid: GlyphId,
    coords: []const F2Dot14,
    scalars: []const Fixed,
): FloatItemDelta? {
    if (coords.len == 0) {
        return FloatItemDelta.ZERO;
    }
    let idx = DeltaSetIndex.new(0, 0);
    if (dsim := mapping) {
        idx = dsim.get(gid.toU32()) catch return null;
    } else {
        const rawGid = gid.toU32();
        if (rawGid > 0xFFFF) return FloatItemDelta.ZERO;
        idx = DeltaSetIndex.new(0, @as(u16, @intCast(rawGid)));
    }
    return store.computeDeltaWithScalars(idx, coords, scalars);
}

fn resolveMappedItemDelta(
    store: ItemVariationStore,
    mapping: DeltaSetIndexMap?,
    gid: GlyphId,
    coords: []const F2Dot14,
    scalars: []const Fixed,
): FloatItemDelta? {
    if (coords.len == 0) {
        return FloatItemDelta.ZERO;
    }
    const dsim = mapping orelse return null;
    const idx = dsim.get(gid.toU32()) catch return null;
    return store.computeDeltaWithScalars(idx, coords, scalars);
}

// ============================================================================
// Hvar Table (Horizontal Metrics Variations)
// ============================================================================

/// The OpenType `HVAR` (Horizontal Metrics Variations) table.
pub struct Hvar {
    pub data: FontData;
    pub version: MajorMinor;
    pub itemVariationStoreOffset: Offset32;
    pub advanceWidthMappingOffset: Offset32;
    pub lsbMappingOffset: Offset32;
    pub rsbMappingOffset: Offset32;

    pub const HEADER_SIZE: usize = 20;

    /// Parse an `HVAR` table from `data`.
    pub static fn read(data: FontData): Hvar! {
        if (data.len() < HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        return Hvar {
            data: data,
            version: try data.readMajorMinor(0),
            itemVariationStoreOffset: try data.readOffset32(4),
            advanceWidthMappingOffset: try data.readOffset32(8),
            lsbMappingOffset: try data.readOffset32(12),
            rsbMappingOffset: try data.readOffset32(16),
        };
    }

    pub fn itemVariationStore(): ItemVariationStore! {
        const sub = try _.data.resolveOffset32(_.itemVariationStoreOffset);
        return ItemVariationStore.read(sub);
    }

    pub fn advanceWidthMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.advanceWidthMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    pub fn lsbMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.lsbMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    pub fn rsbMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.rsbMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    /// Precompute region scalars for all variation regions at `coords`.
    pub fn computeScalars(coords: []const F2Dot14, out: *[]Fixed): usize {
        const store = _.itemVariationStore() catch return 0;
        return store.computeScalars(coords, out);
    }

    /// Compute the advance width delta for `gid` at `coords`, reusing `scalars`.
    pub fn advanceWidthDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.advanceWidthMapping() catch return null;
        return resolveAdvanceDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the advance width delta for `gid` at `coords`.
    pub fn advanceWidthDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.advanceWidthDeltaWithScalars(gid, coords, &emptyScalars);
    }

    /// Compute the left side bearing delta for `gid` at `coords`, reusing `scalars`.
    pub fn lsbDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.lsbMapping() catch return null;
        return resolveMappedItemDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the left side bearing delta for `gid` at `coords`.
    pub fn lsbDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.lsbDeltaWithScalars(gid, coords, &emptyScalars);
    }

    /// Compute the right side bearing delta for `gid` at `coords`, reusing `scalars`.
    pub fn rsbDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.rsbMapping() catch return null;
        return resolveMappedItemDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the right side bearing delta for `gid` at `coords`.
    pub fn rsbDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.rsbDeltaWithScalars(gid, coords, &emptyScalars);
    }
}

// ============================================================================
// Vvar Table (Vertical Metrics Variations)
// ============================================================================

/// The OpenType `VVAR` (Vertical Metrics Variations) table.
pub struct Vvar {
    pub data: FontData;
    pub version: MajorMinor;
    pub itemVariationStoreOffset: Offset32;
    pub advanceHeightMappingOffset: Offset32;
    pub tsbMappingOffset: Offset32;
    pub bsbMappingOffset: Offset32;
    pub vOrgMappingOffset: Offset32;

    pub const HEADER_SIZE: usize = 24;

    /// Parse a `VVAR` table from `data`.
    pub static fn read(data: FontData): Vvar! {
        if (data.len() < HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        return Vvar {
            data: data,
            version: try data.readMajorMinor(0),
            itemVariationStoreOffset: try data.readOffset32(4),
            advanceHeightMappingOffset: try data.readOffset32(8),
            tsbMappingOffset: try data.readOffset32(12),
            bsbMappingOffset: try data.readOffset32(16),
            vOrgMappingOffset: try data.readOffset32(20),
        };
    }

    pub fn itemVariationStore(): ItemVariationStore! {
        const sub = try _.data.resolveOffset32(_.itemVariationStoreOffset);
        return ItemVariationStore.read(sub);
    }

    pub fn advanceHeightMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.advanceHeightMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    pub fn tsbMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.tsbMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    pub fn bsbMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.bsbMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    pub fn vOrgMapping(): DeltaSetIndexMap?! {
        const maybeSub = try _.data.resolveNullableOffset32(_.vOrgMappingOffset);
        if (sub := maybeSub) return try DeltaSetIndexMap.read(sub);
        return null;
    }

    /// Precompute region scalars for all variation regions at `coords`.
    pub fn computeScalars(coords: []const F2Dot14, out: *[]Fixed): usize {
        const store = _.itemVariationStore() catch return 0;
        return store.computeScalars(coords, out);
    }

    /// Compute the advance height delta for `gid` at `coords`, reusing `scalars`.
    pub fn advanceHeightDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.advanceHeightMapping() catch return null;
        return resolveAdvanceDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the advance height delta for `gid` at `coords`.
    pub fn advanceHeightDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.advanceHeightDeltaWithScalars(gid, coords, &emptyScalars);
    }

    /// Compute the top side bearing delta for `gid` at `coords`, reusing `scalars`.
    pub fn tsbDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.tsbMapping() catch return null;
        return resolveMappedItemDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the top side bearing delta for `gid` at `coords`.
    pub fn tsbDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.tsbDeltaWithScalars(gid, coords, &emptyScalars);
    }

    /// Compute the bottom side bearing delta for `gid` at `coords`, reusing `scalars`.
    pub fn bsbDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.bsbMapping() catch return null;
        return resolveMappedItemDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the bottom side bearing delta for `gid` at `coords`.
    pub fn bsbDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.bsbDeltaWithScalars(gid, coords, &emptyScalars);
    }

    /// Compute the vertical origin Y-coordinate delta for `gid` at `coords`, reusing `scalars`.
    pub fn vOrgDeltaWithScalars(
        gid: GlyphId,
        coords: []const F2Dot14,
        scalars: []const Fixed,
    ): FloatItemDelta? {
        const store = _.itemVariationStore() catch return null;
        const mapping = _.vOrgMapping() catch return null;
        return resolveMappedItemDelta(store, mapping, gid, coords, scalars);
    }

    /// Compute the vertical origin Y-coordinate delta for `gid` at `coords`.
    pub fn vOrgDelta(gid: GlyphId, coords: []const F2Dot14): FloatItemDelta? {
        const emptyScalars: [0]Fixed = [];
        return _.vOrgDeltaWithScalars(gid, coords, &emptyScalars);
    }
}

// ============================================================================
// Mvar Table (`MvarTags`, `ValueRecordMvar`, `MvarInstance`, `Mvar`)
// ============================================================================

/// All standard 4-byte metric tags defined by the OpenType `MVAR` specification.
pub struct MvarTags {
    /// Horizontal ascender (`hasc`).
    pub const HASC: Tag = Tag.new(['h', 'a', 's', 'c']);
    /// Horizontal descender (`hdsc`).
    pub const HDSC: Tag = Tag.new(['h', 'd', 's', 'c']);
    /// Horizontal line gap (`hlgp`).
    pub const HLGP: Tag = Tag.new(['h', 'l', 'g', 'p']);

    /// Horizontal clipping ascent (`hcla`).
    pub const HCLA: Tag = Tag.new(['h', 'c', 'l', 'a']);
    /// Horizontal clipping descent (`hcld`).
    pub const HCLD: Tag = Tag.new(['h', 'c', 'l', 'd']);

    /// Vertical ascender (`vasc`).
    pub const VASC: Tag = Tag.new(['v', 'a', 's', 'c']);
    /// Vertical descender (`vdsc`).
    pub const VDSC: Tag = Tag.new(['v', 'd', 's', 'c']);
    /// Vertical line gap (`vlgp`).
    pub const VLGP: Tag = Tag.new(['v', 'l', 'g', 'p']);

    /// Horizontal caret rise (`hcrs`).
    pub const HCRS: Tag = Tag.new(['h', 'c', 'r', 's']);
    /// Horizontal caret run (`hcrn`).
    pub const HCRN: Tag = Tag.new(['h', 'c', 'r', 'n']);
    /// Horizontal caret offset (`hcof`).
    pub const HCOF: Tag = Tag.new(['h', 'c', 'o', 'f']);

    /// Vertical caret rise (`vcrs`).
    pub const VCRS: Tag = Tag.new(['v', 'c', 'r', 's']);
    /// Vertical caret run (`vcrn`).
    pub const VCRN: Tag = Tag.new(['v', 'c', 'r', 'n']);
    /// Vertical caret offset (`vcof`).
    pub const VCOF: Tag = Tag.new(['v', 'c', 'o', 'f']);

    /// X-height (`xhgt`).
    pub const XHGT: Tag = Tag.new(['x', 'h', 'g', 't']);
    /// Cap height (`cpht`).
    pub const CPHT: Tag = Tag.new(['c', 'p', 'h', 't']);

    /// Subscript em x-offset (`sbxo`).
    pub const SBXO: Tag = Tag.new(['s', 'b', 'x', 'o']);
    /// Subscript em y-offset (`sbyo`).
    pub const SBYO: Tag = Tag.new(['s', 'b', 'y', 'o']);
    /// Subscript em x-size (`sbxs`).
    pub const SBXS: Tag = Tag.new(['s', 'b', 'x', 's']);
    /// Subscript em y-size (`sbys`).
    pub const SBYS: Tag = Tag.new(['s', 'b', 'y', 's']);

    /// Superscript em x-offset (`spxo`).
    pub const SPXO: Tag = Tag.new(['s', 'p', 'x', 'o']);
    /// Superscript em y-offset (`spyo`).
    pub const SPYO: Tag = Tag.new(['s', 'p', 'y', 'o']);
    /// Superscript em x-size (`spxs`).
    pub const SPXS: Tag = Tag.new(['s', 'p', 'x', 's']);
    /// Superscript em y-size (`spys`).
    pub const SPYS: Tag = Tag.new(['s', 'p', 'y', 's']);

    /// Strikeout size (`strs`).
    pub const STRS: Tag = Tag.new(['s', 't', 'r', 's']);
    /// Strikeout offset (`stro`).
    pub const STRO: Tag = Tag.new(['s', 't', 'r', 'o']);

    /// Underline size (`unds`).
    pub const UNDS: Tag = Tag.new(['u', 'n', 'd', 's']);
    /// Underline offset (`undo`).
    pub const UNDO: Tag = Tag.new(['u', 'n', 'd', 'o']);

    /// GaspRange[0..=9] (`gsp0`..`gsp9`).
    pub const GSP0: Tag = Tag.new(['g', 's', 'p', '0']);
    pub const GSP1: Tag = Tag.new(['g', 's', 'p', '1']);
    pub const GSP2: Tag = Tag.new(['g', 's', 'p', '2']);
    pub const GSP3: Tag = Tag.new(['g', 's', 'p', '3']);
    pub const GSP4: Tag = Tag.new(['g', 's', 'p', '4']);
    pub const GSP5: Tag = Tag.new(['g', 's', 'p', '5']);
    pub const GSP6: Tag = Tag.new(['g', 's', 'p', '6']);
    pub const GSP7: Tag = Tag.new(['g', 's', 'p', '7']);
    pub const GSP8: Tag = Tag.new(['g', 's', 'p', '8']);
    pub const GSP9: Tag = Tag.new(['g', 's', 'p', '9']);
}

/// An 8-byte (minimum) value record in the `MVAR` table mapping a metric tag to
/// a `(deltaSetOuterIndex, deltaSetInnerIndex)` pair.
pub struct ValueRecordMvar {
    pub valueTag: Tag;
    pub deltaSetOuterIndex: u16;
    pub deltaSetInnerIndex: u16;

    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): ValueRecordMvar! {
        if (offset + RAW_BYTE_LEN > data.len()) {
            return ReadError.OutOfBounds;
        }
        return ValueRecordMvar {
            valueTag: try data.readTag(offset),
            deltaSetOuterIndex: try data.readU16(offset + 4),
            deltaSetInnerIndex: try data.readU16(offset + 6),
        };
    }

    pub fn deltaSetIndex(): DeltaSetIndex {
        return DeltaSetIndex.new(_.deltaSetOuterIndex, _.deltaSetInnerIndex);
    }

    pub fn eql(other: ValueRecordMvar): bool {
        return _.valueTag.eql(other.valueTag) &&
            _.deltaSetOuterIndex == other.deltaSetOuterIndex &&
            _.deltaSetInnerIndex == other.deltaSetInnerIndex;
    }
}

/// The OpenType `MVAR` (Metrics Variations) table.
pub struct Mvar {
    pub data: FontData;
    pub version: MajorMinor;
    pub valueRecordSize: u16;
    pub valueRecordCount: u16;
    pub itemVariationStoreOffset: Offset16;

    pub const HEADER_SIZE: usize = 12;

    /// Parse an `MVAR` table from `data`.
    pub static fn read(data: FontData): Mvar! {
        if (data.len() < HEADER_SIZE) {
            return ReadError.OutOfBounds;
        }
        const version = try data.readMajorMinor(0);
        // offset 4..6 is reserved
        const recSize = try data.readU16(6);
        const recCount = try data.readU16(8);
        const ivsOff = try data.readOffset16(10);

        if (recCount > 0 && recSize < ValueRecordMvar.RAW_BYTE_LEN) {
            return ReadError.MalformedData;
        }
        const recsBytes = try checkedMulUsize(@as(usize, recCount), @as(usize, recSize));
        const endOff = try checkedAddUsize(HEADER_SIZE, recsBytes);
        if (endOff > data.len()) {
            return ReadError.OutOfBounds;
        }

        return Mvar {
            data: data,
            version: version,
            valueRecordSize: recSize,
            valueRecordCount: recCount,
            itemVariationStoreOffset: ivsOff,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.valueRecordCount);
    }

    pub fn isEmpty(): bool {
        return _.valueRecordCount == 0;
    }

    /// Resolve the `ItemVariationStore`, if present (nullable offset).
    pub fn itemVariationStore(): ItemVariationStore?! {
        const maybeSub = try _.data.resolveNullableOffset16(_.itemVariationStoreOffset);
        if (sub := maybeSub) return try ItemVariationStore.read(sub);
        return null;
    }

    /// Read the `ValueRecordMvar` at `index`.
    pub fn valueRecord(index: usize): ValueRecordMvar! {
        if (index >= @as(usize, _.valueRecordCount)) {
            return ReadError.OutOfBounds;
        }
        const off = HEADER_SIZE + index * @as(usize, _.valueRecordSize);
        return ValueRecordMvar.read(_.data, off);
    }

    /// Binary search for the `ValueRecordMvar` matching `tag` (records are sorted by tag).
    pub fn findValueRecord(tag: Tag): ValueRecordMvar? {
        const target = tag.toU32();
        let lo: usize = 0;
        let hi: usize = @as(usize, _.valueRecordCount);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.valueRecord(mid) catch return null;
            const recU32 = rec.valueTag.toU32();
            if (recU32 == target) {
                return rec;
            } else if (recU32 < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Compute the exact high-precision `FloatItemDelta` for metric `tag` at `coords`,
    /// or `null` if `tag` is not varied or the store is unreadable.
    pub fn metricDeltaExact(tag: Tag, coords: []const F2Dot14): FloatItemDelta? {
        const rec = _.findValueRecord(tag) orelse return null;
        const maybeStore = _.itemVariationStore() catch return null;
        const store = maybeStore orelse return null;
        return store.computeDelta(rec.deltaSetIndex(), coords);
    }

    /// Compute the rounded `Fixed` integer metric delta for `tag` at `coords`
    /// (matching `read-fonts::Mvar::metric_delta`).
    pub fn metricDelta(tag: Tag, coords: []const F2Dot14): Fixed? {
        const exact = _.metricDeltaExact(tag, coords) orelse return null;
        return Fixed.fromI32(exact.toI32());
    }

    /// Create an `MvarInstance` bound to `coords` with the variation store resolved once.
    pub fn at(coords: []const F2Dot14): MvarInstance? {
        if (coords.len == 0) return null;
        const maybeStore = _.itemVariationStore() catch return null;
        const store = maybeStore orelse return null;
        return MvarInstance {
            mvar: _,
            store: store,
            coords: coords,
        };
    }
}

/// `MVAR` bound to a single variation location with its `ItemVariationStore` resolved once.
pub struct MvarInstance {
    pub mvar: Mvar;
    pub store: ItemVariationStore;
    pub coords: []const F2Dot14;

    /// Look up the exact `FloatItemDelta` for `tag`, or `null` if not varied.
    pub fn get(tag: Tag): FloatItemDelta? {
        const rec = _.mvar.findValueRecord(tag) orelse return null;
        return _.store.computeDelta(rec.deltaSetIndex(), _.coords);
    }

    /// Look up the rounded integer delta for `tag`, or `null` if not varied.
    pub fn getI32(tag: Tag): i32? {
        const d = _.get(tag) orelse return null;
        return d.toI32();
    }
}
