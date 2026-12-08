// Apple Advanced Typography (AAT) & Kerning font tables:
// `AatLookup`, `StateTable`, `ExtendedStateTable`,
// `kern`, `kerx`, `ankr`, `feat`, `ltag`, `trak`, `mort`, and `morx`.
//
// Ported from `read_fonts::tables::{aat, kern, kerx, ankr, feat, ltag, trak, mort, morx}`
// (crates.io/read-fonts@0.47.0).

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
    Limits,
} from "../font_data.cp";
import {
    Tag,
    Fixed,
    F2Dot14,
    FWord,
    UfWord,
    Uint24,
    Int24,
    GlyphId,
    GlyphId16,
    NameId,
    Offset16,
    Offset24,
    Offset32,
    Version16Dot16,
    MajorMinor,
} from "../../../font-types/src/index.cp";

// ============================================================================
// AAT Common Primitives: AatLookup (Formats 0, 2, 4, 6, 8),
// StateTable (16-bit), and ExtendedStateTable (32-bit)
// ============================================================================

/// Discriminant for AAT Lookup Table formats (0, 2, 4, 6, 8).
pub enum AatLookupFormat {
    Format0,
    Format2,
    Format4,
    Format6,
    Format8,
}

pub fn aatLookupFormatFromU16(raw: u16): AatLookupFormat! {
    return switch (raw) {
        0 => AatLookupFormat.Format0,
        2 => AatLookupFormat.Format2,
        4 => AatLookupFormat.Format4,
        6 => AatLookupFormat.Format6,
        8 => AatLookupFormat.Format8,
        else => ReadError.InvalidFormat,
    };
}

/// Binary search header shared by AAT Lookup formats 2, 4, and 6 (10 bytes).
pub struct BinSearchHeader {
    pub unitSize: u16;
    pub nUnits: u16;
    pub searchRange: u16;
    pub entrySelector: u16;
    pub rangeShift: u16;

    pub const RAW_BYTE_LEN: usize = 10;

    pub static fn read(data: FontData, offset: usize): BinSearchHeader! {
        let cur = try data.cursorAt(offset);
        return BinSearchHeader {
            unitSize: try cur.readU16(),
            nUnits: try cur.readU16(),
            searchRange: try cur.readU16(),
            entrySelector: try cur.readU16(),
            rangeShift: try cur.readU16(),
        };
    }
}

/// Apple Advanced Typography Lookup Table supporting Formats 0, 2, 4, 6, and 8.
///
/// Maps `GlyphId16` to a 16-bit (or 32-bit when `valueU32` is used) payload value.
pub struct AatLookup {
    pub data: FontData;
    pub format: AatLookupFormat;
    pub rawFormat: u16;

    pub static fn read(data: FontData): AatLookup! {
        const rawFmt = try data.readU16(0);
        const fmt = try aatLookupFormatFromU16(rawFmt);
        return AatLookup {
            data: data,
            format: fmt,
            rawFormat: rawFmt,
        };
    }

    /// Look up a `u16` value for `glyphId`, returning `null` if unmapped.
    pub fn valueU16(glyphId: GlyphId16): u16? {
        const g = glyphId.toU16();
        return switch (_.format) {
            AatLookupFormat.Format0 => _.lookupFormat0U16(g),
            AatLookupFormat.Format2 => _.lookupFormat2U16(g),
            AatLookupFormat.Format4 => _.lookupFormat4U16(g),
            AatLookupFormat.Format6 => _.lookupFormat6U16(g),
            AatLookupFormat.Format8 => _.lookupFormat8U16(g),
        };
    }

    /// Look up a `u32` value for `glyphId` (used by `kerx` Format 6 / `ankr` 32-bit tables).
    pub fn valueU32(glyphId: GlyphId16): u32? {
        const g = glyphId.toU16();
        return switch (_.format) {
            AatLookupFormat.Format0 => _.lookupFormat0U32(g),
            AatLookupFormat.Format2 => _.lookupFormat2U32(g),
            AatLookupFormat.Format4 => _.lookupFormat4U32(g),
            AatLookupFormat.Format6 => _.lookupFormat6U32(g),
            AatLookupFormat.Format8 => _.lookupFormat8U32(g),
        };
    }

    fn lookupFormat0U16(g: u16): u16? {
        const off = 2 + @as(usize, g) * 2;
        return _.data.readU16(off) catch return null;
    }

    fn lookupFormat0U32(g: u16): u32? {
        const off = 2 + @as(usize, g) * 4;
        return _.data.readU32(off) catch return null;
    }

    fn lookupFormat2U16(g: u16): u16? {
        const hdr = BinSearchHeader.read(_.data, 2) catch return null;
        const unitSize = if (hdr.unitSize >= 6) @as(usize, hdr.unitSize) else 6;
        let lo: usize = 0;
        let hi: usize = @as(usize, hdr.nUnits);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = 12 + mid * unitSize;
            const lastG = _.data.readU16(recOff) catch return null;
            const firstG = _.data.readU16(recOff + 2) catch return null;
            if (lastG == 0xFFFF && firstG == 0xFFFF) {
                hi = mid;
                continue;
            }
            if (g < firstG) {
                hi = mid;
            } else if (g > lastG) {
                lo = mid + 1;
            } else {
                return _.data.readU16(recOff + 4) catch return null;
            }
        }
        return null;
    }

    fn lookupFormat2U32(g: u16): u32? {
        const hdr = BinSearchHeader.read(_.data, 2) catch return null;
        const unitSize = if (hdr.unitSize >= 8) @as(usize, hdr.unitSize) else 8;
        let lo: usize = 0;
        let hi: usize = @as(usize, hdr.nUnits);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = 12 + mid * unitSize;
            const lastG = _.data.readU16(recOff) catch return null;
            const firstG = _.data.readU16(recOff + 2) catch return null;
            if (lastG == 0xFFFF && firstG == 0xFFFF) {
                hi = mid;
                continue;
            }
            if (g < firstG) {
                hi = mid;
            } else if (g > lastG) {
                lo = mid + 1;
            } else {
                return _.data.readU32(recOff + 4) catch return null;
            }
        }
        return null;
    }

    fn lookupFormat4U16(g: u16): u16? {
        const hdr = BinSearchHeader.read(_.data, 2) catch return null;
        const unitSize = if (hdr.unitSize >= 6) @as(usize, hdr.unitSize) else 6;
        let lo: usize = 0;
        let hi: usize = @as(usize, hdr.nUnits);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = 12 + mid * unitSize;
            const lastG = _.data.readU16(recOff) catch return null;
            const firstG = _.data.readU16(recOff + 2) catch return null;
            if (lastG == 0xFFFF && firstG == 0xFFFF) {
                hi = mid;
                continue;
            }
            if (g < firstG) {
                hi = mid;
            } else if (g > lastG) {
                lo = mid + 1;
            } else {
                const valArrOff = _.data.readU16(recOff + 4) catch return null;
                const valOff = @as(usize, valArrOff) + @as(usize, g - firstG) * 2;
                return _.data.readU16(valOff) catch return null;
            }
        }
        return null;
    }

    fn lookupFormat4U32(g: u16): u32? {
        const hdr = BinSearchHeader.read(_.data, 2) catch return null;
        const unitSize = if (hdr.unitSize >= 6) @as(usize, hdr.unitSize) else 6;
        let lo: usize = 0;
        let hi: usize = @as(usize, hdr.nUnits);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = 12 + mid * unitSize;
            const lastG = _.data.readU16(recOff) catch return null;
            const firstG = _.data.readU16(recOff + 2) catch return null;
            if (lastG == 0xFFFF && firstG == 0xFFFF) {
                hi = mid;
                continue;
            }
            if (g < firstG) {
                hi = mid;
            } else if (g > lastG) {
                lo = mid + 1;
            } else {
                const valArrOff = _.data.readU16(recOff + 4) catch return null;
                const valOff = @as(usize, valArrOff) + @as(usize, g - firstG) * 4;
                return _.data.readU32(valOff) catch return null;
            }
        }
        return null;
    }

    fn lookupFormat6U16(g: u16): u16? {
        const hdr = BinSearchHeader.read(_.data, 2) catch return null;
        const unitSize = if (hdr.unitSize >= 4) @as(usize, hdr.unitSize) else 4;
        let lo: usize = 0;
        let hi: usize = @as(usize, hdr.nUnits);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = 12 + mid * unitSize;
            const curG = _.data.readU16(recOff) catch return null;
            if (curG == 0xFFFF) {
                hi = mid;
                continue;
            }
            if (g < curG) {
                hi = mid;
            } else if (g > curG) {
                lo = mid + 1;
            } else {
                return _.data.readU16(recOff + 2) catch return null;
            }
        }
        return null;
    }

    fn lookupFormat6U32(g: u16): u32? {
        const hdr = BinSearchHeader.read(_.data, 2) catch return null;
        const unitSize = if (hdr.unitSize >= 6) @as(usize, hdr.unitSize) else 6;
        let lo: usize = 0;
        let hi: usize = @as(usize, hdr.nUnits);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const recOff = 12 + mid * unitSize;
            const curG = _.data.readU16(recOff) catch return null;
            if (curG == 0xFFFF) {
                hi = mid;
                continue;
            }
            if (g < curG) {
                hi = mid;
            } else if (g > curG) {
                lo = mid + 1;
            } else {
                return _.data.readU32(recOff + 2) catch return null;
            }
        }
        return null;
    }

    fn lookupFormat8U16(g: u16): u16? {
        const firstG = _.data.readU16(2) catch return null;
        const count = _.data.readU16(4) catch return null;
        if (g < firstG) return null;
        const idx = g - firstG;
        if (idx >= count) return null;
        return _.data.readU16(6 + @as(usize, idx) * 2) catch return null;
    }

    fn lookupFormat8U32(g: u16): u32? {
        const firstG = _.data.readU16(2) catch return null;
        const count = _.data.readU16(4) catch return null;
        if (g < firstG) return null;
        const idx = g - firstG;
        if (idx >= count) return null;
        return _.data.readU32(6 + @as(usize, idx) * 4) catch return null;
    }
}

/// A single decoded transition entry from `StateTable` or `ExtendedStateTable`.
pub struct StateTransition {
    pub newState: u16;
    pub flags: u16;
    pub payload: FontData;
}

/// Legacy 16-bit AAT `StateTable` (used by `kern` Format 1 and `mort`).
pub struct StateTable {
    pub data: FontData;
    pub nClasses: u16;
    pub classTableOffset: Offset16;
    pub stateArrayOffset: Offset16;
    pub entryTableOffset: Offset16;
    pub entryPayloadSize: usize;

    pub const HEADER_LEN: usize = 8;
    pub const CLASS_EOT: u8 = 0;
    pub const CLASS_OUT_OF_BOUNDS: u8 = 1;
    pub const CLASS_DELETED: u8 = 2;
    pub const CLASS_END_OF_LINE: u8 = 3;

    pub static fn read(data: FontData, entryPayloadSize: usize): StateTable! {
        let cur = data.cursor();
        const nClasses = try cur.readU16();
        const classOff = try cur.readOffset16();
        const stateOff = try cur.readOffset16();
        const entryOff = try cur.readOffset16();
        if (nClasses == 0) return ReadError.MalformedData;
        return StateTable {
            data: data,
            nClasses: nClasses,
            classTableOffset: classOff,
            stateArrayOffset: stateOff,
            entryTableOffset: entryOff,
            entryPayloadSize: entryPayloadSize,
        };
    }

    /// Classify `glyphId` using the 16-bit class table; unmapped glyphs return `CLASS_OUT_OF_BOUNDS` (1).
    pub fn classForGlyph(glyphId: GlyphId16): u8 {
        const ctOff = _.classTableOffset.toUsize();
        const firstG = _.data.readU16(ctOff) catch return StateTable.CLASS_OUT_OF_BOUNDS;
        const nGlyphs = _.data.readU16(ctOff + 2) catch return StateTable.CLASS_OUT_OF_BOUNDS;
        const g = glyphId.toU16();
        if (g < firstG) return StateTable.CLASS_OUT_OF_BOUNDS;
        const idx = g - firstG;
        if (idx >= nGlyphs) return StateTable.CLASS_OUT_OF_BOUNDS;
        return _.data.readU8(ctOff + 4 + @as(usize, idx)) catch return StateTable.CLASS_OUT_OF_BOUNDS;
    }

    /// Look up the entry index in the state array for `(state, class)`.
    pub fn entryIndex(state: u16, glyphClass: u8): u8! {
        if (@as(u16, glyphClass) >= _.nClasses) return ReadError.OutOfBounds;
        const rowOffset = @as(usize, state) * @as(usize, _.nClasses) + @as(usize, glyphClass);
        return _.data.readU8(_.stateArrayOffset.toUsize() + rowOffset);
    }

    /// Read the `StateTransition` for `entryIdx`.
    pub fn entry(entryIdx: u8): StateTransition! {
        const stride = 4 + _.entryPayloadSize;
        const off = _.entryTableOffset.toUsize() + @as(usize, entryIdx) * stride;
        const rawNewStateOff = try _.data.readU16(off);
        const flags = try _.data.readU16(off + 2);
        const payload = try _.data.readSubData(off + 4, _.entryPayloadSize);
        let newState: u16 = 0;
        const stateBase = _.stateArrayOffset.toUsize();
        if (@as(usize, rawNewStateOff) >= stateBase && _.nClasses > 0) {
            newState = @as(u16, @intCast((@as(usize, rawNewStateOff) - stateBase) / @as(usize, _.nClasses)));
        }
        return StateTransition {
            newState: newState,
            flags: flags,
            payload: payload,
        };
    }

    /// Step the state machine from `state` on `glyphClass`.
    pub fn step(state: u16, glyphClass: u8): StateTransition! {
        const idx = try _.entryIndex(state, glyphClass);
        return _.entry(idx);
    }
}

/// 32-bit AAT `ExtendedStateTable` (used by `kerx` and `morx`).
pub struct ExtendedStateTable {
    pub data: FontData;
    pub nClasses: u32;
    pub classTableOffset: Offset32;
    pub stateArrayOffset: Offset32;
    pub entryTableOffset: Offset32;
    pub entryPayloadSize: usize;

    pub const HEADER_LEN: usize = 16;
    pub const CLASS_EOT: u16 = 0;
    pub const CLASS_OUT_OF_BOUNDS: u16 = 1;
    pub const CLASS_DELETED: u16 = 2;
    pub const CLASS_END_OF_LINE: u16 = 3;

    pub static fn read(data: FontData, entryPayloadSize: usize): ExtendedStateTable! {
        let cur = data.cursor();
        const nClasses = try cur.readU32();
        const classOff = try cur.readOffset32();
        const stateOff = try cur.readOffset32();
        const entryOff = try cur.readOffset32();
        if (nClasses == 0) return ReadError.MalformedData;
        return ExtendedStateTable {
            data: data,
            nClasses: nClasses,
            classTableOffset: classOff,
            stateArrayOffset: stateOff,
            entryTableOffset: entryOff,
            entryPayloadSize: entryPayloadSize,
        };
    }

    /// Resolve the `AatLookup` class table.
    pub fn classTable(): AatLookup! {
        const sub = try _.data.resolveOffset32(_.classTableOffset);
        return AatLookup.read(sub);
    }

    /// Classify `glyphId` via the `AatLookup` class table, defaulting to `CLASS_OUT_OF_BOUNDS` (1).
    pub fn classForGlyph(glyphId: GlyphId16): u16 {
        const ct = _.classTable() catch return ExtendedStateTable.CLASS_OUT_OF_BOUNDS;
        const cls = ct.valueU16(glyphId) orelse return ExtendedStateTable.CLASS_OUT_OF_BOUNDS;
        if (@as(u32, cls) >= _.nClasses) return ExtendedStateTable.CLASS_OUT_OF_BOUNDS;
        return cls;
    }

    /// Look up the 16-bit entry index in the extended state array for `(state, glyphClass)`.
    pub fn entryIndex(state: u16, glyphClass: u16): u16! {
        if (@as(u32, glyphClass) >= _.nClasses) return ReadError.OutOfBounds;
        const idx = @as(usize, state) * @as(usize, _.nClasses) + @as(usize, glyphClass);
        return _.data.readU16(_.stateArrayOffset.toUsize() + idx * 2);
    }

    /// Read the `StateTransition` for `entryIdx`.
    pub fn entry(entryIdx: u16): StateTransition! {
        const stride = 4 + _.entryPayloadSize;
        const off = _.entryTableOffset.toUsize() + @as(usize, entryIdx) * stride;
        const newState = try _.data.readU16(off);
        const flags = try _.data.readU16(off + 2);
        const payload = try _.data.readSubData(off + 4, _.entryPayloadSize);
        return StateTransition {
            newState: newState,
            flags: flags,
            payload: payload,
        };
    }

    /// Step the extended state machine from `state` on `glyphClass`.
    pub fn step(state: u16, glyphClass: u16): StateTransition! {
        const idx = try _.entryIndex(state, glyphClass);
        return _.entry(idx);
    }
}

// ============================================================================
// kern — Legacy OpenType (v0) & Apple AAT (v1.0) Kerning Table
// ============================================================================

/// A single kerning pair `(left, right) -> value` (6 bytes).
pub struct KerningPair {
    pub left: GlyphId16;
    pub right: GlyphId16;
    pub value: FWord;

    pub const RAW_BYTE_LEN: usize = 6;

    pub static fn read(data: FontData, offset: usize): KerningPair! {
        return KerningPair {
            left: try data.readGlyphId16(offset),
            right: try data.readGlyphId16(offset + 2),
            value: try data.readFWord(offset + 4),
        };
    }

    /// Combined 32-bit sort key `(left << 16) | right` used by Format 0 binary search.
    pub fn pairKey(): u32 {
        return (@as(u32, _.left.toU16()) << 16) | @as(u32, _.right.toU16());
    }

    pub static fn makePairKey(left: GlyphId16, right: GlyphId16): u32 {
        return (@as(u32, left.toU16()) << 16) | @as(u32, right.toU16());
    }
}

/// Discriminant for `kern` subtable formats (0, 1, 2, 3).
pub enum KernSubtableFormat {
    Format0,
    Format1,
    Format2,
    Format3,
}

/// A single subtable inside `kern` (supports OT v0 and Apple v1.0 headers, Formats 0..3).
pub struct KernSubtable {
    pub data: FontData;
    pub isApple: bool;
    pub coverage: u16;
    pub tupleIndex: u16;
    pub format: KernSubtableFormat;
    pub rawFormat: u8;
    pub body: FontData;

    /// Parse a `KernSubtable` from `data` (starting at the subtable header).
    pub static fn read(data: FontData, isApple: bool): KernSubtable! {
        let cur = data.cursor();
        let coverage: u16 = 0;
        let tupleIndex: u16 = 0;
        let rawFmt: u8 = 0;
        let bodyLen: usize = 0;
        let hdrLen: usize = 0;

        if (isApple) {
            const length = try cur.readU32();
            coverage = try cur.readU16();
            tupleIndex = try cur.readU16();
            rawFmt = @as(u8, @truncate(coverage & 0x00FF));
            hdrLen = 8;
            if (@as(usize, length) < hdrLen || @as(usize, length) > data.len()) {
                return ReadError.OutOfBounds;
            }
            bodyLen = @as(usize, length) - hdrLen;
        } else {
            * = try cur.readU16(); // version
            const length = try cur.readU16();
            coverage = try cur.readU16();
            rawFmt = @as(u8, @truncate(coverage >> 8));
            hdrLen = 6;
            if (@as(usize, length) < hdrLen || @as(usize, length) > data.len()) {
                return ReadError.OutOfBounds;
            }
            bodyLen = @as(usize, length) - hdrLen;
        }

        const fmt = switch (rawFmt) {
            0 => KernSubtableFormat.Format0,
            1 => KernSubtableFormat.Format1,
            2 => KernSubtableFormat.Format2,
            3 => KernSubtableFormat.Format3,
            else => return ReadError.InvalidFormat,
        };
        const subSlice = try data.readSubData(0, hdrLen + bodyLen);
        const bodySlice = try data.readSubData(hdrLen, bodyLen);
        return KernSubtable {
            data: subSlice,
            isApple: isApple,
            coverage: coverage,
            tupleIndex: tupleIndex,
            format: fmt,
            rawFormat: rawFmt,
            body: bodySlice,
        };
    }

    pub fn byteLen(): usize {
        return _.data.len();
    }

    pub fn isHorizontal(): bool {
        if (_.isApple) return (_.coverage & 0x8000) == 0;
        return (_.coverage & 0x0001) != 0;
    }

    pub fn isCrossStream(): bool {
        if (_.isApple) return (_.coverage & 0x4000) != 0;
        return (_.coverage & 0x0004) != 0;
    }

    pub fn isOverride(): bool {
        if (_.isApple) return false;
        return (_.coverage & 0x0008) != 0;
    }

    /// Look up pairwise kerning for `(left, right)` in Formats 0, 2, or 3.
    pub fn kerning(left: GlyphId16, right: GlyphId16): i16? {
        return switch (_.format) {
            KernSubtableFormat.Format0 => _.kerningFormat0(left, right),
            KernSubtableFormat.Format1 => null,
            KernSubtableFormat.Format2 => _.kerningFormat2(left, right),
            KernSubtableFormat.Format3 => _.kerningFormat3(left, right),
        };
    }

    /// Format 0: Number of kerning pairs.
    pub fn format0PairCount(): usize {
        if (_.format != KernSubtableFormat.Format0) return 0;
        return @as(usize, _.body.readU16(0) catch return 0);
    }

    /// Format 0: Read the `i`-th `KerningPair`.
    pub fn format0Pair(index: usize): KerningPair? {
        if (_.format != KernSubtableFormat.Format0) return null;
        if (index >= _.format0PairCount()) return null;
        return KerningPair.read(_.body, 8 + index * KerningPair.RAW_BYTE_LEN) catch return null;
    }

    fn kerningFormat0(left: GlyphId16, right: GlyphId16): i16? {
        const count = _.format0PairCount();
        const target = KerningPair.makePairKey(left, right);
        let lo: usize = 0;
        let hi: usize = count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const pair = _.format0Pair(mid) orelse return null;
            const key = pair.pairKey();
            if (key == target) {
                return pair.value.toI16();
            } else if (key < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Format 1: Resolve the contextual `StateTable` (payload is 2-byte `valueOffset`).
    pub fn format1StateTable(): StateTable! {
        if (_.format != KernSubtableFormat.Format1) return ReadError.InvalidFormat;
        return StateTable.read(_.body, 2);
    }

    fn kerningFormat2(left: GlyphId16, right: GlyphId16): i16? {
        const leftOff = _.body.readU16(2) catch return null;
        const rightOff = _.body.readU16(4) catch return null;
        const arrayOff = _.body.readU16(6) catch return null;
        const leftVal = _.readFormat2Class(@as(usize, leftOff), left) orelse return null;
        const rightVal = _.readFormat2Class(@as(usize, rightOff), right) orelse return null;
        // Format 2 class values are pre-multiplied byte offsets relative to subtable start.
        const totalOff = @as(usize, leftVal) + @as(usize, rightVal);
        if (totalOff < @as(usize, arrayOff)) {
            return _.data.readI16(@as(usize, arrayOff) + totalOff) catch return null;
        }
        return _.data.readI16(totalOff) catch return null;
    }

    fn readFormat2Class(classTableOff: usize, glyphId: GlyphId16): u16? {
        const firstG = _.data.readU16(classTableOff) catch return null;
        const nGlyphs = _.data.readU16(classTableOff + 2) catch return null;
        const g = glyphId.toU16();
        if (g < firstG) return null;
        const idx = g - firstG;
        if (idx >= nGlyphs) return null;
        return _.data.readU16(classTableOff + 4 + @as(usize, idx) * 2) catch return null;
    }

    fn kerningFormat3(left: GlyphId16, right: GlyphId16): i16? {
        const glyphCount = _.body.readU16(0) catch return null;
        const kernValueCount = _.body.readU8(2) catch return null;
        const leftClassCount = _.body.readU8(3) catch return null;
        const rightClassCount = _.body.readU8(4) catch return null;
        if (left.toU16() >= glyphCount || right.toU16() >= glyphCount) return null;

        const valuesOff: usize = 6;
        const leftClassesOff = valuesOff + @as(usize, kernValueCount) * 2;
        const rightClassesOff = leftClassesOff + @as(usize, glyphCount);
        const indicesOff = rightClassesOff + @as(usize, glyphCount);

        const lc = _.body.readU8(leftClassesOff + @as(usize, left.toU16())) catch return null;
        const rc = _.body.readU8(rightClassesOff + @as(usize, right.toU16())) catch return null;
        if (lc >= leftClassCount || rc >= rightClassCount) return null;

        const matrixIdx = @as(usize, lc) * @as(usize, rightClassCount) + @as(usize, rc);
        const valIdx = _.body.readU8(indicesOff + matrixIdx) catch return null;
        if (valIdx >= kernValueCount) return null;
        return _.body.readI16(valuesOff + @as(usize, valIdx) * 2) catch return null;
    }
}

/// The `kern` table supporting both OpenType v0 and Apple AAT v1.0 formats.
pub struct Kern {
    pub data: FontData;
    pub isApple: bool;
    pub nTables: u32;
    pub firstSubtableOffset: usize;

    pub const TAG: Tag = Tag.new(['k', 'e', 'r', 'n']);

    pub static fn read(data: FontData): Kern! {
        const firstWord = try data.readU16(0);
        if (firstWord == 0) {
            const nTables = try data.readU16(2);
            return Kern {
                data: data,
                isApple: false,
                nTables: @as(u32, nTables),
                firstSubtableOffset: 4,
            };
        }
        const version32 = try data.readU32(0);
        if (version32 == 0x00010000) {
            const nTables = try data.readU32(4);
            return Kern {
                data: data,
                isApple: true,
                nTables: nTables,
                firstSubtableOffset: 8,
            };
        }
        return ReadError.InvalidVersion;
    }

    pub fn subtableCount(): usize {
        return @as(usize, _.nTables);
    }

    /// Resolve the `index`-th `KernSubtable` by sequentially advancing subtable lengths.
    pub fn subtable(index: usize): KernSubtable! {
        if (index >= _.subtableCount()) return ReadError.OutOfBounds;
        let pos = _.firstSubtableOffset;
        let i: usize = 0;
        while (i <= index) {
            const rem = try _.data.splitOffChecked(pos);
            const sub = try KernSubtable.read(rem, _.isApple);
            if (i == index) return sub;
            pos += sub.byteLen();
            i += 1;
        }
        return ReadError.OutOfBounds;
    }

    /// Accumulate horizontal pairwise kerning across all non-cross-stream subtables.
    pub fn horizontalKerning(left: GlyphId16, right: GlyphId16): i32 {
        let total: i32 = 0;
        let pos = _.firstSubtableOffset;
        let i: usize = 0;
        while (i < _.subtableCount()) {
            const rem = _.data.splitOff(pos) orelse break;
            const sub = KernSubtable.read(rem, _.isApple) catch break;
            if (sub.isHorizontal() && !sub.isCrossStream()) {
                if (val := sub.kerning(left, right)) {
                    if (sub.isOverride()) {
                        total = @as(i32, val);
                    } else {
                        total += @as(i32, val);
                    }
                }
            }
            pos += sub.byteLen();
            i += 1;
        }
        return total;
    }
}

// ============================================================================
// kerx — Extended AAT Kerning Table (Formats 0, 1, 2, 4, 6)
// ============================================================================

/// Discriminant for `kerx` subtable formats (0, 1, 2, 4, 6).
pub enum KerxSubtableFormat {
    Format0,
    Format1,
    Format2,
    Format4,
    Format6,
}

/// Action type encoded in bits 30..31 of `kerx` Format 4 `flags`.
pub enum KerxFormat4ActionType {
    ControlPoint,
    AnchorPoint,
    Coordinates,
    Unknown,
}

/// A single subtable inside `kerx` (12-byte header + Formats 0, 1, 2, 4, 6).
pub struct KerxSubtable {
    pub data: FontData;
    pub length: u32;
    pub coverage: u32;
    pub tupleCount: u32;
    pub format: KerxSubtableFormat;
    pub rawFormat: u8;
    pub body: FontData;

    pub const HEADER_LEN: usize = 12;

    pub static fn read(data: FontData): KerxSubtable! {
        let cur = data.cursor();
        const length = try cur.readU32();
        const coverage = try cur.readU32();
        const tupleCount = try cur.readU32();
        if (@as(usize, length) < KerxSubtable.HEADER_LEN || @as(usize, length) > data.len()) {
            return ReadError.OutOfBounds;
        }
        const rawFmt: u8 = @as(u8, @truncate(coverage & 0x000000FF));
        const fmt = switch (rawFmt) {
            0 => KerxSubtableFormat.Format0,
            1 => KerxSubtableFormat.Format1,
            2 => KerxSubtableFormat.Format2,
            4 => KerxSubtableFormat.Format4,
            6 => KerxSubtableFormat.Format6,
            else => return ReadError.InvalidFormat,
        };
        const subSlice = try data.readSubData(0, @as(usize, length));
        const bodySlice = try data.readSubData(KerxSubtable.HEADER_LEN, @as(usize, length) - KerxSubtable.HEADER_LEN);
        return KerxSubtable {
            data: subSlice,
            length: length,
            coverage: coverage,
            tupleCount: tupleCount,
            format: fmt,
            rawFormat: rawFmt,
            body: bodySlice,
        };
    }

    pub fn isVertical(): bool { return (_.coverage & 0x80000000) != 0; }
    pub fn isCrossStream(): bool { return (_.coverage & 0x40000000) != 0; }
    pub fn isVariation(): bool { return (_.coverage & 0x20000000) != 0; }
    pub fn isBackwards(): bool { return (_.coverage & 0x10000000) != 0; }

    /// Look up pairwise kerning for `(left, right)` in Formats 0, 2, or 6.
    pub fn kerning(left: GlyphId16, right: GlyphId16): i16? {
        return switch (_.format) {
            KerxSubtableFormat.Format0 => _.kerningFormat0(left, right),
            KerxSubtableFormat.Format2 => _.kerningFormat2(left, right),
            KerxSubtableFormat.Format6 => _.kerningFormat6(left, right),
            else => null,
        };
    }

    /// Format 0: Number of kerning pairs.
    pub fn format0PairCount(): usize {
        if (_.format != KerxSubtableFormat.Format0) return 0;
        return @as(usize, _.body.readU32(0) catch return 0);
    }

    pub fn format0Pair(index: usize): KerningPair? {
        if (_.format != KerxSubtableFormat.Format0) return null;
        if (index >= _.format0PairCount()) return null;
        return KerningPair.read(_.body, 16 + index * KerningPair.RAW_BYTE_LEN) catch return null;
    }

    fn kerningFormat0(left: GlyphId16, right: GlyphId16): i16? {
        const count = _.format0PairCount();
        const target = KerningPair.makePairKey(left, right);
        let lo: usize = 0;
        let hi: usize = count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const pair = _.format0Pair(mid) orelse return null;
            const key = pair.pairKey();
            if (key == target) return pair.value.toI16();
            if (key < target) lo = mid + 1 else hi = mid;
        }
        return null;
    }

    /// Format 1: Resolve `ExtendedStateTable` (2-byte `valueIndex` payload) and `valueTable` slice.
    pub fn format1StateTable(): ExtendedStateTable! {
        if (_.format != KerxSubtableFormat.Format1) return ReadError.InvalidFormat;
        return ExtendedStateTable.read(_.body, 2);
    }

    pub fn format1ValueTable(): FontData! {
        if (_.format != KerxSubtableFormat.Format1) return ReadError.InvalidFormat;
        const off = try _.body.readOffset32(ExtendedStateTable.HEADER_LEN);
        return _.body.resolveOffset32(off);
    }

    fn kerningFormat2(left: GlyphId16, right: GlyphId16): i16? {
        const leftOff = _.body.readOffset32(4) catch return null;
        const rightOff = _.body.readOffset32(8) catch return null;
        const arrayOff = _.body.readOffset32(12) catch return null;
        const leftLookup = AatLookup.read(_.body.resolveOffset32(leftOff) catch return null) catch return null;
        const rightLookup = AatLookup.read(_.body.resolveOffset32(rightOff) catch return null) catch return null;
        const lOff = leftLookup.valueU16(left) orelse return null;
        const rOff = rightLookup.valueU16(right) orelse return null;
        const pos = arrayOff.toUsize() + @as(usize, lOff) + @as(usize, rOff);
        return _.body.readI16(pos) catch return null;
    }

    /// Format 4: Resolve `ExtendedStateTable` (2-byte `actionIndex` payload).
    pub fn format4StateTable(): ExtendedStateTable! {
        if (_.format != KerxSubtableFormat.Format4) return ReadError.InvalidFormat;
        return ExtendedStateTable.read(_.body, 2);
    }

    /// Format 4: Decode action type from bits 30..31 of the `flags` field.
    pub fn format4ActionType(): KerxFormat4ActionType! {
        if (_.format != KerxSubtableFormat.Format4) return ReadError.InvalidFormat;
        const flags = try _.body.readU32(ExtendedStateTable.HEADER_LEN);
        const kind = (flags & 0xC0000000) >> 30;
        return switch (kind) {
            0 => KerxFormat4ActionType.ControlPoint,
            1 => KerxFormat4ActionType.AnchorPoint,
            2 => KerxFormat4ActionType.Coordinates,
            else => KerxFormat4ActionType.Unknown,
        };
    }

    /// Format 4: Resolve the action data table slice (offset stored in bits 0..23 of `flags`).
    pub fn format4ActionData(): FontData! {
        if (_.format != KerxSubtableFormat.Format4) return ReadError.InvalidFormat;
        const flags = try _.body.readU32(ExtendedStateTable.HEADER_LEN);
        const off = @as(usize, flags & 0x00FFFFFF);
        return _.body.splitOffChecked(off);
    }

    fn kerningFormat6(left: GlyphId16, right: GlyphId16): i16? {
        const flags = _.body.readU32(0) catch return null;
        const rowCount = _.body.readU16(4) catch return null;
        const colCount = _.body.readU16(6) catch return null;
        const rowIdxOff = _.body.readOffset32(8) catch return null;
        const colIdxOff = _.body.readOffset32(12) catch return null;
        const arrayOff = _.body.readOffset32(16) catch return null;
        const vecOff = _.body.readOffset32(20) catch return null;
        const isLong = (flags & 0x00000001) != 0;

        const rowLookup = AatLookup.read(_.body.resolveOffset32(rowIdxOff) catch return null) catch return null;
        const colLookup = AatLookup.read(_.body.resolveOffset32(colIdxOff) catch return null) catch return null;

        if (isLong) {
            const row = rowLookup.valueU32(left) orelse return null;
            const col = colLookup.valueU32(right) orelse return null;
            if (row >= @as(u32, rowCount) || col >= @as(u32, colCount)) return null;
            const idx = @as(usize, row) + @as(usize, col);
            const vecIdx = _.body.readU32(arrayOff.toUsize() + idx * 4) catch return null;
            return _.body.readI16(vecOff.toUsize() + @as(usize, vecIdx) * 2) catch return null;
        } else {
            const row = rowLookup.valueU16(left) orelse return null;
            const col = colLookup.valueU16(right) orelse return null;
            if (row >= rowCount || col >= colCount) return null;
            const idx = @as(usize, row) + @as(usize, col);
            const vecIdx = _.body.readU16(arrayOff.toUsize() + idx * 2) catch return null;
            return _.body.readI16(vecOff.toUsize() + @as(usize, vecIdx) * 2) catch return null;
        }
    }
}

/// The `kerx` (Extended Kerning) table.
pub struct Kerx {
    pub data: FontData;
    pub version: u16;
    pub nTables: u32;

    pub const TAG: Tag = Tag.new(['k', 'e', 'r', 'x']);
    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): Kerx! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version < 2 || version > 4) {
            return ReadError.InvalidVersion;
        }
        * = try cur.readU16(); // padding
        const nTables = try cur.readU32();
        return Kerx {
            data: data,
            version: version,
            nTables: nTables,
        };
    }

    pub fn subtableCount(): usize {
        return @as(usize, _.nTables);
    }

    pub fn subtable(index: usize): KerxSubtable! {
        if (index >= _.subtableCount()) return ReadError.OutOfBounds;
        let pos = Kerx.HEADER_LEN;
        let i: usize = 0;
        while (i <= index) {
            const rem = try _.data.splitOffChecked(pos);
            const sub = try KerxSubtable.read(rem);
            if (i == index) return sub;
            pos += @as(usize, sub.length);
            i += 1;
        }
        return ReadError.OutOfBounds;
    }
}

// ============================================================================
// ankr — AAT Anchor Point Table
// ============================================================================

/// A 2D anchor point coordinate `(x, y)` in font design units (4 bytes).
pub struct AnchorPoint {
    pub x: i16;
    pub y: i16;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): AnchorPoint! {
        return AnchorPoint {
            x: try data.readI16(offset),
            y: try data.readI16(offset + 2),
        };
    }

    pub fn eql(other: AnchorPoint): bool {
        return _.x == other.x && _.y == other.y;
    }
}

/// The `ankr` (Anchor Point) table.
pub struct Ankr {
    pub data: FontData;
    pub version: u16;
    pub flags: u16;
    pub lookupTableOffset: Offset32;
    pub glyphDataTableOffset: Offset32;

    pub const TAG: Tag = Tag.new(['a', 'n', 'k', 'r']);
    pub const HEADER_LEN: usize = 12;

    pub static fn read(data: FontData): Ankr! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version != 0) return ReadError.InvalidVersion;
        const flags = try cur.readU16();
        const lookupOff = try cur.readOffset32();
        const glyphDataOff = try cur.readOffset32();
        return Ankr {
            data: data,
            version: version,
            flags: flags,
            lookupTableOffset: lookupOff,
            glyphDataTableOffset: glyphDataOff,
        };
    }

    pub fn lookupTable(): AatLookup! {
        const sub = try _.data.resolveOffset32(_.lookupTableOffset);
        return AatLookup.read(sub);
    }

    /// Number of anchor points defined for `glyphId` (0 if unmapped).
    pub fn anchorPointCount(glyphId: GlyphId16): u32! {
        const lookup = try _.lookupTable();
        const relOff = lookup.valueU16(glyphId) orelse return 0;
        const absOff = _.glyphDataTableOffset.toUsize() + @as(usize, relOff);
        return _.data.readU32(absOff);
    }

    /// Read the `pointIndex`-th `AnchorPoint` for `glyphId`.
    pub fn anchorPoint(glyphId: GlyphId16, pointIndex: usize): AnchorPoint?! {
        const lookup = try _.lookupTable();
        const relOff = lookup.valueU16(glyphId) orelse return null;
        const absOff = _.glyphDataTableOffset.toUsize() + @as(usize, relOff);
        const count = try _.data.readU32(absOff);
        if (pointIndex >= @as(usize, count)) return null;
        return try AnchorPoint.read(_.data, absOff + 4 + pointIndex * AnchorPoint.RAW_BYTE_LEN);
    }
}

// ============================================================================
// feat — AAT Feature Name Table
// ============================================================================

/// A single feature setting descriptor inside `feat` (4 bytes).
pub struct SettingName {
    pub setting: u16;
    pub nameIndex: NameId;

    pub const RAW_BYTE_LEN: usize = 4;

    pub static fn read(data: FontData, offset: usize): SettingName! {
        return SettingName {
            setting: try data.readU16(offset),
            nameIndex: try data.readNameId(offset + 2),
        };
    }
}

/// A single feature descriptor inside `feat` (12 bytes).
pub struct FeatureName {
    pub feature: u16;
    pub nSettings: u16;
    pub settingTableOffset: Offset32;
    pub featureFlags: u16;
    pub nameIndex: NameId;

    pub const RAW_BYTE_LEN: usize = 12;
    pub const FLAG_EXCLUSIVE: u16 = 0x8000;
    pub const FLAG_HAS_DEFAULT_INDEX: u16 = 0x4000;

    pub static fn read(data: FontData, offset: usize): FeatureName! {
        let cur = try data.cursorAt(offset);
        return FeatureName {
            feature: try cur.readU16(),
            nSettings: try cur.readU16(),
            settingTableOffset: try cur.readOffset32(),
            featureFlags: try cur.readU16(),
            nameIndex: try cur.readNameId(),
        };
    }

    pub fn isExclusive(): bool {
        return (_.featureFlags & FeatureName.FLAG_EXCLUSIVE) != 0;
    }

    /// Default setting index (low 8 bits of `featureFlags` when `FLAG_HAS_DEFAULT_INDEX` is set).
    pub fn defaultSettingIndex(): u8 {
        if ((_.featureFlags & FeatureName.FLAG_HAS_DEFAULT_INDEX) != 0) {
            return @as(u8, @truncate(_.featureFlags & 0x00FF));
        }
        return 0;
    }

    /// Read the `index`-th `SettingName` relative to the parent `feat` table data.
    pub fn setting(featData: FontData, index: usize): SettingName? {
        if (index >= @as(usize, _.nSettings)) return null;
        const off = _.settingTableOffset.toUsize() + index * SettingName.RAW_BYTE_LEN;
        return SettingName.read(featData, off) catch return null;
    }
}

/// The `feat` (Feature Name) table.
pub struct Feat {
    pub data: FontData;
    pub version: Fixed;
    pub featureNameCount: u16;

    pub const TAG: Tag = Tag.new(['f', 'e', 'a', 't']);
    pub const HEADER_LEN: usize = 12;

    pub static fn read(data: FontData): Feat! {
        let cur = data.cursor();
        const version = try cur.readFixed();
        const count = try cur.readU16();
        * = try cur.readU16(); // reserved1
        * = try cur.readU32(); // reserved2
        const required = Feat.HEADER_LEN + @as(usize, count) * FeatureName.RAW_BYTE_LEN;
        if (required > data.len()) return ReadError.OutOfBounds;
        return Feat {
            data: data,
            version: version,
            featureNameCount: count,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.featureNameCount);
    }

    pub fn featureName(index: usize): FeatureName? {
        if (index >= _.len()) return null;
        const off = Feat.HEADER_LEN + index * FeatureName.RAW_BYTE_LEN;
        return FeatureName.read(_.data, off) catch return null;
    }

    /// Binary search for a `FeatureName` by its numeric `featureType` ID.
    pub fn findFeature(featureType: u16): FeatureName? {
        let lo: usize = 0;
        let hi: usize = _.len();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.featureName(mid) orelse return null;
            if (rec.feature == featureType) return rec;
            if (rec.feature < featureType) lo = mid + 1 else hi = mid;
        }
        return null;
    }
}

// ============================================================================
// ltag — AAT Language Tag Table
// ============================================================================

/// The `ltag` (Language Tag) table mapping numeric indices to BCP-47 ASCII strings.
pub struct Ltag {
    pub data: FontData;
    pub version: u32;
    pub flags: u32;
    pub numTags: u32;

    pub const TAG: Tag = Tag.new(['l', 't', 'a', 'g']);
    pub const HEADER_LEN: usize = 12;

    pub static fn read(data: FontData): Ltag! {
        let cur = data.cursor();
        const version = try cur.readU32();
        if (version != 1) return ReadError.InvalidVersion;
        const flags = try cur.readU32();
        const numTags = try cur.readU32();
        const required = Ltag.HEADER_LEN + @as(usize, numTags) * 4;
        if (required > data.len()) return ReadError.OutOfBounds;
        return Ltag {
            data: data,
            version: version,
            flags: flags,
            numTags: numTags,
        };
    }

    pub fn len(): usize {
        return @as(usize, _.numTags);
    }

    /// Return the BCP-47 language tag byte slice at `index`.
    pub fn tagAt(index: usize): ([]const u8)? {
        if (index >= _.len()) return null;
        const recOff = Ltag.HEADER_LEN + index * 4;
        const strOff = _.data.readU16(recOff) catch return null;
        const strLen = _.data.readU16(recOff + 2) catch return null;
        return _.data.readBytes(@as(usize, strOff), @as(usize, strLen)) catch return null;
    }
}

// ============================================================================
// trak — AAT Tracking Table
// ============================================================================

/// A single track entry in `TrackData` (8 bytes).
pub struct TrackTableEntry {
    pub track: Fixed;
    pub nameIndex: NameId;
    pub offset: u16;

    pub const RAW_BYTE_LEN: usize = 8;

    pub static fn read(data: FontData, offset: usize): TrackTableEntry! {
        return TrackTableEntry {
            track: try data.readFixed(offset),
            nameIndex: try data.readNameId(offset + 4),
            offset: try data.readU16(offset + 6),
        };
    }

    /// Read the per-size tracking value (`i16`, in FUnits) at `sizeIndex` from the parent `trak` table.
    pub fn valueAt(trakData: FontData, sizeIndex: usize): i16? {
        return trakData.readI16(@as(usize, _.offset) + sizeIndex * 2) catch return null;
    }
}

/// Horizontal or vertical `TrackData` subtable inside `trak`.
pub struct TrackData {
    pub trakData: FontData;
    pub data: FontData;
    pub nTracks: u16;
    pub nSizes: u16;
    pub sizeTableOffset: Offset32;

    pub const HEADER_LEN: usize = 8;

    pub static fn read(trakData: FontData, offset: Offset16): TrackData! {
        const sub = try trakData.resolveOffset16(offset);
        let cur = sub.cursor();
        const nTracks = try cur.readU16();
        const nSizes = try cur.readU16();
        const sizeTableOff = try cur.readOffset32();
        const required = TrackData.HEADER_LEN + @as(usize, nTracks) * TrackTableEntry.RAW_BYTE_LEN;
        if (required > sub.len()) return ReadError.OutOfBounds;
        return TrackData {
            trakData: trakData,
            data: sub,
            nTracks: nTracks,
            nSizes: nSizes,
            sizeTableOffset: sizeTableOff,
        };
    }

    pub fn trackCount(): usize { return @as(usize, _.nTracks); }
    pub fn sizeCount(): usize { return @as(usize, _.nSizes); }

    pub fn trackEntry(index: usize): TrackTableEntry? {
        if (index >= _.trackCount()) return null;
        return TrackTableEntry.read(_.data, TrackData.HEADER_LEN + index * TrackTableEntry.RAW_BYTE_LEN) catch return null;
    }

    /// Read the `index`-th point size (`Fixed`) from the size table.
    pub fn sizeAt(index: usize): Fixed? {
        if (index >= _.sizeCount()) return null;
        return _.trakData.readFixed(_.sizeTableOffset.toUsize() + index * 4) catch return null;
    }

    /// Interpolate the tracking adjustment (in FUnits) for `trackValue` and `pointSize`.
    pub fn interpolateTracking(trackValue: Fixed, pointSize: f32): f32? {
        if (_.nTracks == 0 || _.nSizes == 0) return null;
        // Find matching track entry (exact match on Fixed value).
        let entryOpt: TrackTableEntry? = null;
        let t: usize = 0;
        while (t < _.trackCount()) {
            const e = _.trackEntry(t) orelse break;
            if (e.track.eql(trackValue)) {
                entryOpt = e;
                break;
            }
            t += 1;
        }
        const entry = entryOpt orelse return null;

        // Clamp or linearly interpolate across the sorted size table.
        const firstSz = (_.sizeAt(0) orelse return null).toF32();
        const firstVal = @as(f32, @floatFromInt(entry.valueAt(_.trakData, 0) orelse return null));
        if (_.nSizes == 1 || pointSize <= firstSz) return firstVal;

        const lastIdx = _.sizeCount() - 1;
        const lastSz = (_.sizeAt(lastIdx) orelse return null).toF32();
        const lastVal = @as(f32, @floatFromInt(entry.valueAt(_.trakData, lastIdx) orelse return null));
        if (pointSize >= lastSz) return lastVal;

        let i: usize = 0;
        while (i + 1 < _.sizeCount()) {
            const s0 = (_.sizeAt(i) orelse return null).toF32();
            const s1 = (_.sizeAt(i + 1) orelse return null).toF32();
            if (pointSize >= s0 && pointSize <= s1) {
                const v0 = @as(f32, @floatFromInt(entry.valueAt(_.trakData, i) orelse return null));
                const v1 = @as(f32, @floatFromInt(entry.valueAt(_.trakData, i + 1) orelse return null));
                const denom = s1 - s0;
                if (denom <= 0.0) return v0;
                const frac = (pointSize - s0) / denom;
                return v0 + (v1 - v0) * frac;
            }
            i += 1;
        }
        return lastVal;
    }
}

/// The `trak` (Tracking) table.
pub struct Trak {
    pub data: FontData;
    pub version: Fixed;
    pub format: u16;
    pub horizOffset: Offset16;
    pub vertOffset: Offset16;

    pub const TAG: Tag = Tag.new(['t', 'r', 'a', 'k']);
    pub const HEADER_LEN: usize = 12;

    pub static fn read(data: FontData): Trak! {
        let cur = data.cursor();
        const version = try cur.readFixed();
        const format = try cur.readU16();
        if (format != 0) return ReadError.InvalidFormat;
        const horizOff = try cur.readOffset16();
        const vertOff = try cur.readOffset16();
        * = try cur.readU16(); // reserved
        return Trak {
            data: data,
            version: version,
            format: format,
            horizOffset: horizOff,
            vertOffset: vertOff,
        };
    }

    pub fn horiz(): TrackData?! {
        if (_.horizOffset.isNull()) return null;
        return try TrackData.read(_.data, _.horizOffset);
    }

    pub fn vert(): TrackData?! {
        if (_.vertOffset.isNull()) return null;
        return try TrackData.read(_.data, _.vertOffset);
    }
}

// ============================================================================
// mort & morx — AAT Glyph Metamorphosis & Extended Glyph Metamorphosis Tables
// ============================================================================

/// The legacy `mort` (Glyph Metamorphosis) table header.
pub struct Mort {
    pub data: FontData;
    pub version: Fixed;
    pub nChains: u32;

    pub const TAG: Tag = Tag.new(['m', 'o', 'r', 't']);
    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): Mort! {
        let cur = data.cursor();
        const version = try cur.readFixed();
        const nChains = try cur.readU32();
        return Mort {
            data: data,
            version: version,
            nChains: nChains,
        };
    }

    pub fn chainCount(): usize {
        return @as(usize, _.nChains);
    }
}

/// A single 12-byte feature entry inside a `MorxChain`.
pub struct MorxFeature {
    pub featureType: u16;
    pub featureSetting: u16;
    pub enableFlags: u32;
    pub disableFlags: u32;

    pub const RAW_BYTE_LEN: usize = 12;

    pub static fn read(data: FontData, offset: usize): MorxFeature! {
        let cur = try data.cursorAt(offset);
        return MorxFeature {
            featureType: try cur.readU16(),
            featureSetting: try cur.readU16(),
            enableFlags: try cur.readU32(),
            disableFlags: try cur.readU32(),
        };
    }

    /// Apply this feature's enable/disable bitmasks to a chain's active flags.
    pub fn applyToFlags(flags: u32): u32 {
        return (flags & _.disableFlags) | _.enableFlags;
    }
}

/// Discriminant for the 5 `morx` subtable kinds.
pub enum MorxSubtableKind {
    Rearrangement,
    Contextual,
    Ligature,
    NonContextual,
    Insertion,
}

/// A single metamorphosis subtable inside a `MorxChain`.
///
/// Supports all 5 `morx` subtable types:
/// - Type 0: Rearrangement (`ExtendedStateTable`)
/// - Type 1: Contextual (`ExtendedStateTable` + `substitutionTables` array of `AatLookup`s)
/// - Type 2: Ligature (`ExtendedStateTable` + ligature action/component/ligature tables)
/// - Type 4: NonContextual (`AatLookup` direct glyph-to-glyph substitution)
/// - Type 5: Insertion (`ExtendedStateTable` + insertion glyph action table)
pub struct MorxSubtable {
    pub data: FontData;
    pub length: u32;
    pub coverage: u32;
    pub subFeatureFlags: u32;
    pub kind: MorxSubtableKind;
    pub rawType: u8;
    pub body: FontData;

    pub const HEADER_LEN: usize = 12;

    pub static fn read(data: FontData): MorxSubtable! {
        let cur = data.cursor();
        const length = try cur.readU32();
        const coverage = try cur.readU32();
        const subFeatureFlags = try cur.readU32();
        if (@as(usize, length) < MorxSubtable.HEADER_LEN || @as(usize, length) > data.len()) {
            return ReadError.OutOfBounds;
        }
        const rawType: u8 = @as(u8, @truncate(coverage & 0x000000FF));
        const kind = switch (rawType) {
            0 => MorxSubtableKind.Rearrangement,
            1 => MorxSubtableKind.Contextual,
            2 => MorxSubtableKind.Ligature,
            4 => MorxSubtableKind.NonContextual,
            5 => MorxSubtableKind.Insertion,
            else => return ReadError.InvalidFormat,
        };
        const subSlice = try data.readSubData(0, @as(usize, length));
        const bodySlice = try data.readSubData(MorxSubtable.HEADER_LEN, @as(usize, length) - MorxSubtable.HEADER_LEN);
        return MorxSubtable {
            data: subSlice,
            length: length,
            coverage: coverage,
            subFeatureFlags: subFeatureFlags,
            kind: kind,
            rawType: rawType,
            body: bodySlice,
        };
    }

    pub fn isVertical(): bool { return (_.coverage & 0x80000000) != 0; }
    pub fn isDescending(): bool { return (_.coverage & 0x40000000) != 0; }
    pub fn isHorizontalAndVertical(): bool { return (_.coverage & 0x20000000) != 0; }
    pub fn isLogicalOrder(): bool { return (_.coverage & 0x10000000) != 0; }

    /// Returns `true` if this subtable is active for the given chain `flags`.
    pub fn isActive(chainFlags: u32): bool {
        return (_.subFeatureFlags & chainFlags) != 0;
    }

    // ---- Type 0: Rearrangement ----
    pub fn rearrangementStateTable(): ExtendedStateTable! {
        if (_.kind != MorxSubtableKind.Rearrangement) return ReadError.InvalidFormat;
        return ExtendedStateTable.read(_.body, 0);
    }

    // ---- Type 1: Contextual ----
    /// Contextual state table (entry payload: `markIndex: u16, currentIndex: u16` = 4 bytes).
    pub fn contextualStateTable(): ExtendedStateTable! {
        if (_.kind != MorxSubtableKind.Contextual) return ReadError.InvalidFormat;
        return ExtendedStateTable.read(_.body, 4);
    }

    /// Resolve the `index`-th `AatLookup` substitution table for a Contextual subtable.
    pub fn contextualSubstitutionLookup(index: usize): AatLookup! {
        if (_.kind != MorxSubtableKind.Contextual) return ReadError.InvalidFormat;
        const tableOff = try _.body.readOffset32(ExtendedStateTable.HEADER_LEN);
        const subTables = try _.body.resolveOffset32(tableOff);
        const lookupOff = try subTables.readOffset32(index * 4);
        const lookupData = try subTables.resolveOffset32(lookupOff);
        return AatLookup.read(lookupData);
    }

    // ---- Type 2: Ligature ----
    /// Ligature state table (entry payload: `ligActionIndex: u16` = 2 bytes).
    pub fn ligatureStateTable(): ExtendedStateTable! {
        if (_.kind != MorxSubtableKind.Ligature) return ReadError.InvalidFormat;
        return ExtendedStateTable.read(_.body, 2);
    }

    pub fn ligatureActionOffset(): Offset32! {
        if (_.kind != MorxSubtableKind.Ligature) return ReadError.InvalidFormat;
        return _.body.readOffset32(ExtendedStateTable.HEADER_LEN);
    }

    pub fn ligatureComponentOffset(): Offset32! {
        if (_.kind != MorxSubtableKind.Ligature) return ReadError.InvalidFormat;
        return _.body.readOffset32(ExtendedStateTable.HEADER_LEN + 4);
    }

    pub fn ligatureListOffset(): Offset32! {
        if (_.kind != MorxSubtableKind.Ligature) return ReadError.InvalidFormat;
        return _.body.readOffset32(ExtendedStateTable.HEADER_LEN + 8);
    }

    /// Read a 32-bit ligature action word at `actionIndex`.
    pub fn ligatureAction(actionIndex: usize): u32! {
        const base = try _.ligatureActionOffset();
        return _.body.readU32(base.toUsize() + actionIndex * 4);
    }

    /// Read a 16-bit component value at `componentIndex`.
    pub fn ligatureComponent(componentIndex: usize): u16! {
        const base = try _.ligatureComponentOffset();
        return _.body.readU16(base.toUsize() + componentIndex * 2);
    }

    /// Read a 16-bit resulting ligature glyph ID at `ligatureIndex`.
    pub fn ligatureGlyph(ligatureIndex: usize): GlyphId16! {
        const base = try _.ligatureListOffset();
        return _.body.readGlyphId16(base.toUsize() + ligatureIndex * 2);
    }

    // ---- Type 4: NonContextual ----
    /// Resolve the `AatLookup` for a NonContextual (direct glyph substitution) subtable.
    pub fn nonContextualLookup(): AatLookup! {
        if (_.kind != MorxSubtableKind.NonContextual) return ReadError.InvalidFormat;
        return AatLookup.read(_.body);
    }

    /// Convenience direct substitution lookup for NonContextual subtables.
    pub fn substituteNonContextual(glyphId: GlyphId16): GlyphId16? {
        const lookup = _.nonContextualLookup() catch return null;
        if (mapped := lookup.valueU16(glyphId)) {
            return GlyphId16.new(mapped);
        }
        return null;
    }

    // ---- Type 5: Insertion ----
    /// Insertion state table (entry payload: `currentInsertIndex: u16, markedInsertIndex: u16` = 4 bytes).
    pub fn insertionStateTable(): ExtendedStateTable! {
        if (_.kind != MorxSubtableKind.Insertion) return ReadError.InvalidFormat;
        return ExtendedStateTable.read(_.body, 4);
    }

    /// Resolve the insertion glyph array starting at `insertIndex` with `count` glyphs.
    pub fn insertionGlyphs(insertIndex: usize, count: usize): GlyphId16Array! {
        if (_.kind != MorxSubtableKind.Insertion) return ReadError.InvalidFormat;
        const actionOff = try _.body.readOffset32(ExtendedStateTable.HEADER_LEN);
        const start = actionOff.toUsize() + insertIndex * 2;
        return GlyphId16Array.new(_.body, start, count);
    }
}

/// A single metamorphosis chain inside `morx`.
pub struct MorxChain {
    pub data: FontData;
    pub defaultFlags: u32;
    pub chainLength: u32;
    pub nFeatureEntries: u32;
    pub nSubtables: u32;

    pub const HEADER_LEN: usize = 16;

    pub static fn read(data: FontData): MorxChain! {
        let cur = data.cursor();
        const defaultFlags = try cur.readU32();
        const chainLength = try cur.readU32();
        const nFeatures = try cur.readU32();
        const nSubtables = try cur.readU32();
        if (@as(usize, chainLength) < MorxChain.HEADER_LEN || @as(usize, chainLength) > data.len()) {
            return ReadError.OutOfBounds;
        }
        const featuresBytes = @as(usize, nFeatures) * MorxFeature.RAW_BYTE_LEN;
        if (MorxChain.HEADER_LEN + featuresBytes > @as(usize, chainLength)) {
            return ReadError.OutOfBounds;
        }
        const slice = try data.readSubData(0, @as(usize, chainLength));
        return MorxChain {
            data: slice,
            defaultFlags: defaultFlags,
            chainLength: chainLength,
            nFeatureEntries: nFeatures,
            nSubtables: nSubtables,
        };
    }

    pub fn featureCount(): usize { return @as(usize, _.nFeatureEntries); }
    pub fn subtableCount(): usize { return @as(usize, _.nSubtables); }

    pub fn feature(index: usize): MorxFeature? {
        if (index >= _.featureCount()) return null;
        const off = MorxChain.HEADER_LEN + index * MorxFeature.RAW_BYTE_LEN;
        return MorxFeature.read(_.data, off) catch return null;
    }

    /// Resolve the `index`-th `MorxSubtable` in this chain.
    pub fn subtable(index: usize): MorxSubtable! {
        if (index >= _.subtableCount()) return ReadError.OutOfBounds;
        let pos = MorxChain.HEADER_LEN + _.featureCount() * MorxFeature.RAW_BYTE_LEN;
        let i: usize = 0;
        while (i <= index) {
            const rem = try _.data.splitOffChecked(pos);
            const sub = try MorxSubtable.read(rem);
            if (i == index) return sub;
            pos += @as(usize, sub.length);
            i += 1;
        }
        return ReadError.OutOfBounds;
    }

    /// Compute active subtable flags after enabling a `(featureType, featureSetting)` pair.
    pub fn computeFlags(baseFlags: u32, featureType: u16, featureSetting: u16): u32 {
        let flags = baseFlags;
        let i: usize = 0;
        while (i < _.featureCount()) {
            const f = _.feature(i) orelse break;
            if (f.featureType == featureType && f.featureSetting == featureSetting) {
                flags = f.applyToFlags(flags);
            }
            i += 1;
        }
        return flags;
    }
}

/// The `morx` (Extended Glyph Metamorphosis) table — version 2 or 3.
pub struct Morx {
    pub data: FontData;
    pub version: u16;
    pub nChains: u32;

    pub const TAG: Tag = Tag.new(['m', 'o', 'r', 'x']);
    pub const HEADER_LEN: usize = 8;

    pub static fn read(data: FontData): Morx! {
        let cur = data.cursor();
        const version = try cur.readU16();
        if (version != 2 && version != 3) {
            return ReadError.InvalidVersion;
        }
        * = try cur.readU16(); // unused
        const nChains = try cur.readU32();
        return Morx {
            data: data,
            version: version,
            nChains: nChains,
        };
    }

    pub fn chainCount(): usize {
        return @as(usize, _.nChains);
    }

    /// Resolve the `index`-th `MorxChain`.
    pub fn chain(index: usize): MorxChain! {
        if (index >= _.chainCount()) return ReadError.OutOfBounds;
        let pos = Morx.HEADER_LEN;
        let i: usize = 0;
        while (i <= index) {
            const rem = try _.data.splitOffChecked(pos);
            const ch = try MorxChain.read(rem);
            if (i == index) return ch;
            pos += @as(usize, ch.chainLength);
            i += 1;
        }
        return ReadError.OutOfBounds;
    }
}
