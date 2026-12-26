// Core PostScript CFF / CFF2 binary structures:
// INDEX (CFF1 16-bit & CFF2 32-bit), Standard Strings (all 391 SIDs),
// Charset (ISOAdobe, Expert, ExpertSubset, Format 0/1/2),
// Encoding (Standard, Expert, IsoLatin1, Format 0/1 + Supplements),
// FDSelect (Format 0/3/4), BlendState, OperandStack, PsNumber (I32/Fixed/BCD),
// DictOperator, DictToken, DictEntry, DictParser, TopDict, PrivateDict, FontDict.
//
// Ported from `read_fonts::ps::{string, encoding, num, cff::{index, charset, encoding, fd_select, blend, stack, dict}}`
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

const EMPTY_BYTES: []const u8 = "";

// ============================================================================
// PostScript / CFF Error Set
// ============================================================================

/// Unified error set for PostScript, CFF, CFF2, CharString, and Type 1 parsing.
pub err PsError {
    OutOfBounds,
    UnexpectedEof,
    InvalidFormat,
    InvalidVersion,
    InvalidOffSize,
    InvalidIndexOffset,
    IndexOutOfBounds,
    InvalidNumber,
    StackOverflow,
    StackUnderflow,
    ExpectedInt,
    InvalidOperator,
    MissingBlendState,
    InvalidBlend,
    InvalidFdSelect,
    InvalidCharset,
    InvalidEncoding,
    SubrNestingLimit,
    MissingSubrs,
    InvalidSubrIndex,
    MissingCharStrings,
    GlyphNotFound,
    InvalidPfb,
    InvalidType1,
    Overflow,
    OutOfMemory,
    MalformedData,
}

// ============================================================================
// Internal Big-Endian Helpers
// ============================================================================

fn readOffsetBytes(bytes: []const u8, offSize: u8): usize! {
    if (offSize == 1) {
        if (bytes.len < 1) { return PsError.OutOfBounds; }
        return @as(usize, bytes[0]);
    }
    if (offSize == 2) {
        if (bytes.len < 2) { return PsError.OutOfBounds; }
        return (@as(usize, bytes[0]) << 8) | @as(usize, bytes[1]);
    }
    if (offSize == 3) {
        if (bytes.len < 3) { return PsError.OutOfBounds; }
        return (@as(usize, bytes[0]) << 16)
            | (@as(usize, bytes[1]) << 8)
            | @as(usize, bytes[2]);
    }
    if (offSize == 4) {
        if (bytes.len < 4) { return PsError.OutOfBounds; }
        return (@as(usize, bytes[0]) << 24)
            | (@as(usize, bytes[1]) << 16)
            | (@as(usize, bytes[2]) << 8)
            | @as(usize, bytes[3]);
    }
    return PsError.InvalidOffSize;
}

fn readBeU16Slice(bytes: []const u8, pos: usize): u16! {
    if (pos + 2 > bytes.len) { return PsError.OutOfBounds; }
    return std.mem.readInt(u16, bytes[pos..][0..2], .big);
}

fn readBeU32Slice(bytes: []const u8, pos: usize): u32! {
    if (pos + 4 > bytes.len) { return PsError.OutOfBounds; }
    return std.mem.readInt(u32, bytes[pos..][0..4], .big);
}

// ============================================================================
// CFF INDEX Structures (Index1 for CFF1, Index2 for CFF2, Unified CffIndex)
// ============================================================================

/// Byte range `[start, end)` within an INDEX's data section.
pub struct CffIndexRange {
    pub start: usize;
    pub end: usize;

    pub static fn new(start: usize, end: usize): CffIndexRange {
        return CffIndexRange { start: start, end: end };
    }

    pub fn len(): usize {
        if (_.end >= _.start) {
            return _.end - _.start;
        }
        return 0;
    }

    pub fn isEmpty(): bool {
        return _.len() == 0;
    }
}

/// CFF version 1 INDEX with a 16-bit element count.
pub struct Index1 {
    pub count: u16;
    pub offSize: u8;
    pub offsetsBytes: []const u8;
    pub dataBytes: []const u8;
    pub totalBytes: usize;

    pub static fn empty(): Index1 {
        return Index1 {
            count: 0,
            offSize: 0,
            offsetsBytes: EMPTY_BYTES,
            dataBytes: EMPTY_BYTES,
            totalBytes: 2,
        };
    }

    pub static fn read(data: FontData): Index1! {
        const bytes = data.asBytes();
        if (bytes.len < 2) { return PsError.OutOfBounds; }
        const count = std.mem.readInt(u16, bytes[0..][0..2], .big);
        if (count == 0) {
            return Index1 {
                count: 0,
                offSize: 0,
                offsetsBytes: EMPTY_BYTES,
                dataBytes: EMPTY_BYTES,
                totalBytes: 2,
            };
        }
        if (bytes.len < 3) { return PsError.OutOfBounds; }
        const offSize = bytes[2];
        if (offSize < 1 || offSize > 4) { return PsError.InvalidOffSize; }
        const numOffsets: usize = @as(usize, count) + 1;
        const offsetsLen = numOffsets * @as(usize, offSize);
        const offsetsStart: usize = 3;
        const offsetsEnd = offsetsStart + offsetsLen;
        if (offsetsEnd > bytes.len) { return PsError.OutOfBounds; }
        const offsetsSlice = bytes[offsetsStart..offsetsEnd];
        const lastOffStart = @as(usize, count) * @as(usize, offSize);
        const lastOffset = try readOffsetBytes(offsetsSlice[lastOffStart..offsetsLen], offSize);
        if (lastOffset == 0) { return PsError.InvalidIndexOffset; }
        const dataLen = lastOffset - 1;
        const dataEnd = offsetsEnd + dataLen;
        if (dataEnd > bytes.len) { return PsError.OutOfBounds; }
        return Index1 {
            count: count,
            offSize: offSize,
            offsetsBytes: offsetsSlice,
            dataBytes: bytes[offsetsEnd..dataEnd],
            totalBytes: dataEnd,
        };
    }

    pub static fn readFromCursor(cursor: *Cursor): Index1! {
        const remaining = cursor.remainingData();
        const idx = try Index1.read(remaining);
        cursor.advance(idx.totalBytes) catch return PsError.OutOfBounds;
        return idx;
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn byteLen(): usize {
        return _.totalBytes;
    }

    pub fn getRange(index: usize): CffIndexRange! {
        if (index >= @as(usize, _.count)) { return PsError.IndexOutOfBounds; }
        const step = @as(usize, _.offSize);
        const p0 = index * step;
        const p1 = (index + 1) * step;
        const rawStart = try readOffsetBytes(_.offsetsBytes[p0..(p0 + step)], _.offSize);
        const rawEnd = try readOffsetBytes(_.offsetsBytes[p1..(p1 + step)], _.offSize);
        if (rawStart == 0 || rawEnd < rawStart) { return PsError.InvalidIndexOffset; }
        const start = rawStart - 1;
        const end = rawEnd - 1;
        if (end > _.dataBytes.len) { return PsError.OutOfBounds; }
        return CffIndexRange.new(start, end);
    }

    pub fn get(index: usize): ([]const u8)! {
        const range = try _.getRange(index);
        return _.dataBytes[range.start..range.end];
    }

    pub fn getFontData(index: usize): FontData! {
        const slice = try _.get(index);
        return FontData.new(slice);
    }

    pub fn toCffIndex(): CffIndex {
        return CffIndex.fromIndex1(_.*);
    }
}

/// CFF version 2 INDEX with a 32-bit element count.
pub struct Index2 {
    pub count: u32;
    pub offSize: u8;
    pub offsetsBytes: []const u8;
    pub dataBytes: []const u8;
    pub totalBytes: usize;

    pub static fn empty(): Index2 {
        return Index2 {
            count: 0,
            offSize: 0,
            offsetsBytes: EMPTY_BYTES,
            dataBytes: EMPTY_BYTES,
            totalBytes: 4,
        };
    }

    pub static fn read(data: FontData): Index2! {
        const bytes = data.asBytes();
        if (bytes.len < 4) { return PsError.OutOfBounds; }
        const count = std.mem.readInt(u32, bytes[0..][0..4], .big);
        if (count == 0) {
            return Index2 {
                count: 0,
                offSize: 0,
                offsetsBytes: EMPTY_BYTES,
                dataBytes: EMPTY_BYTES,
                totalBytes: 4,
            };
        }
        if (bytes.len < 5) { return PsError.OutOfBounds; }
        const offSize = bytes[4];
        if (offSize < 1 || offSize > 4) { return PsError.InvalidOffSize; }
        const countUsize = @as(usize, count);
        const numOffsets = countUsize + 1;
        const step = @as(usize, offSize);
        if (numOffsets > bytes.len / step + 1) { return PsError.OutOfBounds; }
        const offsetsLen = numOffsets * step;
        const offsetsStart: usize = 5;
        const offsetsEnd = offsetsStart + offsetsLen;
        if (offsetsEnd > bytes.len) { return PsError.OutOfBounds; }
        const offsetsSlice = bytes[offsetsStart..offsetsEnd];
        const lastOffStart = countUsize * step;
        const lastOffset = try readOffsetBytes(offsetsSlice[lastOffStart..offsetsLen], offSize);
        if (lastOffset == 0) { return PsError.InvalidIndexOffset; }
        const dataLen = lastOffset - 1;
        const dataEnd = offsetsEnd + dataLen;
        if (dataEnd > bytes.len) { return PsError.OutOfBounds; }
        return Index2 {
            count: count,
            offSize: offSize,
            offsetsBytes: offsetsSlice,
            dataBytes: bytes[offsetsEnd..dataEnd],
            totalBytes: dataEnd,
        };
    }

    pub static fn readFromCursor(cursor: *Cursor): Index2! {
        const remaining = cursor.remainingData();
        const idx = try Index2.read(remaining);
        cursor.advance(idx.totalBytes) catch return PsError.OutOfBounds;
        return idx;
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn byteLen(): usize {
        return _.totalBytes;
    }

    pub fn getRange(index: usize): CffIndexRange! {
        if (index >= @as(usize, _.count)) { return PsError.IndexOutOfBounds; }
        const step = @as(usize, _.offSize);
        const p0 = index * step;
        const p1 = (index + 1) * step;
        const rawStart = try readOffsetBytes(_.offsetsBytes[p0..(p0 + step)], _.offSize);
        const rawEnd = try readOffsetBytes(_.offsetsBytes[p1..(p1 + step)], _.offSize);
        if (rawStart == 0 || rawEnd < rawStart) { return PsError.InvalidIndexOffset; }
        const start = rawStart - 1;
        const end = rawEnd - 1;
        if (end > _.dataBytes.len) { return PsError.OutOfBounds; }
        return CffIndexRange.new(start, end);
    }

    pub fn get(index: usize): ([]const u8)! {
        const range = try _.getRange(index);
        return _.dataBytes[range.start..range.end];
    }

    pub fn getFontData(index: usize): FontData! {
        const slice = try _.get(index);
        return FontData.new(slice);
    }

    pub fn toCffIndex(): CffIndex {
        return CffIndex.fromIndex2(_.*);
    }
}

/// Discriminant for `CffIndex` version.
pub enum CffIndexVersion {
    Empty,
    Format1,
    Format2,
}

/// Unified CFF1 / CFF2 INDEX table view.
pub struct CffIndex {
    pub version: CffIndexVersion;
    pub count: u32;
    pub offSize: u8;
    pub offsetsBytes: []const u8;
    pub dataBytes: []const u8;
    pub totalBytes: usize;

    pub static fn empty(): CffIndex {
        return CffIndex {
            version: CffIndexVersion.Empty,
            count: 0,
            offSize: 0,
            offsetsBytes: EMPTY_BYTES,
            dataBytes: EMPTY_BYTES,
            totalBytes: 0,
        };
    }

    pub static fn fromIndex1(idx: Index1): CffIndex {
        return CffIndex {
            version: CffIndexVersion.Format1,
            count: @as(u32, idx.count),
            offSize: idx.offSize,
            offsetsBytes: idx.offsetsBytes,
            dataBytes: idx.dataBytes,
            totalBytes: idx.totalBytes,
        };
    }

    pub static fn fromIndex2(idx: Index2): CffIndex {
        return CffIndex {
            version: CffIndexVersion.Format2,
            count: idx.count,
            offSize: idx.offSize,
            offsetsBytes: idx.offsetsBytes,
            dataBytes: idx.dataBytes,
            totalBytes: idx.totalBytes,
        };
    }

    pub static fn read(data: FontData, isCff2: bool): CffIndex! {
        if (isCff2) {
            const idx2 = try Index2.read(data);
            return CffIndex.fromIndex2(idx2);
        }
        const idx1 = try Index1.read(data);
        return CffIndex.fromIndex1(idx1);
    }

    pub static fn readFromCursor(cursor: *Cursor, isCff2: bool): CffIndex! {
        if (isCff2) {
            const idx2 = try Index2.readFromCursor(cursor);
            return CffIndex.fromIndex2(idx2);
        }
        const idx1 = try Index1.readFromCursor(cursor);
        return CffIndex.fromIndex1(idx1);
    }

    pub fn len(): usize {
        return @as(usize, _.count);
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn byteLen(): usize {
        return _.totalBytes;
    }

    pub fn dataSize(): usize {
        return _.dataBytes.len;
    }

    pub fn getRange(index: usize): CffIndexRange! {
        if (index >= @as(usize, _.count)) { return PsError.IndexOutOfBounds; }
        const step = @as(usize, _.offSize);
        const p0 = index * step;
        const p1 = (index + 1) * step;
        const rawStart = try readOffsetBytes(_.offsetsBytes[p0..(p0 + step)], _.offSize);
        const rawEnd = try readOffsetBytes(_.offsetsBytes[p1..(p1 + step)], _.offSize);
        if (rawStart == 0 || rawEnd < rawStart) { return PsError.InvalidIndexOffset; }
        const start = rawStart - 1;
        const end = rawEnd - 1;
        if (end > _.dataBytes.len) { return PsError.OutOfBounds; }
        return CffIndexRange.new(start, end);
    }

    pub fn get(index: usize): ([]const u8)! {
        const range = try _.getRange(index);
        return _.dataBytes[range.start..range.end];
    }

    pub fn getFontData(index: usize): FontData! {
        const slice = try _.get(index);
        return FontData.new(slice);
    }

    pub fn iter(): CffIndexIter {
        return CffIndexIter {
            index: _,
            pos: 0,
        };
    }
}

/// Forward iterator over all byte slices in a `CffIndex`.
pub struct CffIndexIter {
    pub index: CffIndex;
    pub pos: usize;

    pub fn next(*_): ([]const u8)? {
        if (_.pos >= _.index.len()) { return null; }
        const cur = _.pos;
        _.pos += 1;
        return _.index.get(cur) catch return null;
    }
}

// ============================================================================
// String Identifiers (SID) & All 391 CFF Standard Strings
// ============================================================================

/// Number of predefined CFF standard strings (Appendix A of CFF 1.0 spec).
pub const STANDARD_STRING_COUNT: usize = 391;

/// PostScript String Identifier (SID).
pub struct StringId {
    pub raw: u16;

    pub const NOTDEF: StringId = StringId { raw: 0 };

    pub static fn new(raw: u16): StringId {
        return StringId { raw: raw };
    }

    pub static fn fromI32(val: i32): StringId {
        if (val < 0 || val > 65535) { return StringId.NOTDEF; }
        return StringId { raw: @intCast(val) };
    }

    pub fn toU16(): u16 {
        return _.raw;
    }

    pub fn toUsize(): usize {
        return @as(usize, _.raw);
    }

    pub fn isStandard(): bool {
        return @as(usize, _.raw) < STANDARD_STRING_COUNT;
    }

    pub fn customIndex(): usize? {
        const ix = @as(usize, _.raw);
        if (ix < STANDARD_STRING_COUNT) { return null; }
        return ix - STANDARD_STRING_COUNT;
    }

    pub fn resolveStandard(): ([]const u8)? {
        return standardString(_.*);
    }

    pub fn resolve(strings: CffIndex): ([]const u8)? {
        if (stdStr := standardString(_.*)) {
            return stdStr;
        }
        if (customIdx := _.customIndex()) {
            return strings.get(customIdx) catch return null;
        }
        return null;
    }

    pub fn eql(other: StringId): bool {
        return _.raw == other.raw;
    }
}

/// Resolves a `StringId` in the predefined CFF standard string table (0..391).
pub fn standardString(sid: StringId): ([]const u8)? {
    const ix = @as(usize, sid.raw);
    if (ix < STANDARD_STRINGS.len) {
        return STANDARD_STRINGS[ix];
    }
    return null;
}

/// All 391 Adobe CFF Standard Strings (Appendix A, Technical Note #5176).
pub const STANDARD_STRINGS: [391][]const u8 = [
    ".notdef", "space", "exclam", "quotedbl", "numbersign", "dollar", "percent", "ampersand",
    "quoteright", "parenleft", "parenright", "asterisk", "plus", "comma", "hyphen", "period",
    "slash", "zero", "one", "two", "three", "four", "five", "six",
    "seven", "eight", "nine", "colon", "semicolon", "less", "equal", "greater",
    "question", "at", "A", "B", "C", "D", "E", "F",
    "G", "H", "I", "J", "K", "L", "M", "N",
    "O", "P", "Q", "R", "S", "T", "U", "V",
    "W", "X", "Y", "Z", "bracketleft", "backslash", "bracketright", "asciicircum",
    "underscore", "quoteleft", "a", "b", "c", "d", "e", "f",
    "g", "h", "i", "j", "k", "l", "m", "n",
    "o", "p", "q", "r", "s", "t", "u", "v",
    "w", "x", "y", "z", "braceleft", "bar", "braceright", "asciitilde",
    "exclamdown", "cent", "sterling", "fraction", "yen", "florin", "section", "currency",
    "quotesingle", "quotedblleft", "guillemotleft", "guilsinglleft", "guilsinglright", "fi", "fl", "endash",
    "dagger", "daggerdbl", "periodcentered", "paragraph", "bullet", "quotesinglbase", "quotedblbase", "quotedblright",
    "guillemotright", "ellipsis", "perthousand", "questiondown", "grave", "acute", "circumflex", "tilde",
    "macron", "breve", "dotaccent", "dieresis", "ring", "cedilla", "hungarumlaut", "ogonek",
    "caron", "emdash", "AE", "ordfeminine", "Lslash", "Oslash", "OE", "ordmasculine",
    "ae", "dotlessi", "lslash", "oslash", "oe", "germandbls", "onesuperior", "logicalnot",
    "mu", "trademark", "Eth", "onehalf", "plusminus", "Thorn", "onequarter", "divide",
    "brokenbar", "degree", "thorn", "threequarters", "twosuperior", "registered", "minus", "eth",
    "multiply", "threesuperior", "copyright", "Aacute", "Acircumflex", "Adieresis", "Agrave", "Aring",
    "Atilde", "Ccedilla", "Eacute", "Ecircumflex", "Edieresis", "Egrave", "Iacute", "Icircumflex",
    "Idieresis", "Igrave", "Ntilde", "Oacute", "Ocircumflex", "Odieresis", "Ograve", "Otilde",
    "Scaron", "Uacute", "Ucircumflex", "Udieresis", "Ugrave", "Yacute", "Ydieresis", "Zcaron",
    "aacute", "acircumflex", "adieresis", "agrave", "aring", "atilde", "ccedilla", "eacute",
    "ecircumflex", "edieresis", "egrave", "iacute", "icircumflex", "idieresis", "igrave", "ntilde",
    "oacute", "ocircumflex", "odieresis", "ograve", "otilde", "scaron", "uacute", "ucircumflex",
    "udieresis", "ugrave", "yacute", "ydieresis", "zcaron", "exclamsmall", "Hungarumlautsmall", "dollaroldstyle",
    "dollarsuperior", "ampersandsmall", "Acutesmall", "parenleftsuperior", "parenrightsuperior", "twodotenleader", "onedotenleader", "zerooldstyle",
    "oneoldstyle", "twooldstyle", "threeoldstyle", "fouroldstyle", "fiveoldstyle", "sixoldstyle", "sevenoldstyle", "eightoldstyle",
    "nineoldstyle", "commasuperior", "threequartersemdash", "periodsuperior", "questionsmall", "asuperior", "bsuperior", "centsuperior",
    "dsuperior", "esuperior", "isuperior", "lsuperior", "msuperior", "nsuperior", "osuperior", "rsuperior",
    "ssuperior", "tsuperior", "ff", "ffi", "ffl", "parenleftinferior", "parenrightinferior", "Circumflexsmall",
    "hyphensuperior", "Gravesmall", "Asmall", "Bsmall", "Csmall", "Dsmall", "Esmall", "Fsmall",
    "Gsmall", "Hsmall", "Ismall", "Jsmall", "Ksmall", "Lsmall", "Msmall", "Nsmall",
    "Osmall", "Psmall", "Qsmall", "Rsmall", "Ssmall", "Tsmall", "Usmall", "Vsmall",
    "Wsmall", "Xsmall", "Ysmall", "Zsmall", "colonmonetary", "onefitted", "rupiah", "Tildesmall",
    "exclamdownsmall", "centoldstyle", "Lslashsmall", "Scaronsmall", "Zcaronsmall", "Dieresissmall", "Brevesmall", "Caronsmall",
    "Dotaccentsmall", "Macronsmall", "figuredash", "hypheninferior", "Ogoneksmall", "Ringsmall", "Cedillasmall", "questiondownsmall",
    "oneeighth", "threeeighths", "fiveeighths", "seveneighths", "onethird", "twothirds", "zerosuperior", "foursuperior",
    "fivesuperior", "sixsuperior", "sevensuperior", "eightsuperior", "ninesuperior", "zeroinferior", "oneinferior", "twoinferior",
    "threeinferior", "fourinferior", "fiveinferior", "sixinferior", "seveninferior", "eightinferior", "nineinferior", "centinferior",
    "dollarinferior", "periodinferior", "commainferior", "Agravesmall", "Aacutesmall", "Acircumflexsmall", "Atildesmall", "Adieresissmall",
    "Aringsmall", "AEsmall", "Ccedillasmall", "Egravesmall", "Eacutesmall", "Ecircumflexsmall", "Edieresissmall", "Igravesmall",
    "Iacutesmall", "Icircumflexsmall", "Idieresissmall", "Ethsmall", "Ntildesmall", "Ogravesmall", "Oacutesmall", "Ocircumflexsmall",
    "Otildesmall", "Odieresissmall", "OEsmall", "Oslashsmall", "Ugravesmall", "Uacutesmall", "Ucircumflexsmall", "Udieresissmall",
    "Yacutesmall", "Thornsmall", "Ydieresissmall", "001.000", "001.001", "001.002", "001.003", "Black",
    "Bold", "Book", "Light", "Medium", "Regular", "Roman", "Semibold",
];

// ============================================================================
// CFF Charset (ISOAdobe, Expert, ExpertSubset, Format 0, Format 1, Format 2)
// ============================================================================

/// Predefined Expert charset SID table (166 entries).
pub const EXPERT_CHARSET: [166]u16 = [
      0,    1,  229,  230,  231,  232,  233,  234,  235,  236,  237,  238,   13,   14,   15,   99,
    239,  240,  241,  242,  243,  244,  245,  246,  247,  248,   27,   28,  249,  250,  251,  252,
    253,  254,  255,  256,  257,  258,  259,  260,  261,  262,  263,  264,  265,  266,  109,  110,
    267,  268,  269,  270,  271,  272,  273,  274,  275,  276,  277,  278,  279,  280,  281,  282,
    283,  284,  285,  286,  287,  288,  289,  290,  291,  292,  293,  294,  295,  296,  297,  298,
    299,  300,  301,  302,  303,  304,  305,  306,  307,  308,  309,  310,  311,  312,  313,  314,
    315,  316,  317,  318,  158,  155,  163,  319,  320,  321,  322,  323,  324,  325,  326,  150,
    164,  169,  327,  328,  329,  330,  331,  332,  333,  334,  335,  336,  337,  338,  339,  340,
    341,  342,  343,  344,  345,  346,  347,  348,  349,  350,  351,  352,  353,  354,  355,  356,
    357,  358,  359,  360,  361,  362,  363,  364,  365,  366,  367,  368,  369,  370,  371,  372,
    373,  374,  375,  376,  377,  378,
];

/// Predefined Expert Subset charset SID table (87 entries).
pub const EXPERT_SUBSET_CHARSET: [87]u16 = [
      0,    1,  231,  232,  235,  236,  237,  238,   13,   14,   15,   99,  239,  240,  241,  242,
    243,  244,  245,  246,  247,  248,   27,   28,  249,  250,  251,  253,  254,  255,  256,  257,
    258,  259,  260,  261,  262,  263,  264,  265,  266,  109,  110,  267,  268,  269,  270,  272,
    300,  301,  302,  305,  314,  315,  158,  155,  163,  320,  321,  322,  323,  324,  325,  326,
    150,  164,  169,  327,  328,  329,  330,  331,  332,  333,  334,  335,  336,  337,  338,  339,
    340,  341,  342,  343,  344,  345,  346,
];

/// Discriminant for `Charset` representation.
pub enum CharsetKind {
    IsoAdobe,
    Expert,
    ExpertSubset,
    Format0,
    Format1,
    Format2,
}

/// Pair of `(glyphId, stringId)` yielded by `CharsetIter`.
pub struct CharsetEntry {
    pub glyphId: GlyphId;
    pub stringId: StringId;
}

/// CFF Charset mapping between glyph IDs and string IDs (or CIDs for CID-keyed fonts).
pub struct Charset {
    pub kind: CharsetKind;
    pub numGlyphs: u32;
    pub rawData: []const u8;

    pub static fn read(cffData: FontData, charsetOffset: usize, numGlyphs: u32): Charset! {
        if (charsetOffset == 0) {
            return Charset { kind: CharsetKind.IsoAdobe, numGlyphs: numGlyphs, rawData: EMPTY_BYTES };
        }
        if (charsetOffset == 1) {
            return Charset { kind: CharsetKind.Expert, numGlyphs: numGlyphs, rawData: EMPTY_BYTES };
        }
        if (charsetOffset == 2) {
            return Charset { kind: CharsetKind.ExpertSubset, numGlyphs: numGlyphs, rawData: EMPTY_BYTES };
        }
        const sub = cffData.splitOff(charsetOffset) orelse return PsError.OutOfBounds;
        const bytes = sub.asBytes();
        if (bytes.len < 1) { return PsError.OutOfBounds; }
        const fmt = bytes[0];
        if (fmt == 0) {
            return Charset { kind: CharsetKind.Format0, numGlyphs: numGlyphs, rawData: bytes[1..bytes.len] };
        }
        if (fmt == 1) {
            return Charset { kind: CharsetKind.Format1, numGlyphs: numGlyphs, rawData: bytes[1..bytes.len] };
        }
        if (fmt == 2) {
            return Charset { kind: CharsetKind.Format2, numGlyphs: numGlyphs, rawData: bytes[1..bytes.len] };
        }
        return PsError.InvalidCharset;
    }

    pub fn stringId(gidArg: GlyphId): StringId? {
        const gid = gidArg.toU32();
        if (gid >= _.numGlyphs) { return null; }
        if (gid == 0) { return StringId.NOTDEF; }
        switch (_.kind) {
            CharsetKind.IsoAdobe => {
                if (gid <= 228) { return StringId.new(@intCast(gid)); }
                return null;
            }
            CharsetKind.Expert => {
                const ix = @as(usize, gid);
                if (ix < EXPERT_CHARSET.len) { return StringId.new(EXPERT_CHARSET[ix]); }
                return null;
            }
            CharsetKind.ExpertSubset => {
                const ix = @as(usize, gid);
                if (ix < EXPERT_SUBSET_CHARSET.len) { return StringId.new(EXPERT_SUBSET_CHARSET[ix]); }
                return null;
            }
            CharsetKind.Format0 => {
                const pos = (@as(usize, gid) - 1) * 2;
                const val = readBeU16Slice(_.rawData, pos) catch return null;
                return StringId.new(val);
            }
            CharsetKind.Format1 => {
                let target: u32 = gid - 1;
                let pos: usize = 0;
                while (pos + 3 <= _.rawData.len) {
                    const first = @as(u32, std.mem.readInt(u16, _.rawData[pos..][0..2], .big));
                    const nLeft = @as(u32, _.rawData[pos + 2]);
                    if (target <= nLeft) {
                        const sid = first + target;
                        if (sid <= 65535) { return StringId.new(@intCast(sid)); }
                        return null;
                    }
                    target -= nLeft + 1;
                    pos += 3;
                }
                return null;
            }
            CharsetKind.Format2 => {
                let target: u32 = gid - 1;
                let pos: usize = 0;
                while (pos + 4 <= _.rawData.len) {
                    const first = @as(u32, std.mem.readInt(u16, _.rawData[pos..][0..2], .big));
                    const nLeft = @as(u32, std.mem.readInt(u16, _.rawData[(pos + 2)..][0..2], .big));
                    if (target <= nLeft) {
                        const sid = first + target;
                        if (sid <= 65535) { return StringId.new(@intCast(sid)); }
                        return null;
                    }
                    target -= nLeft + 1;
                    pos += 4;
                }
                return null;
            }
        }
    }

    pub fn glyphId(sid: StringId): GlyphId? {
        const rawSid = sid.toU16();
        if (rawSid == 0) {
            if (_.numGlyphs > 0) { return GlyphId.new(0); }
            return null;
        }
        switch (_.kind) {
            CharsetKind.IsoAdobe => {
                if (rawSid <= 228 && @as(u32, rawSid) < _.numGlyphs) {
                    return GlyphId.new(@as(u32, rawSid));
                }
                return null;
            }
            CharsetKind.Expert => {
                let i: usize = 0;
                while (i < EXPERT_CHARSET.len && i < @as(usize, _.numGlyphs)) {
                    if (EXPERT_CHARSET[i] == rawSid) { return GlyphId.new(@intCast(i)); }
                    i += 1;
                }
                return null;
            }
            CharsetKind.ExpertSubset => {
                let i: usize = 0;
                while (i < EXPERT_SUBSET_CHARSET.len && i < @as(usize, _.numGlyphs)) {
                    if (EXPERT_SUBSET_CHARSET[i] == rawSid) { return GlyphId.new(@intCast(i)); }
                    i += 1;
                }
                return null;
            }
            CharsetKind.Format0 => {
                let gid: u32 = 1;
                let pos: usize = 0;
                while (gid < _.numGlyphs && pos + 2 <= _.rawData.len) {
                    const val = std.mem.readInt(u16, _.rawData[pos..][0..2], .big);
                    if (val == rawSid) { return GlyphId.new(gid); }
                    gid += 1;
                    pos += 2;
                }
                return null;
            }
            CharsetKind.Format1 => {
                let gid: u32 = 1;
                let pos: usize = 0;
                while (gid < _.numGlyphs && pos + 3 <= _.rawData.len) {
                    const first = @as(u32, std.mem.readInt(u16, _.rawData[pos..][0..2], .big));
                    const nLeft = @as(u32, _.rawData[pos + 2]);
                    const target = @as(u32, rawSid);
                    if (target >= first && target <= first + nLeft) {
                        const found = gid + (target - first);
                        if (found < _.numGlyphs) { return GlyphId.new(found); }
                        return null;
                    }
                    gid += nLeft + 1;
                    pos += 3;
                }
                return null;
            }
            CharsetKind.Format2 => {
                let gid: u32 = 1;
                let pos: usize = 0;
                while (gid < _.numGlyphs && pos + 4 <= _.rawData.len) {
                    const first = @as(u32, std.mem.readInt(u16, _.rawData[pos..][0..2], .big));
                    const nLeft = @as(u32, std.mem.readInt(u16, _.rawData[(pos + 2)..][0..2], .big));
                    const target = @as(u32, rawSid);
                    if (target >= first && target <= first + nLeft) {
                        const found = gid + (target - first);
                        if (found < _.numGlyphs) { return GlyphId.new(found); }
                        return null;
                    }
                    gid += nLeft + 1;
                    pos += 4;
                }
                return null;
            }
        }
    }

    pub fn iter(): CharsetIter {
        return CharsetIter { charset: _, nextGid: 0 };
    }
}

/// Forward iterator over `(GlyphId, StringId)` mappings in a `Charset`.
pub struct CharsetIter {
    pub charset: Charset;
    pub nextGid: u32;

    pub fn next(*_): CharsetEntry? {
        while (_.nextGid < _.charset.numGlyphs) {
            const gid = GlyphId.new(_.nextGid);
            _.nextGid += 1;
            if (sid := _.charset.stringId(gid)) {
                return CharsetEntry { glyphId: gid, stringId: sid };
            }
        }
        return null;
    }
}

// ============================================================================
// Predefined & Custom CFF Encodings (Standard, Expert, IsoLatin1, Format 0/1)
// ============================================================================

/// Predefined PostScript encoding schemes.
pub enum PredefinedEncoding {
    Standard,
    Expert,
    IsoLatin1,
}

/// Standard Encoding byte -> SID table (256 entries).
pub const STANDARD_ENCODING: [256]u8 = [
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      1,   2,   3,   4,   5,   6,   7,   8,   9,  10,  11,  12,  13,  14,  15,  16,
     17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,  32,
     33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,
     49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,
     65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,  79,  80,
     81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,  96,  97,  98,  99, 100, 101, 102, 103, 104, 105, 106, 107, 108, 109, 110,
      0, 111, 112, 113, 114,   0, 115, 116, 117, 118, 119, 120, 121, 122,   0, 123,
      0, 124, 125, 126, 127, 128, 129, 130, 131,   0, 132, 133,   0, 134, 135, 136,
    137,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0, 138,   0, 139,   0,   0,   0,   0, 140, 141, 142, 143,   0,   0,   0,   0,
      0, 144,   0,   0,   0, 145,   0,   0, 146, 147, 148, 149,   0,   0,   0,   0,
];

/// Expert Encoding byte -> SID table (256 entries).
pub const EXPERT_ENCODING: [256]u16 = [
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      1, 229, 230,   0, 231, 232, 233, 234, 235, 236, 237, 238,  13,  14,  15,  99,
    239, 240, 241, 242, 243, 244, 245, 246, 247, 248,  27,  28, 249, 250, 251, 252,
      0, 253, 254, 255, 256, 257,   0,   0,   0, 258,   0,   0, 259, 260, 261, 262,
      0,   0, 263, 264, 265,   0, 266, 109, 110, 267, 268, 269,   0, 270, 271, 272,
    273, 274, 275, 276, 277, 278, 279, 280, 281, 282, 283, 284, 285, 286, 287, 288,
    289, 290, 291, 292, 293, 294, 295, 296, 297, 298, 299, 300, 301, 302, 303,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0, 304, 305, 306,   0,   0, 307, 308, 309, 310, 311,   0, 312,   0,   0, 313,
      0,   0, 314, 315,   0,   0, 316, 317, 318,   0,   0,   0, 158, 155, 163, 319,
    320, 321, 322, 323, 324, 325,   0,   0, 326, 150, 164, 169, 327, 328, 329, 330,
    331, 332, 333, 334, 335, 336, 337, 338, 339, 340, 341, 342, 343, 344, 345, 346,
    347, 348, 349, 350, 351, 352, 353, 354, 355, 356, 357, 358, 359, 360, 361, 362,
    363, 364, 365, 366, 367, 368, 369, 370, 371, 372, 373, 374, 375, 376, 377, 378,
];

/// ISO Latin-1 Encoding byte -> SID table (256 entries).
pub const ISO_LATIN1_ENCODING: [256]u16 = [
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      1,   2,   3,   4,   5,   6,   7, 104,   9,  10,  11,  12,  13,  14,  15,  16,
     17,  18,  19,  20,  21,  22,  23,  24,  25,  26,  27,  28,  29,  30,  31,  32,
     33,  34,  35,  36,  37,  38,  39,  40,  41,  42,  43,  44,  45,  46,  47,  48,
     49,  50,  51,  52,  53,  54,  55,  56,  57,  58,  59,  60,  61,  62,  63,  64,
     65,  66,  67,  68,  69,  70,  71,  72,  73,  74,  75,  76,  77,  78,  79,  80,
     81,  82,  83,  84,  85,  86,  87,  88,  89,  90,  91,  92,  93,  94,  95,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,   0,
      1,  96,  97,  98, 103, 100, 160, 102, 131, 170, 139, 106, 151,  14, 165, 128,
    161, 156, 164, 169, 125, 152, 115, 114, 133, 150, 143, 120, 158, 155, 163, 123,
    174, 171, 172, 176, 173, 175, 138, 177, 181, 178, 179, 180, 185, 182, 183, 184,
    154, 186, 190, 187, 188, 191, 189, 168, 141, 196, 193, 194, 195, 197, 157, 149,
    203, 200, 201, 205, 202, 204, 144, 206, 210, 207, 208, 209, 214, 211, 212, 213,
    167, 215, 219, 216, 217, 220, 218, 159, 147, 225, 222, 223, 224, 226, 162, 227,
];

/// Resolves a character code in a `PredefinedEncoding` to its glyph name.
pub fn predefinedEncodingName(enc: PredefinedEncoding, code: u8): []const u8 {
    const ix = @as(usize, code);
    switch (enc) {
        PredefinedEncoding.Standard => {
            const sid = @as(usize, STANDARD_ENCODING[ix]);
            if (sid < STANDARD_STRINGS.len) { return STANDARD_STRINGS[sid]; }
            return ".notdef";
        }
        PredefinedEncoding.Expert => {
            const sid = @as(usize, EXPERT_ENCODING[ix]);
            if (sid < STANDARD_STRINGS.len) { return STANDARD_STRINGS[sid]; }
            return ".notdef";
        }
        PredefinedEncoding.IsoLatin1 => {
            if (code == 0xA0) { return "nonbreakingspace"; }
            if (code == 0xAD) { return "softhyphen"; }
            const sid = @as(usize, ISO_LATIN1_ENCODING[ix]);
            if (sid < STANDARD_STRINGS.len) { return STANDARD_STRINGS[sid]; }
            return ".notdef";
        }
    }
}

/// Resolves a character code in a `PredefinedEncoding` to its `StringId`.
pub fn predefinedEncodingSid(enc: PredefinedEncoding, code: u8): StringId? {
    const ix = @as(usize, code);
    switch (enc) {
        PredefinedEncoding.Standard => {
            return StringId.new(@as(u16, STANDARD_ENCODING[ix]));
        }
        PredefinedEncoding.Expert => {
            return StringId.new(EXPERT_ENCODING[ix]);
        }
        PredefinedEncoding.IsoLatin1 => {
            return StringId.new(ISO_LATIN1_ENCODING[ix]);
        }
    }
}

/// Discriminant for `CffEncoding` representation.
pub enum CffEncodingKind {
    Standard,
    Expert,
    Format0,
    Format1,
}

/// Format 1 encoding range `(first, nLeft)`.
pub struct EncodingRange1 {
    pub first: u8;
    pub nLeft: u8;
}

/// Supplemental encoding entry mapping a character code directly to a `StringId`.
pub struct EncodingSupplement {
    pub code: u8;
    pub glyph: StringId;
}

/// CFF Encoding table (Standard, Expert, Format 0, or Format 1 with optional supplements).
pub struct CffEncoding {
    pub kind: CffEncodingKind;
    pub primaryData: []const u8;
    pub primaryCount: usize;
    pub supplementData: []const u8;
    pub supplementCount: usize;

    pub static fn read(cffData: FontData, offset: usize): CffEncoding! {
        if (offset == 0) {
            return CffEncoding {
                kind: CffEncodingKind.Standard,
                primaryData: EMPTY_BYTES,
                primaryCount: 0,
                supplementData: EMPTY_BYTES,
                supplementCount: 0,
            };
        }
        if (offset == 1) {
            return CffEncoding {
                kind: CffEncodingKind.Expert,
                primaryData: EMPTY_BYTES,
                primaryCount: 0,
                supplementData: EMPTY_BYTES,
                supplementCount: 0,
            };
        }
        const sub = cffData.splitOff(offset) orelse return PsError.OutOfBounds;
        const bytes = sub.asBytes();
        if (bytes.len < 2) { return PsError.OutOfBounds; }
        const header = bytes[0];
        const hasSupp = (header & 0x80) != 0;
        const fmt = header & 0x7F;
        if (fmt == 0) {
            const nCodes = @as(usize, bytes[1]);
            const primaryEnd = 2 + nCodes;
            if (primaryEnd > bytes.len) { return PsError.OutOfBounds; }
            let suppSlice: []const u8 = EMPTY_BYTES;
            let suppCount: usize = 0;
            if (hasSupp) {
                if (primaryEnd >= bytes.len) { return PsError.OutOfBounds; }
                suppCount = @as(usize, bytes[primaryEnd]);
                const suppEnd = primaryEnd + 1 + suppCount * 3;
                if (suppEnd > bytes.len) { return PsError.OutOfBounds; }
                suppSlice = bytes[(primaryEnd + 1)..suppEnd];
            }
            return CffEncoding {
                kind: CffEncodingKind.Format0,
                primaryData: bytes[2..primaryEnd],
                primaryCount: nCodes,
                supplementData: suppSlice,
                supplementCount: suppCount,
            };
        }
        if (fmt == 1) {
            const nRanges = @as(usize, bytes[1]);
            const primaryEnd = 2 + nRanges * 2;
            if (primaryEnd > bytes.len) { return PsError.OutOfBounds; }
            let suppSlice: []const u8 = EMPTY_BYTES;
            let suppCount: usize = 0;
            if (hasSupp) {
                if (primaryEnd >= bytes.len) { return PsError.OutOfBounds; }
                suppCount = @as(usize, bytes[primaryEnd]);
                const suppEnd = primaryEnd + 1 + suppCount * 3;
                if (suppEnd > bytes.len) { return PsError.OutOfBounds; }
                suppSlice = bytes[(primaryEnd + 1)..suppEnd];
            }
            return CffEncoding {
                kind: CffEncodingKind.Format1,
                primaryData: bytes[2..primaryEnd],
                primaryCount: nRanges,
                supplementData: suppSlice,
                supplementCount: suppCount,
            };
        }
        return PsError.InvalidEncoding;
    }

    pub fn findSupplement(code: u8): StringId? {
        let i: usize = 0;
        while (i < _.supplementCount) {
            const pos = i * 3;
            if (pos + 3 > _.supplementData.len) { break; }
            if (_.supplementData[pos] == code) {
                const sid = std.mem.readInt(u16, _.supplementData[(pos + 1)..][0..2], .big);
                return StringId.new(sid);
            }
            i += 1;
        }
        return null;
    }

    pub fn map(charset: Charset, code: u8): GlyphId? {
        switch (_.kind) {
            CffEncodingKind.Standard => {
                const sid = StringId.new(@as(u16, STANDARD_ENCODING[@as(usize, code)]));
                return charset.glyphId(sid);
            }
            CffEncodingKind.Expert => {
                const sid = StringId.new(EXPERT_ENCODING[@as(usize, code)]);
                return charset.glyphId(sid);
            }
            CffEncodingKind.Format0 => {
                if (suppSid := _.findSupplement(code)) {
                    return charset.glyphId(suppSid);
                }
                let i: usize = 0;
                while (i < _.primaryCount && i < _.primaryData.len) {
                    if (_.primaryData[i] == code) {
                        const gid: u32 = @intCast(i + 1);
                        if (gid < charset.numGlyphs) { return GlyphId.new(gid); }
                        return null;
                    }
                    i += 1;
                }
                return null;
            }
            CffEncodingKind.Format1 => {
                if (suppSid := _.findSupplement(code)) {
                    return charset.glyphId(suppSid);
                }
                let gid: u32 = 1;
                let i: usize = 0;
                while (i < _.primaryCount) {
                    const pos = i * 2;
                    if (pos + 2 > _.primaryData.len) { break; }
                    const first = _.primaryData[pos];
                    const nLeft = _.primaryData[pos + 1];
                    const endCode = @as(u16, first) + @as(u16, nLeft);
                    const c16 = @as(u16, code);
                    if (c16 >= @as(u16, first) && c16 <= endCode) {
                        const found = gid + @as(u32, code - first);
                        if (found < charset.numGlyphs) { return GlyphId.new(found); }
                        return null;
                    }
                    gid += @as(u32, nLeft) + 1;
                    i += 1;
                }
                return null;
            }
        }
    }
}

// ============================================================================
// FDSelect (Format 0, Format 3, Format 4)
// ============================================================================

/// Discriminant for `FdSelect` table format.
pub enum FdSelectKind {
    Format0,
    Format3,
    Format4,
}

/// Format 3 FDSelect range record (16-bit first GID, 8-bit FD index).
pub struct FdSelectRange3 {
    pub first: u16;
    pub fd: u8;
}

/// Format 4 FDSelect range record (32-bit first GID, 16-bit FD index).
pub struct FdSelectRange4 {
    pub first: u32;
    pub fd: u16;
}

/// Associates each glyph ID with a Font DICT (subfont) index.
pub struct FdSelect {
    pub kind: FdSelectKind;
    pub nRanges: u32;
    pub sentinel: u32;
    pub rawData: []const u8;

    pub static fn read(data: FontData): FdSelect! {
        const bytes = data.asBytes();
        if (bytes.len < 1) { return PsError.OutOfBounds; }
        const fmt = bytes[0];
        if (fmt == 0) {
            return FdSelect {
                kind: FdSelectKind.Format0,
                nRanges: @intCast(bytes.len - 1),
                sentinel: @intCast(bytes.len - 1),
                rawData: bytes[1..bytes.len],
            };
        }
        if (fmt == 3) {
            if (bytes.len < 5) { return PsError.OutOfBounds; }
            const nRanges = @as(u32, std.mem.readInt(u16, bytes[1..][0..2], .big));
            const rangesLen = @as(usize, nRanges) * 3;
            const sentinelPos = 3 + rangesLen;
            if (sentinelPos + 2 > bytes.len) { return PsError.OutOfBounds; }
            const sentinel = @as(u32, std.mem.readInt(u16, bytes[sentinelPos..][0..2], .big));
            return FdSelect {
                kind: FdSelectKind.Format3,
                nRanges: nRanges,
                sentinel: sentinel,
                rawData: bytes[3..sentinelPos],
            };
        }
        if (fmt == 4) {
            if (bytes.len < 9) { return PsError.OutOfBounds; }
            const nRanges = std.mem.readInt(u32, bytes[1..][0..4], .big);
            const rangesLen = @as(usize, nRanges) * 6;
            const sentinelPos = 5 + rangesLen;
            if (sentinelPos + 4 > bytes.len) { return PsError.OutOfBounds; }
            const sentinel = std.mem.readInt(u32, bytes[sentinelPos..][0..4], .big);
            return FdSelect {
                kind: FdSelectKind.Format4,
                nRanges: nRanges,
                sentinel: sentinel,
                rawData: bytes[5..sentinelPos],
            };
        }
        return PsError.InvalidFdSelect;
    }

    pub fn fontIndex(glyphId: GlyphId): u16? {
        const gid = glyphId.toU32();
        switch (_.kind) {
            FdSelectKind.Format0 => {
                const ix = @as(usize, gid);
                if (ix < _.rawData.len) { return @as(u16, _.rawData[ix]); }
                return null;
            }
            FdSelectKind.Format3 => {
                if (_.nRanges == 0 || gid >= _.sentinel) { return null; }
                let lo: usize = 0;
                let hi: usize = @as(usize, _.nRanges);
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const pos = mid * 3;
                    const first = @as(u32, std.mem.readInt(u16, _.rawData[pos..][0..2], .big));
                    if (gid < first) {
                        hi = mid;
                    } else {
                        lo = mid + 1;
                    }
                }
                if (lo == 0) { return null; }
                const idx = lo - 1;
                return @as(u16, _.rawData[idx * 3 + 2]);
            }
            FdSelectKind.Format4 => {
                if (_.nRanges == 0 || gid >= _.sentinel) { return null; }
                let lo: usize = 0;
                let hi: usize = @as(usize, _.nRanges);
                while (lo < hi) {
                    const mid = lo + (hi - lo) / 2;
                    const pos = mid * 6;
                    const first = std.mem.readInt(u32, _.rawData[pos..][0..4], .big);
                    if (gid < first) {
                        hi = mid;
                    } else {
                        lo = mid + 1;
                    }
                }
                if (lo == 0) { return null; }
                const idx = lo - 1;
                return std.mem.readInt(u16, _.rawData[(idx * 6 + 4)..][0..2], .big);
            }
        }
    }
}

// ============================================================================
// BlendState (CFF2 ItemVariationStore Scalar Evaluation)
// ============================================================================

/// Maximum variation regions cached in a single `BlendState` active set.
pub const MAX_BLEND_SCALARS: usize = 64;

const EMPTY_COORDS: [0]F2Dot14 = [];

/// A single variation region axis triple `(start, peak, end)` in F2Dot14 units.
pub struct BlendAxisTriple {
    pub start: F2Dot14;
    pub peak: F2Dot14;
    pub end: F2Dot14;

    pub fn computeScalar(coord: F2Dot14): Fixed {
        const s = _.start.toBits();
        const p = _.peak.toBits();
        const e = _.end.toBits();
        const c = coord.toBits();
        if (s > p || p > e) { return Fixed.ONE; }
        if (s < 0 && e > 0 && p != 0) { return Fixed.ONE; }
        if (p == 0 || c == p) { return Fixed.ONE; }
        if (c <= s || c >= e) { return Fixed.ZERO; }
        if (c < p) {
            const num = @as(i64, c - s) * 65536;
            const den = @as(i64, p - s);
            return Fixed.fromBits(@intCast(@divTrunc(num, den)));
        }
        const num = @as(i64, e - c) * 65536;
        const den = @as(i64, e - p);
        return Fixed.fromBits(@intCast(@divTrunc(num, den)));
    }
}

/// Evaluates CFF2 `vsindex` and `blend` variation scalars from an ItemVariationStore.
pub struct BlendState {
    pub ivsData: []const u8;
    pub coords: []const F2Dot14;
    pub storeIndex: u16;
    pub scalarCount: usize;
    pub scalars: [64]Fixed;
    pub hasStore: bool;

    pub static fn none(): BlendState {
        return BlendState {
            ivsData: EMPTY_BYTES,
            coords: &EMPTY_COORDS,
            storeIndex: 0,
            scalarCount: 0,
            scalars: [Fixed.ZERO; 64],
            hasStore: false,
        };
    }

    pub static fn init(ivsData: []const u8, coords: []const F2Dot14, storeIndex: u16): BlendState! {
        let state = BlendState {
            ivsData: ivsData,
            coords: coords,
            storeIndex: 0,
            scalarCount: 0,
            scalars: [Fixed.ZERO; 64],
            hasStore: ivsData.len >= 8,
        };
        if (state.hasStore) {
            try state.setStoreIndex(storeIndex);
        }
        return state;
    }

    pub static fn fromScalars(scalarsSlice: []const Fixed): BlendState {
        let state = BlendState.none();
        state.hasStore = true;
        let n = scalarsSlice.len;
        if (n > MAX_BLEND_SCALARS) { n = MAX_BLEND_SCALARS; }
        let i: usize = 0;
        while (i < n) {
            state.scalars[i] = scalarsSlice[i];
            i += 1;
        }
        state.scalarCount = n;
        return state;
    }

    pub fn regionCount(): usize {
        return _.scalarCount;
    }

    pub fn activeScalars(): []const Fixed {
        return _.scalars[0.._.scalarCount];
    }

    pub fn setStoreIndex(*_, vsIndex: u16): void! {
        _.storeIndex = vsIndex;
        _.scalarCount = 0;
        if (!_.hasStore || _.ivsData.len < 8) { return PsError.MissingBlendState; }
        const fmt = std.mem.readInt(u16, _.ivsData[0..2], .big);
        if (fmt != 1) { return PsError.InvalidBlend; }
        const regionListOff = @as(usize, std.mem.readInt(u32, _.ivsData[2..6], .big));
        const dataCount = std.mem.readInt(u16, _.ivsData[6..8], .big);
        if (vsIndex >= dataCount) { return PsError.InvalidBlend; }
        const offEntryPos = 8 + @as(usize, vsIndex) * 4;
        if (offEntryPos + 4 > _.ivsData.len) { return PsError.OutOfBounds; }
        const varDataOff = @as(usize, std.mem.readInt(u32, _.ivsData[offEntryPos..][0..4], .big));
        if (varDataOff == 0 || varDataOff + 6 > _.ivsData.len) { return PsError.InvalidBlend; }
        const regionIndexCount = @as(usize, std.mem.readInt(u16, _.ivsData[varDataOff + 4..][0..2], .big));
        if (regionIndexCount > MAX_BLEND_SCALARS) { return PsError.InvalidBlend; }
        const regionIndicesStart = varDataOff + 6;
        if (regionIndicesStart + regionIndexCount * 2 > _.ivsData.len) { return PsError.OutOfBounds; }
        if (regionListOff + 4 > _.ivsData.len) { return PsError.OutOfBounds; }
        const axisCount = @as(usize, std.mem.readInt(u16, _.ivsData[regionListOff..][0..2], .big));
        const totalRegions = @as(usize, std.mem.readInt(u16, _.ivsData[regionListOff + 2..][0..2], .big));
        const regionByteLen = axisCount * 6;
        const regionsStart = regionListOff + 4;

        let i: usize = 0;
        while (i < regionIndexCount) {
            const rPos = regionIndicesStart + i * 2;
            const regIdx = @as(usize, std.mem.readInt(u16, _.ivsData[rPos..][0..2], .big));
            if (regIdx >= totalRegions) { return PsError.InvalidBlend; }
            const regBase = regionsStart + regIdx * regionByteLen;
            if (regBase + regionByteLen > _.ivsData.len) { return PsError.OutOfBounds; }
            let scalar = Fixed.ONE;
            let a: usize = 0;
            while (a < axisCount) {
                const tOff = regBase + a * 6;
                const startBits: i16 = @bitCast(std.mem.readInt(u16, _.ivsData[tOff..][0..2], .big));
                const peakBits: i16 = @bitCast(std.mem.readInt(u16, _.ivsData[tOff + 2..][0..2], .big));
                const endBits: i16 = @bitCast(std.mem.readInt(u16, _.ivsData[tOff + 4..][0..2], .big));
                const coord = if (a < _.coords.len) _.coords[a] else F2Dot14.fromBits(0);
                const triple = BlendAxisTriple {
                    start: F2Dot14.fromBits(startBits),
                    peak: F2Dot14.fromBits(peakBits),
                    end: F2Dot14.fromBits(endBits),
                };
                const axisScalar = triple.computeScalar(coord);
                if (axisScalar.toBits() == 0) {
                    scalar = Fixed.ZERO;
                    break;
                }
                if (axisScalar.toBits() != Fixed.ONE.toBits()) {
                    scalar = scalar.mul(axisScalar);
                }
                a += 1;
            }
            _.scalars[i] = scalar;
            i += 1;
        }
        _.scalarCount = regionIndexCount;
    }
}

// ============================================================================
// PostScript Numbers (PsNumber, BCD Real Parser, OperandStack)
// ============================================================================

/// Discriminant for `PsNumber` storage format.
pub enum PsNumberKind {
    I32,
    Fixed,
}

/// PostScript numeric operand: either a 32-bit signed integer or a 16.16 `Fixed`.
pub struct PsNumber {
    pub kind: PsNumberKind;
    pub raw: i32;

    pub const ZERO: PsNumber = PsNumber { kind: PsNumberKind.I32, raw: 0 };

    pub static fn fromI32(val: i32): PsNumber {
        return PsNumber { kind: PsNumberKind.I32, raw: val };
    }

    pub static fn fromFixed(val: Fixed): PsNumber {
        return PsNumber { kind: PsNumberKind.Fixed, raw: val.toBits() };
    }

    pub fn isFixed(): bool {
        return _.kind == PsNumberKind.Fixed;
    }

    pub fn toI32(): i32 {
        if (_.kind == PsNumberKind.Fixed) {
            return Fixed.fromBits(_.raw).toI32();
        }
        return _.raw;
    }

    pub fn toFixed(): Fixed {
        if (_.kind == PsNumberKind.Fixed) {
            return Fixed.fromBits(_.raw);
        }
        return Fixed.fromI32(_.raw);
    }

    pub fn toF32(): f32 {
        if (_.kind == PsNumberKind.Fixed) {
            return Fixed.fromBits(_.raw).toF32();
        }
        return @floatFromInt(_.raw);
    }

    pub fn toF64(): f64 {
        if (_.kind == PsNumberKind.Fixed) {
            return Fixed.fromBits(_.raw).toF64();
        }
        return @floatFromInt(_.raw);
    }

    pub fn eql(other: PsNumber): bool {
        return _.toFixed().eql(other.toFixed());
    }
}

/// Parsed Binary-Coded Decimal (BCD) real number components (opcode 30 in CFF DICT).
pub struct BcdComponents {
    pub mantissa: i64;
    pub exponent: i32;
    pub negative: bool;

    pub static fn parse(cursor: *Cursor): BcdComponents! {
        let negative = false;
        let mantissa: i64 = 0;
        let fracDigits: i32 = 0;
        let seenDot = false;
        let inExponent = false;
        let expNeg = false;
        let expVal: i32 = 0;
        let digitCount: usize = 0;
        let done = false;

        while (!done) {
            const byte = cursor.readU8() catch return PsError.UnexpectedEof;
            let shift: u3 = 4;
            let pass: usize = 0;
            while (pass < 2) {
                const nibble: u8 = (byte >> shift) & 0x0F;
                if (nibble <= 9) {
                    if (inExponent) {
                        if (expVal < 10000) {
                            expVal = expVal * 10 + @as(i32, nibble);
                        }
                    } else {
                        if (digitCount < 15) {
                            mantissa = mantissa * 10 + @as(i64, nibble);
                            digitCount += 1;
                            if (seenDot) { fracDigits += 1; }
                        } else if (!seenDot) {
                            fracDigits -= 1;
                        }
                    }
                } else if (nibble == 0x0A) {
                    if (seenDot || inExponent) { return PsError.InvalidNumber; }
                    seenDot = true;
                } else if (nibble == 0x0B) {
                    if (inExponent) { return PsError.InvalidNumber; }
                    inExponent = true;
                    expNeg = false;
                } else if (nibble == 0x0C) {
                    if (inExponent) { return PsError.InvalidNumber; }
                    inExponent = true;
                    expNeg = true;
                } else if (nibble == 0x0D) {
                    return PsError.InvalidNumber;
                } else if (nibble == 0x0E) {
                    if (digitCount > 0 || seenDot || inExponent) { return PsError.InvalidNumber; }
                    negative = true;
                } else {
                    done = true;
                    break;
                }
                shift = 0;
                pass += 1;
            }
        }

        const signedExp = if (expNeg) -expVal else expVal;
        return BcdComponents {
            mantissa: mantissa,
            exponent: signedExp - fracDigits,
            negative: negative,
        };
    }

    pub fn toF64(): f64 {
        let val: f64 = @floatFromInt(_.mantissa);
        let e = _.exponent;
        if (e > 0) {
            if (e > 308) {
                val = 1.0e308;
            } else {
                while (e > 0) {
                    val *= 10.0;
                    e -= 1;
                }
            }
        } else if (e < 0) {
            if (e < -308) {
                val = 0.0;
            } else {
                while (e < 0) {
                    val /= 10.0;
                    e += 1;
                }
            }
        }
        if (_.negative) { return -val; }
        return val;
    }

    pub fn toFixed(): Fixed {
        return Fixed.fromF64(_.toF64());
    }
}

/// Parses a CFF/CFF2 DICT or CharString integer given the already-read leading byte `b0`.
pub fn parsePsInt(cursor: *Cursor, b0: u8): i32! {
    if (b0 == 28) {
        const hi = cursor.readU8() catch return PsError.UnexpectedEof;
        const lo = cursor.readU8() catch return PsError.UnexpectedEof;
        const raw: u16 = (@as(u16, hi) << 8) | @as(u16, lo);
        const signed: i16 = @bitCast(raw);
        return @as(i32, signed);
    }
    if (b0 == 29) {
        const b1 = cursor.readU8() catch return PsError.UnexpectedEof;
        const b2 = cursor.readU8() catch return PsError.UnexpectedEof;
        const b3 = cursor.readU8() catch return PsError.UnexpectedEof;
        const b4 = cursor.readU8() catch return PsError.UnexpectedEof;
        const raw: u32 = (@as(u32, b1) << 24)
            | (@as(u32, b2) << 16)
            | (@as(u32, b3) << 8)
            | @as(u32, b4);
        const signed: i32 = @bitCast(raw);
        return signed;
    }
    if (b0 >= 32 && b0 <= 246) {
        return @as(i32, b0) - 139;
    }
    if (b0 >= 247 && b0 <= 250) {
        const b1 = cursor.readU8() catch return PsError.UnexpectedEof;
        return (@as(i32, b0) - 247) * 256 + @as(i32, b1) + 108;
    }
    if (b0 >= 251 && b0 <= 254) {
        const b1 = cursor.readU8() catch return PsError.UnexpectedEof;
        return -(@as(i32, b0) - 251) * 256 - @as(i32, b1) - 108;
    }
    return PsError.InvalidNumber;
}

/// Operand stack for CFF1 (max 48) and CFF2 (max 513) DICT & CharString evaluation.
pub struct OperandStack {
    pub values: [513]PsNumber;
    pub top: usize;
    pub maxLen: usize;

    pub static fn new(isCff2: bool): OperandStack {
        return OperandStack {
            values: [PsNumber.ZERO; 513],
            top: 0,
            maxLen: if (isCff2) 513 else 48,
        };
    }

    pub static fn withLimit(limit: usize): OperandStack {
        let cap = limit;
        if (cap > 513) { cap = 513; }
        return OperandStack {
            values: [PsNumber.ZERO; 513],
            top: 0,
            maxLen: cap,
        };
    }

    pub fn len(): usize { return _.top; }
    pub fn isEmpty(): bool { return _.top == 0; }
    pub fn clear(*_) { _.top = 0; }

    pub fn push(*_, value: PsNumber): void! {
        if (_.top >= _.maxLen) { return PsError.StackOverflow; }
        _.values[_.top] = value;
        _.top += 1;
    }

    pub fn pushI32(*_, value: i32): void! {
        try _.push(PsNumber.fromI32(value));
    }

    pub fn pushFixed(*_, value: Fixed): void! {
        try _.push(PsNumber.fromFixed(value));
    }

    pub fn pop(*_): PsNumber! {
        if (_.top == 0) { return PsError.StackUnderflow; }
        _.top -= 1;
        return _.values[_.top];
    }

    pub fn popI32(*_): i32! {
        const v = try _.pop();
        return v.toI32();
    }

    pub fn popFixed(*_): Fixed! {
        const v = try _.pop();
        return v.toFixed();
    }

    pub fn get(index: usize): PsNumber! {
        if (index >= _.top) { return PsError.StackUnderflow; }
        return _.values[index];
    }

    pub fn getI32(index: usize): i32! {
        const v = try _.get(index);
        return v.toI32();
    }

    pub fn getFixed(index: usize): Fixed! {
        const v = try _.get(index);
        return v.toFixed();
    }

    pub fn slice(): []const PsNumber {
        return _.values[0.._.top];
    }

    pub fn applyBlend(*_, blend: BlendState): void! {
        if (!blend.hasStore) { return PsError.MissingBlendState; }
        const nVal = try _.popI32();
        if (nVal <= 0) { return PsError.InvalidBlend; }
        const n: usize = @intCast(nVal);
        const k = blend.regionCount();
        const totalDeltas = n * k;
        if (_.top < n + totalDeltas) { return PsError.StackUnderflow; }
        const baseStart = _.top - n - totalDeltas;
        const deltasStart = baseStart + n;
        const scalars = blend.activeScalars();

        let i: usize = 0;
        while (i < n) {
            let acc = _.values[baseStart + i].toFixed();
            let j: usize = 0;
            while (j < k) {
                const delta = _.values[deltasStart + i * k + j].toFixed();
                const scaled = delta.mul(scalars[j]);
                acc = acc.wrappingAdd(scaled);
                j += 1;
            }
            _.values[baseStart + i] = PsNumber.fromFixed(acc);
            i += 1;
        }
        _.top = baseStart + n;
    }

    pub fn decodeDeltaFixed(out: *[]Fixed): usize {
        let count = _.top;
        if (count > out.*.len) { count = out.*.len; }
        let sum = Fixed.ZERO;
        let i: usize = 0;
        while (i < count) {
            sum = sum.wrappingAdd(_.values[i].toFixed());
            out.*[i] = sum;
            i += 1;
        }
        return count;
    }
}

// ============================================================================
// CFF / CFF2 DICT Operators, Tokens, Entries, and Parser
// ============================================================================

/// PostScript CFF / CFF2 DICT operator (Tables 9, 10, and 23 of CFF spec).
pub enum DictOperator {
    Version,
    Notice,
    FullName,
    FamilyName,
    Weight,
    FontBbox,
    BlueValues,
    OtherBlues,
    FamilyBlues,
    FamilyOtherBlues,
    StdHw,
    StdVw,
    UniqueId,
    Xuid,
    Charset,
    Encoding,
    CharstringsOffset,
    PrivateDictRange,
    SubrsOffset,
    DefaultWidthX,
    NominalWidthX,
    VariationStoreIndex,
    Blend,
    VariationStoreOffset,
    Copyright,
    IsFixedPitch,
    ItalicAngle,
    UnderlinePosition,
    UnderlineThickness,
    PaintType,
    CharstringType,
    FontMatrix,
    StrokeWidth,
    BlueScale,
    BlueShift,
    BlueFuzz,
    StemSnapH,
    StemSnapV,
    ForceBold,
    LanguageGroup,
    ExpansionFactor,
    InitialRandomSeed,
    SyntheticBase,
    PostScript,
    BaseFontName,
    BaseFontBlend,
    Ros,
    CidFontVersion,
    CidFontRevision,
    CidFontType,
    CidCount,
    UidBase,
    FdArrayOffset,
    FdSelectOffset,
    FontName,
}

/// Decodes a 1-byte CFF DICT opcode into a `DictOperator`.
pub fn dictOperatorFromByte(b0: u8): DictOperator? {
    if (b0 == 0) { return DictOperator.Version; }
    if (b0 == 1) { return DictOperator.Notice; }
    if (b0 == 2) { return DictOperator.FullName; }
    if (b0 == 3) { return DictOperator.FamilyName; }
    if (b0 == 4) { return DictOperator.Weight; }
    if (b0 == 5) { return DictOperator.FontBbox; }
    if (b0 == 6) { return DictOperator.BlueValues; }
    if (b0 == 7) { return DictOperator.OtherBlues; }
    if (b0 == 8) { return DictOperator.FamilyBlues; }
    if (b0 == 9) { return DictOperator.FamilyOtherBlues; }
    if (b0 == 10) { return DictOperator.StdHw; }
    if (b0 == 11) { return DictOperator.StdVw; }
    if (b0 == 13) { return DictOperator.UniqueId; }
    if (b0 == 14) { return DictOperator.Xuid; }
    if (b0 == 15) { return DictOperator.Charset; }
    if (b0 == 16) { return DictOperator.Encoding; }
    if (b0 == 17) { return DictOperator.CharstringsOffset; }
    if (b0 == 18) { return DictOperator.PrivateDictRange; }
    if (b0 == 19) { return DictOperator.SubrsOffset; }
    if (b0 == 20) { return DictOperator.DefaultWidthX; }
    if (b0 == 21) { return DictOperator.NominalWidthX; }
    if (b0 == 22) { return DictOperator.VariationStoreIndex; }
    if (b0 == 23) { return DictOperator.Blend; }
    if (b0 == 24) { return DictOperator.VariationStoreOffset; }
    return null;
}

/// Decodes a 2-byte (`12 <b1>`) CFF DICT extended opcode into a `DictOperator`.
pub fn dictOperatorFromEscapedByte(b1: u8): DictOperator? {
    if (b1 == 0) { return DictOperator.Copyright; }
    if (b1 == 1) { return DictOperator.IsFixedPitch; }
    if (b1 == 2) { return DictOperator.ItalicAngle; }
    if (b1 == 3) { return DictOperator.UnderlinePosition; }
    if (b1 == 4) { return DictOperator.UnderlineThickness; }
    if (b1 == 5) { return DictOperator.PaintType; }
    if (b1 == 6) { return DictOperator.CharstringType; }
    if (b1 == 7) { return DictOperator.FontMatrix; }
    if (b1 == 8) { return DictOperator.StrokeWidth; }
    if (b1 == 9) { return DictOperator.BlueScale; }
    if (b1 == 10) { return DictOperator.BlueShift; }
    if (b1 == 11) { return DictOperator.BlueFuzz; }
    if (b1 == 12) { return DictOperator.StemSnapH; }
    if (b1 == 13) { return DictOperator.StemSnapV; }
    if (b1 == 14) { return DictOperator.ForceBold; }
    if (b1 == 17) { return DictOperator.LanguageGroup; }
    if (b1 == 18) { return DictOperator.ExpansionFactor; }
    if (b1 == 19) { return DictOperator.InitialRandomSeed; }
    if (b1 == 20) { return DictOperator.SyntheticBase; }
    if (b1 == 21) { return DictOperator.PostScript; }
    if (b1 == 22) { return DictOperator.BaseFontName; }
    if (b1 == 23) { return DictOperator.BaseFontBlend; }
    if (b1 == 30) { return DictOperator.Ros; }
    if (b1 == 31) { return DictOperator.CidFontVersion; }
    if (b1 == 32) { return DictOperator.CidFontRevision; }
    if (b1 == 33) { return DictOperator.CidFontType; }
    if (b1 == 34) { return DictOperator.CidCount; }
    if (b1 == 35) { return DictOperator.UidBase; }
    if (b1 == 36) { return DictOperator.FdArrayOffset; }
    if (b1 == 37) { return DictOperator.FdSelectOffset; }
    if (b1 == 38) { return DictOperator.FontName; }
    return null;
}

/// Discriminant for `DictToken`.
pub enum DictTokenKind {
    Operator,
    Operand,
    InvalidOperator,
    InvalidTwoByteOperator,
}

/// Raw token emitted by `DictParser.nextToken`.
pub struct DictToken {
    pub kind: DictTokenKind;
    pub operator: DictOperator;
    pub operand: PsNumber;
    pub rawOpcode: u8;
    pub hasBcd: bool;
    pub bcd: BcdComponents;
}

/// Registry-Ordering-Supplement tuple for CID-keyed CFF fonts.
pub struct RosInfo {
    pub registry: StringId;
    pub ordering: StringId;
    pub supplement: i32;
}

/// Fixed-capacity blue values array (up to 14 values per PostScript spec).
pub struct BlueValuesArray {
    pub values: [14]Fixed;
    pub len: usize;

    pub static fn empty(): BlueValuesArray {
        return BlueValuesArray { values: [Fixed.ZERO; 14], len: 0 };
    }

    pub fn slice(): []const Fixed {
        return _.values[0.._.len];
    }
}

/// Fixed-capacity stem snap array (up to 12 values per PostScript spec).
pub struct StemSnapArray {
    pub values: [12]Fixed;
    pub len: usize;

    pub static fn empty(): StemSnapArray {
        return StemSnapArray { values: [Fixed.ZERO; 12], len: 0 };
    }

    pub fn slice(): []const Fixed {
        return _.values[0.._.len];
    }
}

/// Decoded DICT entry produced by `DictParser.nextEntry`.
pub struct DictEntry {
    pub operator: DictOperator;
    pub operandCount: usize;
    pub operands: [14]PsNumber;
    pub sidValue: StringId;
    pub intValue: i32;
    pub usizeValue: usize;
    pub rangeStart: usize;
    pub rangeLen: usize;
    pub fixedValue: Fixed;
    pub matrixValue: MatrixF32;
    pub bboxValue: BoundingBoxF32;
    pub rosValue: RosInfo;

    pub static fn empty(op: DictOperator): DictEntry {
        return DictEntry {
            operator: op,
            operandCount: 0,
            operands: [PsNumber.ZERO; 14],
            sidValue: StringId.NOTDEF,
            intValue: 0,
            usizeValue: 0,
            rangeStart: 0,
            rangeLen: 0,
            fixedValue: Fixed.ZERO,
            matrixValue: MatrixF32.IDENTITY,
            bboxValue: BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            rosValue: RosInfo {
                registry: StringId.NOTDEF,
                ordering: StringId.NOTDEF,
                supplement: 0,
            },
        };
    }
}

/// Streaming parser for CFF / CFF2 DICT byte sequences.
pub struct DictParser {
    pub cursor: Cursor;
    pub stack: OperandStack;
    pub blend: BlendState;
    pub isCff2: bool;

    pub static fn new(dictBytes: []const u8, isCff2: bool): DictParser {
        return DictParser {
            cursor: Cursor.new(FontData.new(dictBytes)),
            stack: OperandStack.new(isCff2),
            blend: BlendState.none(),
            isCff2: isCff2,
        };
    }

    pub static fn withBlend(dictBytes: []const u8, isCff2: bool, blend: BlendState): DictParser {
        return DictParser {
            cursor: Cursor.new(FontData.new(dictBytes)),
            stack: OperandStack.new(isCff2),
            blend: blend,
            isCff2: isCff2,
        };
    }

    pub fn nextToken(*_): DictToken?! {
        if (_.cursor.remainingBytes() == 0) { return null; }
        const b0 = _.cursor.readU8() catch return PsError.UnexpectedEof;
        if (b0 == 12) {
            const b1 = _.cursor.readU8() catch return PsError.UnexpectedEof;
            if (op := dictOperatorFromEscapedByte(b1)) {
                return DictToken {
                    kind: DictTokenKind.Operator,
                    operator: op,
                    operand: PsNumber.ZERO,
                    rawOpcode: b1,
                    hasBcd: false,
                    bcd: BcdComponents { mantissa: 0, exponent: 0, negative: false },
                };
            }
            return DictToken {
                kind: DictTokenKind.InvalidTwoByteOperator,
                operator: DictOperator.Version,
                operand: PsNumber.ZERO,
                rawOpcode: b1,
                hasBcd: false,
                bcd: BcdComponents { mantissa: 0, exponent: 0, negative: false },
            };
        }
        if (b0 == 28 || b0 == 29 || (b0 >= 32 && b0 <= 254)) {
            const val = try parsePsInt(&_.cursor, b0);
            return DictToken {
                kind: DictTokenKind.Operand,
                operator: DictOperator.Version,
                operand: PsNumber.fromI32(val),
                rawOpcode: b0,
                hasBcd: false,
                bcd: BcdComponents { mantissa: 0, exponent: 0, negative: false },
            };
        }
        if (b0 == 30) {
            const bcd = try BcdComponents.parse(&_.cursor);
            return DictToken {
                kind: DictTokenKind.Operand,
                operator: DictOperator.Version,
                operand: PsNumber.fromFixed(bcd.toFixed()),
                rawOpcode: b0,
                hasBcd: true,
                bcd: bcd,
            };
        }
        if (op := dictOperatorFromByte(b0)) {
            return DictToken {
                kind: DictTokenKind.Operator,
                operator: op,
                operand: PsNumber.ZERO,
                rawOpcode: b0,
                hasBcd: false,
                bcd: BcdComponents { mantissa: 0, exponent: 0, negative: false },
            };
        }
        return DictToken {
            kind: DictTokenKind.InvalidOperator,
            operator: DictOperator.Version,
            operand: PsNumber.ZERO,
            rawOpcode: b0,
            hasBcd: false,
            bcd: BcdComponents { mantissa: 0, exponent: 0, negative: false },
        };
    }

    pub fn nextEntry(*_): DictEntry?! {
        while (true) {
            const maybeTok = try _.nextToken();
            const tok = maybeTok orelse return null;
            if (tok.kind == DictTokenKind.Operand) {
                try _.stack.push(tok.operand);
                continue;
            }
            if (tok.kind == DictTokenKind.InvalidOperator || tok.kind == DictTokenKind.InvalidTwoByteOperator) {
                _.stack.clear();
                continue;
            }
            const op = tok.operator;
            if (op == DictOperator.VariationStoreIndex) {
                const idx = try _.stack.popI32();
                _.stack.clear();
                if (idx >= 0 && idx <= 65535 && _.blend.hasStore) {
                    try _.blend.setStoreIndex(@intCast(idx));
                }
                let entry = DictEntry.empty(op);
                entry.intValue = idx;
                return entry;
            }
            if (op == DictOperator.Blend) {
                if (_.blend.hasStore) {
                    try _.stack.applyBlend(_.blend);
                } else {
                    _.stack.clear();
                }
                continue;
            }

            let entry = DictEntry.empty(op);
            let copyCount = _.stack.len();
            if (copyCount > 14) { copyCount = 14; }
            let i: usize = 0;
            while (i < copyCount) {
                entry.operands[i] = _.stack.values[i];
                i += 1;
            }
            entry.operandCount = copyCount;

            if (_.stack.len() >= 1) {
                const v0 = _.stack.values[0];
                entry.intValue = v0.toI32();
                entry.fixedValue = v0.toFixed();
                entry.sidValue = StringId.fromI32(v0.toI32());
                if (entry.intValue >= 0) {
                    entry.usizeValue = @intCast(entry.intValue);
                }
            }
            if (op == DictOperator.PrivateDictRange && _.stack.len() >= 2) {
                const sizeVal = _.stack.values[0].toI32();
                const offVal = _.stack.values[1].toI32();
                if (sizeVal >= 0 && offVal >= 0) {
                    entry.rangeLen = @intCast(sizeVal);
                    entry.rangeStart = @intCast(offVal);
                }
            } else if (op == DictOperator.FontBbox && _.stack.len() >= 4) {
                entry.bboxValue = BoundingBoxF32.new(
                    _.stack.values[0].toF32(),
                    _.stack.values[1].toF32(),
                    _.stack.values[2].toF32(),
                    _.stack.values[3].toF32(),
                );
            } else if (op == DictOperator.FontMatrix && _.stack.len() >= 6) {
                entry.matrixValue = MatrixF32.fromElements([
                    _.stack.values[0].toF32(),
                    _.stack.values[1].toF32(),
                    _.stack.values[2].toF32(),
                    _.stack.values[3].toF32(),
                    _.stack.values[4].toF32(),
                    _.stack.values[5].toF32(),
                ]);
            } else if (op == DictOperator.Ros && _.stack.len() >= 3) {
                entry.rosValue = RosInfo {
                    registry: StringId.fromI32(_.stack.values[0].toI32()),
                    ordering: StringId.fromI32(_.stack.values[1].toI32()),
                    supplement: _.stack.values[2].toI32(),
                };
            }

            _.stack.clear();
            return entry;
        }
    }
}

// ============================================================================
// Parsed TopDict, PrivateDict, and FontDict
// ============================================================================

/// Default CFF FontMatrix (`[0.001, 0, 0, 0.001, 0, 0]`).
pub const DEFAULT_CFF_FONT_MATRIX: MatrixF32 = MatrixF32 {
    xx: 0.001,
    yx: 0.0,
    xy: 0.0,
    yy: 0.001,
    dx: 0.0,
    dy: 0.0,
};

/// Parsed CFF / CFF2 Top DICT fields.
pub struct TopDict {
    pub version: StringId?;
    pub notice: StringId?;
    pub copyright: StringId?;
    pub fullName: StringId?;
    pub familyName: StringId?;
    pub weight: StringId?;
    pub isFixedPitch: bool;
    pub italicAngle: Fixed;
    pub underlinePosition: Fixed;
    pub underlineThickness: Fixed;
    pub paintType: i32;
    pub charstringType: i32;
    pub fontMatrix: MatrixF32;
    pub hasFontMatrix: bool;
    pub uniqueId: i32?;
    pub fontBbox: BoundingBoxF32;
    pub strokeWidth: Fixed;
    pub charsetOffset: usize;
    pub encodingOffset: usize;
    pub charstringsOffset: usize?;
    pub privateRangeStart: usize;
    pub privateRangeLen: usize;
    pub hasPrivateRange: bool;
    pub syntheticBase: i32?;
    pub postScript: StringId?;
    pub baseFontName: StringId?;
    pub isCid: bool;
    pub ros: RosInfo?;
    pub cidFontVersion: Fixed;
    pub cidFontRevision: Fixed;
    pub cidFontType: i32;
    pub cidCount: u32;
    pub uidBase: i32?;
    pub fdArrayOffset: usize?;
    pub fdSelectOffset: usize?;
    pub fontName: StringId?;
    pub varStoreOffset: usize?;

    pub static fn defaultDict(): TopDict {
        return TopDict {
            version: null,
            notice: null,
            copyright: null,
            fullName: null,
            familyName: null,
            weight: null,
            isFixedPitch: false,
            italicAngle: Fixed.ZERO,
            underlinePosition: Fixed.fromI32(-100),
            underlineThickness: Fixed.fromI32(50),
            paintType: 0,
            charstringType: 2,
            fontMatrix: DEFAULT_CFF_FONT_MATRIX,
            hasFontMatrix: false,
            uniqueId: null,
            fontBbox: BoundingBoxF32.new(0.0, 0.0, 0.0, 0.0),
            strokeWidth: Fixed.ZERO,
            charsetOffset: 0,
            encodingOffset: 0,
            charstringsOffset: null,
            privateRangeStart: 0,
            privateRangeLen: 0,
            hasPrivateRange: false,
            syntheticBase: null,
            postScript: null,
            baseFontName: null,
            isCid: false,
            ros: null,
            cidFontVersion: Fixed.ZERO,
            cidFontRevision: Fixed.ZERO,
            cidFontType: 0,
            cidCount: 8720,
            uidBase: null,
            fdArrayOffset: null,
            fdSelectOffset: null,
            fontName: null,
            varStoreOffset: null,
        };
    }

    pub static fn parse(dictBytes: []const u8, isCff2: bool): TopDict! {
        let out = TopDict.defaultDict();
        let parser = DictParser.new(dictBytes, isCff2);
        while (true) {
            const maybeEntry = try parser.nextEntry();
            const entry = maybeEntry orelse break;
            switch (entry.operator) {
                DictOperator.Version => { out.version = entry.sidValue; }
                DictOperator.Notice => { out.notice = entry.sidValue; }
                DictOperator.Copyright => { out.copyright = entry.sidValue; }
                DictOperator.FullName => { out.fullName = entry.sidValue; }
                DictOperator.FamilyName => { out.familyName = entry.sidValue; }
                DictOperator.Weight => { out.weight = entry.sidValue; }
                DictOperator.IsFixedPitch => { out.isFixedPitch = entry.intValue != 0; }
                DictOperator.ItalicAngle => { out.italicAngle = entry.fixedValue; }
                DictOperator.UnderlinePosition => { out.underlinePosition = entry.fixedValue; }
                DictOperator.UnderlineThickness => { out.underlineThickness = entry.fixedValue; }
                DictOperator.PaintType => { out.paintType = entry.intValue; }
                DictOperator.CharstringType => { out.charstringType = entry.intValue; }
                DictOperator.FontMatrix => {
                    out.fontMatrix = entry.matrixValue;
                    out.hasFontMatrix = true;
                }
                DictOperator.UniqueId => { out.uniqueId = entry.intValue; }
                DictOperator.FontBbox => { out.fontBbox = entry.bboxValue; }
                DictOperator.StrokeWidth => { out.strokeWidth = entry.fixedValue; }
                DictOperator.Charset => { out.charsetOffset = entry.usizeValue; }
                DictOperator.Encoding => { out.encodingOffset = entry.usizeValue; }
                DictOperator.CharstringsOffset => { out.charstringsOffset = entry.usizeValue; }
                DictOperator.PrivateDictRange => {
                    out.privateRangeStart = entry.rangeStart;
                    out.privateRangeLen = entry.rangeLen;
                    out.hasPrivateRange = true;
                }
                DictOperator.SyntheticBase => { out.syntheticBase = entry.intValue; }
                DictOperator.PostScript => { out.postScript = entry.sidValue; }
                DictOperator.BaseFontName => { out.baseFontName = entry.sidValue; }
                DictOperator.Ros => {
                    out.isCid = true;
                    out.ros = entry.rosValue;
                }
                DictOperator.CidFontVersion => { out.cidFontVersion = entry.fixedValue; }
                DictOperator.CidFontRevision => { out.cidFontRevision = entry.fixedValue; }
                DictOperator.CidFontType => { out.cidFontType = entry.intValue; }
                DictOperator.CidCount => {
                    if (entry.intValue >= 0) { out.cidCount = @intCast(entry.intValue); }
                }
                DictOperator.UidBase => { out.uidBase = entry.intValue; }
                DictOperator.FdArrayOffset => { out.fdArrayOffset = entry.usizeValue; }
                DictOperator.FdSelectOffset => { out.fdSelectOffset = entry.usizeValue; }
                DictOperator.FontName => { out.fontName = entry.sidValue; }
                DictOperator.VariationStoreOffset => { out.varStoreOffset = entry.usizeValue; }
                else => {}
            }
        }
        return out;
    }
}

/// Parsed CFF / CFF2 Private DICT fields.
pub struct PrivateDict {
    pub blueValues: BlueValuesArray;
    pub otherBlues: BlueValuesArray;
    pub familyBlues: BlueValuesArray;
    pub familyOtherBlues: BlueValuesArray;
    pub blueScale: Fixed;
    pub blueShift: Fixed;
    pub blueFuzz: Fixed;
    pub stdHw: Fixed?;
    pub stdVw: Fixed?;
    pub stemSnapH: StemSnapArray;
    pub stemSnapV: StemSnapArray;
    pub forceBold: bool;
    pub languageGroup: i32;
    pub expansionFactor: Fixed;
    pub initialRandomSeed: i32;
    pub subrsOffset: usize?;
    pub defaultWidthX: Fixed;
    pub nominalWidthX: Fixed;
    pub variationStoreIndex: u16;

    pub static fn defaultDict(): PrivateDict {
        return PrivateDict {
            blueValues: BlueValuesArray.empty(),
            otherBlues: BlueValuesArray.empty(),
            familyBlues: BlueValuesArray.empty(),
            familyOtherBlues: BlueValuesArray.empty(),
            blueScale: Fixed.fromF64(0.039625),
            blueShift: Fixed.fromI32(7),
            blueFuzz: Fixed.fromI32(1),
            stdHw: null,
            stdVw: null,
            stemSnapH: StemSnapArray.empty(),
            stemSnapV: StemSnapArray.empty(),
            forceBold: false,
            languageGroup: 0,
            expansionFactor: Fixed.fromF64(0.06),
            initialRandomSeed: 0,
            subrsOffset: null,
            defaultWidthX: Fixed.ZERO,
            nominalWidthX: Fixed.ZERO,
            variationStoreIndex: 0,
        };
    }

    pub static fn parse(dictBytes: []const u8, isCff2: bool, blend: BlendState): PrivateDict! {
        let out = PrivateDict.defaultDict();
        let parser = DictParser.withBlend(dictBytes, isCff2, blend);
        while (true) {
            const maybeEntry = try parser.nextEntry();
            const entry = maybeEntry orelse break;
            switch (entry.operator) {
                DictOperator.BlueValues => {
                    out.blueValues = decodeDeltaBlues(entry.operands[0..entry.operandCount]);
                }
                DictOperator.OtherBlues => {
                    out.otherBlues = decodeDeltaBlues(entry.operands[0..entry.operandCount]);
                }
                DictOperator.FamilyBlues => {
                    out.familyBlues = decodeDeltaBlues(entry.operands[0..entry.operandCount]);
                }
                DictOperator.FamilyOtherBlues => {
                    out.familyOtherBlues = decodeDeltaBlues(entry.operands[0..entry.operandCount]);
                }
                DictOperator.BlueScale => { out.blueScale = entry.fixedValue; }
                DictOperator.BlueShift => { out.blueShift = entry.fixedValue; }
                DictOperator.BlueFuzz => { out.blueFuzz = entry.fixedValue; }
                DictOperator.StdHw => { out.stdHw = entry.fixedValue; }
                DictOperator.StdVw => { out.stdVw = entry.fixedValue; }
                DictOperator.StemSnapH => {
                    out.stemSnapH = decodeDeltaStems(entry.operands[0..entry.operandCount]);
                }
                DictOperator.StemSnapV => {
                    out.stemSnapV = decodeDeltaStems(entry.operands[0..entry.operandCount]);
                }
                DictOperator.ForceBold => { out.forceBold = entry.intValue != 0; }
                DictOperator.LanguageGroup => { out.languageGroup = entry.intValue; }
                DictOperator.ExpansionFactor => { out.expansionFactor = entry.fixedValue; }
                DictOperator.InitialRandomSeed => { out.initialRandomSeed = entry.intValue; }
                DictOperator.SubrsOffset => { out.subrsOffset = entry.usizeValue; }
                DictOperator.DefaultWidthX => { out.defaultWidthX = entry.fixedValue; }
                DictOperator.NominalWidthX => { out.nominalWidthX = entry.fixedValue; }
                DictOperator.VariationStoreIndex => {
                    if (entry.intValue >= 0 && entry.intValue <= 65535) {
                        out.variationStoreIndex = @intCast(entry.intValue);
                    }
                }
                else => {}
            }
        }
        return out;
    }
}

fn decodeDeltaBlues(ops: []const PsNumber): BlueValuesArray {
    let arr = BlueValuesArray.empty();
    let count = ops.len;
    if (count > 14) { count = 14; }
    let acc = Fixed.ZERO;
    let i: usize = 0;
    while (i < count) {
        acc = acc.wrappingAdd(ops[i].toFixed());
        arr.values[i] = acc;
        i += 1;
    }
    arr.len = count;
    return arr;
}

fn decodeDeltaStems(ops: []const PsNumber): StemSnapArray {
    let arr = StemSnapArray.empty();
    let count = ops.len;
    if (count > 12) { count = 12; }
    let acc = Fixed.ZERO;
    let i: usize = 0;
    while (i < count) {
        acc = acc.wrappingAdd(ops[i].toFixed());
        arr.values[i] = acc;
        i += 1;
    }
    arr.len = count;
    return arr;
}

/// Parsed CFF / CFF2 Font DICT entry (element of `FDArray` INDEX).
pub struct FontDict {
    pub fontName: StringId?;
    pub fontMatrix: MatrixF32;
    pub hasFontMatrix: bool;
    pub privateRangeStart: usize;
    pub privateRangeLen: usize;
    pub hasPrivateRange: bool;

    pub static fn defaultDict(): FontDict {
        return FontDict {
            fontName: null,
            fontMatrix: MatrixF32.IDENTITY,
            hasFontMatrix: false,
            privateRangeStart: 0,
            privateRangeLen: 0,
            hasPrivateRange: false,
        };
    }

    pub static fn parse(dictBytes: []const u8, isCff2: bool): FontDict! {
        let out = FontDict.defaultDict();
        let parser = DictParser.new(dictBytes, isCff2);
        while (true) {
            const maybeEntry = try parser.nextEntry();
            const entry = maybeEntry orelse break;
            switch (entry.operator) {
                DictOperator.FontName => { out.fontName = entry.sidValue; }
                DictOperator.FontMatrix => {
                    out.fontMatrix = entry.matrixValue;
                    out.hasFontMatrix = true;
                }
                DictOperator.PrivateDictRange => {
                    out.privateRangeStart = entry.rangeStart;
                    out.privateRangeLen = entry.rangeLen;
                    out.hasPrivateRange = true;
                }
                else => {}
            }
        }
        return out;
    }
}
