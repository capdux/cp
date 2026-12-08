// Character-to-glyph mapping (`Charmap`, `MappingIndex`, `MapVariant`).
//
// Ported from `skrifa::charmap` (crates.io/skrifa@0.50.0).

const std = @import("std");
import { GlyphId } from "../../font-types/src/index.cp";
import {
    FontRef,
    Cmap,
    CmapSubtable,
    CmapSubtableIter,
    CmapSubtableFormat,
    CmapMapping,
    Cmap14,
    MapVariant,
    BestCmapSubtable,
    UvsCmapSubtable,
    CMAP_PLATFORM_UNICODE,
    CMAP_PLATFORM_WINDOWS,
    WINDOWS_SYMBOL_ENCODING,
} from "../../read-fonts/src/index.cp";

// ============================================================================
// MappingIndex
// ============================================================================

/// Indices into a `cmap` table for the best character-to-glyph mapping
/// subtable and optional Unicode Variation Sequence (format 14) subtable.
///
/// Storing a `MappingIndex` avoids repeatedly scanning `cmap` encoding records
/// when creating multiple `Charmap` instances for the same font.
pub struct MappingIndex {
    /// Index of the best general cmap subtable (format 4, 12, etc.), or `null`.
    bestSubtableIndex: usize?,
    /// True if the selected subtable is a Windows symbol encoding (3, 0).
    isSymbolEncoding: bool,
    /// Index of the Unicode Variation Sequence (format 14) subtable, or `null`.
    uvsSubtableIndex: usize?,

    /// Creates a `MappingIndex` by scanning the `cmap` table of `font`.
    pub static fn new(font: FontRef): MappingIndex {
        const cmapOpt: Cmap? = font.cmap() catch null;
        if (cmapTable := cmapOpt) {
            return MappingIndex.fromCmap(cmapTable);
        }
        return MappingIndex {
            .bestSubtableIndex = null,
            .isSymbolEncoding = false,
            .uvsSubtableIndex = null,
        };
    }

    /// Creates a `MappingIndex` directly from a `Cmap` table.
    pub static fn fromCmap(cmapTable: Cmap): MappingIndex {
        let bestIdx: usize? = null;
        let isSym = false;
        if (best := cmapTable.bestSubtable()) {
            bestIdx = best.recordIndex;
            isSym = best.isSymbol;
        }
        let uvsIdx: usize? = null;
        if (uvs := cmapTable.uvsSubtable()) {
            uvsIdx = uvs.recordIndex;
        }
        return MappingIndex {
            .bestSubtableIndex = bestIdx,
            .isSymbolEncoding = isSym,
            .uvsSubtableIndex = uvsIdx,
        };
    }

    /// Returns true if this mapping uses Windows symbol encoding (platform 3, encoding 0).
    pub fn isSymbol(): bool {
        return _.isSymbolEncoding;
    }

    /// Returns true if a Unicode Variation Sequence (format 14) subtable is present.
    pub fn hasVariantMap(): bool {
        return _.uvsSubtableIndex != null;
    }

    /// Instantiates a `Charmap` using this precomputed index.
    pub fn charmap(font: FontRef): Charmap {
        return Charmap.fromMappingIndex(font, _.*);
    }
}

// ============================================================================
// Charmap
// ============================================================================

/// High-level character-to-glyph mapper for a font.
///
/// Selects the best available `cmap` subtable (preferring full Unicode
/// format 12 over BMP format 4, with symbol encoding fallback) and also
/// supports Unicode Variation Sequences via format 14.
pub struct Charmap {
    cmapOpt: Cmap?,
    subtableOpt: CmapSubtable?,
    uvsOpt: Cmap14?,
    isSymbolEncoding: bool,

    /// Creates a new `Charmap` for `font`.
    pub static fn new(font: FontRef): Charmap {
        const idx = MappingIndex.new(font);
        return Charmap.fromMappingIndex(font, idx);
    }

    /// Creates a `Charmap` from `font` and a precomputed `MappingIndex`.
    pub static fn fromMappingIndex(font: FontRef, index: MappingIndex): Charmap {
        const cmapOpt: Cmap? = font.cmap() catch null;
        const cmapTable = cmapOpt orelse {
            return Charmap {
                .cmapOpt = null,
                .subtableOpt = null,
                .uvsOpt = null,
                .isSymbolEncoding = false,
            };
        };
        let subOpt: CmapSubtable? = null;
        if (bIdx := index.bestSubtableIndex) {
            if (rec := cmapTable.encodingRecord(bIdx)) {
                subOpt = cmapTable.subtable(rec) catch null;
            }
        }
        let uvsOpt: Cmap14? = null;
        if (uIdx := index.uvsSubtableIndex) {
            if (rec := cmapTable.encodingRecord(uIdx)) {
                const sub = cmapTable.subtable(rec) catch null;
                if (s := sub) {
                    if (s.format() == .Format14) {
                        uvsOpt = s.format14;
                    }
                }
            }
        }
        return Charmap {
            .cmapOpt = cmapTable,
            .subtableOpt = subOpt,
            .uvsOpt = uvsOpt,
            .isSymbolEncoding = index.isSymbolEncoding,
        };
    }

    /// Creates a `Charmap` directly from a `Cmap` table.
    pub static fn fromCmap(cmapTable: Cmap): Charmap {
        let subOpt: CmapSubtable? = null;
        let isSym = false;
        if (best := cmapTable.bestSubtable()) {
            subOpt = best.subtable;
            isSym = best.isSymbol;
        }
        let uvsOpt: Cmap14? = null;
        if (uvs := cmapTable.uvsSubtable()) {
            uvsOpt = uvs.subtable;
        }
        return Charmap {
            .cmapOpt = cmapTable,
            .subtableOpt = subOpt,
            .uvsOpt = uvsOpt,
            .isSymbolEncoding = isSym,
        };
    }

    /// Returns true if the active subtable is a Windows symbol encoding.
    pub fn isSymbol(): bool {
        return _.isSymbolEncoding;
    }

    /// Returns true if a valid character-to-glyph subtable was found.
    pub fn hasSubtable(): bool {
        return _.subtableOpt != null;
    }

    /// Returns true if a format 14 variation sequence subtable is available.
    pub fn hasVariantMap(): bool {
        return _.uvsOpt != null;
    }

    /// Maps a Unicode codepoint (`u32`) to a nominal `GlyphId`.
    ///
    /// For Windows symbol fonts, codepoints in `0x0000..=0x00FF` are also
    /// remapped into the `0xF000..=0xF0FF` Private Use Area if the direct
    /// lookup fails (matching HarfBuzz/FreeType/skrifa behavior).
    pub fn map(codepoint: u32): GlyphId? {
        const sub = _.subtableOpt orelse return null;
        if (gid := sub.mapCodepoint(codepoint)) {
            return gid;
        }
        if (_.isSymbolEncoding and codepoint <= 0x00FF) {
            return sub.mapCodepoint(codepoint + 0xF000);
        }
        return null;
    }

    /// Maps a Unicode codepoint (`u32`) and variation selector (`u32`) to a `GlyphId`.
    ///
    /// If the format 14 subtable specifies `UseDefault`, falls back to `map(codepoint)`.
    /// If the variation sequence is not present in format 14, returns `null`.
    pub fn mapVariant(codepoint: u32, selector: u32): GlyphId? {
        const uvs = _.uvsOpt orelse return null;
        const mv = uvs.mapVariant(codepoint, selector) orelse return null;
        if (mv.isUseDefault()) {
            return _.map(codepoint);
        }
        return mv.variantGlyph();
    }

    /// Maps a Unicode codepoint and variation selector, returning the raw `MapVariant`.
    pub fn mapVariantRaw(codepoint: u32, selector: u32): MapVariant? {
        const uvs = _.uvsOpt orelse return null;
        return uvs.mapVariant(codepoint, selector);
    }

    /// Returns an iterator over all `(codepoint, glyphId)` mappings in the active subtable.
    pub fn mappings(): CharmapMappings {
        if (sub := _.subtableOpt) {
            return CharmapMappings {
                .iter = sub.iter(),
                .hasIter = true,
            };
        }
        return CharmapMappings {
            .iter = undefined,
            .hasIter = false,
        };
    }

    /// Counts the total number of mapped codepoints in the active subtable.
    pub fn mappingCount(): usize {
        let it = _.mappings();
        let n: usize = 0;
        while (it.next() != null) {
            n += 1;
        }
        return n;
    }

    /// Collects all mapped codepoints that map to `targetGid` into `out`.
    /// Returns the number of codepoints written.
    pub fn codepointsForGlyph(targetGid: GlyphId, out: *[]u32): usize {
        let it = _.mappings();
        let written: usize = 0;
        while (entry := it.next()) {
            if (entry.glyphId.eql(targetGid)) {
                if (written < out.*.len) {
                    out.*[written] = entry.codepoint;
                    written += 1;
                } else {
                    break;
                }
            }
        }
        return written;
    }
}

// ============================================================================
// CharmapMappings
// ============================================================================

/// Iterator over `(codepoint, glyphId)` pairs yielded by `Charmap.mappings()`.
pub struct CharmapMappings {
    iter: CmapSubtableIter,
    hasIter: bool,

    /// Returns the next `CmapMapping`, or `null` when exhausted.
    pub fn next(*_): CmapMapping? {
        if (!_.hasIter) return null;
        return _.iter.next();
    }
}
