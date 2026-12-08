// Glyph name resolution from `post` and `CFF` tables with `gidN` fallback.
//
// Ported from `skrifa::glyph_name` (crates.io/skrifa@0.50.0).

const std = @import("std");
import {
    GlyphId,
    GlyphId16,
} from "../../font-types/src/index.cp";
import {
    FontRef,
    Post,
    Cff,
    Maxp,
} from "../../read-fonts/src/index.cp";

// ============================================================================
// GlyphName
// ============================================================================

/// Source of a resolved glyph name.
pub enum GlyphNameSource: u8 {
    /// Name was read from the `post` table.
    post,
    /// Name was read from the `CFF` charset / string index.
    cff,
    /// Synthesized fallback name (`"gid<N>"`).
    synthesized,
}

/// A resolved glyph name stored either as a borrowed slice or an inline
/// synthesized buffer (e.g. `"gid42"`).
pub struct GlyphName {
    borrowed: ([]const u8)?,
    inlineBuf: [32]u8,
    inlineLen: usize,
    sourceVal: GlyphNameSource,

    /// Creates a `GlyphName` backed by a borrowed byte slice.
    pub static fn fromBorrowed(nameSlice: []const u8, src: GlyphNameSource): GlyphName {
        return GlyphName {
            .borrowed = nameSlice,
            .inlineBuf = std.mem.zeroes([32]u8),
            .inlineLen = 0,
            .sourceVal = src,
        };
    }

    /// Creates a synthesized `"gid<N>"` glyph name.
    pub static fn synthesized(gid: GlyphId): GlyphName {
        let gn = GlyphName {
            .borrowed = null,
            .inlineBuf = std.mem.zeroes([32]u8),
            .inlineLen = 0,
            .sourceVal = .synthesized,
        };
        const written = std.fmt.bufPrint(&gn.inlineBuf, "gid{d}", .{gid.toU32()}) catch &gn.inlineBuf[0..0];
        gn.inlineLen = written.len;
        return gn;
    }

    /// Returns the glyph name as a UTF-8 / ASCII byte slice.
    pub fn asStr(): []const u8 {
        if (b := _.borrowed) {
            return b;
        }
        return _.inlineBuf[0.._.inlineLen];
    }

    /// Returns true if the name was synthesized (`"gidN"`) rather than read
    /// from the font's `post` or `CFF` tables.
    pub fn isSynthesized(): bool {
        return _.sourceVal == .synthesized;
    }

    /// Returns the source of this glyph name.
    pub fn source(): GlyphNameSource {
        return _.sourceVal;
    }

    /// Returns true if the glyph name equals `expected`.
    pub fn eql(expected: []const u8): bool {
        return std.mem.eql(u8, _.asStr(), expected);
    }
}

// ============================================================================
// GlyphNames
// ============================================================================

/// Mapping from `GlyphId` to glyph names using `post` (v1.0/v2.0) or `CFF`
/// charset/string tables, with automatic `"gidN"` synthesis fallback.
pub struct GlyphNames {
    postOpt: Post?,
    cffOpt: Cff?,
    numGlyphsVal: u32,

    /// Creates a new `GlyphNames` lookup table for `font`.
    pub static fn new(font: FontRef): GlyphNames {
        const postOpt: Post? = font.post() catch null;
        const cffOpt: Cff? = font.cff() catch null;
        const count: u32 = @as(u32, font.glyphCount());
        return GlyphNames {
            .postOpt = postOpt,
            .cffOpt = cffOpt,
            .numGlyphsVal = count,
        };
    }

    /// Returns the total number of glyphs in the font (from `maxp`).
    pub fn numGlyphs(): u32 {
        return _.numGlyphsVal;
    }

    /// Returns the name of the given glyph, or `null` if `gid >= numGlyphs`
    /// (when `numGlyphs > 0`).
    ///
    /// Lookup order matches `skrifa::GlyphNames`:
    /// 1. `post` table (version 1.0 or 2.0)
    /// 2. `CFF` table charset + string index (non-CID fonts)
    /// 3. Synthesized `"gid<N>"` fallback
    pub fn get(gid: GlyphId): GlyphName? {
        if (_.numGlyphsVal > 0 and gid.toU32() >= _.numGlyphsVal) {
            return null;
        }
        // 1. Try post table
        if (postTable := _.postOpt) {
            if (nameSlice := postTable.glyphName(gid)) {
                return GlyphName.fromBorrowed(nameSlice, .post);
            }
        }
        // 2. Try CFF table
        if (cffTable := _.cffOpt) {
            const cffRefOpt = cffTable.fontRef(0) catch null;
            if (cffRef := cffRefOpt) {
                if (nameSlice := cffRef.glyphName(gid)) {
                    return GlyphName.fromBorrowed(nameSlice, .cff);
                }
            }
        }
        // 3. Fallback to synthesized "gidN"
        return GlyphName.synthesized(gid);
    }

    /// Convenience lookup taking a raw `u32` glyph ID.
    pub fn getU32(rawGid: u32): GlyphName? {
        return _.get(GlyphId.new(rawGid));
    }

    /// Returns an iterator over all `(GlyphId, GlyphName)` pairs in the font.
    pub fn iter(): GlyphNamesIter {
        return GlyphNamesIter {
            .names = _.*,
            .cur = 0,
        };
    }
}

/// Entry yielded by `GlyphNamesIter`.
pub struct GlyphNamePair {
    glyphId: GlyphId,
    name: GlyphName,
}

/// Iterator over all glyph names in a `GlyphNames` table.
pub struct GlyphNamesIter {
    names: GlyphNames,
    cur: u32,

    pub fn next(*_): GlyphNamePair? {
        if (_.cur >= _.names.numGlyphsVal) return null;
        const gid = GlyphId.new(_.cur);
        _.cur += 1;
        const gn = _.names.get(gid) orelse GlyphName.synthesized(gid);
        return GlyphNamePair {
            .glyphId = gid,
            .name = gn,
        };
    }
}
