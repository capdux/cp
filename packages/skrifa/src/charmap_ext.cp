// Extended `Charmap` utilities: reverse glyph-to-codepoint map, Unicode block
// coverage profiler, and `FontHealthCheck`.

const std = @import("std");
import { GlyphId } from "../../font-types/src/index.cp";
import { FontRef, CmapMapping } from "../../read-fonts/src/index.cp";
import { Charmap } from "./charmap.cp";
import { ScriptId, scriptForCodepoint } from "./outline/autohint/style.cp";

// ============================================================================
// ReverseCharmap — O(1) GlyphId -> Nominal Primary Codepoint Lookup
// ============================================================================

/// Maps each `GlyphId` in a font back to its lowest nominal Unicode codepoint
/// (or `0xFFFF_FFFF` if unmapped).
pub struct ReverseCharmap {
    codepoints: std.ArrayListUnmanaged(u32),
    allocator: std.mem.Allocator,
    mappedCount: usize,

    pub const UNMAPPED: u32 = 0xFFFF_FFFF;

    pub static fn build(allocator: std.mem.Allocator, font: FontRef): ReverseCharmap! {
        const numGlyphs: usize = @as(usize, font.glyphCount());
        let cps = std.ArrayListUnmanaged(u32).empty;
        errdefer cps.deinit(allocator);
        try cps.resize(allocator, numGlyphs);

        let i: usize = 0;
        while (i < numGlyphs) : (i += 1) {
            cps.items[i] = UNMAPPED;
        }

        const cmap = Charmap.new(font);
        let it = cmap.mappings();
        let mapped: usize = 0;
        while (entry := it.next()) {
            const idx: usize = @intCast(entry.glyphId.toU32());
            if (idx >= numGlyphs) continue;
            if (cps.items[idx] == UNMAPPED) {
                cps.items[idx] = entry.codepoint;
                mapped += 1;
            } else if (entry.codepoint < cps.items[idx]) {
                cps.items[idx] = entry.codepoint;
            }
        }

        return ReverseCharmap {
            .codepoints = cps,
            .allocator = allocator,
            .mappedCount = mapped,
        };
    }

    pub fn deinit(*_) {
        _.codepoints.deinit(_.allocator);
    }

    /// Returns the lowest Unicode codepoint mapped to `gid`, or `null` if unmapped.
    pub fn codepointFor(gid: GlyphId): u32? {
        const idx: usize = @intCast(gid.toU32());
        if (idx >= _.codepoints.items.len) return null;
        const cp = _.codepoints.items[idx];
        if (cp == UNMAPPED) return null;
        return cp;
    }

    /// Returns the number of distinct glyphs that have at least one mapped codepoint.
    pub fn mappedGlyphCount(): usize {
        return _.mappedCount;
    }
}

// ============================================================================
// ScriptCoverageProfile — Character Counts Per Script
// ============================================================================

/// Counts how many codepoints in a font's `cmap` belong to each `ScriptId`.
pub struct ScriptCoverageProfile {
    counts: [48]usize,
    totalMapped: usize,

    pub static fn compute(font: FontRef): ScriptCoverageProfile {
        let prof = ScriptCoverageProfile {
            .counts = std.mem.zeroes([48]usize),
            .totalMapped = 0,
        };
        const cmap = Charmap.new(font);
        let it = cmap.mappings();
        while (entry := it.next()) {
            const sc = scriptForCodepoint(entry.codepoint);
            const idx = @intFromEnum(sc);
            if (idx < prof.counts.len) {
                prof.counts[idx] += 1;
            }
            prof.totalMapped += 1;
        }
        return prof;
    }

    pub fn countFor(script: ScriptId): usize {
        const idx = @intFromEnum(script);
        if (idx < _.counts.len) return _.counts[idx];
        return 0;
    }

    /// Returns the dominant `ScriptId` (excluding `.none`) with the highest count.
    pub fn dominantScript(): ScriptId {
        let bestIdx: usize = @intFromEnum(ScriptId.none);
        let bestCount: usize = 0;
        let i: usize = 0;
        while (i < @intFromEnum(ScriptId.none)) : (i += 1) {
            if (_.counts[i] > bestCount) {
                bestCount = _.counts[i];
                bestIdx = i;
            }
        }
        return @enumFromInt(bestIdx);
    }
}

// ============================================================================
// FontHealthReport — Integrity & Readiness Verification
// ============================================================================

/// Diagnostic health report for a `FontRef`.
pub struct FontHealthReport {
    hasHead: bool,
    hasMaxp: bool,
    hasHhea: bool,
    hasHmtx: bool,
    hasCmap: bool,
    hasName: bool,
    hasPost: bool,
    hasOs2: bool,
    hasOutlines: bool,
    validChecksums: usize,
    totalTables: usize,

    pub static fn check(font: FontRef): FontHealthReport {
        const hasGlyf = (font.glyf() catch null) != null and (font.loca() catch null) != null;
        const hasCff = (font.cff() catch null) != null;
        const hasCff2 = (font.cff2() catch null) != null;
        return FontHealthReport {
            .hasHead = (font.head() catch null) != null,
            .hasMaxp = (font.maxp() catch null) != null,
            .hasHhea = (font.hhea() catch null) != null,
            .hasHmtx = (font.hmtx() catch null) != null,
            .hasCmap = (font.cmap() catch null) != null,
            .hasName = (font.name() catch null) != null,
            .hasPost = (font.post() catch null) != null,
            .hasOs2 = (font.os2() catch null) != null,
            .hasOutlines = hasGlyf or hasCff or hasCff2,
            .validChecksums = font.verifyChecksums(),
            .totalTables = font.tableDirectory.numTables(),
        };
    }

    /// Returns true if all required SFNT tables (`head`, `maxp`, `hhea`, `hmtx`, `cmap`)
    /// and at least one outline source are present.
    pub fn isMinimallyValid(): bool {
        return _.hasHead and _.hasMaxp and _.hasHhea and _.hasHmtx and _.hasCmap and _.hasOutlines;
    }
}
