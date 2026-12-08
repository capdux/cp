// SFNT / TrueType Collection (TTC) container parser, `TableDirectory`,
// `FileRef`, `CollectionRef`, `FontRef`, and `TableProvider` methods.
//
// Ported from `read_fonts::{table_ref, table_provider, lib}` and
// `generated/font.rs` (crates.io/read-fonts@0.47.0).

const std = @import("std");
import {
    FontData,
    Cursor,
    ReadError,
    TAG_HEAD,
    TAG_HHEA,
    TAG_HMTX,
    TAG_VHEA,
    TAG_VMTX,
    TAG_MAXP,
    TAG_NAME,
    TAG_OS2,
    TAG_POST,
    TAG_CMAP,
    TAG_LOCA,
    TAG_GLYF,
    TAG_GVAR,
    TAG_FVAR,
    TAG_AVAR,
    TAG_HVAR,
    TAG_VVAR,
    TAG_MVAR,
    TAG_CVAR,
    TAG_STAT,
    TAG_GDEF,
    TAG_GPOS,
    TAG_GSUB,
    TAG_BASE,
    TAG_JSTF,
    TAG_MATH,
    TAG_COLR,
    TAG_CPAL,
    TAG_SBIX,
    TAG_CBDT,
    TAG_CBLC,
    TAG_EBDT,
    TAG_EBLC,
    TAG_SVG,
    TAG_VORG,
    TAG_META,
    TAG_FEAT,
    TAG_MORT,
    TAG_MORX,
    TAG_KERN,
    TAG_KERX,
    TAG_ANKR,
    TAG_LTAG,
    TAG_TRAK,
    TAG_GASP,
    TAG_HDMX,
    TAG_LTSH,
    TAG_PCLT,
    TAG_VDMX,
    TAG_DSIG,
    TAG_IFT,
    TAG_IFTX,
    TAG_VARC,
    TAG_CFF,
    TAG_CFF2,
    TAG_FPGM,
    TAG_PREP,
    TAG_CVT,
} from "./font_data.cp";
import {
    Tag,
    TTC_HEADER_TAG,
    TT_SFNT_VERSION,
    TRUE_SFNT_VERSION,
    CFF_SFNT_VERSION,
    MajorMinor,
    Version16Dot16,
} from "../../font-types/src/index.cp";
import { Head, Maxp, Gasp, Hdmx, Ltsh, Pclt, Vdmx, Dsig } from "./tables/head_maxp.cp";
import { Hhea, Hmtx, Vhea, Vmtx, Vorg, Cvar } from "./tables/metrics_tables.cp";
import { Name, Post } from "./tables/name_post.cp";
import { Os2 } from "./tables/os2.cp";
import { Cmap } from "./tables/cmap.cp";
import { Loca, Glyf } from "./tables/loca_glyf.cp";
import { Fvar, Avar, Stat } from "./tables/fvar_avar_stat.cp";
import { Gvar, Hvar, Vvar, Mvar } from "./tables/gvar_hvar_vvar_mvar.cp";
import { Gdef } from "./tables/gdef.cp";
import { Gsub } from "./tables/gsub.cp";
import { Gpos } from "./tables/gpos.cp";
import { Base, Jstf, MathTable } from "./tables/base_jstf_math.cp";
import { Colr, Cpal } from "./tables/colr_cpal.cp";
import { Sbix, Cblc, Cbdt, Eblc, Ebdt, Svg, Meta } from "./tables/bitmap_svg.cp";
import { Kern, Kerx, Ankr, Feat, Ltag, Trak, Mort, Morx } from "./tables/aat_kern_morx.cp";
import { Ift, Varc } from "./tables/ift_varc.cp";
import { Cff, Cff2 } from "./ps/cff_tables.cp";

// ============================================================================
// Constants
// ============================================================================

/// Apple 'typ1' SFNT version tag (0x74797031).
pub const TYP1_SFNT_VERSION: u32 = 0x7479_7031;

/// Byte length of the SFNT offset table header (`sfntVersion` + 4 u16s).
pub const TABLE_DIRECTORY_HEADER_LEN: usize = 12;

/// Byte length of each `TableRecord` entry in a `TableDirectory`.
pub const TABLE_RECORD_LEN: usize = 16;

/// Minimum byte length of a TrueType Collection (`ttcf`) header (version 1.0).
pub const TTC_HEADER_V1_MIN_LEN: usize = 12;

/// Minimum byte length of a TrueType Collection (`ttcf`) header (version 2.0).
pub const TTC_HEADER_V2_MIN_LEN: usize = 24;

// ============================================================================
// TableRecord — Single Entry in SFNT Table Directory
// ============================================================================

/// A 16-byte record in an SFNT `TableDirectory` describing one font table.
pub struct TableRecord {
    pub tag: Tag;
    pub checksum: u32;
    pub offset: u32;
    pub length: u32;

    pub static fn read(data: FontData, byteOffset: usize): TableRecord! {
        const tag = try data.readTag(byteOffset);
        const checksum = try data.readU32(byteOffset + 4);
        const offset = try data.readU32(byteOffset + 8);
        const length = try data.readU32(byteOffset + 12);
        return TableRecord {
            tag: tag,
            checksum: checksum,
            offset: offset,
            length: length,
        };
    }

    /// End offset (`offset + length`) checked for overflow.
    pub fn endOffset(): usize! {
        const start: usize = @as(usize, _.offset);
        const len: usize = @as(usize, _.length);
        const sum = @addWithOverflow(start, len);
        if (sum[1] != 0) return ReadError.Overflow;
        return sum[0];
    }

    /// Slice the raw table bytes from the enclosing font buffer.
    pub fn sliceFrom(fontData: FontData): FontData! {
        const start: usize = @as(usize, _.offset);
        const len: usize = @as(usize, _.length);
        return fontData.readSubData(start, len);
    }

    pub fn eql(other: TableRecord): bool {
        return _.tag.eql(other.tag) &&
            _.checksum == other.checksum &&
            _.offset == other.offset &&
            _.length == other.length;
    }
}

// ============================================================================
// TableDirectory — SFNT Offset Table & Sorted Table Record Array
// ============================================================================

/// The top-level SFNT offset table and array of `TableRecord`s.
///
/// Mirrors `read_fonts::TableDirectory<'a>`.
pub struct TableDirectory {
    pub data: FontData;
    pub sfntVersion: u32;
    pub numTables: u16;
    pub searchRange: u16;
    pub entrySelector: u16;
    pub rangeShift: u16;

    /// Parse a `TableDirectory` starting at offset 0 of `data`.
    pub static fn read(data: FontData): TableDirectory! {
        if (data.len() < TABLE_DIRECTORY_HEADER_LEN) {
            return ReadError.OutOfBounds;
        }
        const sfntVersion = try data.readU32(0);
        if (!isValidSfntVersion(sfntVersion)) {
            return ReadError.InvalidSfnt;
        }
        const numTables = try data.readU16(4);
        const searchRange = try data.readU16(6);
        const entrySelector = try data.readU16(8);
        const rangeShift = try data.readU16(10);

        const recordsBytes = @as(usize, numTables) * TABLE_RECORD_LEN;
        if (TABLE_DIRECTORY_HEADER_LEN + recordsBytes > data.len()) {
            return ReadError.OutOfBounds;
        }

        return TableDirectory {
            data: data,
            sfntVersion: sfntVersion,
            numTables: numTables,
            searchRange: searchRange,
            entrySelector: entrySelector,
            rangeShift: rangeShift,
        };
    }

    /// Number of table records in this directory.
    pub fn tableCount(): usize {
        return @as(usize, _.numTables);
    }

    /// Returns `true` if the SFNT version indicates TrueType outlines (`0x00010000` or `true`).
    pub fn isTrueType(): bool {
        return _.sfntVersion == TT_SFNT_VERSION || _.sfntVersion == TRUE_SFNT_VERSION;
    }

    /// Returns `true` if the SFNT version indicates OpenType CFF/CFF2 outlines (`OTTO`).
    pub fn isOpenTypeCff(): bool {
        return _.sfntVersion == CFF_SFNT_VERSION;
    }

    /// Read the `index`-th `TableRecord`, or `null` if out of range.
    pub fn recordAt(index: usize): TableRecord? {
        if (index >= @as(usize, _.numTables)) return null;
        const off = TABLE_DIRECTORY_HEADER_LEN + index * TABLE_RECORD_LEN;
        return TableRecord.read(_.data, off) catch return null;
    }

    /// Binary search for a table record matching `tag` (falls back to linear scan
    /// if the font's table directory is not strictly sorted by tag).
    pub fn tableRecord(tag: Tag): TableRecord? {
        const target = tag.toU32();
        let lo: usize = 0;
        let hi: usize = @as(usize, _.numTables);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const rec = _.recordAt(mid) orelse break;
            const cur = rec.tag.toU32();
            if (cur == target) {
                return rec;
            } else if (cur < target) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        // Fallback linear scan for non-conformant fonts with unsorted directories.
        let i: usize = 0;
        const n = @as(usize, _.numTables);
        while (i < n) {
            if (rec := _.recordAt(i)) {
                if (rec.tag.toU32() == target) {
                    return rec;
                }
            }
            i += 1;
        }
        return null;
    }

    /// Returns `true` if a table with `tag` exists in the directory.
    pub fn contains(tag: Tag): bool {
        return _.tableRecord(tag) != null;
    }

    /// Iterator over all `TableRecord`s in this directory.
    pub fn iter(): TableRecordIter {
        return TableRecordIter {
            dir: _,
            index: 0,
        };
    }
}

/// Forward iterator over `TableRecord`s in a `TableDirectory`.
pub struct TableRecordIter {
    pub dir: TableDirectory;
    pub index: usize;

    pub fn next(*_): TableRecord? {
        if (_.index >= _.dir.tableCount()) return null;
        const rec = _.dir.recordAt(_.index);
        _.index += 1;
        return rec;
    }
}

/// Check whether a 32-bit `sfntVersion` is a recognized OpenType/TrueType header.
pub fn isValidSfntVersion(version: u32): bool {
    return version == TT_SFNT_VERSION ||
        version == CFF_SFNT_VERSION ||
        version == TRUE_SFNT_VERSION ||
        version == TYP1_SFNT_VERSION;
}

// ============================================================================
// TtcHeader — TrueType / OpenType Font Collection Header
// ============================================================================

/// Header of a TrueType/OpenType Font Collection (`.ttc` / `.otc`).
///
/// Mirrors `read_fonts::TtcHeader<'a>`.
pub struct TtcHeader {
    pub data: FontData;
    pub version: MajorMinor;
    pub numFonts: u32;
    pub dsigTag: u32;
    pub dsigLength: u32;
    pub dsigOffset: u32;

    pub static fn read(data: FontData): TtcHeader! {
        if (data.len() < TTC_HEADER_V1_MIN_LEN) {
            return ReadError.OutOfBounds;
        }
        const ttcTag = try data.readTag(0);
        if (!ttcTag.eql(TTC_HEADER_TAG)) {
            return ReadError.InvalidTtc;
        }
        const version = try data.readMajorMinor(4);
        if (version.major != 1 && version.major != 2) {
            return ReadError.InvalidVersion;
        }
        const numFonts = try data.readU32(8);
        const offsetsBytes = @as(usize, numFonts) * 4;
        if (12 + offsetsBytes > data.len()) {
            return ReadError.OutOfBounds;
        }

        let dsigTag: u32 = 0;
        let dsigLength: u32 = 0;
        let dsigOffset: u32 = 0;
        if (version.major == 2) {
            const dsigPos = 12 + offsetsBytes;
            if (dsigPos + 12 <= data.len()) {
                dsigTag = try data.readU32(dsigPos);
                dsigLength = try data.readU32(dsigPos + 4);
                dsigOffset = try data.readU32(dsigPos + 8);
            }
        }

        return TtcHeader {
            data: data,
            version: version,
            numFonts: numFonts,
            dsigTag: dsigTag,
            dsigLength: dsigLength,
            dsigOffset: dsigOffset,
        };
    }

    /// Read the byte offset of the `index`-th font's `TableDirectory`.
    pub fn tableDirectoryOffset(index: u32): u32! {
        if (index >= _.numFonts) {
            return ReadError.InvalidCollectionIndex;
        }
        return _.data.readU32(12 + @as(usize, index) * 4);
    }

    pub fn hasDsig(): bool {
        return _.version.major >= 2 && _.dsigTag == TAG_DSIG.toU32() && _.dsigLength > 0;
    }
}

// ============================================================================
// CollectionRef & FileRef — Top-Level Font File Dispatcher
// ============================================================================

/// Reference to a TrueType/OpenType font collection (`.ttc` / `.otc`).
pub struct CollectionRef {
    pub data: FontData;
    pub header: TtcHeader;

    pub static fn new(bytes: []const u8): CollectionRef! {
        const data = FontData.new(bytes);
        const header = try TtcHeader.read(data);
        return CollectionRef { data: data, header: header };
    }

    pub fn len(): u32 {
        return _.header.numFonts;
    }

    pub fn isEmpty(): bool {
        return _.header.numFonts == 0;
    }

    /// Resolve the `index`-th font in the collection as a `FontRef`.
    pub fn get(index: u32): FontRef! {
        const dirOffset = try _.header.tableDirectoryOffset(index);
        const dirSlice = try _.data.splitOffChecked(@as(usize, dirOffset));
        const dir = try TableDirectory.read(dirSlice);
        return FontRef {
            data: _.data,
            tableDirectory: dir,
        };
    }
}

/// Discriminant for `FileRef` (either a single SFNT font or a TTC collection).
pub enum FileRefKind {
    Font,
    Collection,
}

/// A parsed font file that is either a single SFNT font or a TTC collection.
///
/// Mirrors `read_fonts::FileRef<'a>`.
pub struct FileRef {
    pub kind: FileRefKind;
    pub data: FontData;
    pub fontCount: u32;

    pub static fn new(bytes: []const u8): FileRef! {
        const data = FontData.new(bytes);
        if (data.len() < 4) {
            return ReadError.OutOfBounds;
        }
        const tag = try data.readTag(0);
        if (tag.eql(TTC_HEADER_TAG)) {
            const header = try TtcHeader.read(data);
            return FileRef {
                kind: FileRefKind.Collection,
                data: data,
                fontCount: header.numFonts,
            };
        }
        // Validate single SFNT directory.
        * = try TableDirectory.read(data);
        return FileRef {
            kind: FileRefKind.Font,
            data: data,
            fontCount: 1,
        };
    }

    pub fn isCollection(): bool {
        return _.kind == FileRefKind.Collection;
    }

    pub fn len(): u32 {
        return _.fontCount;
    }

    /// Retrieve the `index`-th font (for single fonts, `index` must be 0).
    pub fn fontAt(index: u32): FontRef! {
        if (_.kind == FileRefKind.Collection) {
            const col = try CollectionRef.new(_.data.asBytes());
            return col.get(index);
        }
        if (index != 0) {
            return ReadError.InvalidCollectionIndex;
        }
        return FontRef.new(_.data.asBytes());
    }
}

// ============================================================================
// FontRef — Primary Zero-Copy Entry Point & Full `TableProvider`
// ============================================================================

/// Zero-copy reference to an OpenType/TrueType font and all of its tables.
///
/// Mirrors `read_fonts::FontRef<'a>` + `read_fonts::TableProvider<'a>`.
/// Every table accessor locates the table in `tableDirectory`, slices its bytes
/// from `data`, and parses the strongly-typed table reader on demand.
pub struct FontRef {
    pub data: FontData;
    pub tableDirectory: TableDirectory;

    /// Parse a single SFNT font (`.ttf` / `.otf`) from raw bytes.
    pub static fn new(bytes: []const u8): FontRef! {
        const data = FontData.new(bytes);
        const dir = try TableDirectory.read(data);
        return FontRef {
            data: data,
            tableDirectory: dir,
        };
    }

    /// Parse either a single SFNT font (`index == 0`) or the `index`-th font
    /// inside a TrueType Collection (`.ttc` / `.otc`).
    pub static fn fromIndex(bytes: []const u8, index: u32): FontRef! {
        const file = try FileRef.new(bytes);
        return file.fontAt(index);
    }

    /// Raw underlying font file bytes.
    pub fn rawData(): FontData {
        return _.data;
    }

    /// Look up raw `FontData` for `tag`, returning `null` if absent or out of bounds.
    pub fn tableData(tag: Tag): FontData? {
        if (rec := _.tableDirectory.tableRecord(tag)) {
            return rec.sliceFrom(_.data) catch return null;
        }
        return null;
    }

    /// Look up raw `FontData` for `tag`, returning `ReadError.TableIsMissing` if absent.
    pub fn expectTableData(tag: Tag): FontData! {
        if (rec := _.tableDirectory.tableRecord(tag)) {
            return rec.sliceFrom(_.data);
        }
        return ReadError.TableIsMissing;
    }

    /// Returns `true` if the font contains a table with `tag`.
    pub fn hasTable(tag: Tag): bool {
        return _.tableDirectory.contains(tag);
    }

    /// Number of tables in this font.
    pub fn tableCount(): usize {
        return _.tableDirectory.tableCount();
    }

    /// Returns `true` if this font has variable font tables (`fvar`).
    pub fn isVariable(): bool {
        return _.hasTable(TAG_FVAR);
    }

    /// Returns `true` if this font has TrueType outlines (`glyf` + `loca`).
    pub fn hasTrueTypeOutlines(): bool {
        return _.hasTable(TAG_GLYF) && _.hasTable(TAG_LOCA);
    }

    /// Returns `true` if this font has CFF or CFF2 outlines.
    pub fn hasCffOutlines(): bool {
        return _.hasTable(TAG_CFF) || _.hasTable(TAG_CFF2);
    }

    /// Returns `true` if this font has color glyph tables (`COLR`/`CPAL`, `sbix`, `CBDT`, or `SVG `).
    pub fn isColorFont(): bool {
        return (_.hasTable(TAG_COLR) && _.hasTable(TAG_CPAL)) ||
            _.hasTable(TAG_SBIX) ||
            (_.hasTable(TAG_CBLC) && _.hasTable(TAG_CBDT)) ||
            _.hasTable(TAG_SVG);
    }

    // ------------------------------------------------------------------------
    // Core Metrics & Metadata Tables
    // ------------------------------------------------------------------------

    pub fn head(): Head! {
        return Head.read(try _.expectTableData(TAG_HEAD));
    }

    pub fn maxp(): Maxp! {
        return Maxp.read(try _.expectTableData(TAG_MAXP));
    }

    pub fn hhea(): Hhea! {
        return Hhea.read(try _.expectTableData(TAG_HHEA));
    }

    pub fn hmtx(): Hmtx! {
        const h = try _.hhea();
        return Hmtx.read(try _.expectTableData(TAG_HMTX), h.numberOfHMetrics());
    }

    pub fn vhea(): Vhea! {
        return Vhea.read(try _.expectTableData(TAG_VHEA));
    }

    pub fn vmtx(): Vmtx! {
        const v = try _.vhea();
        return Vmtx.read(try _.expectTableData(TAG_VMTX), v.numberOfLongVerMetrics());
    }

    pub fn vorg(): Vorg! {
        return Vorg.read(try _.expectTableData(TAG_VORG));
    }

    pub fn cvar(): Cvar! {
        return Cvar.read(try _.expectTableData(TAG_CVAR));
    }

    pub fn name(): Name! {
        return Name.read(try _.expectTableData(TAG_NAME));
    }

    pub fn post(): Post! {
        return Post.read(try _.expectTableData(TAG_POST));
    }

    pub fn os2(): Os2! {
        return Os2.read(try _.expectTableData(TAG_OS2));
    }

    pub fn cmap(): Cmap! {
        return Cmap.read(try _.expectTableData(TAG_CMAP));
    }

    pub fn gasp(): Gasp! {
        return Gasp.read(try _.expectTableData(TAG_GASP));
    }

    pub fn hdmx(): Hdmx! {
        const m = try _.maxp();
        return Hdmx.read(try _.expectTableData(TAG_HDMX), m.numGlyphs());
    }

    pub fn ltsh(): Ltsh! {
        return Ltsh.read(try _.expectTableData(TAG_LTSH));
    }

    pub fn pclt(): Pclt! {
        return Pclt.read(try _.expectTableData(TAG_PCLT));
    }

    pub fn vdmx(): Vdmx! {
        return Vdmx.read(try _.expectTableData(TAG_VDMX));
    }

    pub fn dsig(): Dsig! {
        return Dsig.read(try _.expectTableData(TAG_DSIG));
    }

    // ------------------------------------------------------------------------
    // TrueType Outlines & Hinting Programs
    // ------------------------------------------------------------------------

    pub fn loca(): Loca! {
        const h = try _.head();
        return Loca.read(try _.expectTableData(TAG_LOCA), h.indexToLocFormatRaw() == 1);
    }

    pub fn glyf(): Glyf! {
        return Glyf.read(try _.expectTableData(TAG_GLYF));
    }

    pub fn fpgm(): FontData! {
        return _.expectTableData(TAG_FPGM);
    }

    pub fn prep(): FontData! {
        return _.expectTableData(TAG_PREP);
    }

    pub fn cvt(): FontData! {
        return _.expectTableData(TAG_CVT);
    }

    // ------------------------------------------------------------------------
    // Variable Font Tables
    // ------------------------------------------------------------------------

    pub fn fvar(): Fvar! {
        return Fvar.read(try _.expectTableData(TAG_FVAR));
    }

    pub fn avar(): Avar! {
        return Avar.read(try _.expectTableData(TAG_AVAR));
    }

    pub fn stat(): Stat! {
        return Stat.read(try _.expectTableData(TAG_STAT));
    }

    pub fn gvar(): Gvar! {
        return Gvar.read(try _.expectTableData(TAG_GVAR));
    }

    pub fn hvar(): Hvar! {
        return Hvar.read(try _.expectTableData(TAG_HVAR));
    }

    pub fn vvar(): Vvar! {
        return Vvar.read(try _.expectTableData(TAG_VVAR));
    }

    pub fn mvar(): Mvar! {
        return Mvar.read(try _.expectTableData(TAG_MVAR));
    }

    // ------------------------------------------------------------------------
    // OpenType Layout Tables
    // ------------------------------------------------------------------------

    pub fn gdef(): Gdef! {
        return Gdef.read(try _.expectTableData(TAG_GDEF));
    }

    pub fn gsub(): Gsub! {
        return Gsub.read(try _.expectTableData(TAG_GSUB));
    }

    pub fn gpos(): Gpos! {
        return Gpos.read(try _.expectTableData(TAG_GPOS));
    }

    pub fn base(): Base! {
        return Base.read(try _.expectTableData(TAG_BASE));
    }

    pub fn jstf(): Jstf! {
        return Jstf.read(try _.expectTableData(TAG_JSTF));
    }

    pub fn math(): MathTable! {
        return MathTable.read(try _.expectTableData(TAG_MATH));
    }

    // ------------------------------------------------------------------------
    // Color, Bitmap, SVG & Metadata Tables
    // ------------------------------------------------------------------------

    pub fn colr(): Colr! {
        return Colr.read(try _.expectTableData(TAG_COLR));
    }

    pub fn cpal(): Cpal! {
        return Cpal.read(try _.expectTableData(TAG_CPAL));
    }

    pub fn sbix(): Sbix! {
        const m = try _.maxp();
        return Sbix.read(try _.expectTableData(TAG_SBIX), m.numGlyphs());
    }

    pub fn cblc(): Cblc! {
        return Cblc.read(try _.expectTableData(TAG_CBLC));
    }

    pub fn cbdt(): Cbdt! {
        return Cbdt.read(try _.expectTableData(TAG_CBDT));
    }

    pub fn eblc(): Eblc! {
        return Eblc.read(try _.expectTableData(TAG_EBLC));
    }

    pub fn ebdt(): Ebdt! {
        return Ebdt.read(try _.expectTableData(TAG_EBDT));
    }

    pub fn svg(): Svg! {
        return Svg.read(try _.expectTableData(TAG_SVG));
    }

    pub fn meta(): Meta! {
        return Meta.read(try _.expectTableData(TAG_META));
    }

    // ------------------------------------------------------------------------
    // Apple Advanced Typography (AAT) Tables
    // ------------------------------------------------------------------------

    pub fn kern(): Kern! {
        return Kern.read(try _.expectTableData(TAG_KERN));
    }

    pub fn kerx(): Kerx! {
        return Kerx.read(try _.expectTableData(TAG_KERX));
    }

    pub fn ankr(): Ankr! {
        return Ankr.read(try _.expectTableData(TAG_ANKR));
    }

    pub fn feat(): Feat! {
        return Feat.read(try _.expectTableData(TAG_FEAT));
    }

    pub fn ltag(): Ltag! {
        return Ltag.read(try _.expectTableData(TAG_LTAG));
    }

    pub fn trak(): Trak! {
        return Trak.read(try _.expectTableData(TAG_TRAK));
    }

    pub fn mort(): Mort! {
        return Mort.read(try _.expectTableData(TAG_MORT));
    }

    pub fn morx(): Morx! {
        return Morx.read(try _.expectTableData(TAG_MORX));
    }

    // ------------------------------------------------------------------------
    // Incremental Font Transfer (IFT) & Variable Composites (VARC)
    // ------------------------------------------------------------------------

    pub fn ift(): Ift! {
        return Ift.read(try _.expectTableData(TAG_IFT));
    }

    pub fn iftx(): Ift! {
        return Ift.read(try _.expectTableData(TAG_IFTX));
    }

    pub fn varc(): Varc! {
        return Varc.read(try _.expectTableData(TAG_VARC));
    }

    // ------------------------------------------------------------------------
    // PostScript Outlines (CFF / CFF2)
    // ------------------------------------------------------------------------

    pub fn cff(): Cff! {
        return Cff.read(try _.expectTableData(TAG_CFF));
    }

    pub fn cff2(): Cff2! {
        return Cff2.read(try _.expectTableData(TAG_CFF2));
    }

    // ------------------------------------------------------------------------
    // Convenience Summary Helpers
    // ------------------------------------------------------------------------

    /// Return `maxp.numGlyphs` or `0` if `maxp` is missing/malformed.
    pub fn glyphCount(): u16 {
        const m = _.maxp() catch return 0;
        return m.numGlyphs();
    }

    /// Return `head.unitsPerEm` or `0` if `head` is missing/malformed.
    pub fn unitsPerEm(): u16 {
        const h = _.head() catch return 0;
        return h.unitsPerEm();
    }

    /// Verify table checksums for all tables except `head` (which uses the
    /// `checkSumAdjustment` zeroing rule). Returns number of tables checked.
    pub fn verifyChecksums(): usize {
        let valid: usize = 0;
        let it = _.tableDirectory.iter();
        while (rec := it.next()) {
            if (rec.tag.eql(TAG_HEAD)) {
                valid += 1;
                continue;
            }
            const sub = rec.sliceFrom(_.data) catch continue;
            if (sub.computeChecksum() == rec.checksum) {
                valid += 1;
            }
        }
        return valid;
    }
}
