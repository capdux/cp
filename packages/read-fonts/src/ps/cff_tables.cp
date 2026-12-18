// CFF / CFF2 top-level tables, Subfont / CffFontRef abstraction,
// subroutine bias calculation, font/glyph metadata helpers, and
// Adobe Glyph List (AGL) glyph name <-> Unicode codepoint resolution.
//
// Ported from `read_fonts::ps::{cff::{v1, v2, font}, agl, charmap}`
// (crates.io/read-fonts@0.47.0).

const std = @import("std");
import { FontData, Cursor, ReadError, Limits } from "../font_data.cp";
import {
    Fixed,
    F2Dot14,
    GlyphId,
    GlyphId16,
    BoundingBoxF32,
    PointF32,
    MatrixF32,
    readBeU16,
    readBeU32,
} from "../../../font-types/src/index.cp";
import {
    PsError,
    Index1,
    Index2,
    CffIndex,
    StringId,
    STANDARD_STRINGS,
    standardString,
    Charset,
    CharsetKind,
    CffEncoding,
    CffEncodingKind,
    FdSelect,
    FdSelectKind,
    BlendState,
    TopDict,
    PrivateDict,
    FontDict,
    RosInfo,
    DEFAULT_CFF_FONT_MATRIX,
} from "./cff_core.cp";

const EMPTY_BYTES: []const u8 = "";

// ============================================================================
// CFF / CFF2 Subroutine Bias Calculation
// ============================================================================

/// Computes the CFF / CFF2 subroutine index bias per Technical Note #5177:
/// - `< 1240` subrs -> bias `107`
/// - `< 33900` subrs -> bias `1131`
/// - `>= 33900` subrs -> bias `32768`
pub fn cffSubrBias(subrCount: usize): i32 {
    if (subrCount < 1240) {
        return 107;
    }
    if (subrCount < 33900) {
        return 1131;
    }
    return 32768;
}

/// Resolves a biased subroutine operand `biasedIndex` into a 0-based INDEX slot.
pub fn resolveSubrIndex(subrCount: usize, biasedIndex: i32): usize! {
    const bias = cffSubrBias(subrCount);
    const resolved = @as(i64, biasedIndex) + @as(i64, bias);
    if (resolved < 0 || @as(usize, @intCast(resolved)) >= subrCount) {
        return PsError.InvalidSubrIndex;
    }
    return @intCast(resolved);
}

// ============================================================================
// CFF Version 1 Table (`CFF `)
// ============================================================================

/// Header of a CFF version 1 (`CFF `) table.
///
/// Layout:
/// - `major: u8` (must be 1)
/// - `minor: u8` (typically 0)
/// - `hdrSize: u8` (>= 4)
/// - `offSize: u8` (1..=4, absolute offset size)
pub struct CffHeader {
    pub major: u8;
    pub minor: u8;
    pub hdrSize: u8;
    pub offSize: u8;
    pub offsetData: FontData;
    pub trailingData: []const u8;

    /// Parses a `CffHeader` from `data`.
    pub static fn read(data: FontData): CffHeader! {
        const bytes = data.asBytes();
        if (bytes.len < 4) {
            return PsError.OutOfBounds;
        }
        const major = bytes[0];
        const minor = bytes[1];
        const hdrSize = bytes[2];
        const offSize = bytes[3];
        if (major != 1) {
            return PsError.InvalidVersion;
        }
        if (hdrSize < 4 || @as(usize, hdrSize) > bytes.len) {
            return PsError.OutOfBounds;
        }
        return CffHeader {
            major: major,
            minor: minor,
            hdrSize: hdrSize,
            offSize: offSize,
            offsetData: data,
            trailingData: bytes[@as(usize, hdrSize)..bytes.len],
        };
    }

    pub fn isVersion1(): bool {
        return _.major == 1;
    }
}

/// Parsed CFF version 1 (`CFF `) table.
pub struct Cff {
    pub header: CffHeader;
    pub names: Index1;
    pub topDicts: Index1;
    pub strings: Index1;
    pub globalSubrs: Index1;

    /// Parses a CFF1 table from `data`.
    pub static fn read(data: FontData): Cff! {
        const header = try CffHeader.read(data);
        let cursor = Cursor.new(FontData.new(header.trailingData));
        const names = try Index1.readFromCursor(&cursor);
        const topDicts = try Index1.readFromCursor(&cursor);
        const strings = try Index1.readFromCursor(&cursor);
        const globalSubrs = try Index1.readFromCursor(&cursor);
        return Cff {
            header: header,
            names: names,
            topDicts: topDicts,
            strings: strings,
            globalSubrs: globalSubrs,
        };
    }

    pub fn offsetData(): FontData {
        return _.header.offsetData;
    }

    pub fn fontCount(): usize {
        return _.topDicts.len();
    }

    pub fn name(index: usize): ([]const u8)? {
        return _.names.get(index) catch return null;
    }

    pub fn topDictData(index: usize): ([]const u8)? {
        return _.topDicts.get(index) catch return null;
    }

    pub fn parseTopDict(index: usize): TopDict! {
        const dictBytes = try _.topDicts.get(index);
        return TopDict.parse(dictBytes, false);
    }

    pub fn string(sid: StringId): ([]const u8)? {
        return sid.resolve(_.strings.toCffIndex());
    }

    pub fn globalSubrIndex(): CffIndex {
        return _.globalSubrs.toCffIndex();
    }

    pub fn charstrings(topDictIndex: usize): CffIndex! {
        const td = try _.parseTopDict(topDictIndex);
        const csOff = td.charstringsOffset orelse return PsError.MissingCharStrings;
        const sub = _.header.offsetData.splitOff(csOff) orelse return PsError.OutOfBounds;
        const idx = try Index1.read(sub);
        return idx.toCffIndex();
    }

    pub fn charset(topDictIndex: usize): Charset?! {
        const td = try _.parseTopDict(topDictIndex);
        const csOff = td.charstringsOffset orelse return null;
        const sub = _.header.offsetData.splitOff(csOff) orelse return PsError.OutOfBounds;
        const csIdx = try Index1.read(sub);
        const numGlyphs: u32 = @intCast(csIdx.len());
        return try Charset.read(_.header.offsetData, td.charsetOffset, numGlyphs);
    }

    pub fn encoding(topDictIndex: usize): CffEncoding?! {
        const td = try _.parseTopDict(topDictIndex);
        if (td.isCid) {
            return null;
        }
        return try CffEncoding.read(_.header.offsetData, td.encodingOffset);
    }

    /// Creates a `CffFontRef` for font `topDictIndex` (typically 0) in this CFF1 table.
    pub fn fontRef(topDictIndex: usize): CffFontRef! {
        return CffFontRef.fromCff(_.*, topDictIndex);
    }
}

// ============================================================================
// CFF Version 2 Table (`CFF2`)
// ============================================================================

/// Header of a CFF version 2 (`CFF2`) table.
///
/// Layout:
/// - `major: u8` (must be 2)
/// - `minor: u8` (typically 0)
/// - `headerSize: u8` (>= 5)
/// - `topDictLength: u16` (big-endian)
pub struct Cff2Header {
    pub major: u8;
    pub minor: u8;
    pub headerSize: u8;
    pub topDictLength: u16;
    pub offsetData: FontData;
    pub topDictBytes: []const u8;
    pub trailingData: []const u8;

    /// Parses a `Cff2Header` from `data`.
    pub static fn read(data: FontData): Cff2Header! {
        const bytes = data.asBytes();
        if (bytes.len < 5) {
            return PsError.OutOfBounds;
        }
        const major = bytes[0];
        const minor = bytes[1];
        const headerSize = bytes[2];
        const topDictLength = readBeU16(bytes[3..5].*);
        if (major != 2) {
            return PsError.InvalidVersion;
        }
        const hdrEnd = @as(usize, headerSize);
        if (hdrEnd < 5 || hdrEnd > bytes.len) {
            return PsError.OutOfBounds;
        }
        const topDictEnd = hdrEnd + @as(usize, topDictLength);
        if (topDictEnd > bytes.len) {
            return PsError.OutOfBounds;
        }
        return Cff2Header {
            major: major,
            minor: minor,
            headerSize: headerSize,
            topDictLength: topDictLength,
            offsetData: data,
            topDictBytes: bytes[hdrEnd..topDictEnd],
            trailingData: bytes[topDictEnd..bytes.len],
        };
    }

    pub fn isVersion2(): bool {
        return _.major == 2;
    }
}

/// Parsed CFF version 2 (`CFF2`) table.
pub struct Cff2 {
    pub header: Cff2Header;
    pub globalSubrs: Index2;

    /// Parses a CFF2 table from `data`.
    pub static fn read(data: FontData): Cff2! {
        const header = try Cff2Header.read(data);
        const globalSubrs = try Index2.read(FontData.new(header.trailingData));
        return Cff2 {
            header: header,
            globalSubrs: globalSubrs,
        };
    }

    pub fn offsetData(): FontData {
        return _.header.offsetData;
    }

    pub fn topDictData(): []const u8 {
        return _.header.topDictBytes;
    }

    pub fn parseTopDict(): TopDict! {
        return TopDict.parse(_.header.topDictBytes, true);
    }

    pub fn globalSubrIndex(): CffIndex {
        return _.globalSubrs.toCffIndex();
    }

    /// Returns the raw ItemVariationStore slice (skipping the 2-byte length prefix), if present.
    pub fn varStoreData(): ([]const u8)?! {
        const td = try _.parseTopDict();
        const vsOff = td.varStoreOffset orelse return null;
        const sub = _.header.offsetData.splitOff(vsOff) orelse return PsError.OutOfBounds;
        const bytes = sub.asBytes();
        if (bytes.len < 2) {
            return PsError.OutOfBounds;
        }
        const storeLen = @as(usize, readBeU16(bytes[0..2].*));
        if (2 + storeLen > bytes.len) {
            return PsError.OutOfBounds;
        }
        return bytes[2..(2 + storeLen)];
    }

    /// Creates a `CffFontRef` for this CFF2 table.
    pub fn fontRef(): CffFontRef! {
        return CffFontRef.fromCff2(_.*);
    }
}

// ============================================================================
// Subfont & Unified CffFontRef
// ============================================================================

/// Resolved subfont (Font DICT + Private DICT + Local Subrs + Variation Store index).
pub struct Subfont {
    pub index: u16;
    pub isCff2: bool;
    pub fontMatrix: MatrixF32;
    pub hasFontMatrix: bool;
    pub privateDict: PrivateDict;
    pub privateDictRangeStart: usize;
    pub privateDictRangeLen: usize;
    pub localSubrs: CffIndex;
    pub hasLocalSubrs: bool;
    pub storeIndex: u16;

    pub fn defaultWidthX(): Fixed {
        return _.privateDict.defaultWidthX;
    }

    pub fn nominalWidthX(): Fixed {
        return _.privateDict.nominalWidthX;
    }

    pub fn localSubrBias(): i32 {
        return cffSubrBias(_.localSubrs.len());
    }

    pub fn localSubr(biasedIndex: i32): ([]const u8)! {
        if (!_.hasLocalSubrs || _.localSubrs.isEmpty()) {
            return PsError.MissingSubrs;
        }
        const slot = try resolveSubrIndex(_.localSubrs.len(), biasedIndex);
        return _.localSubrs.get(slot);
    }
}

/// High-level metadata extracted from a CFF1 or CFF2 font.
pub struct CffFontInfo {
    pub isCff2: bool;
    pub isCid: bool;
    pub numGlyphs: u32;
    pub subfontCount: u16;
    pub globalSubrCount: usize;
    pub unitsPerEm: u16;
    pub fontName: []const u8;
    pub fullName: []const u8;
    pub familyName: []const u8;
    pub weight: []const u8;
    pub version: []const u8;
    pub notice: []const u8;
    pub copyright: []const u8;
    pub isFixedPitch: bool;
    pub italicAngle: f32;
    pub underlinePosition: f32;
    pub underlineThickness: f32;
    pub fontBbox: BoundingBoxF32;
    pub fontMatrix: MatrixF32;
}

/// Outline metrics summary for a CFF / CFF2 glyph.
pub struct CffOutlineMetrics {
    pub glyphId: GlyphId;
    pub subfontIndex: u16;
    pub advanceWidth: f32;
    pub hasExplicitWidth: bool;
    pub bbox: BoundingBoxF32;
    pub commandCount: usize;
    pub contourCount: usize;
}

/// Glyph-level metadata resolved from a `CffFontRef`.
pub struct CffGlyphInfo {
    pub glyphId: GlyphId;
    pub subfontIndex: u16;
    pub sid: StringId?;
    pub name: []const u8;
    pub unicode: u32?;
    pub charstringLen: usize;
}

/// Unified, zero-allocation view over either a CFF1 or CFF2 font.
pub struct CffFontRef {
    pub isCff2: bool;
    pub offsetData: FontData;
    pub topDict: TopDict;
    pub fontName: []const u8;
    pub strings: CffIndex;
    pub globalSubrs: CffIndex;
    pub charstrings: CffIndex;
    pub fdArray: CffIndex;
    pub hasFdArray: bool;
    pub fdSelect: FdSelect;
    pub hasFdSelect: bool;
    pub charset: Charset;
    pub hasCharset: bool;
    pub encoding: CffEncoding;
    pub hasEncoding: bool;
    pub varStoreBytes: []const u8;
    pub hasVarStore: bool;

    /// Constructs a `CffFontRef` from a parsed `Cff` (CFF1) table and font index.
    pub static fn fromCff(cff: Cff, topDictIndex: usize): CffFontRef! {
        const tdBytes = try cff.topDicts.get(topDictIndex);
        const topDict = try TopDict.parse(tdBytes, false);
        const csOff = topDict.charstringsOffset orelse return PsError.MissingCharStrings;
        const csSub = cff.header.offsetData.splitOff(csOff) orelse return PsError.OutOfBounds;
        const csIdx1 = try Index1.read(csSub);
        const charstrings = csIdx1.toCffIndex();
        const glyphCount: u32 = @intCast(charstrings.len());

        const fName = cff.name(topDictIndex) orelse EMPTY_BYTES;

        let fdArray = CffIndex.empty();
        let hasFdArray = false;
        if (fdOff := topDict.fdArrayOffset) {
            const fdSub = cff.header.offsetData.splitOff(fdOff) orelse return PsError.OutOfBounds;
            const fdIdx1 = try Index1.read(fdSub);
            fdArray = fdIdx1.toCffIndex();
            hasFdArray = true;
        }

        let fdSelect = FdSelect {
            kind: FdSelectKind.Format0,
            nRanges: 0,
            sentinel: 0,
            rawData: EMPTY_BYTES,
        };
        let hasFdSelect = false;
        if (fdsOff := topDict.fdSelectOffset) {
            const fdsSub = cff.header.offsetData.splitOff(fdsOff) orelse return PsError.OutOfBounds;
            fdSelect = try FdSelect.read(fdsSub);
            hasFdSelect = true;
        }

        let charsetVal = try Charset.read(cff.header.offsetData, topDict.charsetOffset, glyphCount);
        let hasCharset = true;

        let encVal = CffEncoding {
            kind: CffEncodingKind.Standard,
            primaryData: EMPTY_BYTES,
            primaryCount: 0,
            supplementData: EMPTY_BYTES,
            supplementCount: 0,
        };
        let hasEncoding = false;
        if (!topDict.isCid) {
            encVal = CffEncoding.read(cff.header.offsetData, topDict.encodingOffset) catch encVal;
            hasEncoding = true;
        }

        return CffFontRef {
            isCff2: false,
            offsetData: cff.header.offsetData,
            topDict: topDict,
            fontName: fName,
            strings: cff.strings.toCffIndex(),
            globalSubrs: cff.globalSubrs.toCffIndex(),
            charstrings: charstrings,
            fdArray: fdArray,
            hasFdArray: hasFdArray,
            fdSelect: fdSelect,
            hasFdSelect: hasFdSelect,
            charset: charsetVal,
            hasCharset: hasCharset,
            encoding: encVal,
            hasEncoding: hasEncoding,
            varStoreBytes: EMPTY_BYTES,
            hasVarStore: false,
        };
    }

    /// Constructs a `CffFontRef` from a parsed `Cff2` table.
    pub static fn fromCff2(cff2: Cff2): CffFontRef! {
        const topDict = try cff2.parseTopDict();
        const csOff = topDict.charstringsOffset orelse return PsError.MissingCharStrings;
        const csSub = cff2.header.offsetData.splitOff(csOff) orelse return PsError.OutOfBounds;
        const csIdx2 = try Index2.read(csSub);
        const charstrings = csIdx2.toCffIndex();

        let fdArray = CffIndex.empty();
        let hasFdArray = false;
        if (fdOff := topDict.fdArrayOffset) {
            const fdSub = cff2.header.offsetData.splitOff(fdOff) orelse return PsError.OutOfBounds;
            const fdIdx2 = try Index2.read(fdSub);
            fdArray = fdIdx2.toCffIndex();
            hasFdArray = true;
        }

        let fdSelect = FdSelect {
            kind: FdSelectKind.Format0,
            nRanges: 0,
            sentinel: 0,
            rawData: EMPTY_BYTES,
        };
        let hasFdSelect = false;
        if (fdsOff := topDict.fdSelectOffset) {
            const fdsSub = cff2.header.offsetData.splitOff(fdsOff) orelse return PsError.OutOfBounds;
            fdSelect = try FdSelect.read(fdsSub);
            hasFdSelect = true;
        }

        let vsBytes: []const u8 = EMPTY_BYTES;
        let hasVs = false;
        const maybeVs = try cff2.varStoreData();
        if (vs := maybeVs) {
            vsBytes = vs;
            hasVs = true;
        }

        const defaultCharset = Charset {
            kind: CharsetKind.IsoAdobe,
            numGlyphs: 0,
            rawData: EMPTY_BYTES,
        };
        const defaultEnc = CffEncoding {
            kind: CffEncodingKind.Standard,
            primaryData: EMPTY_BYTES,
            primaryCount: 0,
            supplementData: EMPTY_BYTES,
            supplementCount: 0,
        };

        return CffFontRef {
            isCff2: true,
            offsetData: cff2.header.offsetData,
            topDict: topDict,
            fontName: EMPTY_BYTES,
            strings: CffIndex.empty(),
            globalSubrs: cff2.globalSubrs.toCffIndex(),
            charstrings: charstrings,
            fdArray: fdArray,
            hasFdArray: hasFdArray,
            fdSelect: fdSelect,
            hasFdSelect: hasFdSelect,
            charset: defaultCharset,
            hasCharset: false,
            encoding: defaultEnc,
            hasEncoding: false,
            varStoreBytes: vsBytes,
            hasVarStore: hasVs,
        };
    }

    /// Returns the total number of glyphs in this font.
    pub fn numGlyphs(): u32 {
        return @intCast(_.charstrings.len());
    }

    /// Returns the number of subfonts (1 for non-CID CFF1, `fdArray.len()` otherwise).
    pub fn subfontCount(): u16 {
        if (_.hasFdArray && !_.fdArray.isEmpty()) {
            return @intCast(_.fdArray.len());
        }
        return 1;
    }

    /// Returns the subfont index for `gidArg`.
    pub fn subfontIndex(gidArg: GlyphId): u16 {
        if (_.hasFdSelect) {
            return _.fdSelect.fontIndex(gidArg) orelse 0;
        }
        return 0;
    }

    /// Resolves the `Subfont` at `subfontIdx` with optional variation coordinates.
    pub fn subfont(subfontIdx: u16, coords: []const F2Dot14): Subfont! {
        let privStart: usize = _.topDict.privateRangeStart;
        let privLen: usize = _.topDict.privateRangeLen;
        let hasPriv = _.topDict.hasPrivateRange;
        let matrix = _.topDict.fontMatrix;
        let hasMatrix = _.topDict.hasFontMatrix;

        if (_.hasFdArray && !_.fdArray.isEmpty()) {
            const fdBytes = try _.fdArray.get(@as(usize, subfontIdx));
            const fd = try FontDict.parse(fdBytes, _.isCff2);
            if (fd.hasPrivateRange) {
                privStart = fd.privateRangeStart;
                privLen = fd.privateRangeLen;
                hasPriv = true;
            }
            if (fd.hasFontMatrix) {
                matrix = fd.fontMatrix;
                hasMatrix = true;
            }
        }

        let blend = BlendState.none();
        if (_.isCff2 && _.hasVarStore) {
            blend = try BlendState.init(_.varStoreBytes, coords, 0);
        }

        let privDict = PrivateDict.defaultDict();
        let localSubrs = CffIndex.empty();
        let hasLocalSubrs = false;

        if (hasPriv && privLen > 0) {
            const privEnd = privStart + privLen;
            const privSlice = _.offsetData.sliceRange(privStart, privEnd) orelse return PsError.OutOfBounds;
            privDict = try PrivateDict.parse(privSlice.asBytes(), _.isCff2, blend);
            if (subrsRel := privDict.subrsOffset) {
                const subrsAbs = privStart + subrsRel;
                const subrsData = _.offsetData.splitOff(subrsAbs) orelse return PsError.OutOfBounds;
                localSubrs = try CffIndex.read(subrsData, _.isCff2);
                hasLocalSubrs = true;
            }
        }

        return Subfont {
            index: subfontIdx,
            isCff2: _.isCff2,
            fontMatrix: matrix,
            hasFontMatrix: hasMatrix,
            privateDict: privDict,
            privateDictRangeStart: privStart,
            privateDictRangeLen: privLen,
            localSubrs: localSubrs,
            hasLocalSubrs: hasLocalSubrs,
            storeIndex: privDict.variationStoreIndex,
        };
    }

    /// Returns the raw charstring bytecode slice for `gidArg`.
    pub fn charstringData(gidArg: GlyphId): ([]const u8)! {
        const ix = @as(usize, gidArg.toU32());
        if (ix >= _.charstrings.len()) {
            return PsError.GlyphNotFound;
        }
        return _.charstrings.get(ix);
    }

    /// Resolves a `StringId` against standard strings and this font's String INDEX.
    pub fn resolveString(sid: StringId): ([]const u8)? {
        return sid.resolve(_.strings);
    }

    /// Resolves the glyph name for `gidArg` (CFF1 non-CID fonts).
    pub fn glyphName(gidArg: GlyphId): ([]const u8)? {
        if (_.isCff2 || _.topDict.isCid || !_.hasCharset) {
            return null;
        }
        const sid = _.charset.stringId(gidArg) orelse return null;
        return sid.resolve(_.strings);
    }

    /// Returns a `CffGlyphInfo` snapshot for `gidArg`.
    pub fn glyphInfo(gidArg: GlyphId): CffGlyphInfo! {
        const csBytes = try _.charstringData(gidArg);
        const sfIdx = _.subfontIndex(gidArg);
        let sidVal: StringId? = null;
        let nameStr: []const u8 = EMPTY_BYTES;
        let uniVal: u32? = null;
        if (!_.isCff2 && !_.topDict.isCid && _.hasCharset) {
            sidVal = _.charset.stringId(gidArg);
            if (sid := sidVal) {
                if (resolved := sid.resolve(_.strings)) {
                    nameStr = resolved;
                    uniVal = AglGlyphName.nameToUnicode(resolved);
                }
            }
        }
        return CffGlyphInfo {
            glyphId: gidArg,
            subfontIndex: sfIdx,
            sid: sidVal,
            name: nameStr,
            unicode: uniVal,
            charstringLen: csBytes.len,
        };
    }

    /// Computes approximate `unitsPerEm` from the Top DICT `FontMatrix`.
    pub fn unitsPerEm(): u16 {
        const xx = _.topDict.fontMatrix.xx;
        if (xx > 0.0) {
            const upem = 1.0 / xx + 0.5;
            if (upem >= 16.0 && upem <= 16384.0) {
                return @intFromFloat(upem);
            }
        }
        return 1000;
    }

    /// Returns a `CffFontInfo` summary of this CFF/CFF2 font.
    pub fn fontInfo(): CffFontInfo {
        let fullStr: []const u8 = EMPTY_BYTES;
        if (s := _.topDict.fullName) { fullStr = _.resolveString(s) orelse EMPTY_BYTES; }
        let famStr: []const u8 = EMPTY_BYTES;
        if (s := _.topDict.familyName) { famStr = _.resolveString(s) orelse EMPTY_BYTES; }
        let weightStr: []const u8 = EMPTY_BYTES;
        if (s := _.topDict.weight) { weightStr = _.resolveString(s) orelse EMPTY_BYTES; }
        let verStr: []const u8 = EMPTY_BYTES;
        if (s := _.topDict.version) { verStr = _.resolveString(s) orelse EMPTY_BYTES; }
        let noticeStr: []const u8 = EMPTY_BYTES;
        if (s := _.topDict.notice) { noticeStr = _.resolveString(s) orelse EMPTY_BYTES; }
        let copyStr: []const u8 = EMPTY_BYTES;
        if (s := _.topDict.copyright) { copyStr = _.resolveString(s) orelse EMPTY_BYTES; }
        return CffFontInfo {
            isCff2: _.isCff2,
            isCid: _.topDict.isCid,
            numGlyphs: _.numGlyphs(),
            subfontCount: _.subfontCount(),
            globalSubrCount: _.globalSubrs.len(),
            unitsPerEm: _.unitsPerEm(),
            fontName: _.fontName,
            fullName: fullStr,
            familyName: famStr,
            weight: weightStr,
            version: verStr,
            notice: noticeStr,
            copyright: copyStr,
            isFixedPitch: _.topDict.isFixedPitch,
            italicAngle: _.topDict.italicAngle.toF32(),
            underlinePosition: _.topDict.underlinePosition.toF32(),
            underlineThickness: _.topDict.underlineThickness.toF32(),
            fontBbox: _.topDict.fontBbox,
            fontMatrix: _.topDict.fontMatrix,
        };
    }

    /// Creates a `BlendState` for this font at the given variation `coords` and `storeIdx`.
    pub fn blendState(coords: []const F2Dot14, storeIdx: u16): BlendState! {
        if (!_.isCff2 || !_.hasVarStore) {
            return BlendState.none();
        }
        return BlendState.init(_.varStoreBytes, coords, storeIdx);
    }
}

// ============================================================================
// Adobe Glyph List (AGL) — Glyph Name <-> Unicode Resolution
// ============================================================================

/// Result of splitting a glyph name into base and `.variant` suffix.
pub struct AglVariantSplit {
    pub base: []const u8;
    pub variant: ([]const u8)?;
}

/// Entry in the built-in sorted AGL common glyph name table.
pub struct AglEntry {
    pub name: []const u8;
    pub codepoint: u32;
}

/// Sorted table of common Adobe Glyph List (AGL) & PostScript standard glyph names
/// covering printable ASCII, Latin-1, Latin Extended, punctuation, math, Greek,
/// currency, typographic ligatures, and CFF standard names.
pub const AGL_COMMON_TABLE: [260]AglEntry = [
    AglEntry { name: "A", codepoint: 0x0041 },
    AglEntry { name: "AE", codepoint: 0x00C6 },
    AglEntry { name: "Aacute", codepoint: 0x00C1 },
    AglEntry { name: "Abreve", codepoint: 0x0102 },
    AglEntry { name: "Acircumflex", codepoint: 0x00C2 },
    AglEntry { name: "Adieresis", codepoint: 0x00C4 },
    AglEntry { name: "Agrave", codepoint: 0x00C0 },
    AglEntry { name: "Alpha", codepoint: 0x0391 },
    AglEntry { name: "Amacron", codepoint: 0x0100 },
    AglEntry { name: "Aogonek", codepoint: 0x0104 },
    AglEntry { name: "Aring", codepoint: 0x00C5 },
    AglEntry { name: "Atilde", codepoint: 0x00C3 },
    AglEntry { name: "B", codepoint: 0x0042 },
    AglEntry { name: "Beta", codepoint: 0x0392 },
    AglEntry { name: "C", codepoint: 0x0043 },
    AglEntry { name: "Cacute", codepoint: 0x0106 },
    AglEntry { name: "Ccaron", codepoint: 0x010C },
    AglEntry { name: "Ccedilla", codepoint: 0x00C7 },
    AglEntry { name: "Chi", codepoint: 0x03A7 },
    AglEntry { name: "D", codepoint: 0x0044 },
    AglEntry { name: "Dcaron", codepoint: 0x010E },
    AglEntry { name: "Dcroat", codepoint: 0x0110 },
    AglEntry { name: "Delta", codepoint: 0x2206 },
    AglEntry { name: "E", codepoint: 0x0045 },
    AglEntry { name: "Eacute", codepoint: 0x00C9 },
    AglEntry { name: "Ecaron", codepoint: 0x011A },
    AglEntry { name: "Ecircumflex", codepoint: 0x00CA },
    AglEntry { name: "Edieresis", codepoint: 0x00CB },
    AglEntry { name: "Edotaccent", codepoint: 0x0116 },
    AglEntry { name: "Egrave", codepoint: 0x00C8 },
    AglEntry { name: "Emacron", codepoint: 0x0112 },
    AglEntry { name: "Eogonek", codepoint: 0x0118 },
    AglEntry { name: "Epsilon", codepoint: 0x0395 },
    AglEntry { name: "Eta", codepoint: 0x0397 },
    AglEntry { name: "Eth", codepoint: 0x00D0 },
    AglEntry { name: "Euro", codepoint: 0x20AC },
    AglEntry { name: "F", codepoint: 0x0046 },
    AglEntry { name: "G", codepoint: 0x0047 },
    AglEntry { name: "Gamma", codepoint: 0x0393 },
    AglEntry { name: "Gbreve", codepoint: 0x011E },
    AglEntry { name: "H", codepoint: 0x0048 },
    AglEntry { name: "I", codepoint: 0x0049 },
    AglEntry { name: "Iacute", codepoint: 0x00CD },
    AglEntry { name: "Icircumflex", codepoint: 0x00CE },
    AglEntry { name: "Idieresis", codepoint: 0x00CF },
    AglEntry { name: "Idotaccent", codepoint: 0x0130 },
    AglEntry { name: "Igrave", codepoint: 0x00CC },
    AglEntry { name: "Imacron", codepoint: 0x012A },
    AglEntry { name: "Iogonek", codepoint: 0x012E },
    AglEntry { name: "Iota", codepoint: 0x0399 },
    AglEntry { name: "J", codepoint: 0x004A },
    AglEntry { name: "K", codepoint: 0x004B },
    AglEntry { name: "Kappa", codepoint: 0x039A },
    AglEntry { name: "L", codepoint: 0x004C },
    AglEntry { name: "Lacute", codepoint: 0x0139 },
    AglEntry { name: "Lambda", codepoint: 0x039B },
    AglEntry { name: "Lcaron", codepoint: 0x013D },
    AglEntry { name: "Lslash", codepoint: 0x0141 },
    AglEntry { name: "M", codepoint: 0x004D },
    AglEntry { name: "Mu", codepoint: 0x039C },
    AglEntry { name: "N", codepoint: 0x004E },
    AglEntry { name: "Nacute", codepoint: 0x0143 },
    AglEntry { name: "Ncaron", codepoint: 0x0147 },
    AglEntry { name: "Ntilde", codepoint: 0x00D1 },
    AglEntry { name: "Nu", codepoint: 0x039D },
    AglEntry { name: "O", codepoint: 0x004F },
    AglEntry { name: "OE", codepoint: 0x0152 },
    AglEntry { name: "Oacute", codepoint: 0x00D3 },
    AglEntry { name: "Ocircumflex", codepoint: 0x00D4 },
    AglEntry { name: "Odieresis", codepoint: 0x00D6 },
    AglEntry { name: "Ograve", codepoint: 0x00D2 },
    AglEntry { name: "Ohungarumlaut", codepoint: 0x0150 },
    AglEntry { name: "Omacron", codepoint: 0x014C },
    AglEntry { name: "Omega", codepoint: 0x2126 },
    AglEntry { name: "Omicron", codepoint: 0x039F },
    AglEntry { name: "Oslash", codepoint: 0x00D8 },
    AglEntry { name: "Otilde", codepoint: 0x00D5 },
    AglEntry { name: "P", codepoint: 0x0050 },
    AglEntry { name: "Phi", codepoint: 0x03A6 },
    AglEntry { name: "Pi", codepoint: 0x03A0 },
    AglEntry { name: "Psi", codepoint: 0x03A8 },
    AglEntry { name: "Q", codepoint: 0x0051 },
    AglEntry { name: "R", codepoint: 0x0052 },
    AglEntry { name: "Racute", codepoint: 0x0154 },
    AglEntry { name: "Rcaron", codepoint: 0x0158 },
    AglEntry { name: "Rho", codepoint: 0x03A1 },
    AglEntry { name: "S", codepoint: 0x0053 },
    AglEntry { name: "Sacute", codepoint: 0x015A },
    AglEntry { name: "Scaron", codepoint: 0x0160 },
    AglEntry { name: "Scedilla", codepoint: 0x015E },
    AglEntry { name: "Sigma", codepoint: 0x03A3 },
    AglEntry { name: "T", codepoint: 0x0054 },
    AglEntry { name: "Tau", codepoint: 0x03A4 },
    AglEntry { name: "Tcaron", codepoint: 0x0164 },
    AglEntry { name: "Theta", codepoint: 0x0398 },
    AglEntry { name: "Thorn", codepoint: 0x00DE },
    AglEntry { name: "U", codepoint: 0x0055 },
    AglEntry { name: "Uacute", codepoint: 0x00DA },
    AglEntry { name: "Ucircumflex", codepoint: 0x00DB },
    AglEntry { name: "Udieresis", codepoint: 0x00DC },
    AglEntry { name: "Ugrave", codepoint: 0x00D9 },
    AglEntry { name: "Uhungarumlaut", codepoint: 0x0170 },
    AglEntry { name: "Umacron", codepoint: 0x016A },
    AglEntry { name: "Uogonek", codepoint: 0x0172 },
    AglEntry { name: "Upsilon", codepoint: 0x03A5 },
    AglEntry { name: "Uring", codepoint: 0x016E },
    AglEntry { name: "V", codepoint: 0x0056 },
    AglEntry { name: "W", codepoint: 0x0057 },
    AglEntry { name: "X", codepoint: 0x0058 },
    AglEntry { name: "Xi", codepoint: 0x039E },
    AglEntry { name: "Y", codepoint: 0x0059 },
    AglEntry { name: "Yacute", codepoint: 0x00DD },
    AglEntry { name: "Ydieresis", codepoint: 0x0178 },
    AglEntry { name: "Z", codepoint: 0x005A },
    AglEntry { name: "Zacute", codepoint: 0x0179 },
    AglEntry { name: "Zcaron", codepoint: 0x017D },
    AglEntry { name: "Zdotaccent", codepoint: 0x017B },
    AglEntry { name: "Zeta", codepoint: 0x0396 },
    AglEntry { name: "a", codepoint: 0x0061 },
    AglEntry { name: "aacute", codepoint: 0x00E1 },
    AglEntry { name: "abreve", codepoint: 0x0103 },
    AglEntry { name: "acircumflex", codepoint: 0x00E2 },
    AglEntry { name: "acute", codepoint: 0x00B4 },
    AglEntry { name: "adieresis", codepoint: 0x00E4 },
    AglEntry { name: "ae", codepoint: 0x00E6 },
    AglEntry { name: "agrave", codepoint: 0x00E0 },
    AglEntry { name: "alpha", codepoint: 0x03B1 },
    AglEntry { name: "amacron", codepoint: 0x0101 },
    AglEntry { name: "ampersand", codepoint: 0x0026 },
    AglEntry { name: "aogonek", codepoint: 0x0105 },
    AglEntry { name: "approxequal", codepoint: 0x2248 },
    AglEntry { name: "aring", codepoint: 0x00E5 },
    AglEntry { name: "asciicircum", codepoint: 0x005E },
    AglEntry { name: "asciitilde", codepoint: 0x007E },
    AglEntry { name: "asterisk", codepoint: 0x002A },
    AglEntry { name: "at", codepoint: 0x0040 },
    AglEntry { name: "atilde", codepoint: 0x00E3 },
    AglEntry { name: "b", codepoint: 0x0062 },
    AglEntry { name: "backslash", codepoint: 0x005C },
    AglEntry { name: "bar", codepoint: 0x007C },
    AglEntry { name: "beta", codepoint: 0x03B2 },
    AglEntry { name: "braceleft", codepoint: 0x007B },
    AglEntry { name: "braceright", codepoint: 0x007D },
    AglEntry { name: "bracketleft", codepoint: 0x005B },
    AglEntry { name: "bracketright", codepoint: 0x005D },
    AglEntry { name: "breve", codepoint: 0x02D8 },
    AglEntry { name: "brokenbar", codepoint: 0x00A6 },
    AglEntry { name: "bullet", codepoint: 0x2022 },
    AglEntry { name: "c", codepoint: 0x0063 },
    AglEntry { name: "cacute", codepoint: 0x0107 },
    AglEntry { name: "caron", codepoint: 0x02C7 },
    AglEntry { name: "ccaron", codepoint: 0x010D },
    AglEntry { name: "ccedilla", codepoint: 0x00E7 },
    AglEntry { name: "cedilla", codepoint: 0x00B8 },
    AglEntry { name: "cent", codepoint: 0x00A2 },
    AglEntry { name: "chi", codepoint: 0x03C7 },
    AglEntry { name: "circumflex", codepoint: 0x02C6 },
    AglEntry { name: "colon", codepoint: 0x003A },
    AglEntry { name: "comma", codepoint: 0x002C },
    AglEntry { name: "copyright", codepoint: 0x00A9 },
    AglEntry { name: "currency", codepoint: 0x00A4 },
    AglEntry { name: "d", codepoint: 0x0064 },
    AglEntry { name: "dagger", codepoint: 0x2020 },
    AglEntry { name: "daggerdbl", codepoint: 0x2021 },
    AglEntry { name: "dcaron", codepoint: 0x010F },
    AglEntry { name: "dcroat", codepoint: 0x0111 },
    AglEntry { name: "degree", codepoint: 0x00B0 },
    AglEntry { name: "delta", codepoint: 0x03B4 },
    AglEntry { name: "dieresis", codepoint: 0x00A8 },
    AglEntry { name: "divide", codepoint: 0x00F7 },
    AglEntry { name: "dollar", codepoint: 0x0024 },
    AglEntry { name: "dotaccent", codepoint: 0x02D9 },
    AglEntry { name: "dotlessi", codepoint: 0x0131 },
    AglEntry { name: "e", codepoint: 0x0065 },
    AglEntry { name: "eacute", codepoint: 0x00E9 },
    AglEntry { name: "ecaron", codepoint: 0x011B },
    AglEntry { name: "ecircumflex", codepoint: 0x00EA },
    AglEntry { name: "edieresis", codepoint: 0x00EB },
    AglEntry { name: "edotaccent", codepoint: 0x0117 },
    AglEntry { name: "egrave", codepoint: 0x00E8 },
    AglEntry { name: "eight", codepoint: 0x0038 },
    AglEntry { name: "ellipsis", codepoint: 0x2026 },
    AglEntry { name: "emacron", codepoint: 0x0113 },
    AglEntry { name: "emdash", codepoint: 0x2014 },
    AglEntry { name: "endash", codepoint: 0x2013 },
    AglEntry { name: "eogonek", codepoint: 0x0119 },
    AglEntry { name: "epsilon", codepoint: 0x03B5 },
    AglEntry { name: "equal", codepoint: 0x003D },
    AglEntry { name: "eta", codepoint: 0x03B7 },
    AglEntry { name: "eth", codepoint: 0x00F0 },
    AglEntry { name: "exclam", codepoint: 0x0021 },
    AglEntry { name: "exclamdown", codepoint: 0x00A1 },
    AglEntry { name: "f", codepoint: 0x0066 },
    AglEntry { name: "ff", codepoint: 0xFB00 },
    AglEntry { name: "ffi", codepoint: 0xFB03 },
    AglEntry { name: "ffl", codepoint: 0xFB04 },
    AglEntry { name: "fi", codepoint: 0xFB01 },
    AglEntry { name: "five", codepoint: 0x0035 },
    AglEntry { name: "fl", codepoint: 0xFB02 },
    AglEntry { name: "florin", codepoint: 0x0192 },
    AglEntry { name: "four", codepoint: 0x0034 },
    AglEntry { name: "fraction", codepoint: 0x2044 },
    AglEntry { name: "g", codepoint: 0x0067 },
    AglEntry { name: "gamma", codepoint: 0x03B3 },
    AglEntry { name: "gbreve", codepoint: 0x011F },
    AglEntry { name: "germandbls", codepoint: 0x00DF },
    AglEntry { name: "grave", codepoint: 0x0060 },
    AglEntry { name: "greater", codepoint: 0x003E },
    AglEntry { name: "greaterequal", codepoint: 0x2265 },
    AglEntry { name: "guillemotleft", codepoint: 0x00AB },
    AglEntry { name: "guillemotright", codepoint: 0x00BB },
    AglEntry { name: "guilsinglleft", codepoint: 0x2039 },
    AglEntry { name: "guilsinglright", codepoint: 0x203A },
    AglEntry { name: "h", codepoint: 0x0068 },
    AglEntry { name: "hungarumlaut", codepoint: 0x02DD },
    AglEntry { name: "hyphen", codepoint: 0x002D },
    AglEntry { name: "i", codepoint: 0x0069 },
    AglEntry { name: "iacute", codepoint: 0x00ED },
    AglEntry { name: "icircumflex", codepoint: 0x00EE },
    AglEntry { name: "idieresis", codepoint: 0x00EF },
    AglEntry { name: "igrave", codepoint: 0x00EC },
    AglEntry { name: "imacron", codepoint: 0x012B },
    AglEntry { name: "infinity", codepoint: 0x221E },
    AglEntry { name: "integral", codepoint: 0x222B },
    AglEntry { name: "iogonek", codepoint: 0x012F },
    AglEntry { name: "iota", codepoint: 0x03B9 },
    AglEntry { name: "j", codepoint: 0x006A },
    AglEntry { name: "k", codepoint: 0x006B },
    AglEntry { name: "kappa", codepoint: 0x03BA },
    AglEntry { name: "l", codepoint: 0x006C },
    AglEntry { name: "lacute", codepoint: 0x013A },
    AglEntry { name: "lambda", codepoint: 0x03BB },
    AglEntry { name: "lcaron", codepoint: 0x013E },
    AglEntry { name: "less", codepoint: 0x003C },
    AglEntry { name: "lessequal", codepoint: 0x2264 },
    AglEntry { name: "logicalnot", codepoint: 0x00AC },
    AglEntry { name: "lozenge", codepoint: 0x25CA },
    AglEntry { name: "lslash", codepoint: 0x0142 },
    AglEntry { name: "m", codepoint: 0x006D },
    AglEntry { name: "macron", codepoint: 0x00AF },
    AglEntry { name: "minus", codepoint: 0x2212 },
    AglEntry { name: "mu", codepoint: 0x00B5 },
    AglEntry { name: "multiply", codepoint: 0x00D7 },
    AglEntry { name: "n", codepoint: 0x006E },
    AglEntry { name: "nacute", codepoint: 0x0144 },
    AglEntry { name: "ncaron", codepoint: 0x0148 },
    AglEntry { name: "nine", codepoint: 0x0039 },
    AglEntry { name: "nonbreakingspace", codepoint: 0x00A0 },
    AglEntry { name: "notequal", codepoint: 0x2260 },
    AglEntry { name: "ntilde", codepoint: 0x00F1 },
    AglEntry { name: "nu", codepoint: 0x03BD },
    AglEntry { name: "numbersign", codepoint: 0x0023 },
    AglEntry { name: "o", codepoint: 0x006F },
    AglEntry { name: "oacute", codepoint: 0x00F3 },
    AglEntry { name: "ocircumflex", codepoint: 0x00F4 },
    AglEntry { name: "odieresis", codepoint: 0x00F6 },
    AglEntry { name: "oe", codepoint: 0x0153 },
    AglEntry { name: "ogonek", codepoint: 0x02DB },
    AglEntry { name: "ograve", codepoint: 0x00F2 },
    AglEntry { name: "ohungarumlaut", codepoint: 0x0151 },
];

/// Second half of the sorted AGL common glyph name table (`omacron`..`zero`).
pub const AGL_COMMON_TABLE_EXT: [106]AglEntry = [
    AglEntry { name: "omacron", codepoint: 0x014D },
    AglEntry { name: "omega", codepoint: 0x03C9 },
    AglEntry { name: "omicron", codepoint: 0x03BF },
    AglEntry { name: "one", codepoint: 0x0031 },
    AglEntry { name: "onehalf", codepoint: 0x00BD },
    AglEntry { name: "onequarter", codepoint: 0x00BC },
    AglEntry { name: "onesuperior", codepoint: 0x00B9 },
    AglEntry { name: "ordfeminine", codepoint: 0x00AA },
    AglEntry { name: "ordmasculine", codepoint: 0x00BA },
    AglEntry { name: "oslash", codepoint: 0x00F8 },
    AglEntry { name: "otilde", codepoint: 0x00F5 },
    AglEntry { name: "p", codepoint: 0x0070 },
    AglEntry { name: "paragraph", codepoint: 0x00B6 },
    AglEntry { name: "parenleft", codepoint: 0x0028 },
    AglEntry { name: "parenright", codepoint: 0x0029 },
    AglEntry { name: "partialdiff", codepoint: 0x2202 },
    AglEntry { name: "percent", codepoint: 0x0025 },
    AglEntry { name: "period", codepoint: 0x002E },
    AglEntry { name: "periodcentered", codepoint: 0x00B7 },
    AglEntry { name: "perthousand", codepoint: 0x2030 },
    AglEntry { name: "phi", codepoint: 0x03C6 },
    AglEntry { name: "pi", codepoint: 0x03C0 },
    AglEntry { name: "plus", codepoint: 0x002B },
    AglEntry { name: "plusminus", codepoint: 0x00B1 },
    AglEntry { name: "product", codepoint: 0x220F },
    AglEntry { name: "psi", codepoint: 0x03C8 },
    AglEntry { name: "q", codepoint: 0x0071 },
    AglEntry { name: "question", codepoint: 0x003F },
    AglEntry { name: "questiondown", codepoint: 0x00BF },
    AglEntry { name: "quotedbl", codepoint: 0x0022 },
    AglEntry { name: "quotedblbase", codepoint: 0x201E },
    AglEntry { name: "quotedblleft", codepoint: 0x201C },
    AglEntry { name: "quotedblright", codepoint: 0x201D },
    AglEntry { name: "quoteleft", codepoint: 0x2018 },
    AglEntry { name: "quoteright", codepoint: 0x2019 },
    AglEntry { name: "quotesinglbase", codepoint: 0x201A },
    AglEntry { name: "quotesingle", codepoint: 0x0027 },
    AglEntry { name: "r", codepoint: 0x0072 },
    AglEntry { name: "racute", codepoint: 0x0155 },
    AglEntry { name: "radical", codepoint: 0x221A },
    AglEntry { name: "rcaron", codepoint: 0x0159 },
    AglEntry { name: "registered", codepoint: 0x00AE },
    AglEntry { name: "rho", codepoint: 0x03C1 },
    AglEntry { name: "ring", codepoint: 0x02DA },
    AglEntry { name: "s", codepoint: 0x0073 },
    AglEntry { name: "sacute", codepoint: 0x015B },
    AglEntry { name: "scaron", codepoint: 0x0161 },
    AglEntry { name: "scedilla", codepoint: 0x015F },
    AglEntry { name: "section", codepoint: 0x00A7 },
    AglEntry { name: "semicolon", codepoint: 0x003B },
    AglEntry { name: "seven", codepoint: 0x0037 },
    AglEntry { name: "sigma", codepoint: 0x03C3 },
    AglEntry { name: "sigma1", codepoint: 0x03C2 },
    AglEntry { name: "six", codepoint: 0x0036 },
    AglEntry { name: "slash", codepoint: 0x002F },
    AglEntry { name: "softhyphen", codepoint: 0x00AD },
    AglEntry { name: "space", codepoint: 0x0020 },
    AglEntry { name: "sterling", codepoint: 0x00A3 },
    AglEntry { name: "summation", codepoint: 0x2211 },
    AglEntry { name: "t", codepoint: 0x0074 },
    AglEntry { name: "tau", codepoint: 0x03C4 },
    AglEntry { name: "tcaron", codepoint: 0x0165 },
    AglEntry { name: "theta", codepoint: 0x03B8 },
    AglEntry { name: "thorn", codepoint: 0x00FE },
    AglEntry { name: "three", codepoint: 0x0033 },
    AglEntry { name: "threequarters", codepoint: 0x00BE },
    AglEntry { name: "threesuperior", codepoint: 0x00B3 },
    AglEntry { name: "tilde", codepoint: 0x02DC },
    AglEntry { name: "trademark", codepoint: 0x2122 },
    AglEntry { name: "two", codepoint: 0x0032 },
    AglEntry { name: "twosuperior", codepoint: 0x00B2 },
    AglEntry { name: "u", codepoint: 0x0075 },
    AglEntry { name: "uacute", codepoint: 0x00FA },
    AglEntry { name: "ucircumflex", codepoint: 0x00FB },
    AglEntry { name: "udieresis", codepoint: 0x00FC },
    AglEntry { name: "ugrave", codepoint: 0x00F9 },
    AglEntry { name: "uhungarumlaut", codepoint: 0x0171 },
    AglEntry { name: "umacron", codepoint: 0x016B },
    AglEntry { name: "underscore", codepoint: 0x005F },
    AglEntry { name: "uogonek", codepoint: 0x0173 },
    AglEntry { name: "upsilon", codepoint: 0x03C5 },
    AglEntry { name: "uring", codepoint: 0x016F },
    AglEntry { name: "v", codepoint: 0x0076 },
    AglEntry { name: "w", codepoint: 0x0077 },
    AglEntry { name: "x", codepoint: 0x0078 },
    AglEntry { name: "xi", codepoint: 0x03BE },
    AglEntry { name: "y", codepoint: 0x0079 },
    AglEntry { name: "yacute", codepoint: 0x00FD },
    AglEntry { name: "ydieresis", codepoint: 0x00FF },
    AglEntry { name: "yen", codepoint: 0x00A5 },
    AglEntry { name: "z", codepoint: 0x007A },
    AglEntry { name: "zacute", codepoint: 0x017A },
    AglEntry { name: "zcaron", codepoint: 0x017E },
    AglEntry { name: "zdotaccent", codepoint: 0x017C },
    AglEntry { name: "zero", codepoint: 0x0030 },
    AglEntry { name: "zeta", codepoint: 0x03B6 },
    AglEntry { name: "nbspace", codepoint: 0x00A0 },
    AglEntry { name: "sfthyphen", codepoint: 0x00AD },
    AglEntry { name: "CR", codepoint: 0x000D },
    AglEntry { name: "NULL", codepoint: 0x0000 },
    AglEntry { name: "nonmarkingreturn", codepoint: 0x000D },
    AglEntry { name: "overscore", codepoint: 0x00AF },
    AglEntry { name: "periodcenter", codepoint: 0x00B7 },
    AglEntry { name: "scommaaccent", codepoint: 0x0219 },
    AglEntry { name: "Scommaaccent", codepoint: 0x0218 },
    AglEntry { name: "tcommaaccent", codepoint: 0x021B },
];

fn compareBytes(a: []const u8, b: []const u8): i32 {
    const minLen = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < minLen) {
        if (a[i] < b[i]) { return -1; }
        if (a[i] > b[i]) { return 1; }
        i += 1;
    }
    if (a.len < b.len) { return -1; }
    if (a.len > b.len) { return 1; }
    return 0;
}

fn isUpperHex(b: u8): bool {
    return (b >= '0' && b <= '9') || (b >= 'A' && b <= 'F');
}

fn hexDigitValue(b: u8): u32? {
    if (b >= '0' && b <= '9') { return @as(u32, b - '0'); }
    if (b >= 'A' && b <= 'F') { return @as(u32, b - 'A') + 10; }
    return null;
}

fn isValidUnicodeScalar(cp: u32): bool {
    if (cp > 0x10FFFF) { return false; }
    if (cp >= 0xD800 && cp <= 0xDFFF) { return false; }
    return true;
}

fn parseUpperHexU32(digits: []const u8): u32? {
    if (digits.len == 0 || digits.len > 6) { return null; }
    let val: u32 = 0;
    let i: usize = 0;
    while (i < digits.len) {
        const d = hexDigitValue(digits[i]) orelse return null;
        val = (val << 4) | d;
        i += 1;
    }
    if (!isValidUnicodeScalar(val)) { return null; }
    return val;
}

/// Adobe Glyph List (AGL) glyph name resolver supporting:
/// - Variant suffix splitting (`"A.swash"` -> `("A", "swash")`)
/// - Common AGL / PostScript Standard glyph name lookup
/// - `uniXXXX` (4-hex-digit BMP) and `uniXXXXYYYY` (multi-codepoint) decoding
/// - `uXXXX` / `uXXXXX` / `uXXXXXX` (4..6-hex-digit Unicode scalar) decoding
/// - Underscore-separated ligature component decoding (`"f_i"`, `"A_acute"`)
pub struct AglGlyphName {
    pub raw: []const u8;

    pub static fn new(name: []const u8): AglGlyphName {
        return AglGlyphName { raw: name };
    }

    /// Splits a glyph name at the first `.` into base name and optional variant suffix.
    pub static fn splitVariant(name: []const u8): AglVariantSplit {
        let i: usize = 0;
        while (i < name.len) {
            if (name[i] == '.') {
                if (i == 0) {
                    return AglVariantSplit { base: name, variant: null };
                }
                return AglVariantSplit {
                    base: name[0..i],
                    variant: name[(i + 1)..name.len],
                };
            }
            i += 1;
        }
        return AglVariantSplit { base: name, variant: null };
    }

    /// Looks up an exact base name in `AGL_COMMON_TABLE` (binary search) and `AGL_COMMON_TABLE_EXT`.
    pub static fn lookupTable(name: []const u8): u32? {
        // Binary search primary sorted table
        let lo: usize = 0;
        let hi: usize = AGL_COMMON_TABLE.len;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cmp = compareBytes(AGL_COMMON_TABLE[mid].name, name);
            if (cmp == 0) {
                return AGL_COMMON_TABLE[mid].codepoint;
            }
            if (cmp < 0) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        // Scan extended table (also sorted up to `zeta`, plus aliases at the end)
        let i: usize = 0;
        while (i < AGL_COMMON_TABLE_EXT.len) {
            if (compareBytes(AGL_COMMON_TABLE_EXT[i].name, name) == 0) {
                return AGL_COMMON_TABLE_EXT[i].codepoint;
            }
            i += 1;
        }
        return null;
    }

    /// Decodes a `uXXXX` / `uXXXXX` / `uXXXXXX` (4..=6 uppercase hex digits) name.
    pub static fn decodeUHex(name: []const u8): u32? {
        if (name.len < 5 || name.len > 7 || name[0] != 'u') {
            return null;
        }
        const digits = name[1..name.len];
        let i: usize = 0;
        while (i < digits.len) {
            if (!isUpperHex(digits[i])) { return null; }
            i += 1;
        }
        return parseUpperHexU32(digits);
    }

    /// Decodes a single-codepoint `uniXXXX` name (exactly 4 uppercase hex digits).
    pub static fn decodeUniHex(name: []const u8): u32? {
        if (name.len != 7) { return null; }
        if (name[0] != 'u' || name[1] != 'n' || name[2] != 'i') { return null; }
        const digits = name[3..7];
        let i: usize = 0;
        while (i < 4) {
            if (!isUpperHex(digits[i])) { return null; }
            i += 1;
        }
        return parseUpperHexU32(digits);
    }

    /// Resolves a glyph name to a single Unicode codepoint per AGL rules.
    ///
    /// Ignores `.variant` suffixes (e.g. `"A.sc"` -> `U+0041`).
    pub static fn nameToUnicode(name: []const u8): u32? {
        const split = AglGlyphName.splitVariant(name);
        const base = split.base;
        if (base.len == 0) { return null; }
        if (cp := AglGlyphName.lookupTable(base)) {
            return cp;
        }
        if (cp := AglGlyphName.decodeUHex(base)) {
            return cp;
        }
        if (cp := AglGlyphName.decodeUniHex(base)) {
            return cp;
        }
        return null;
    }

    /// Resolves a glyph name (including underscore-separated components and
    /// multi-codepoint `uniXXXXYYYY` names) into `out`, returning the number of
    /// Unicode codepoints written.
    pub static fn nameToUnicodes(name: []const u8, out: *[]u32): usize {
        const split = AglGlyphName.splitVariant(name);
        const base = split.base;
        if (base.len == 0 || out.*.len == 0) { return 0; }

        let written: usize = 0;
        let segStart: usize = 0;
        let i: usize = 0;
        while (i <= base.len) {
            if (i == base.len || base[i] == '_') {
                const comp = base[segStart..i];
                if (comp.len > 0 && written < out.*.len) {
                    if (cp := AglGlyphName.lookupTable(comp)) {
                        out.*[written] = cp;
                        written += 1;
                    } else if (cp := AglGlyphName.decodeUHex(comp)) {
                        out.*[written] = cp;
                        written += 1;
                    } else if (comp.len >= 7 && comp[0] == 'u' && comp[1] == 'n' && comp[2] == 'i' && ((comp.len - 3) % 4) == 0) {
                        let off: usize = 3;
                        while (off + 4 <= comp.len && written < out.*.len) {
                            const chunk = comp[off..(off + 4)];
                            if (cp := parseUpperHexU32(chunk)) {
                                out.*[written] = cp;
                                written += 1;
                            } else {
                                break;
                            }
                            off += 4;
                        }
                    }
                }
                segStart = i + 1;
            }
            i += 1;
        }
        return written;
    }

    /// Reverse lookup: maps a Unicode codepoint to its primary AGL glyph name, if in the common table.
    pub static fn unicodeToName(codepoint: u32): ([]const u8)? {
        let i: usize = 0;
        while (i < AGL_COMMON_TABLE.len) {
            if (AGL_COMMON_TABLE[i].codepoint == codepoint) {
                return AGL_COMMON_TABLE[i].name;
            }
            i += 1;
        }
        let j: usize = 0;
        while (j < AGL_COMMON_TABLE_EXT.len) {
            if (AGL_COMMON_TABLE_EXT[j].codepoint == codepoint) {
                return AGL_COMMON_TABLE_EXT[j].name;
            }
            j += 1;
        }
        return null;
    }

    /// Resolves this `AglGlyphName` to a single Unicode codepoint.
    pub fn toUnicode(): u32? {
        return AglGlyphName.nameToUnicode(_.raw);
    }

    /// Returns the base component (before `.variant`) of this glyph name.
    pub fn baseName(): []const u8 {
        return AglGlyphName.splitVariant(_.raw).base;
    }

    /// Returns the optional `.variant` suffix of this glyph name.
    pub fn variantName(): ([]const u8)? {
        return AglGlyphName.splitVariant(_.raw).variant;
    }
}
