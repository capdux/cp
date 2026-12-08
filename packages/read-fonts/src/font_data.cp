// Core font binary data reader, bounds-checked cursor, offset resolution,
// table tag constants, and global safety limits.
//
// Ported from `read_fonts::{font_data, offset, offset_array, array, read, limits}`
// (crates.io/read-fonts@0.47.0).

const std = @import("std");
import {
    readBeU16,
    readBeI16,
    readBeU32,
    readBeI32,
    readBeU64,
    readBeI64,
    BeU16,
    BeI16,
    BeU32,
    BeI32,
    BeI64,
    TableDataRef,
    Tag,
    TTC_HEADER_TAG,
    TT_SFNT_VERSION,
    TRUE_SFNT_VERSION,
    CFF_SFNT_VERSION,
    Fixed,
    F2Dot14,
    F4Dot12,
    F6Dot10,
    F26Dot6,
    F48Dot16,
    FWord,
    UfWord,
    Uint24,
    Int24,
    LongDateTime,
    Offset16,
    Offset24,
    Offset32,
    NullableOffset16,
    NullableOffset24,
    NullableOffset32,
    GlyphId,
    GlyphId16,
    GlyphId24,
    NameId,
    Version16Dot16,
    MajorMinor,
    BoundingBoxI32,
    BoundingBoxF32,
    PointI32,
    PointF32,
    MatrixF32,
} from "../../font-types/src/index.cp";

// ============================================================================
// Standard OpenType / TrueType / AAT / PostScript Table Tags
// ============================================================================

pub const TAG_HEAD: Tag = Tag.new(['h', 'e', 'a', 'd']);
pub const TAG_HHEA: Tag = Tag.new(['h', 'h', 'e', 'a']);
pub const TAG_HMTX: Tag = Tag.new(['h', 'm', 't', 'x']);
pub const TAG_VHEA: Tag = Tag.new(['v', 'h', 'e', 'a']);
pub const TAG_VMTX: Tag = Tag.new(['v', 'm', 't', 'x']);
pub const TAG_MAXP: Tag = Tag.new(['m', 'a', 'x', 'p']);
pub const TAG_NAME: Tag = Tag.new(['n', 'a', 'm', 'e']);
pub const TAG_OS2: Tag = Tag.new(['O', 'S', '/', '2']);
pub const TAG_POST: Tag = Tag.new(['p', 'o', 's', 't']);
pub const TAG_CMAP: Tag = Tag.new(['c', 'm', 'a', 'p']);
pub const TAG_LOCA: Tag = Tag.new(['l', 'o', 'c', 'a']);
pub const TAG_GLYF: Tag = Tag.new(['g', 'l', 'y', 'f']);
pub const TAG_GVAR: Tag = Tag.new(['g', 'v', 'a', 'r']);
pub const TAG_FVAR: Tag = Tag.new(['f', 'v', 'a', 'r']);
pub const TAG_AVAR: Tag = Tag.new(['a', 'v', 'a', 'r']);
pub const TAG_HVAR: Tag = Tag.new(['H', 'V', 'A', 'R']);
pub const TAG_VVAR: Tag = Tag.new(['V', 'V', 'A', 'R']);
pub const TAG_MVAR: Tag = Tag.new(['M', 'V', 'A', 'R']);
pub const TAG_CVAR: Tag = Tag.new(['c', 'v', 'a', 'r']);
pub const TAG_STAT: Tag = Tag.new(['S', 'T', 'A', 'T']);
pub const TAG_GDEF: Tag = Tag.new(['G', 'D', 'E', 'F']);
pub const TAG_GPOS: Tag = Tag.new(['G', 'P', 'O', 'S']);
pub const TAG_GSUB: Tag = Tag.new(['G', 'S', 'U', 'B']);
pub const TAG_BASE: Tag = Tag.new(['B', 'A', 'S', 'E']);
pub const TAG_JSTF: Tag = Tag.new(['J', 'S', 'T', 'F']);
pub const TAG_MATH: Tag = Tag.new(['M', 'A', 'T', 'H']);
pub const TAG_COLR: Tag = Tag.new(['C', 'O', 'L', 'R']);
pub const TAG_CPAL: Tag = Tag.new(['C', 'P', 'A', 'L']);
pub const TAG_SBIX: Tag = Tag.new(['s', 'b', 'i', 'x']);
pub const TAG_CBDT: Tag = Tag.new(['C', 'B', 'D', 'T']);
pub const TAG_CBLC: Tag = Tag.new(['C', 'B', 'L', 'C']);
pub const TAG_EBDT: Tag = Tag.new(['E', 'B', 'D', 'T']);
pub const TAG_EBLC: Tag = Tag.new(['E', 'B', 'L', 'C']);
pub const TAG_SVG: Tag = Tag.new(['S', 'V', 'G', ' ']);
pub const TAG_VORG: Tag = Tag.new(['V', 'O', 'R', 'G']);
pub const TAG_META: Tag = Tag.new(['m', 'e', 't', 'a']);
pub const TAG_FEAT: Tag = Tag.new(['f', 'e', 'a', 't']);
pub const TAG_MORT: Tag = Tag.new(['m', 'o', 'r', 't']);
pub const TAG_MORX: Tag = Tag.new(['m', 'o', 'r', 'x']);
pub const TAG_KERN: Tag = Tag.new(['k', 'e', 'r', 'n']);
pub const TAG_KERX: Tag = Tag.new(['k', 'e', 'r', 'x']);
pub const TAG_ANKR: Tag = Tag.new(['a', 'n', 'k', 'r']);
pub const TAG_LTAG: Tag = Tag.new(['l', 't', 'a', 'g']);
pub const TAG_TRAK: Tag = Tag.new(['t', 'r', 'a', 'k']);
pub const TAG_GASP: Tag = Tag.new(['g', 'a', 's', 'p']);
pub const TAG_HDMX: Tag = Tag.new(['h', 'd', 'm', 'x']);
pub const TAG_LTSH: Tag = Tag.new(['L', 'T', 'S', 'H']);
pub const TAG_PCLT: Tag = Tag.new(['P', 'C', 'L', 'T']);
pub const TAG_VDMX: Tag = Tag.new(['V', 'D', 'M', 'X']);
pub const TAG_DSIG: Tag = Tag.new(['D', 'S', 'I', 'G']);
pub const TAG_IFT: Tag = Tag.new(['I', 'F', 'T', ' ']);
pub const TAG_IFTX: Tag = Tag.new(['I', 'F', 'T', 'X']);
pub const TAG_VARC: Tag = Tag.new(['V', 'A', 'R', 'C']);
pub const TAG_CFF: Tag = Tag.new(['C', 'F', 'F', ' ']);
pub const TAG_CFF2: Tag = Tag.new(['C', 'F', 'F', '2']);
pub const TAG_FPGM: Tag = Tag.new(['f', 'p', 'g', 'm']);
pub const TAG_PREP: Tag = Tag.new(['p', 'r', 'e', 'p']);
pub const TAG_CVT: Tag = Tag.new(['c', 'v', 't', ' ']);
pub const TAG_BBOX: Tag = Tag.new(['b', 'b', 'o', 'x']);
pub const TAG_EBSC: Tag = Tag.new(['E', 'B', 'S', 'C']);
pub const TAG_JSTF_ALT: Tag = Tag.new(['J', 'S', 'T', 'F']);
pub const TAG_OPBD: Tag = Tag.new(['o', 'p', 'b', 'd']);
pub const TAG_PROP: Tag = Tag.new(['p', 'r', 'o', 'p']);
pub const TAG_BSLN: Tag = Tag.new(['b', 's', 'l', 'n']);
pub const TAG_LCAR: Tag = Tag.new(['l', 'c', 'a', 'r']);
pub const TAG_JUST: Tag = Tag.new(['j', 'u', 's', 't']);
pub const TAG_GCID: Tag = Tag.new(['g', 'c', 'i', 'd']);

// ============================================================================
// Global Safety & Traversal Limits (`read_fonts::limits`)
// ============================================================================

/// Safety limits matching `read-fonts::limits` to prevent resource exhaustion
/// when traversing malformed or deeply nested font tables.
pub struct Limits {
    pub const MAX_NESTING_LEVEL: usize = 64;
    pub const MAX_GLYPH_COUNT: usize = 65536;
    pub const MAX_SUBR_NESTING: usize = 10;
    pub const MAX_COMPOSITE_DEPTH: usize = 64;
    pub const MAX_COLR_DEPTH: usize = 64;
    pub const MAX_COLR_VISITS: usize = 10000;
    pub const MAX_CFF_STACK: usize = 513;
    pub const MAX_CHARSTRING_STACK: usize = 513;
    pub const MAX_TUPLE_VARIATIONS: usize = 4096;
    pub const MAX_LOOKUP_DEPTH: usize = 64;
    pub const MAX_AXIS_COUNT: usize = 512;
    pub const MAX_REGION_COUNT: usize = 65535;
}

// ============================================================================
// ReadError — Unified Error Set for All Font Table Readers
// ============================================================================

/// Error returned when reading or validating OpenType/TrueType binary font data.
pub err ReadError {
    /// Attempted to read beyond the end of the available byte slice.
    OutOfBounds,
    /// Table data was malformed or violated a structural invariant.
    MalformedData,
    /// Offset was unexpectedly null (0) when a non-null offset was required.
    NullOffset,
    /// Invalid or unsupported table/subtable format discriminant.
    InvalidFormat,
    /// Invalid or unsupported major/minor table version.
    InvalidVersion,
    /// Requested table was not present in the font's table directory.
    TableIsMissing,
    /// Font collection index was out of range.
    InvalidCollectionIndex,
    /// Font header SFNT version or TTC tag was not recognized.
    InvalidSfnt,
    /// Font collection header was malformed.
    InvalidTtc,
    /// Requested glyph ID exceeded `maxp.numGlyphs`.
    GlyphNotFound,
    /// Arithmetic overflow occurred during offset or size calculation.
    Overflow,
    /// Maximum nesting or recursion depth exceeded.
    NestingLimitExceeded,
    /// Invalid UTF-8 or UTF-16 string data.
    InvalidEncoding,
    /// Memory allocation failed while materializing owned data.
    OutOfMemory,
    /// Unexpected end of bytecode or charstring stream.
    UnexpectedEof,
    /// Invalid PostScript / CFF / Type1 operator or operand stack state.
    InvalidPostScript,
    /// Invalid or unsupported variation coordinate / delta set index.
    InvalidVariation,
    /// Cyclic reference detected during graph traversal (e.g. COLR or composites).
    CycleDetected,
}

/// Detailed error information struct for diagnostic reporting.
pub struct ReadErrorDetail {
    pub kind: ReadErrorKind;
    pub offset: usize;
    pub tag: Tag;
    pub format: u16;
    pub message: []const u8;

    pub static fn outOfBounds(offset: usize): ReadErrorDetail {
        return ReadErrorDetail {
            kind: ReadErrorKind.OutOfBounds,
            offset: offset,
            tag: Tag.defaultTag(),
            format: 0,
            message: "read out of bounds",
        };
    }

    pub static fn tableMissing(tag: Tag): ReadErrorDetail {
        return ReadErrorDetail {
            kind: ReadErrorKind.TableIsMissing,
            offset: 0,
            tag: tag,
            format: 0,
            message: "required table is missing",
        };
    }

    pub static fn invalidFormat(format: u16, offset: usize): ReadErrorDetail {
        return ReadErrorDetail {
            kind: ReadErrorKind.InvalidFormat,
            offset: offset,
            tag: Tag.defaultTag(),
            format: format,
            message: "unsupported or invalid format",
        };
    }

    pub static fn malformed(msg: []const u8, offset: usize): ReadErrorDetail {
        return ReadErrorDetail {
            kind: ReadErrorKind.MalformedData,
            offset: offset,
            tag: Tag.defaultTag(),
            format: 0,
            message: msg,
        };
    }
}

pub enum ReadErrorKind {
    OutOfBounds,
    MalformedData,
    NullOffset,
    InvalidFormat,
    InvalidVersion,
    TableIsMissing,
    InvalidCollectionIndex,
    InvalidSfnt,
    InvalidTtc,
    GlyphNotFound,
    Overflow,
    NestingLimitExceeded,
    InvalidEncoding,
    OutOfMemory,
    UnexpectedEof,
    InvalidPostScript,
    InvalidVariation,
    CycleDetected,
}

// ============================================================================
// FontData — Zero-Copy Big-Endian Binary Buffer Reference
// ============================================================================

/// A reference to raw font table bytes with bounds-checked big-endian readers.
///
/// Mirrors `read_fonts::FontData<'a>`. All reads are unaligned-safe and
/// strictly bounds-checked, returning `ReadError.OutOfBounds` on truncation.
pub struct FontData {
    pub bytes: []const u8;

    /// Empty `FontData` slice.
    pub const EMPTY: FontData = FontData { bytes: "" };

    /// Wrap a raw byte slice as `FontData`.
    pub static fn new(bytes: []const u8): FontData {
        return FontData { bytes: bytes };
    }

    /// Construct from a `font-types` `TableDataRef`.
    pub static fn fromTableDataRef(td: TableDataRef): FontData {
        return FontData { bytes: td.asBytes() };
    }

    /// Convert to a `font-types` `TableDataRef`.
    pub fn toTableDataRef(): TableDataRef {
        return TableDataRef.new(_.bytes);
    }

    /// Underlying byte slice.
    pub fn asBytes(): []const u8 {
        return _.bytes;
    }

    /// Byte length of the underlying buffer.
    pub fn len(): usize {
        return _.bytes.len;
    }

    /// Returns `true` if the buffer has zero length.
    pub fn isEmpty(): bool {
        return _.bytes.len == 0;
    }

    /// Create a cursor positioned at the start (offset 0) of this buffer.
    pub fn cursor(): Cursor {
        return Cursor.new(_);
    }

    /// Create a cursor positioned at `offset`, returning an error if out of bounds.
    pub fn cursorAt(offset: usize): Cursor! {
        if (offset > _.bytes.len) {
            return ReadError.OutOfBounds;
        }
        return Cursor { data: _, pos: offset };
    }

    /// Return a sub-slice starting at `offset` to the end of the buffer.
    pub fn splitOff(offset: usize): FontData? {
        if (offset > _.bytes.len) {
            return null;
        }
        return FontData { bytes: _.bytes[offset.._.bytes.len] };
    }

    /// Return a sub-slice starting at `offset` to the end, or `ReadError.OutOfBounds`.
    pub fn splitOffChecked(offset: usize): FontData! {
        if (offset > _.bytes.len) {
            return ReadError.OutOfBounds;
        }
        return FontData { bytes: _.bytes[offset.._.bytes.len] };
    }

    /// Return a sub-slice covering `[start..end]`, or `null` if out of bounds.
    pub fn sliceRange(start: usize, end: usize): FontData? {
        if (start > end || end > _.bytes.len) {
            return null;
        }
        return FontData { bytes: _.bytes[start..end] };
    }

    /// Return a sub-slice covering `[start..end]`, or `ReadError.OutOfBounds`.
    pub fn sliceRangeChecked(start: usize, end: usize): FontData! {
        if (start > end || end > _.bytes.len) {
            return ReadError.OutOfBounds;
        }
        return FontData { bytes: _.bytes[start..end] };
    }

    /// Return a sub-slice of length `count` starting at `offset`.
    pub fn readBytes(offset: usize, count: usize): []const u8! {
        if (offset > _.bytes.len || count > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return _.bytes[offset..(offset + count)];
    }

    /// Return a `FontData` window of length `count` starting at `offset`.
    pub fn readSubData(offset: usize, count: usize): FontData! {
        const sub = try _.readBytes(offset, count);
        return FontData { bytes: sub };
    }

    /// Read a `u8` at `offset`.
    pub fn readU8(offset: usize): u8! {
        if (offset >= _.bytes.len) {
            return ReadError.OutOfBounds;
        }
        return _.bytes[offset];
    }

    /// Read an `i8` at `offset`.
    pub fn readI8(offset: usize): i8! {
        const b = try _.readU8(offset);
        return @as(i8, @bitCast(b));
    }

    /// Read a big-endian `u16` at `offset`.
    pub fn readU16(offset: usize): u16! {
        if (offset > _.bytes.len || 2 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return readBeU16([_.bytes[offset], _.bytes[offset + 1]]);
    }

    /// Read a big-endian `i16` at `offset`.
    pub fn readI16(offset: usize): i16! {
        if (offset > _.bytes.len || 2 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return readBeI16([_.bytes[offset], _.bytes[offset + 1]]);
    }

    /// Read a big-endian unsigned 24-bit integer (`Uint24`) at `offset`.
    pub fn readUint24(offset: usize): Uint24! {
        if (offset > _.bytes.len || 3 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return Uint24.fromBeBytes([_.bytes[offset], _.bytes[offset + 1], _.bytes[offset + 2]]);
    }

    /// Read a big-endian signed 24-bit integer (`Int24`) at `offset`.
    pub fn readInt24(offset: usize): Int24! {
        if (offset > _.bytes.len || 3 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return Int24.fromBeBytes([_.bytes[offset], _.bytes[offset + 1], _.bytes[offset + 2]]);
    }

    /// Read a big-endian `u32` at `offset`.
    pub fn readU32(offset: usize): u32! {
        if (offset > _.bytes.len || 4 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return readBeU32([
            _.bytes[offset],
            _.bytes[offset + 1],
            _.bytes[offset + 2],
            _.bytes[offset + 3],
        ]);
    }

    /// Read a big-endian `i32` at `offset`.
    pub fn readI32(offset: usize): i32! {
        if (offset > _.bytes.len || 4 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return readBeI32([
            _.bytes[offset],
            _.bytes[offset + 1],
            _.bytes[offset + 2],
            _.bytes[offset + 3],
        ]);
    }

    /// Read a big-endian `u64` at `offset`.
    pub fn readU64(offset: usize): u64! {
        if (offset > _.bytes.len || 8 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return readBeU64([
            _.bytes[offset],
            _.bytes[offset + 1],
            _.bytes[offset + 2],
            _.bytes[offset + 3],
            _.bytes[offset + 4],
            _.bytes[offset + 5],
            _.bytes[offset + 6],
            _.bytes[offset + 7],
        ]);
    }

    /// Read a big-endian `i64` at `offset`.
    pub fn readI64(offset: usize): i64! {
        if (offset > _.bytes.len || 8 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return readBeI64([
            _.bytes[offset],
            _.bytes[offset + 1],
            _.bytes[offset + 2],
            _.bytes[offset + 3],
            _.bytes[offset + 4],
            _.bytes[offset + 5],
            _.bytes[offset + 6],
            _.bytes[offset + 7],
        ]);
    }

    /// Read a 4-byte `Tag` at `offset`.
    pub fn readTag(offset: usize): Tag! {
        if (offset > _.bytes.len || 4 > _.bytes.len - offset) {
            return ReadError.OutOfBounds;
        }
        return Tag.new([
            _.bytes[offset],
            _.bytes[offset + 1],
            _.bytes[offset + 2],
            _.bytes[offset + 3],
        ]);
    }

    /// Read a 16.16 `Fixed` value at `offset`.
    pub fn readFixed(offset: usize): Fixed! {
        const raw = try _.readI32(offset);
        return Fixed.fromBits(raw);
    }

    /// Read a 2.14 `F2Dot14` value at `offset`.
    pub fn readF2Dot14(offset: usize): F2Dot14! {
        const raw = try _.readI16(offset);
        return F2Dot14.fromBits(raw);
    }

    /// Read a signed `FWord` at `offset`.
    pub fn readFWord(offset: usize): FWord! {
        const raw = try _.readI16(offset);
        return FWord.new(raw);
    }

    /// Read an unsigned `UfWord` at `offset`.
    pub fn readUfWord(offset: usize): UfWord! {
        const raw = try _.readU16(offset);
        return UfWord.new(raw);
    }

    /// Read a `LongDateTime` (64-bit signed seconds since 1904-01-01) at `offset`.
    pub fn readLongDateTime(offset: usize): LongDateTime! {
        const raw = try _.readI64(offset);
        return LongDateTime.new(raw);
    }

    /// Read a `GlyphId16` at `offset`.
    pub fn readGlyphId16(offset: usize): GlyphId16! {
        const raw = try _.readU16(offset);
        return GlyphId16.new(raw);
    }

    /// Read a `GlyphId24` at `offset`.
    pub fn readGlyphId24(offset: usize): GlyphId24! {
        const raw = try _.readUint24(offset);
        return GlyphId24 { raw: raw };
    }

    /// Read a `NameId` at `offset`.
    pub fn readNameId(offset: usize): NameId! {
        const raw = try _.readU16(offset);
        return NameId.new(raw);
    }

    /// Read a `Version16Dot16` at `offset`.
    pub fn readVersion16Dot16(offset: usize): Version16Dot16! {
        const raw = try _.readU32(offset);
        return Version16Dot16.fromU32(raw);
    }

    /// Read a `MajorMinor` version at `offset`.
    pub fn readMajorMinor(offset: usize): MajorMinor! {
        const major = try _.readU16(offset);
        const minor = try _.readU16(offset + 2);
        return MajorMinor.new(major, minor);
    }

    /// Read an `Offset16` at `offset`.
    pub fn readOffset16(offset: usize): Offset16! {
        const raw = try _.readU16(offset);
        return Offset16.new(raw);
    }

    /// Read an `Offset24` at `offset`.
    pub fn readOffset24(offset: usize): Offset24! {
        const raw = try _.readUint24(offset);
        return Offset24.new(raw);
    }

    /// Read an `Offset32` at `offset`.
    pub fn readOffset32(offset: usize): Offset32! {
        const raw = try _.readU32(offset);
        return Offset32.new(raw);
    }

    /// Resolve a non-null `Offset16` relative to this `FontData` base.
    pub fn resolveOffset16(off: Offset16): FontData! {
        if (off.isNull()) {
            return ReadError.NullOffset;
        }
        return _.splitOffChecked(off.toUsize());
    }

    /// Resolve a nullable `Offset16` relative to this `FontData` base.
    pub fn resolveNullableOffset16(off: Offset16): FontData?! {
        if (off.isNull()) {
            return null;
        }
        return try _.splitOffChecked(off.toUsize());
    }

    /// Resolve a non-null `Offset24` relative to this `FontData` base.
    pub fn resolveOffset24(off: Offset24): FontData! {
        if (off.isNull()) {
            return ReadError.NullOffset;
        }
        return _.splitOffChecked(off.toUsize());
    }

    /// Resolve a nullable `Offset24` relative to this `FontData` base.
    pub fn resolveNullableOffset24(off: Offset24): FontData?! {
        if (off.isNull()) {
            return null;
        }
        return try _.splitOffChecked(off.toUsize());
    }

    /// Resolve a non-null `Offset32` relative to this `FontData` base.
    pub fn resolveOffset32(off: Offset32): FontData! {
        if (off.isNull()) {
            return ReadError.NullOffset;
        }
        return _.splitOffChecked(off.toUsize());
    }

    /// Resolve a nullable `Offset32` relative to this `FontData` base.
    pub fn resolveNullableOffset32(off: Offset32): FontData?! {
        if (off.isNull()) {
            return null;
        }
        return try _.splitOffChecked(off.toUsize());
    }

    /// Read an `Offset16` at `fieldOffset` and resolve it relative to this `FontData`.
    pub fn readAndResolveOffset16(fieldOffset: usize): FontData! {
        const off = try _.readOffset16(fieldOffset);
        return _.resolveOffset16(off);
    }

    /// Read a nullable `Offset16` at `fieldOffset` and resolve it relative to this `FontData`.
    pub fn readAndResolveNullableOffset16(fieldOffset: usize): FontData?! {
        const off = try _.readOffset16(fieldOffset);
        return _.resolveNullableOffset16(off);
    }

    /// Read an `Offset32` at `fieldOffset` and resolve it relative to this `FontData`.
    pub fn readAndResolveOffset32(fieldOffset: usize): FontData! {
        const off = try _.readOffset32(fieldOffset);
        return _.resolveOffset32(off);
    }

    /// Read a nullable `Offset32` at `fieldOffset` and resolve it relative to this `FontData`.
    pub fn readAndResolveNullableOffset32(fieldOffset: usize): FontData?! {
        const off = try _.readOffset32(fieldOffset);
        return _.resolveNullableOffset32(off);
    }

    /// Compute the standard OpenType 32-bit table checksum over this buffer.
    pub fn computeChecksum(): u32 {
        let sum: u32 = 0;
        let i: usize = 0;
        while (i + 4 <= _.bytes.len) {
            const word = readBeU32([_.bytes[i], _.bytes[i + 1], _.bytes[i + 2], _.bytes[i + 3]]);
            sum = sum +% word;
            i += 4;
        }
        const rem = _.bytes.len - i;
        if (rem > 0) {
            let tail: [4]u8 = [0, 0, 0, 0];
            let j: usize = 0;
            while (j < rem) {
                tail[j] = _.bytes[i + j];
                j += 1;
            }
            sum = sum +% readBeU32(tail);
        }
        return sum;
    }
}

// ============================================================================
// Cursor — Sequential Bounds-Checked Reader Over `FontData`
// ============================================================================

/// Sequential cursor for reading structured binary tables from `FontData`.
///
/// Mirrors `read_fonts::Cursor<'a>`. Tracks the current byte offset and advances
/// on every read, returning `ReadError.OutOfBounds` if insufficient bytes remain.
pub struct Cursor {
    pub data: FontData;
    pub pos: usize;

    pub static fn new(data: FontData): Cursor {
        return Cursor { data: data, pos: 0 };
    }

    /// Current byte position from the start of `data`.
    pub fn position(): usize {
        return _.pos;
    }

    /// Remaining unread bytes in the buffer.
    pub fn remainingBytes(): usize {
        if (_.pos >= _.data.len()) return 0;
        return _.data.len() - _.pos;
    }

    /// Returns `true` if no unread bytes remain.
    pub fn isEmpty(): bool {
        return _.remainingBytes() == 0;
    }

    /// Returns the remaining unread slice as `FontData`.
    pub fn remainingData(): FontData {
        if (_.pos >= _.data.len()) return FontData.EMPTY;
        return FontData { bytes: _.data.bytes[_.pos.._.data.len()] };
    }

    /// Advance the cursor by `n` bytes, failing if fewer than `n` bytes remain.
    pub fn advance(*_, n: usize): void! {
        if (n > _.remainingBytes()) {
            return ReadError.OutOfBounds;
        }
        _.pos += n;
    }

    /// Skip `n` bytes (alias for `advance`).
    pub fn skip(*_, n: usize): void! {
        return _.advance(n);
    }

    /// Seek to an absolute offset within `data`.
    pub fn seek(*_, offset: usize): void! {
        if (offset > _.data.len()) {
            return ReadError.OutOfBounds;
        }
        _.pos = offset;
    }

    /// Read `count` raw bytes and advance cursor.
    pub fn readBytes(*_, count: usize): []const u8! {
        const slice = try _.data.readBytes(_.pos, count);
        _.pos += count;
        return slice;
    }

    /// Read a `FontData` sub-slice of length `count` and advance cursor.
    pub fn readSubData(*_, count: usize): FontData! {
        const sub = try _.data.readSubData(_.pos, count);
        _.pos += count;
        return sub;
    }

    pub fn readU8(*_): u8! {
        const v = try _.data.readU8(_.pos);
        _.pos += 1;
        return v;
    }

    pub fn readI8(*_): i8! {
        const v = try _.data.readI8(_.pos);
        _.pos += 1;
        return v;
    }

    pub fn readU16(*_): u16! {
        const v = try _.data.readU16(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readI16(*_): i16! {
        const v = try _.data.readI16(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readUint24(*_): Uint24! {
        const v = try _.data.readUint24(_.pos);
        _.pos += 3;
        return v;
    }

    pub fn readInt24(*_): Int24! {
        const v = try _.data.readInt24(_.pos);
        _.pos += 3;
        return v;
    }

    pub fn readU32(*_): u32! {
        const v = try _.data.readU32(_.pos);
        _.pos += 4;
        return v;
    }

    pub fn readI32(*_): i32! {
        const v = try _.data.readI32(_.pos);
        _.pos += 4;
        return v;
    }

    pub fn readU64(*_): u64! {
        const v = try _.data.readU64(_.pos);
        _.pos += 8;
        return v;
    }

    pub fn readI64(*_): i64! {
        const v = try _.data.readI64(_.pos);
        _.pos += 8;
        return v;
    }

    pub fn readTag(*_): Tag! {
        const v = try _.data.readTag(_.pos);
        _.pos += 4;
        return v;
    }

    pub fn readFixed(*_): Fixed! {
        const v = try _.data.readFixed(_.pos);
        _.pos += 4;
        return v;
    }

    pub fn readF2Dot14(*_): F2Dot14! {
        const v = try _.data.readF2Dot14(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readFWord(*_): FWord! {
        const v = try _.data.readFWord(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readUfWord(*_): UfWord! {
        const v = try _.data.readUfWord(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readLongDateTime(*_): LongDateTime! {
        const v = try _.data.readLongDateTime(_.pos);
        _.pos += 8;
        return v;
    }

    pub fn readGlyphId16(*_): GlyphId16! {
        const v = try _.data.readGlyphId16(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readGlyphId24(*_): GlyphId24! {
        const v = try _.data.readGlyphId24(_.pos);
        _.pos += 3;
        return v;
    }

    pub fn readNameId(*_): NameId! {
        const v = try _.data.readNameId(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readVersion16Dot16(*_): Version16Dot16! {
        const v = try _.data.readVersion16Dot16(_.pos);
        _.pos += 4;
        return v;
    }

    pub fn readMajorMinor(*_): MajorMinor! {
        const v = try _.data.readMajorMinor(_.pos);
        _.pos += 4;
        return v;
    }

    pub fn readOffset16(*_): Offset16! {
        const v = try _.data.readOffset16(_.pos);
        _.pos += 2;
        return v;
    }

    pub fn readOffset24(*_): Offset24! {
        const v = try _.data.readOffset24(_.pos);
        _.pos += 3;
        return v;
    }

    pub fn readOffset32(*_): Offset32! {
        const v = try _.data.readOffset32(_.pos);
        _.pos += 4;
        return v;
    }

    /// Peek a `u16` at the current cursor position without advancing.
    pub fn peekU16(): u16! {
        return _.data.readU16(_.pos);
    }

    /// Peek a `u32` at the current cursor position without advancing.
    pub fn peekU32(): u32! {
        return _.data.readU32(_.pos);
    }

    /// Peek a `MajorMinor` version at the current cursor position without advancing.
    pub fn peekMajorMinor(): MajorMinor! {
        return _.data.readMajorMinor(_.pos);
    }

    /// Peek a `Version16Dot16` at the current cursor position without advancing.
    pub fn peekVersion16Dot16(): Version16Dot16! {
        return _.data.readVersion16Dot16(_.pos);
    }
}

// ============================================================================
// Big-Endian Slice Arrays & Offset Arrays (`read_fonts::array` / `offset_array`)
// ============================================================================

/// Zero-copy view over a big-endian array of `u16` elements inside `FontData`.
pub struct U16Array {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): U16Array! {
        const byteLen = count * 2;
        const sub = try data.readSubData(offset, byteLen);
        return U16Array { data: sub, count: count };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): u16? {
        if (index >= _.count) return null;
        return _.data.readU16(index * 2) catch return null;
    }

    pub fn getChecked(index: usize): u16! {
        if (index >= _.count) return ReadError.OutOfBounds;
        return _.data.readU16(index * 2);
    }

    /// Binary search for `target` assuming ascending sorted order.
    pub fn binarySearch(target: u16): usize? {
        let lo: usize = 0;
        let hi: usize = _.count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const val = _.get(mid) orelse return null;
            if (val == target) {
                return mid;
            } else if (val < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }
}

/// Zero-copy view over a big-endian array of `i16` elements inside `FontData`.
pub struct I16Array {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): I16Array! {
        const byteLen = count * 2;
        const sub = try data.readSubData(offset, byteLen);
        return I16Array { data: sub, count: count };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): i16? {
        if (index >= _.count) return null;
        return _.data.readI16(index * 2) catch return null;
    }
}

/// Zero-copy view over a big-endian array of `u32` elements inside `FontData`.
pub struct U32Array {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): U32Array! {
        const byteLen = count * 4;
        const sub = try data.readSubData(offset, byteLen);
        return U32Array { data: sub, count: count };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn isEmpty(): bool {
        return _.count == 0;
    }

    pub fn get(index: usize): u32? {
        if (index >= _.count) return null;
        return _.data.readU32(index * 4) catch return null;
    }

    pub fn binarySearch(target: u32): usize? {
        let lo: usize = 0;
        let hi: usize = _.count;
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const val = _.get(mid) orelse return null;
            if (val == target) {
                return mid;
            } else if (val < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }
}

/// Zero-copy view over a big-endian array of `GlyphId16` elements.
pub struct GlyphId16Array {
    pub inner: U16Array;

    pub static fn new(data: FontData, offset: usize, count: usize): GlyphId16Array! {
        return GlyphId16Array { inner: try U16Array.new(data, offset, count) };
    }

    pub fn len(): usize {
        return _.inner.len();
    }

    pub fn get(index: usize): GlyphId16? {
        if (v := _.inner.get(index)) {
            return GlyphId16.new(v);
        }
        return null;
    }

    pub fn binarySearch(gid: GlyphId16): usize? {
        return _.inner.binarySearch(gid.raw);
    }
}

/// Zero-copy view over a big-endian array of `Tag` elements.
pub struct TagArray {
    pub data: FontData;
    pub count: usize;

    pub static fn new(data: FontData, offset: usize, count: usize): TagArray! {
        const sub = try data.readSubData(offset, count * 4);
        return TagArray { data: sub, count: count };
    }

    pub fn len(): usize {
        return _.count;
    }

    pub fn get(index: usize): Tag? {
        if (index >= _.count) return null;
        return _.data.readTag(index * 4) catch return null;
    }
}

/// Zero-copy view over an array of `Offset16` values resolved relative to `base`.
pub struct Offset16Array {
    pub base: FontData;
    pub offsets: U16Array;

    pub static fn new(base: FontData, arrayOffset: usize, count: usize): Offset16Array! {
        return Offset16Array {
            base: base,
            offsets: try U16Array.new(base, arrayOffset, count),
        };
    }

    pub fn len(): usize {
        return _.offsets.len();
    }

    pub fn isEmpty(): bool {
        return _.offsets.isEmpty();
    }

    pub fn rawOffset(index: usize): Offset16? {
        if (v := _.offsets.get(index)) {
            return Offset16.new(v);
        }
        return null;
    }

    /// Resolve a non-null offset at `index` into a `FontData` slice.
    pub fn resolve(index: usize): FontData! {
        const raw = try _.offsets.getChecked(index);
        return _.base.resolveOffset16(Offset16.new(raw));
    }

    /// Resolve a nullable offset at `index` into an optional `FontData` slice.
    pub fn resolveNullable(index: usize): FontData?! {
        const raw = try _.offsets.getChecked(index);
        return _.base.resolveNullableOffset16(Offset16.new(raw));
    }
}

/// Zero-copy view over an array of `Offset32` values resolved relative to `base`.
pub struct Offset32Array {
    pub base: FontData;
    pub offsets: U32Array;

    pub static fn new(base: FontData, arrayOffset: usize, count: usize): Offset32Array! {
        return Offset32Array {
            base: base,
            offsets: try U32Array.new(base, arrayOffset, count),
        };
    }

    pub fn len(): usize {
        return _.offsets.len();
    }

    pub fn isEmpty(): bool {
        return _.offsets.isEmpty();
    }

    pub fn rawOffset(index: usize): Offset32? {
        if (v := _.offsets.get(index)) {
            return Offset32.new(v);
        }
        return null;
    }

    pub fn resolve(index: usize): FontData! {
        if (index >= _.offsets.len()) return ReadError.OutOfBounds;
        const raw = _.offsets.get(index) orelse return ReadError.OutOfBounds;
        return _.base.resolveOffset32(Offset32.new(raw));
    }

    pub fn resolveNullable(index: usize): FontData?! {
        if (index >= _.offsets.len()) return ReadError.OutOfBounds;
        const raw = _.offsets.get(index) orelse return ReadError.OutOfBounds;
        return _.base.resolveNullableOffset32(Offset32.new(raw));
    }
}

// ============================================================================
// Checked Arithmetic Helpers
// ============================================================================

/// Checked multiplication for `usize`, returning `ReadError.Overflow` on overflow.
pub fn checkedMulUsize(a: usize, b: usize): usize! {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) {
        return ReadError.Overflow;
    }
    return res[0];
}

/// Checked addition for `usize`, returning `ReadError.Overflow` on overflow.
pub fn checkedAddUsize(a: usize, b: usize): usize! {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) {
        return ReadError.Overflow;
    }
    return res[0];
}

/// Align `offset` upward to a 4-byte boundary (standard SFNT table padding).
pub fn align4(offset: usize): usize {
    return (offset + 3) & ~@as(usize, 3);
}
