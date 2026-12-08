// OpenType Layout GSUB/GPOS Glyph & Lookup Closure Engine.
//
// Computes the transitive closure of glyph IDs and lookup indices reachable
// under a set of active OpenType scripts, language systems, features, and
// variation coordinates. Used by font subsetting, incremental font transfer
// (IFT), and shaping-time feature analysis.
//
// Ported from `read_fonts::tables::{layout::closure, gsub::closure, gpos::closure}`
// (crates.io/read-fonts@0.47.0).

const std = @import("std");
import { Tag, F2Dot14, Fixed, GlyphId16, Offset16, Offset32 } from "../../../font-types/src/index.cp";
import { FontData, ReadError, Limits, U16Array, GlyphId16Array } from "../font_data.cp";
import { IntSet, BitSetIter, U32Range } from "../collections/int_set.cp";
import {
    NO_REQUIRED_FEATURE, SCRIPT_DFLT, LookupFlag, ScriptRecord, ScriptList, LangSysRecord,
    Script, LangSys, FeatureRecord, FeatureList, Feature, LookupHeader, LookupList, RangeRecord,
    CoverageFormat, CoverageFormat1, CoverageFormat2, CoverageTable, ClassRangeRecord,
    ClassDefFormat, ClassDefFormat1, ClassDefFormat2, ClassDef, SequenceLookupRecord,
    SequenceLookupRecordArray, ConditionFormat, ConditionFormat1, ConditionFormat2,
    ConditionFormat3, ConditionFormat4, ConditionFormat5, Condition, ConditionSet,
    FeatureTableSubstitutionRecord, FeatureTableSubstitution, FeatureVariationRecord,
    FeatureVariations, ContextFormat,
} from "./layout_common.cp";
import {
    GsubLookupType, gsubLookupTypeFromU16, SingleSubstFormat, SingleSubstFormat1,
    SingleSubstFormat2, SingleSubst, Sequence, MultipleSubst, AlternateSet, AlternateSubst,
    Ligature, LigatureSet, LigatureSubst, SubstSequenceRule, SubstSequenceRuleSet,
    SubstClassSequenceRule, SubstClassSequenceRuleSet, ContextSubstFormat1, ContextSubstFormat2,
    ContextSubstFormat3, ContextSubst, ChainedSubstRule, ChainedSubstRuleSet,
    ChainedSubstClassRule, ChainedSubstClassRuleSet, ChainedContextSubstFormat1,
    ChainedContextSubstFormat2, ChainedContextSubstFormat3, ChainedContextSubst, ExtensionSubst,
    ReverseChainSingleSubst, ResolvedGsubSubtable, Gsub,
} from "./gsub.cp";
import {
    GposLookupType, gposLookupTypeFromU16, SinglePosFormat, SinglePosFormat1, SinglePosFormat2,
    SinglePos, PairPosFormat, PairValueRecord, PairSet, PairPosFormat1, PairPosFormat2, PairPos,
    CursivePos, MarkBasePos, MarkLigPos, MarkMarkPos, PosSequenceRule, PosSequenceRuleSet,
    PosClassSequenceRule, PosClassSequenceRuleSet, ContextPosFormat1, ContextPosFormat2,
    ContextPosFormat3, ContextPos, ChainedPosRule, ChainedPosRuleSet, ChainedPosClassRule,
    ChainedPosClassRuleSet, ChainedContextPosFormat1, ChainedContextPosFormat2,
    ChainedContextPosFormat3, ChainedContextPos, ExtensionPos, ResolvedGposSubtable, Gpos,
} from "./gpos.cp";
import { Gdef, GlyphClassDef } from "./gdef.cp";
import { ItemVariationStore, DeltaSetIndex } from "./variations.cp";

// ============================================================================
// Closure Limits, Errors, Filter, and Diagnostics
// ============================================================================

/// Safety bounds enforced during OpenType Layout closure to guard against
/// pathological or cyclic lookup graphs.
pub struct ClosureLimits {
    /// Maximum nested contextual lookup recursion depth (matches OpenType/HarfBuzz).
    pub const MAX_LOOKUP_DEPTH: usize = Limits.MAX_LOOKUP_DEPTH;
    /// Maximum fixed-point outer iterations for GSUB glyph closure.
    pub const MAX_CLOSURE_ITERATIONS: usize = 64;
    /// Maximum recursion depth for nested Condition Format 3/4/5 trees.
    pub const MAX_CONDITION_DEPTH: usize = Limits.MAX_NESTING_LEVEL;
    /// Maximum total lookup visits in a single closure run.
    pub const MAX_LOOKUP_VISITS: usize = 65536;
}

/// Errors that can occur during layout closure computation.
pub err ClosureError {
    /// Contextual lookup nesting exceeded `Limits.MAX_LOOKUP_DEPTH`.
    NestingLimitExceeded,
    /// GSUB fixed-point loop exceeded `MAX_CLOSURE_ITERATIONS`.
    IterationLimitExceeded,
    /// Referenced lookup index was out of range of the `LookupList`.
    InvalidLookupIndex,
    /// Memory allocation failed while growing glyph or lookup sets.
    OutOfMemory,
    /// Underlying binary layout table failed validation.
    InvalidTable,
}

/// Feature selection and variation filter for `collectFeatures` / `collectLookups`.
pub struct FeatureFilter {
    /// Script tags to match. Empty slice selects all scripts in `ScriptList`.
    pub scriptTags: []const Tag;
    /// Language system tags to match. Empty slice selects default + all LangSys.
    pub langSysTags: []const Tag;
    /// Feature tags to keep. Ignored when `includeAllFeatures` is `true`.
    pub featureTags: []const Tag;
    /// When `true`, all features referenced by matched LangSys tables are selected.
    pub includeAllFeatures: bool;
    /// When `true`, `LangSys.requiredFeatureIndex` is always included regardless of `featureTags`.
    pub includeRequiredFeatures: bool;
    /// When `true`, fall back to `DFLT` script if none of `scriptTags` match.
    pub fallbackToDefaultScript: bool;
    /// Normalized variation coordinates used to evaluate `FeatureVariations`.
    pub variationCoords: []const F2Dot14;
    /// When `true`, collect lookups from ALL `FeatureVariations` records (conservative subsetting).
    pub collectAllVariations: bool;

    /// Filter that selects all scripts, all language systems, and all features.
    pub static fn all(): FeatureFilter {
        const emptyTags: [0]Tag = [];
        const emptyCoords: [0]F2Dot14 = [];
        return FeatureFilter {
            scriptTags: &emptyTags,
            langSysTags: &emptyTags,
            featureTags: &emptyTags,
            includeAllFeatures: true,
            includeRequiredFeatures: true,
            fallbackToDefaultScript: true,
            variationCoords: &emptyCoords,
            collectAllVariations: true,
        };
    }

    /// Filter that selects only features matching `tags` across all scripts and languages.
    pub static fn forFeatures(tags: []const Tag): FeatureFilter {
        const emptyTags: [0]Tag = [];
        const emptyCoords: [0]F2Dot14 = [];
        return FeatureFilter {
            scriptTags: &emptyTags,
            langSysTags: &emptyTags,
            featureTags: tags,
            includeAllFeatures: false,
            includeRequiredFeatures: true,
            fallbackToDefaultScript: true,
            variationCoords: &emptyCoords,
            collectAllVariations: false,
        };
    }

    /// Filter pinned to specific variation coordinates and feature tags.
    pub static fn forInstance(
        scripts: []const Tag,
        langs: []const Tag,
        features: []const Tag,
        coords: []const F2Dot14,
    ): FeatureFilter {
        return FeatureFilter {
            scriptTags: scripts,
            langSysTags: langs,
            featureTags: features,
            includeAllFeatures: features.len == 0,
            includeRequiredFeatures: true,
            fallbackToDefaultScript: true,
            variationCoords: coords,
            collectAllVariations: false,
        };
    }

    /// Returns `true` if `tag` is accepted by this filter's feature tag list.
    pub fn acceptsFeatureTag(tag: Tag): bool {
        if (_.includeAllFeatures) return true;
        let i: usize = 0;
        while (i < _.featureTags.len) {
            if (_.featureTags[i].eql(tag)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Returns `true` if `tag` is accepted by this filter's script tag list.
    pub fn acceptsScriptTag(tag: Tag): bool {
        if (_.scriptTags.len == 0) return true;
        let i: usize = 0;
        while (i < _.scriptTags.len) {
            if (_.scriptTags[i].eql(tag)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Returns `true` if `tag` is accepted by this filter's LangSys tag list.
    pub fn acceptsLangSysTag(tag: Tag): bool {
        if (_.langSysTags.len == 0) return true;
        let i: usize = 0;
        while (i < _.langSysTags.len) {
            if (_.langSysTags[i].eql(tag)) {
                return true;
            }
            i += 1;
        }
        return false;
    }
}

/// Telemetry collected during a closure pass for debugging and profiling.
pub struct ClosureStats {
    /// Number of fixed-point iterations executed.
    pub iterations: usize;
    /// Total number of lookup evaluations performed.
    pub lookupsVisited: usize;
    /// Total number of subtable evaluations performed.
    pub subtablesVisited: usize;
    /// Total number of new glyphs discovered and added to the closure set.
    pub glyphsAdded: usize;
    /// Total number of nested contextual lookups triggered.
    pub nestedLookupsTriggered: usize;
    /// Peak contextual recursion depth reached.
    pub maxDepthReached: usize;
    /// Set to `true` if `maxDepth` prevented deeper recursion.
    pub hitNestingLimit: bool;
    /// Set to `true` if `maxIterations` terminated the fixed-point loop early.
    pub hitIterationLimit: bool;

    pub static fn zero(): ClosureStats {
        return ClosureStats {
            iterations: 0,
            lookupsVisited: 0,
            subtablesVisited: 0,
            glyphsAdded: 0,
            nestedLookupsTriggered: 0,
            maxDepthReached: 0,
            hitNestingLimit: false,
            hitIterationLimit: false,
        };
    }
}

// ============================================================================
// CoverageClosure — Intersecting CoverageTable with IntSet
// ============================================================================

/// Helpers for intersecting OpenType `CoverageTable` entries with `IntSet` glyph sets.
pub struct CoverageClosure {
    /// Returns `true` if any glyph in `cov` is present in `glyphs`.
    pub static fn intersects(cov: CoverageTable, glyphs: IntSet): bool {
        if (cov.isEmpty() || glyphs.isEmpty()) {
            return false;
        }
        if (glyphs.isInverted()) {
            // Check if any covered glyph is not excluded from the inverted set.
            return CoverageClosure.intersectsByScanningCoverage(cov, glyphs);
        }
        const glyphLen = glyphs.len() orelse 0;
        const covPop = cov.population();
        if (glyphLen <= covPop && glyphLen <= 256) {
            let it = glyphs.iter();
            while (gidU32 := it.next()) {
                if (gidU32 > 0xFFFF) break;
                if (cov.getU16(@as(u16, @truncate(gidU32))) != null) {
                    return true;
                }
            }
            return false;
        }
        return CoverageClosure.intersectsByScanningCoverage(cov, glyphs);
    }

    /// Scan `cov` entries directly and test membership in `glyphs`.
    pub static fn intersectsByScanningCoverage(cov: CoverageTable, glyphs: IntSet): bool {
        switch (cov.format) {
            CoverageFormat.Format1 => {
                const f1 = cov.asFormat1() orelse return false;
                let i: usize = 0;
                while (i < @as(usize, f1.glyphCount)) {
                    if (gid := f1.glyphAt(i)) {
                        if (glyphs.contains(@as(u32, gid.raw))) {
                            return true;
                        }
                    }
                    i += 1;
                }
                return false;
            },
            CoverageFormat.Format2 => {
                const f2 = cov.asFormat2() orelse return false;
                let r: usize = 0;
                while (r < @as(usize, f2.rangeCount)) {
                    if (rec := f2.getRange(r)) {
                        if (rec.startGlyphId.raw <= rec.endGlyphId.raw) {
                            let g: u32 = @as(u32, rec.startGlyphId.raw);
                            const endG: u32 = @as(u32, rec.endGlyphId.raw);
                            while (g <= endG) {
                                if (glyphs.contains(g)) {
                                    return true;
                                }
                                g += 1;
                            }
                        }
                    }
                    r += 1;
                }
                return false;
            },
        }
    }

    /// Insert every glyph present in both `cov` and `glyphs` into `out`.
    pub static fn intersectInto(
        cov: CoverageTable,
        glyphs: IntSet,
        allocator: std.mem.Allocator,
        out: *IntSet,
    ): void! {
        if (cov.isEmpty() || glyphs.isEmpty()) {
            return;
        }
        if (!glyphs.isInverted()) {
            const glyphLen = glyphs.len() orelse 0;
            const covPop = cov.population();
            if (glyphLen <= covPop && glyphLen <= 512) {
                let it = glyphs.iter();
                while (gidU32 := it.next()) {
                    if (gidU32 > 0xFFFF) break;
                    if (cov.getU16(@as(u16, @truncate(gidU32))) != null) {
                        * = try out.insert(allocator, gidU32);
                    }
                }
                return;
            }
        }
        switch (cov.format) {
            CoverageFormat.Format1 => {
                const f1 = cov.asFormat1() orelse return;
                let i: usize = 0;
                while (i < @as(usize, f1.glyphCount)) {
                    if (gid := f1.glyphAt(i)) {
                        const rawU32 = @as(u32, gid.raw);
                        if (glyphs.contains(rawU32)) {
                            * = try out.insert(allocator, rawU32);
                        }
                    }
                    i += 1;
                }
            },
            CoverageFormat.Format2 => {
                const f2 = cov.asFormat2() orelse return;
                let r: usize = 0;
                while (r < @as(usize, f2.rangeCount)) {
                    if (rec := f2.getRange(r)) {
                        if (rec.startGlyphId.raw <= rec.endGlyphId.raw) {
                            let g: u32 = @as(u32, rec.startGlyphId.raw);
                            const endG: u32 = @as(u32, rec.endGlyphId.raw);
                            while (g <= endG) {
                                if (glyphs.contains(g)) {
                                    * = try out.insert(allocator, g);
                                }
                                g += 1;
                            }
                        }
                    }
                    r += 1;
                }
            },
        }
    }

    /// Insert all glyphs covered by `cov` into `out`.
    pub static fn collectAll(
        cov: CoverageTable,
        allocator: std.mem.Allocator,
        out: *IntSet,
    ): void! {
        if (cov.isEmpty()) return;
        switch (cov.format) {
            CoverageFormat.Format1 => {
                const f1 = cov.asFormat1() orelse return;
                let i: usize = 0;
                while (i < @as(usize, f1.glyphCount)) {
                    if (gid := f1.glyphAt(i)) {
                        * = try out.insert(allocator, @as(u32, gid.raw));
                    }
                    i += 1;
                }
            },
            CoverageFormat.Format2 => {
                const f2 = cov.asFormat2() orelse return;
                let r: usize = 0;
                while (r < @as(usize, f2.rangeCount)) {
                    if (rec := f2.getRange(r)) {
                        if (rec.startGlyphId.raw <= rec.endGlyphId.raw) {
                            try out.insertRange(
                                allocator,
                                @as(u32, rec.startGlyphId.raw),
                                @as(u32, rec.endGlyphId.raw),
                            );
                        }
                    }
                    r += 1;
                }
            },
        }
    }

    /// Collect the coverage indices of all glyphs in `cov` that are also present in `glyphs`.
    pub static fn collectIndices(
        cov: CoverageTable,
        glyphs: IntSet,
        allocator: std.mem.Allocator,
        outIndices: *IntSet,
    ): void! {
        if (cov.isEmpty() || glyphs.isEmpty()) return;
        if (!glyphs.isInverted()) {
            const glyphLen = glyphs.len() orelse 0;
            const covPop = cov.population();
            if (glyphLen <= covPop && glyphLen <= 512) {
                let it = glyphs.iter();
                while (gidU32 := it.next()) {
                    if (gidU32 > 0xFFFF) break;
                    if (covIdx := cov.getU16(@as(u16, @truncate(gidU32)))) {
                        * = try outIndices.insert(allocator, @as(u32, covIdx));
                    }
                }
                return;
            }
        }
        switch (cov.format) {
            CoverageFormat.Format1 => {
                const f1 = cov.asFormat1() orelse return;
                let i: usize = 0;
                while (i < @as(usize, f1.glyphCount)) {
                    if (gid := f1.glyphAt(i)) {
                        if (glyphs.contains(@as(u32, gid.raw))) {
                            * = try outIndices.insert(allocator, @as(u32, @truncate(i)));
                        }
                    }
                    i += 1;
                }
            },
            CoverageFormat.Format2 => {
                const f2 = cov.asFormat2() orelse return;
                let r: usize = 0;
                while (r < @as(usize, f2.rangeCount)) {
                    if (rec := f2.getRange(r)) {
                        if (rec.startGlyphId.raw <= rec.endGlyphId.raw) {
                            let g: u32 = @as(u32, rec.startGlyphId.raw);
                            const endG: u32 = @as(u32, rec.endGlyphId.raw);
                            while (g <= endG) {
                                if (glyphs.contains(g)) {
                                    const offsetInRange = g - @as(u32, rec.startGlyphId.raw);
                                    const covIdx = @as(u32, rec.startCoverageIndex) + offsetInRange;
                                    if (covIdx <= 0xFFFF) {
                                        * = try outIndices.insert(allocator, covIdx);
                                    }
                                }
                                g += 1;
                            }
                        }
                    }
                    r += 1;
                }
            },
        }
    }

    /// Reverse-lookup the glyph ID at `targetCovIdx` in `cov`, or `null` if out of range.
    pub static fn glyphAtIndex(cov: CoverageTable, targetCovIdx: u16): GlyphId16? {
        switch (cov.format) {
            CoverageFormat.Format1 => {
                const f1 = cov.asFormat1() orelse return null;
                return f1.glyphAt(@as(usize, targetCovIdx));
            },
            CoverageFormat.Format2 => {
                const f2 = cov.asFormat2() orelse return null;
                const target = @as(u32, targetCovIdx);
                let r: usize = 0;
                while (r < @as(usize, f2.rangeCount)) {
                    if (rec := f2.getRange(r)) {
                        const startIdx = @as(u32, rec.startCoverageIndex);
                        const span = rec.glyphCount();
                        if (target >= startIdx && target < startIdx + span) {
                            const gidU32 = @as(u32, rec.startGlyphId.raw) + (target - startIdx);
                            if (gidU32 <= 0xFFFF) {
                                return GlyphId16.new(@as(u16, @truncate(gidU32)));
                            }
                        }
                    }
                    r += 1;
                }
                return null;
            },
        }
    }

    /// Returns `true` if every coverage table in `coverages` intersects `glyphs`.
    pub static fn intersectsAll(coverages: []const CoverageTable, glyphs: IntSet): bool {
        let i: usize = 0;
        while (i < coverages.len) {
            if (!CoverageClosure.intersects(coverages[i], glyphs)) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// ClassDefClosure — Intersecting ClassDef with IntSet
// ============================================================================

/// Helpers for intersecting OpenType `ClassDef` tables with `IntSet` glyph sets.
pub struct ClassDefClosure {
    /// Collect all class values assigned by `classDef` to glyphs in `glyphs`.
    ///
    /// Properly accounts for implicit Class 0 (glyphs not listed in `classDef`
    /// or explicitly mapped to class 0).
    pub static fn collectClasses(
        classDef: ClassDef,
        glyphs: IntSet,
        allocator: std.mem.Allocator,
        outClasses: *IntSet,
    ): void! {
        if (glyphs.isEmpty()) return;
        if (!glyphs.isInverted()) {
            let it = glyphs.iter();
            while (gidU32 := it.next()) {
                if (gidU32 > 0xFFFF) break;
                const cls = classDef.getU16(@as(u16, @truncate(gidU32)));
                * = try outClasses.insert(allocator, @as(u32, cls));
            }
            return;
        }
        // Inverted glyph set: class 0 is almost always present unless all 65536 glyphs are mapped.
        * = try outClasses.insert(allocator, 0);
        switch (classDef.format) {
            ClassDefFormat.Format1 => {
                const f1 = classDef.asFormat1() orelse return;
                const arr = f1.classValueArray() catch return;
                let i: usize = 0;
                while (i < arr.len()) {
                    const gidU32 = @as(u32, f1.startGlyphId.raw) + @as(u32, @truncate(i));
                    if (gidU32 <= 0xFFFF && glyphs.contains(gidU32)) {
                        if (cls := arr.get(i)) {
                            * = try outClasses.insert(allocator, @as(u32, cls));
                        }
                    }
                    i += 1;
                }
            },
            ClassDefFormat.Format2 => {
                const f2 = classDef.asFormat2() orelse return;
                let r: usize = 0;
                while (r < @as(usize, f2.classRangeCount)) {
                    if (rec := f2.getRange(r)) {
                        if (rec.startGlyphId.raw <= rec.endGlyphId.raw) {
                            let g: u32 = @as(u32, rec.startGlyphId.raw);
                            const endG: u32 = @as(u32, rec.endGlyphId.raw);
                            while (g <= endG) {
                                if (glyphs.contains(g)) {
                                    * = try outClasses.insert(allocator, @as(u32, rec.classValue));
                                    break;
                                }
                                g += 1;
                            }
                        }
                    }
                    r += 1;
                }
            },
        }
    }

    /// Returns `true` if at least one glyph in `glyphs` maps to `targetClass`.
    pub static fn hasClass(classDef: ClassDef, glyphs: IntSet, targetClass: u16): bool {
        if (glyphs.isEmpty()) return false;
        if (!glyphs.isInverted()) {
            let it = glyphs.iter();
            while (gidU32 := it.next()) {
                if (gidU32 > 0xFFFF) break;
                if (classDef.getU16(@as(u16, @truncate(gidU32))) == targetClass) {
                    return true;
                }
            }
            return false;
        }
        if (targetClass == 0) return true;
        switch (classDef.format) {
            ClassDefFormat.Format1 => {
                const f1 = classDef.asFormat1() orelse return false;
                const arr = f1.classValueArray() catch return false;
                let i: usize = 0;
                while (i < arr.len()) {
                    if (cls := arr.get(i)) {
                        if (cls == targetClass) {
                            const gidU32 = @as(u32, f1.startGlyphId.raw) + @as(u32, @truncate(i));
                            if (gidU32 <= 0xFFFF && glyphs.contains(gidU32)) {
                                return true;
                            }
                        }
                    }
                    i += 1;
                }
                return false;
            },
            ClassDefFormat.Format2 => {
                const f2 = classDef.asFormat2() orelse return false;
                let r: usize = 0;
                while (r < @as(usize, f2.classRangeCount)) {
                    if (rec := f2.getRange(r)) {
                        if (rec.classValue == targetClass && rec.startGlyphId.raw <= rec.endGlyphId.raw) {
                            let g: u32 = @as(u32, rec.startGlyphId.raw);
                            const endG: u32 = @as(u32, rec.endGlyphId.raw);
                            while (g <= endG) {
                                if (glyphs.contains(g)) return true;
                                g += 1;
                            }
                        }
                    }
                    r += 1;
                }
                return false;
            },
        }
    }

    /// Collect all glyphs in `universe` whose class equals `targetClass` into `outGlyphs`.
    pub static fn collectGlyphsForClass(
        classDef: ClassDef,
        targetClass: u16,
        universe: IntSet,
        allocator: std.mem.Allocator,
        outGlyphs: *IntSet,
    ): void! {
        if (universe.isEmpty() || universe.isInverted()) return;
        let it = universe.iter();
        while (gidU32 := it.next()) {
            if (gidU32 > 0xFFFF) break;
            if (classDef.getU16(@as(u16, @truncate(gidU32))) == targetClass) {
                * = try outGlyphs.insert(allocator, gidU32);
            }
        }
    }

    /// Returns `true` if every class ID in `seq` is present in `activeClasses`.
    pub static fn sequenceClassesPresent(seq: U16Array, activeClasses: IntSet): bool {
        let i: usize = 0;
        while (i < seq.len()) {
            const cls = seq.get(i) orelse return false;
            if (!activeClasses.contains(@as(u32, cls))) {
                return false;
            }
            i += 1;
        }
        return true;
    }

    /// Returns `true` if every glyph ID in `seq` is present in `glyphs`.
    pub static fn sequenceGlyphsPresent(seq: GlyphId16Array, glyphs: IntSet): bool {
        let i: usize = 0;
        while (i < seq.len()) {
            const gid = seq.get(i) orelse return false;
            if (!glyphs.contains(@as(u32, gid.raw))) {
                return false;
            }
            i += 1;
        }
        return true;
    }
}

// ============================================================================
// Condition & ConditionSet Evaluation (Formats 1..5)
// ============================================================================

/// Evaluate a single OpenType `Condition` (Formats 1 through 5) against
/// normalized variation `coords` and an optional `ItemVariationStore` (for Format 2).
pub fn evaluateCondition(
    cond: Condition,
    coords: []const F2Dot14,
    varStore: ItemVariationStore?,
): bool {
    return evaluateConditionWithDepth(cond, coords, varStore, 0);
}

/// Depth-bounded recursive evaluator for `Condition` Formats 1..5.
///
/// - Format 1: axis index range check (`filterRangeMinValue <= coord <= filterRangeMaxValue`)
/// - Format 2: `ItemVariationStore` delta check (`computeDelta > 0`)
/// - Format 3: logical AND over child conditions
/// - Format 4: logical OR over child conditions
/// - Format 5: logical NOT over single child condition
pub fn evaluateConditionWithDepth(
    cond: Condition,
    coords: []const F2Dot14,
    varStore: ItemVariationStore?,
    depth: usize,
): bool {
    if (depth >= ClosureLimits.MAX_CONDITION_DEPTH) {
        return false;
    }
    switch (cond.format) {
        ConditionFormat.Format1 => {
            const c1 = cond.asFormat1() orelse return false;
            return c1.evaluate(coords);
        },
        ConditionFormat.Format2 => {
            const c2 = cond.asFormat2() orelse return false;
            if (store := varStore) {
                const idx = DeltaSetIndex {
                    outer: c2.deltaSetOuterIndex(),
                    inner: c2.deltaSetInnerIndex(),
                };
                if (delta := store.computeDelta(idx, coords)) {
                    return delta.toI32() > 0;
                }
            }
            return false;
        },
        ConditionFormat.Format3 => {
            const c3 = cond.asFormat3() orelse return false;
            let i: usize = 0;
            while (i < c3.len()) {
                const child = c3.getCondition(i) catch return false;
                if (!evaluateConditionWithDepth(child, coords, varStore, depth + 1)) {
                    return false;
                }
                i += 1;
            }
            return true;
        },
        ConditionFormat.Format4 => {
            const c4 = cond.asFormat4() orelse return false;
            let i: usize = 0;
            while (i < c4.len()) {
                const child = c4.getCondition(i) catch return false;
                if (evaluateConditionWithDepth(child, coords, varStore, depth + 1)) {
                    return true;
                }
                i += 1;
            }
            return false;
        },
        ConditionFormat.Format5 => {
            const c5 = cond.asFormat5() orelse return false;
            const child = c5.childCondition() catch return false;
            return !evaluateConditionWithDepth(child, coords, varStore, depth + 1);
        },
    }
}

/// Evaluate an OpenType `ConditionSet` (conjunction of all contained `Condition`s).
///
/// An empty `ConditionSet` evaluates to `true` per the OpenType specification.
pub fn evaluateConditionSet(
    condSet: ConditionSet,
    coords: []const F2Dot14,
    varStore: ItemVariationStore?,
): bool {
    let i: usize = 0;
    while (i < condSet.len()) {
        const cond = condSet.getCondition(i) catch return false;
        if (!evaluateCondition(cond, coords, varStore)) {
            return false;
        }
        i += 1;
    }
    return true;
}

/// Find the first `FeatureTableSubstitution` in `fv` whose `ConditionSet`
/// evaluates to `true` for `(coords, varStore)`.
///
/// Per the OpenType specification, a `FeatureVariationRecord` with a null
/// `conditionSetOffset` matches unconditionally.
pub fn findMatchingFeatureSubstitution(
    fv: FeatureVariations,
    coords: []const F2Dot14,
    varStore: ItemVariationStore?,
): FeatureTableSubstitution?! {
    let i: usize = 0;
    while (i < fv.len()) {
        const rec = try fv.getRecord(i);
        let matched = true;
        if (condSet := try rec.resolveConditionSet(fv.data)) {
            matched = evaluateConditionSet(condSet, coords, varStore);
        }
        if (matched) {
            return rec.resolveSubstitution(fv.data);
        }
        i += 1;
    }
    return null;
}

// ============================================================================
// ClosureContext — State Container for GSUB & GPOS Closure
// ============================================================================

/// Mutable state container shared across GSUB and GPOS closure passes.
///
/// Tracks:
/// - `glyphs`: active input/closed glyph set
/// - `outputGlyphs`: newly discovered glyphs in the current iteration
/// - `lookupIndices`: reachable lookup list indices
/// - `featureIndices`: active feature list indices
/// - `featureTags`: explicit feature tags of interest
/// - `depth` / `maxDepth`: contextual lookup recursion guard (`Limits.MAX_LOOKUP_DEPTH`)
pub struct ClosureContext {
    pub allocator: std.mem.Allocator;
    pub glyphs: IntSet;
    pub outputGlyphs: IntSet;
    pub lookupIndices: IntSet;
    pub visitedLookups: IntSet;
    pub featureIndices: IntSet;
    pub featureTags: std.ArrayListUnmanaged(Tag);
    pub depth: usize;
    pub maxDepth: usize;
    pub maxIterations: usize;
    pub stats: ClosureStats;

    /// Construct an empty `ClosureContext` with default OpenType safety limits.
    pub static fn init(allocator: std.mem.Allocator): ClosureContext {
        return ClosureContext {
            allocator: allocator,
            glyphs: IntSet.empty(),
            outputGlyphs: IntSet.empty(),
            lookupIndices: IntSet.empty(),
            visitedLookups: IntSet.empty(),
            featureIndices: IntSet.empty(),
            featureTags: std.ArrayListUnmanaged(Tag).empty,
            depth: 0,
            maxDepth: ClosureLimits.MAX_LOOKUP_DEPTH,
            maxIterations: ClosureLimits.MAX_CLOSURE_ITERATIONS,
            stats: ClosureStats.zero(),
        };
    }

    /// Construct a `ClosureContext` pre-populated with `initialGlyphs`.
    pub static fn initWithGlyphs(
        allocator: std.mem.Allocator,
        initialGlyphs: IntSet,
    ): ClosureContext! {
        let ctx = ClosureContext.init(allocator);
        errdefer ctx.deinit();
        try ctx.glyphs.unionWith(allocator, initialGlyphs);
        return ctx;
    }

    /// Release all heap-allocated sets and lists owned by this context.
    pub fn deinit(*_) {
        _.glyphs.deinit(_.allocator);
        _.outputGlyphs.deinit(_.allocator);
        _.lookupIndices.deinit(_.allocator);
        _.visitedLookups.deinit(_.allocator);
        _.featureIndices.deinit(_.allocator);
        _.featureTags.deinit(_.allocator);
        _.depth = 0;
    }

    /// Clear per-pass temporary state (`outputGlyphs`, `visitedLookups`, `depth`).
    pub fn resetPassState(*_) {
        _.outputGlyphs.clear();
        _.visitedLookups.clear();
        _.depth = 0;
    }

    /// Add a glyph directly to the active `glyphs` set.
    pub fn addGlyph(*_, gid: GlyphId16): bool! {
        return _.glyphs.insert(_.allocator, @as(u32, gid.raw));
    }

    /// Add a raw `u16` glyph ID directly to the active `glyphs` set.
    pub fn addGlyphU16(*_, gid: u16): bool! {
        return _.glyphs.insert(_.allocator, @as(u32, gid));
    }

    /// Record a newly discovered output glyph in `outputGlyphs` if not already in `glyphs`.
    pub fn addOutputGlyph(*_, gid: GlyphId16): bool! {
        const rawU32 = @as(u32, gid.raw);
        if (_.glyphs.contains(rawU32)) {
            return false;
        }
        return _.outputGlyphs.insert(_.allocator, rawU32);
    }

    /// Record a raw `u16` output glyph in `outputGlyphs` if not already in `glyphs`.
    pub fn addOutputGlyphU16(*_, gid: u16): bool! {
        const rawU32 = @as(u32, gid);
        if (_.glyphs.contains(rawU32)) {
            return false;
        }
        return _.outputGlyphs.insert(_.allocator, rawU32);
    }

    /// Record a reachable lookup index in `lookupIndices`.
    pub fn addLookup(*_, lookupIdx: u16): bool! {
        return _.lookupIndices.insert(_.allocator, @as(u32, lookupIdx));
    }

    /// Record an active feature index in `featureIndices`.
    pub fn addFeatureIndex(*_, featIdx: u16): bool! {
        return _.featureIndices.insert(_.allocator, @as(u32, featIdx));
    }

    /// Append a feature `Tag` to `featureTags` if not already present.
    pub fn addFeatureTag(*_, tag: Tag): void! {
        if (_.hasFeatureTag(tag)) return;
        try _.featureTags.append(_.allocator, tag);
    }

    /// Check whether `tag` is present in `featureTags`.
    pub fn hasFeatureTag(tag: Tag): bool {
        let i: usize = 0;
        while (i < _.featureTags.items.len) {
            if (_.featureTags.items[i].eql(tag)) {
                return true;
            }
            i += 1;
        }
        return false;
    }

    /// Enter a nested contextual lookup. Returns `false` if `maxDepth` would be exceeded.
    pub fn enterNested(*_): bool {
        if (_.depth >= _.maxDepth) {
            _.stats.hitNestingLimit = true;
            return false;
        }
        _.depth += 1;
        if (_.depth > _.stats.maxDepthReached) {
            _.stats.maxDepthReached = _.depth;
        }
        _.stats.nestedLookupsTriggered += 1;
        return true;
    }

    /// Leave a nested contextual lookup.
    pub fn leaveNested(*_) {
        if (_.depth > 0) {
            _.depth -= 1;
        }
    }

    /// Merge `outputGlyphs` into `glyphs` and clear `outputGlyphs`.
    /// Returns `true` if at least one new glyph was added to `glyphs`.
    pub fn flushOutputGlyphs(*_): bool! {
        if (_.outputGlyphs.isEmpty()) {
            return false;
        }
        let addedAny = false;
        let it = _.outputGlyphs.iter();
        while (gidU32 := it.next()) {
            if (try _.glyphs.insert(_.allocator, gidU32)) {
                addedAny = true;
                _.stats.glyphsAdded += 1;
            }
        }
        _.outputGlyphs.clear();
        return addedAny;
    }

    /// Returns `true` if the lookup visit budget has not been exhausted.
    pub fn withinVisitBudget(): bool {
        return _.stats.lookupsVisited < ClosureLimits.MAX_LOOKUP_VISITS;
    }

    /// Return the current number of active glyphs, or `null` if inverted.
    pub fn glyphCount(): u64? {
        return _.glyphs.len();
    }

    /// Return the current number of reachable lookup indices, or `null` if inverted.
    pub fn lookupCount(): u64? {
        return _.lookupIndices.len();
    }
}

// ============================================================================
// Feature & Lookup Collection (`collectFeatures`, `collectLookups`)
// ============================================================================

/// Collect feature indices referenced by a single `LangSys` table that pass `filter`.
pub fn collectFeaturesFromLangSys(
    langSys: LangSys,
    featureList: FeatureList,
    filter: FeatureFilter,
    allocator: std.mem.Allocator,
    outFeatures: *IntSet,
): void! {
    if (filter.includeRequiredFeatures) {
        if (reqIdx := langSys.requiredFeatureIndex()) {
            if (@as(usize, reqIdx) < featureList.len()) {
                * = try outFeatures.insert(allocator, @as(u32, reqIdx));
            }
        }
    }
    const indices = try langSys.featureIndices();
    let i: usize = 0;
    while (i < indices.len()) {
        if (featIdx := indices.get(i)) {
            if (@as(usize, featIdx) < featureList.len()) {
                if (filter.includeAllFeatures) {
                    * = try outFeatures.insert(allocator, @as(u32, featIdx));
                } else {
                    const rec = try featureList.getRecord(@as(usize, featIdx));
                    if (filter.acceptsFeatureTag(rec.featureTag)) {
                        * = try outFeatures.insert(allocator, @as(u32, featIdx));
                    }
                }
            }
        }
        i += 1;
    }
}

/// Collect feature indices from a single `Script` table matching `filter.langSysTags`.
pub fn collectFeaturesFromScript(
    script: Script,
    featureList: FeatureList,
    filter: FeatureFilter,
    allocator: std.mem.Allocator,
    outFeatures: *IntSet,
): void! {
    if (filter.langSysTags.len == 0) {
        if (defLang := try script.defaultLangSys()) {
            try collectFeaturesFromLangSys(defLang, featureList, filter, allocator, outFeatures);
        }
        let i: usize = 0;
        while (i < script.len()) {
            const ls = try script.getLangSys(i);
            try collectFeaturesFromLangSys(ls, featureList, filter, allocator, outFeatures);
            i += 1;
        }
        return;
    }

    let matchedAny = false;
    let i: usize = 0;
    while (i < script.len()) {
        const rec = try script.getLangSysRecord(i);
        if (filter.acceptsLangSysTag(rec.langSysTag)) {
            const ls = try rec.resolve(script.data);
            try collectFeaturesFromLangSys(ls, featureList, filter, allocator, outFeatures);
            matchedAny = true;
        }
        i += 1;
    }
    if (!matchedAny) {
        if (defLang := try script.defaultLangSys()) {
            try collectFeaturesFromLangSys(defLang, featureList, filter, allocator, outFeatures);
        }
    }
}

/// Collect all active feature indices for the scripts, language systems,
/// feature tags, and variation conditions specified in `filter`.
///
/// Also inspects `featureVariations` (when present) to ensure any feature index
/// substituted under active variation conditions is accounted for.
pub fn collectFeatures(
    scriptList: ScriptList,
    featureList: FeatureList,
    featureVariations: FeatureVariations?,
    filter: FeatureFilter,
    varStore: ItemVariationStore?,
    allocator: std.mem.Allocator,
    outFeatures: *IntSet,
): void! {
    if (filter.scriptTags.len == 0) {
        let s: usize = 0;
        while (s < scriptList.len()) {
            const script = try scriptList.getScript(s);
            try collectFeaturesFromScript(script, featureList, filter, allocator, outFeatures);
            s += 1;
        }
    } else {
        let matchedScript = false;
        let s: usize = 0;
        while (s < scriptList.len()) {
            const rec = try scriptList.getRecord(s);
            if (filter.acceptsScriptTag(rec.scriptTag)) {
                const script = try rec.resolve(scriptList.data);
                try collectFeaturesFromScript(script, featureList, filter, allocator, outFeatures);
                matchedScript = true;
            }
            s += 1;
        }
        if (!matchedScript && filter.fallbackToDefaultScript) {
            if (defScript := try scriptList.findScript(SCRIPT_DFLT)) {
                try collectFeaturesFromScript(defScript, featureList, filter, allocator, outFeatures);
            }
        }
    }

    // Check FeatureVariations: if a variation record substitutes a feature whose tag
    // matches `filter`, ensure that feature index is also tracked if present in FeatureList.
    if (fv := featureVariations) {
        if (filter.collectAllVariations) {
            let v: usize = 0;
            while (v < fv.len()) {
                if (subst := try fv.getFeatureTableSubstitution(v)) {
                    let r: usize = 0;
                    while (r < subst.len()) {
                        const srec = try subst.getRecord(r);
                        const fIdx = @as(usize, srec.featureIndex);
                        if (fIdx < featureList.len()) {
                            const frec = try featureList.getRecord(fIdx);
                            if (filter.acceptsFeatureTag(frec.featureTag)) {
                                * = try outFeatures.insert(allocator, @as(u32, srec.featureIndex));
                            }
                        }
                        r += 1;
                    }
                }
                v += 1;
            }
        } else {
            if (subst := try findMatchingFeatureSubstitution(fv, filter.variationCoords, varStore)) {
                let r: usize = 0;
                while (r < subst.len()) {
                    const srec = try subst.getRecord(r);
                    const fIdx = @as(usize, srec.featureIndex);
                    if (fIdx < featureList.len()) {
                        const frec = try featureList.getRecord(fIdx);
                        if (filter.acceptsFeatureTag(frec.featureTag)) {
                            * = try outFeatures.insert(allocator, @as(u32, srec.featureIndex));
                        }
                    }
                    r += 1;
                }
            }
        }
    }
}

/// Append all lookup indices from a single `Feature` table into `outLookups`.
pub fn collectFeatureLookups(
    feature: Feature,
    allocator: std.mem.Allocator,
    outLookups: *IntSet,
): void! {
    const indices = try feature.lookupListIndices();
    let i: usize = 0;
    while (i < indices.len()) {
        if (lookupIdx := indices.get(i)) {
            * = try outLookups.insert(allocator, @as(u32, lookupIdx));
        }
        i += 1;
    }
}

/// Collect all lookup indices referenced by `featureIndices` in `featureList`,
/// applying any active `FeatureTableSubstitution` from `featureVariations`.
///
/// When `collectAllVariations` is `true`, both the base `Feature` lookups and
/// every alternate `Feature` table from all `FeatureVariations` records are
/// unioned into `outLookups` (conservative mode for variable-font subsetting).
pub fn collectLookups(
    featureList: FeatureList,
    featureVariations: FeatureVariations?,
    featureIndices: IntSet,
    coords: []const F2Dot14,
    varStore: ItemVariationStore?,
    collectAllVariations: bool,
    allocator: std.mem.Allocator,
    outLookups: *IntSet,
): void! {
    if (featureIndices.isEmpty() || featureIndices.isInverted()) {
        return;
    }

    // Resolve the single active FeatureTableSubstitution when pinned to variation coords.
    let activeSubst: FeatureTableSubstitution? = null;
    if (!collectAllVariations) {
        if (fv := featureVariations) {
            activeSubst = try findMatchingFeatureSubstitution(fv, coords, varStore);
        }
    }

    let it = featureIndices.iter();
    while (featIdxU32 := it.next()) {
        const featIdx = @as(usize, featIdxU32);
        if (featIdx >= featureList.len()) continue;
        const featIdxU16 = @as(u16, @truncate(featIdxU32));

        if (!collectAllVariations) {
            if (subst := activeSubst) {
                if (altFeat := try subst.findAlternateFeature(featIdxU16)) {
                    try collectFeatureLookups(altFeat, allocator, outLookups);
                    continue;
                }
            }
        }

        const baseFeat = try featureList.getFeature(featIdx);
        try collectFeatureLookups(baseFeat, allocator, outLookups);

        if (collectAllVariations) {
            if (fv := featureVariations) {
                let v: usize = 0;
                while (v < fv.len()) {
                    if (subst := try fv.getFeatureTableSubstitution(v)) {
                        if (altFeat := try subst.findAlternateFeature(featIdxU16)) {
                            try collectFeatureLookups(altFeat, allocator, outLookups);
                        }
                    }
                    v += 1;
                }
            }
        }
    }
}

/// Convenience helper: collect features and lookups for a `Gsub` table into `ctx`.
pub fn collectGsubFeaturesAndLookups(
    gsub: Gsub,
    filter: FeatureFilter,
    varStore: ItemVariationStore?,
    ctx: *ClosureContext,
): void! {
    const scripts = try gsub.scriptList();
    const features = try gsub.featureList();
    const fv = try gsub.featureVariations();
    try collectFeatures(
        scripts,
        features,
        fv,
        filter,
        varStore,
        ctx.allocator,
        &ctx.featureIndices,
    );
    try collectLookups(
        features,
        fv,
        ctx.featureIndices,
        filter.variationCoords,
        varStore,
        filter.collectAllVariations,
        ctx.allocator,
        &ctx.lookupIndices,
    );
}

/// Convenience helper: collect features and lookups for a `Gpos` table into `ctx`.
pub fn collectGposFeaturesAndLookups(
    gpos: Gpos,
    filter: FeatureFilter,
    varStore: ItemVariationStore?,
    ctx: *ClosureContext,
): void! {
    const scripts = try gpos.scriptList();
    const features = try gpos.featureList();
    const fv = try gpos.featureVariations();
    try collectFeatures(
        scripts,
        features,
        fv,
        filter,
        varStore,
        ctx.allocator,
        &ctx.featureIndices,
    );
    try collectLookups(
        features,
        fv,
        ctx.featureIndices,
        filter.variationCoords,
        varStore,
        filter.collectAllVariations,
        ctx.allocator,
        &ctx.lookupIndices,
    );
}

// ============================================================================
// GSUB Subtable Closure Implementations (Lookup Types 1..8)
// ============================================================================

/// Apply closure for `SingleSubst` (GSUB Lookup Type 1: Format 1 & Format 2).
pub fn closureSingleSubst(subtable: SingleSubst, ctx: *ClosureContext): void! {
    switch (subtable.format) {
        SingleSubstFormat.Format1 => {
            const f1 = subtable.asFormat1() orelse return;
            const cov = try f1.coverage();
            let matched = IntSet.empty();
            defer matched.deinit(ctx.allocator);
            try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &matched);
            let it = matched.iter();
            while (gidU32 := it.next()) {
                if (gidU32 > 0xFFFF) break;
                const gid = GlyphId16.new(@as(u16, @truncate(gidU32)));
                if (subst := f1.substitute(gid)) {
                    * = try ctx.addOutputGlyph(subst);
                }
            }
        },
        SingleSubstFormat.Format2 => {
            const f2 = subtable.asFormat2() orelse return;
            const cov = try f2.coverage();
            const substArr = try f2.substituteGlyphIds();
            let covIndices = IntSet.empty();
            defer covIndices.deinit(ctx.allocator);
            try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
            let it = covIndices.iter();
            while (idxU32 := it.next()) {
                if (subst := substArr.get(@as(usize, idxU32))) {
                    * = try ctx.addOutputGlyph(subst);
                }
            }
        },
    }
}

/// Apply closure for `MultipleSubst` (GSUB Lookup Type 2).
pub fn closureMultipleSubst(subtable: MultipleSubst, ctx: *ClosureContext): void! {
    const cov = try subtable.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= subtable.len()) continue;
        const seq = subtable.getSequence(idx) catch continue;
        const arr = seq.substituteGlyphIds() catch continue;
        let j: usize = 0;
        while (j < arr.len()) {
            if (gid := arr.get(j)) {
                * = try ctx.addOutputGlyph(gid);
            }
            j += 1;
        }
    }
}

/// Apply closure for `AlternateSubst` (GSUB Lookup Type 3).
pub fn closureAlternateSubst(subtable: AlternateSubst, ctx: *ClosureContext): void! {
    const cov = try subtable.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= subtable.len()) continue;
        const altSet = subtable.getAlternateSet(idx) catch continue;
        const arr = altSet.alternateGlyphIds() catch continue;
        let j: usize = 0;
        while (j < arr.len()) {
            if (gid := arr.get(j)) {
                * = try ctx.addOutputGlyph(gid);
            }
            j += 1;
        }
    }
}

/// Apply closure for `LigatureSubst` (GSUB Lookup Type 4).
///
/// A ligature is only reachable if its first glyph (from coverage) AND all of
/// its trailing component glyphs are present in `ctx.glyphs`.
pub fn closureLigatureSubst(subtable: LigatureSubst, ctx: *ClosureContext): void! {
    const cov = try subtable.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= subtable.len()) continue;
        const ligSet = subtable.getLigatureSet(idx) catch continue;
        let l: usize = 0;
        while (l < ligSet.len()) {
            const lig = ligSet.getLigature(l) catch {
                l += 1;
                continue;
            };
            const comps = lig.componentGlyphIds() catch {
                l += 1;
                continue;
            };
            if (ClassDefClosure.sequenceGlyphsPresent(comps, ctx.glyphs)) {
                * = try ctx.addOutputGlyph(lig.ligatureGlyph);
            }
            l += 1;
        }
    }
}

/// Dispatch all nested `SequenceLookupRecord`s referenced by a matched contextual GSUB rule.
fn dispatchGsubSequenceLookups(
    gsub: Gsub,
    records: SequenceLookupRecordArray,
    ctx: *ClosureContext,
): void! {
    let i: usize = 0;
    while (i < records.len()) {
        if (rec := records.get(i)) {
            * = try ctx.addLookup(rec.lookupListIndex);
            if (ctx.enterNested()) {
                defer ctx.leaveNested();
                try closureGsubLookup(gsub, @as(usize, rec.lookupListIndex), ctx);
            }
        }
        i += 1;
    }
}

/// Apply closure for `ContextSubst` Format 1 (simple glyph contexts).
pub fn closureContextSubstFormat1(gsub: Gsub, f1: ContextSubstFormat1, ctx: *ClosureContext): void! {
    const cov = try f1.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= @as(usize, f1.seqRuleSetCount)) continue;
        const ruleSet = (f1.getRuleSet(idx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const inputSeq = rule.inputSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceGlyphsPresent(inputSeq, ctx.glyphs)) {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGsubSequenceLookups(gsub, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply closure for `ContextSubst` Format 2 (class-based glyph contexts).
pub fn closureContextSubstFormat2(gsub: Gsub, f2: ContextSubstFormat2, ctx: *ClosureContext): void! {
    const cov = try f2.coverage();
    let coveredGlyphs = IntSet.empty();
    defer coveredGlyphs.deinit(ctx.allocator);
    try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &coveredGlyphs);
    if (coveredGlyphs.isEmpty()) return;

    const classDef = try f2.classDef();
    let firstClasses = IntSet.empty();
    defer firstClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(classDef, coveredGlyphs, ctx.allocator, &firstClasses);

    let allClasses = IntSet.empty();
    defer allClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(classDef, ctx.glyphs, ctx.allocator, &allClasses);

    let it = firstClasses.iter();
    while (clsU32 := it.next()) {
        const clsIdx = @as(usize, clsU32);
        if (clsIdx >= @as(usize, f2.classSeqRuleSetCount)) continue;
        const ruleSet = (f2.getClassRuleSet(clsIdx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const inputSeq = rule.inputSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceClassesPresent(inputSeq, allClasses)) {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGsubSequenceLookups(gsub, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply closure for `ContextSubst` Format 3 (coverage-based glyph contexts).
pub fn closureContextSubstFormat3(gsub: Gsub, f3: ContextSubstFormat3, ctx: *ClosureContext): void! {
    let i: usize = 0;
    while (i < @as(usize, f3.glyphCount)) {
        const cov = f3.getCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    const seqLookups = try f3.seqLookupRecords();
    try dispatchGsubSequenceLookups(gsub, seqLookups, ctx);
}

/// Apply closure for `ContextSubst` (GSUB Lookup Type 5: Formats 1, 2, and 3).
pub fn closureContextSubst(gsub: Gsub, subtable: ContextSubst, ctx: *ClosureContext): void! {
    switch (subtable.format) {
        ContextFormat.Format1 => { if (f1 := subtable.asFormat1()) try closureContextSubstFormat1(gsub, f1, ctx); },
        ContextFormat.Format2 => { if (f2 := subtable.asFormat2()) try closureContextSubstFormat2(gsub, f2, ctx); },
        ContextFormat.Format3 => { if (f3 := subtable.asFormat3()) try closureContextSubstFormat3(gsub, f3, ctx); },
    }
}

/// Apply closure for `ChainedContextSubst` Format 1 (simple glyph contexts).
pub fn closureChainedContextSubstFormat1(gsub: Gsub, f1: ChainedContextSubstFormat1, ctx: *ClosureContext): void! {
    const cov = try f1.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= @as(usize, f1.ruleSetCount)) continue;
        const ruleSet = (f1.getRuleSet(idx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const btSeq = rule.backtrackSequence() catch { r += 1; continue; };
            const inSeq = rule.inputSequence() catch { r += 1; continue; };
            const laSeq = rule.lookaheadSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceGlyphsPresent(btSeq, ctx.glyphs) &&
                ClassDefClosure.sequenceGlyphsPresent(inSeq, ctx.glyphs) &&
                ClassDefClosure.sequenceGlyphsPresent(laSeq, ctx.glyphs))
            {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGsubSequenceLookups(gsub, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply closure for `ChainedContextSubst` Format 2 (class-based glyph contexts).
pub fn closureChainedContextSubstFormat2(gsub: Gsub, f2: ChainedContextSubstFormat2, ctx: *ClosureContext): void! {
    const cov = try f2.coverage();
    let coveredGlyphs = IntSet.empty();
    defer coveredGlyphs.deinit(ctx.allocator);
    try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &coveredGlyphs);
    if (coveredGlyphs.isEmpty()) return;

    const inClassDef = try f2.inputClassDef();
    let firstClasses = IntSet.empty();
    defer firstClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(inClassDef, coveredGlyphs, ctx.allocator, &firstClasses);

    let activeInClasses = IntSet.empty();
    defer activeInClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(inClassDef, ctx.glyphs, ctx.allocator, &activeInClasses);

    const btClassDef = try f2.backtrackClassDef();
    let activeBtClasses = IntSet.empty();
    defer activeBtClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(btClassDef, ctx.glyphs, ctx.allocator, &activeBtClasses);

    const laClassDef = try f2.lookaheadClassDef();
    let activeLaClasses = IntSet.empty();
    defer activeLaClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(laClassDef, ctx.glyphs, ctx.allocator, &activeLaClasses);

    let it = firstClasses.iter();
    while (clsU32 := it.next()) {
        const clsIdx = @as(usize, clsU32);
        if (clsIdx >= @as(usize, f2.classRuleSetCount)) continue;
        const ruleSet = (f2.getClassRuleSet(clsIdx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const btSeq = rule.backtrackSequence() catch { r += 1; continue; };
            const inSeq = rule.inputSequence() catch { r += 1; continue; };
            const laSeq = rule.lookaheadSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceClassesPresent(btSeq, activeBtClasses) &&
                ClassDefClosure.sequenceClassesPresent(inSeq, activeInClasses) &&
                ClassDefClosure.sequenceClassesPresent(laSeq, activeLaClasses))
            {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGsubSequenceLookups(gsub, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply closure for `ChainedContextSubst` Format 3 (coverage-based glyph contexts).
pub fn closureChainedContextSubstFormat3(gsub: Gsub, f3: ChainedContextSubstFormat3, ctx: *ClosureContext): void! {
    let i: usize = 0;
    while (i < @as(usize, f3.backtrackGlyphCount)) {
        const cov = f3.getBacktrackCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    i = 0;
    while (i < @as(usize, f3.inputGlyphCount)) {
        const cov = f3.getInputCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    i = 0;
    while (i < @as(usize, f3.lookaheadGlyphCount)) {
        const cov = f3.getLookaheadCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    const seqLookups = try f3.seqLookupRecords();
    try dispatchGsubSequenceLookups(gsub, seqLookups, ctx);
}

/// Apply closure for `ChainedContextSubst` (GSUB Lookup Type 6: Formats 1, 2, and 3).
pub fn closureChainedContextSubst(gsub: Gsub, subtable: ChainedContextSubst, ctx: *ClosureContext): void! {
    switch (subtable.format) {
        ContextFormat.Format1 => { if (f1 := subtable.asFormat1()) try closureChainedContextSubstFormat1(gsub, f1, ctx); },
        ContextFormat.Format2 => { if (f2 := subtable.asFormat2()) try closureChainedContextSubstFormat2(gsub, f2, ctx); },
        ContextFormat.Format3 => { if (f3 := subtable.asFormat3()) try closureChainedContextSubstFormat3(gsub, f3, ctx); },
    }
}

/// Apply closure for `ReverseChainSingleSubst` (GSUB Lookup Type 8).
pub fn closureReverseChainSingleSubst(
    subtable: ReverseChainSingleSubst,
    ctx: *ClosureContext,
): void! {
    // All backtrack and lookahead coverages must intersect the active glyph set.
    let i: usize = 0;
    while (i < @as(usize, subtable.backtrackGlyphCount)) {
        const cov = subtable.getBacktrackCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    i = 0;
    while (i < @as(usize, subtable.lookaheadGlyphCount)) {
        const cov = subtable.getLookaheadCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    const cov = try subtable.coverage();
    const substArr = try subtable.substituteGlyphIds();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        if (subst := substArr.get(@as(usize, idxU32))) {
            * = try ctx.addOutputGlyph(subst);
        }
    }
}

/// Evaluate a single GSUB lookup (unwrapping `ExtensionSubst` Type 7 automatically).
pub fn closureGsubLookup(
    gsub: Gsub,
    lookupIndex: usize,
    ctx: *ClosureContext,
): void! {
    if (!ctx.withinVisitBudget()) return;
    const ll = try gsub.lookupList();
    if (lookupIndex >= ll.len()) return;

    const lookupIdxU32 = @as(u32, @truncate(lookupIndex));
    if (ctx.visitedLookups.contains(lookupIdxU32)) {
        return;
    }
    * = try ctx.visitedLookups.insert(ctx.allocator, lookupIdxU32);
    ctx.stats.lookupsVisited += 1;

    const lookup = try ll.getLookup(lookupIndex);
    let s: usize = 0;
    while (s < lookup.len()) {
        const resolved = gsub.resolveSubtable(lookup, s) catch {
            s += 1;
            continue;
        };
        ctx.stats.subtablesVisited += 1;
        switch (resolved.lookupType) {
            GsubLookupType.Single => {
                if (st := SingleSubst.read(resolved.data) catch null) {
                    try closureSingleSubst(st, ctx);
                }
            },
            GsubLookupType.Multiple => {
                if (st := MultipleSubst.read(resolved.data) catch null) {
                    try closureMultipleSubst(st, ctx);
                }
            },
            GsubLookupType.Alternate => {
                if (st := AlternateSubst.read(resolved.data) catch null) {
                    try closureAlternateSubst(st, ctx);
                }
            },
            GsubLookupType.Ligature => {
                if (st := LigatureSubst.read(resolved.data) catch null) {
                    try closureLigatureSubst(st, ctx);
                }
            },
            GsubLookupType.Context => {
                if (st := ContextSubst.read(resolved.data) catch null) {
                    try closureContextSubst(gsub, st, ctx);
                }
            },
            GsubLookupType.ChainedContext => {
                if (st := ChainedContextSubst.read(resolved.data) catch null) {
                    try closureChainedContextSubst(gsub, st, ctx);
                }
            },
            GsubLookupType.Extension => {
                // Already unwrapped by `gsub.resolveSubtable`; nested extensions are invalid.
            },
            GsubLookupType.ReverseChainSingle => {
                if (st := ReverseChainSingleSubst.read(resolved.data) catch null) {
                    try closureReverseChainSingleSubst(st, ctx);
                }
            },
        }
        s += 1;
    }
}

/// Iteratively compute the fixed-point glyph and lookup closure over `gsub`
/// starting from `ctx.glyphs` and `ctx.lookupIndices`.
///
/// Repeats until no new glyphs or lookups are discovered, or until
/// `ctx.maxIterations` is reached.
pub fn closureGsub(gsub: Gsub, ctx: *ClosureContext): void! {
    if (ctx.glyphs.isEmpty() || ctx.lookupIndices.isEmpty()) {
        return;
    }
    let iter: usize = 0;
    while (iter < ctx.maxIterations) {
        ctx.stats.iterations += 1;
        ctx.visitedLookups.clear();
        ctx.depth = 0;

        // Snapshot current lookup indices so nested contextual lookups can insert new ones.
        let currentLookups = try ctx.lookupIndices.clone(ctx.allocator);
        defer currentLookups.deinit(ctx.allocator);

        const prevLookupCount = ctx.lookupIndices.len() orelse 0;

        let it = currentLookups.iter();
        while (lookupIdxU32 := it.next()) {
            try closureGsubLookup(gsub, @as(usize, lookupIdxU32), ctx);
            if (!ctx.withinVisitBudget()) break;
        }

        const glyphsChanged = try ctx.flushOutputGlyphs();
        const newLookupCount = ctx.lookupIndices.len() orelse 0;
        const lookupsChanged = newLookupCount != prevLookupCount;

        if (!glyphsChanged && !lookupsChanged) {
            return;
        }
        iter += 1;
    }
    ctx.stats.hitIterationLimit = true;
}

/// High-level GSUB closure: selects features & lookups according to `filter`,
/// then runs fixed-point `closureGsub`.
pub fn closureGsubWithFeatures(
    gsub: Gsub,
    filter: FeatureFilter,
    varStore: ItemVariationStore?,
    ctx: *ClosureContext,
): void! {
    try collectGsubFeaturesAndLookups(gsub, filter, varStore, ctx);
    try closureGsub(gsub, ctx);
}

// ============================================================================
// GPOS Subtable Closure Implementations (Lookup Types 1..9)
// ============================================================================

/// Check whether a `SinglePos` (GPOS Lookup Type 1) subtable applies to `ctx.glyphs`,
/// collecting any covered glyphs into `ctx.outputGlyphs`.
pub fn closureSinglePos(subtable: SinglePos, ctx: *ClosureContext): bool! {
    switch (subtable.format) {
        SinglePosFormat.Format1 => {
            const f1 = subtable.asFormat1() orelse return false;
            const cov = try f1.coverage();
            if (!CoverageClosure.intersects(cov, ctx.glyphs)) return false;
            try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
            return true;
        },
        SinglePosFormat.Format2 => {
            const f2 = subtable.asFormat2() orelse return false;
            const cov = try f2.coverage();
            if (!CoverageClosure.intersects(cov, ctx.glyphs)) return false;
            try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
            return true;
        },
    }
}

/// Check whether a `PairPos` (GPOS Lookup Type 2) subtable applies to `ctx.glyphs`,
/// collecting covered glyphs that participate in at least one active pair.
pub fn closurePairPos(subtable: PairPos, ctx: *ClosureContext): bool! {
    switch (subtable.format) {
        PairPosFormat.Format1 => {
            const f1 = subtable.asFormat1() orelse return false;
            const cov = try f1.coverage();
            let covIndices = IntSet.empty();
            defer covIndices.deinit(ctx.allocator);
            try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
            if (covIndices.isEmpty()) return false;

            let matchedAny = false;
            let it = covIndices.iter();
            while (idxU32 := it.next()) {
                const idx = @as(usize, idxU32);
                const pairSet = f1.getPairSet(idx) catch continue;
                let p: usize = 0;
                while (p < pairSet.len()) {
                    const rec = pairSet.getRecord(p) catch {
                        p += 1;
                        continue;
                    };
                    if (ctx.glyphs.contains(@as(u32, rec.secondGlyph.raw))) {
                        matchedAny = true;
                        * = try ctx.outputGlyphs.insert(ctx.allocator, @as(u32, rec.secondGlyph.raw));
                        if (firstGid := CoverageClosure.glyphAtIndex(cov, @as(u16, @truncate(idxU32)))) {
                            * = try ctx.outputGlyphs.insert(ctx.allocator, @as(u32, firstGid.raw));
                        }
                    }
                    p += 1;
                }
            }
            return matchedAny;
        },
        PairPosFormat.Format2 => {
            const f2 = subtable.asFormat2() orelse return false;
            const cov = try f2.coverage();
            let coveredFirst = IntSet.empty();
            defer coveredFirst.deinit(ctx.allocator);
            try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &coveredFirst);
            if (coveredFirst.isEmpty()) return false;

            const cd1 = try f2.classDef1();
            const cd2 = try f2.classDef2();
            let activeC1 = IntSet.empty();
            defer activeC1.deinit(ctx.allocator);
            try ClassDefClosure.collectClasses(cd1, coveredFirst, ctx.allocator, &activeC1);

            let activeC2 = IntSet.empty();
            defer activeC2.deinit(ctx.allocator);
            try ClassDefClosure.collectClasses(cd2, ctx.glyphs, ctx.allocator, &activeC2);

            if (activeC1.isEmpty() || activeC2.isEmpty()) return false;
            try ctx.outputGlyphs.unionWith(ctx.allocator, coveredFirst);
            return true;
        },
    }
}

/// Check whether a `CursivePos` (GPOS Lookup Type 3) subtable intersects `ctx.glyphs`.
pub fn closureCursivePos(subtable: CursivePos, ctx: *ClosureContext): bool! {
    const cov = try subtable.coverage();
    if (!CoverageClosure.intersects(cov, ctx.glyphs)) return false;
    try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    return true;
}

/// Check whether a `MarkBasePos` (GPOS Lookup Type 4) subtable intersects `ctx.glyphs`
/// on both its mark coverage and base coverage.
pub fn closureMarkBasePos(subtable: MarkBasePos, ctx: *ClosureContext): bool! {
    const markCov = try subtable.markCoverage();
    const baseCov = try subtable.baseCoverage();
    if (!CoverageClosure.intersects(markCov, ctx.glyphs)) return false;
    if (!CoverageClosure.intersects(baseCov, ctx.glyphs)) return false;
    try CoverageClosure.intersectInto(markCov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    try CoverageClosure.intersectInto(baseCov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    return true;
}

/// Check whether a `MarkLigPos` (GPOS Lookup Type 5) subtable intersects `ctx.glyphs`
/// on both its mark coverage and ligature coverage.
pub fn closureMarkLigPos(subtable: MarkLigPos, ctx: *ClosureContext): bool! {
    const markCov = try subtable.markCoverage();
    const ligCov = try subtable.ligatureCoverage();
    if (!CoverageClosure.intersects(markCov, ctx.glyphs)) return false;
    if (!CoverageClosure.intersects(ligCov, ctx.glyphs)) return false;
    try CoverageClosure.intersectInto(markCov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    try CoverageClosure.intersectInto(ligCov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    return true;
}

/// Check whether a `MarkMarkPos` (GPOS Lookup Type 6) subtable intersects `ctx.glyphs`
/// on both its mark1 and mark2 coverages.
pub fn closureMarkMarkPos(subtable: MarkMarkPos, ctx: *ClosureContext): bool! {
    const mark1Cov = try subtable.mark1Coverage();
    const mark2Cov = try subtable.mark2Coverage();
    if (!CoverageClosure.intersects(mark1Cov, ctx.glyphs)) return false;
    if (!CoverageClosure.intersects(mark2Cov, ctx.glyphs)) return false;
    try CoverageClosure.intersectInto(mark1Cov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    try CoverageClosure.intersectInto(mark2Cov, ctx.glyphs, ctx.allocator, &ctx.outputGlyphs);
    return true;
}

/// Dispatch all nested `SequenceLookupRecord`s referenced by a matched contextual GPOS rule.
fn dispatchGposSequenceLookups(
    gpos: Gpos,
    records: SequenceLookupRecordArray,
    ctx: *ClosureContext,
): void! {
    let i: usize = 0;
    while (i < records.len()) {
        if (rec := records.get(i)) {
            * = try ctx.addLookup(rec.lookupListIndex);
            if (ctx.enterNested()) {
                defer ctx.leaveNested();
                try closureGposLookup(gpos, @as(usize, rec.lookupListIndex), ctx);
            }
        }
        i += 1;
    }
}

/// Apply lookup closure for `ContextPos` Format 1 (simple glyph contexts).
pub fn closureContextPosFormat1(gpos: Gpos, f1: ContextPosFormat1, ctx: *ClosureContext): void! {
    const cov = try f1.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= @as(usize, f1.ruleSetCount)) continue;
        const ruleSet = (f1.getRuleSet(idx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const inputSeq = rule.inputSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceGlyphsPresent(inputSeq, ctx.glyphs)) {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGposSequenceLookups(gpos, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply lookup closure for `ContextPos` Format 2 (class-based glyph contexts).
pub fn closureContextPosFormat2(gpos: Gpos, f2: ContextPosFormat2, ctx: *ClosureContext): void! {
    const cov = try f2.coverage();
    let coveredGlyphs = IntSet.empty();
    defer coveredGlyphs.deinit(ctx.allocator);
    try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &coveredGlyphs);
    if (coveredGlyphs.isEmpty()) return;

    const classDef = try f2.classDef();
    let firstClasses = IntSet.empty();
    defer firstClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(classDef, coveredGlyphs, ctx.allocator, &firstClasses);

    let allClasses = IntSet.empty();
    defer allClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(classDef, ctx.glyphs, ctx.allocator, &allClasses);

    let it = firstClasses.iter();
    while (clsU32 := it.next()) {
        const clsIdx = @as(usize, clsU32);
        if (clsIdx >= @as(usize, f2.classRuleSetCount)) continue;
        const ruleSet = (f2.getClassRuleSet(clsIdx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const inputSeq = rule.inputSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceClassesPresent(inputSeq, allClasses)) {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGposSequenceLookups(gpos, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply lookup closure for `ContextPos` Format 3 (coverage-based glyph contexts).
pub fn closureContextPosFormat3(gpos: Gpos, f3: ContextPosFormat3, ctx: *ClosureContext): void! {
    let i: usize = 0;
    while (i < @as(usize, f3.glyphCount)) {
        const cov = f3.getCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    const seqLookups = try f3.seqLookupRecords();
    try dispatchGposSequenceLookups(gpos, seqLookups, ctx);
}

/// Apply lookup closure for `ContextPos` (GPOS Lookup Type 7: Formats 1, 2, and 3).
pub fn closureContextPos(gpos: Gpos, subtable: ContextPos, ctx: *ClosureContext): void! {
    switch (subtable.format) {
        ContextFormat.Format1 => { if (f1 := subtable.asFormat1()) try closureContextPosFormat1(gpos, f1, ctx); },
        ContextFormat.Format2 => { if (f2 := subtable.asFormat2()) try closureContextPosFormat2(gpos, f2, ctx); },
        ContextFormat.Format3 => { if (f3 := subtable.asFormat3()) try closureContextPosFormat3(gpos, f3, ctx); },
    }
}

/// Apply lookup closure for `ChainedContextPos` Format 1 (simple glyph contexts).
pub fn closureChainedContextPosFormat1(gpos: Gpos, f1: ChainedContextPosFormat1, ctx: *ClosureContext): void! {
    const cov = try f1.coverage();
    let covIndices = IntSet.empty();
    defer covIndices.deinit(ctx.allocator);
    try CoverageClosure.collectIndices(cov, ctx.glyphs, ctx.allocator, &covIndices);
    let it = covIndices.iter();
    while (idxU32 := it.next()) {
        const idx = @as(usize, idxU32);
        if (idx >= @as(usize, f1.ruleSetCount)) continue;
        const ruleSet = (f1.getRuleSet(idx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const btSeq = rule.backtrackSequence() catch { r += 1; continue; };
            const inSeq = rule.inputSequence() catch { r += 1; continue; };
            const laSeq = rule.lookaheadSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceGlyphsPresent(btSeq, ctx.glyphs) &&
                ClassDefClosure.sequenceGlyphsPresent(inSeq, ctx.glyphs) &&
                ClassDefClosure.sequenceGlyphsPresent(laSeq, ctx.glyphs))
            {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGposSequenceLookups(gpos, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply lookup closure for `ChainedContextPos` Format 2 (class-based glyph contexts).
pub fn closureChainedContextPosFormat2(gpos: Gpos, f2: ChainedContextPosFormat2, ctx: *ClosureContext): void! {
    const cov = try f2.coverage();
    let coveredGlyphs = IntSet.empty();
    defer coveredGlyphs.deinit(ctx.allocator);
    try CoverageClosure.intersectInto(cov, ctx.glyphs, ctx.allocator, &coveredGlyphs);
    if (coveredGlyphs.isEmpty()) return;

    const inClassDef = try f2.inputClassDef();
    let firstClasses = IntSet.empty();
    defer firstClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(inClassDef, coveredGlyphs, ctx.allocator, &firstClasses);

    let activeInClasses = IntSet.empty();
    defer activeInClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(inClassDef, ctx.glyphs, ctx.allocator, &activeInClasses);

    const btClassDef = try f2.backtrackClassDef();
    let activeBtClasses = IntSet.empty();
    defer activeBtClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(btClassDef, ctx.glyphs, ctx.allocator, &activeBtClasses);

    const laClassDef = try f2.lookaheadClassDef();
    let activeLaClasses = IntSet.empty();
    defer activeLaClasses.deinit(ctx.allocator);
    try ClassDefClosure.collectClasses(laClassDef, ctx.glyphs, ctx.allocator, &activeLaClasses);

    let it = firstClasses.iter();
    while (clsU32 := it.next()) {
        const clsIdx = @as(usize, clsU32);
        if (clsIdx >= @as(usize, f2.classRuleSetCount)) continue;
        const ruleSet = (f2.getClassRuleSet(clsIdx) catch continue) orelse continue;
        let r: usize = 0;
        while (r < ruleSet.len()) {
            const rule = ruleSet.getRule(r) catch { r += 1; continue; };
            const btSeq = rule.backtrackSequence() catch { r += 1; continue; };
            const inSeq = rule.inputSequence() catch { r += 1; continue; };
            const laSeq = rule.lookaheadSequence() catch { r += 1; continue; };
            if (ClassDefClosure.sequenceClassesPresent(btSeq, activeBtClasses) &&
                ClassDefClosure.sequenceClassesPresent(inSeq, activeInClasses) &&
                ClassDefClosure.sequenceClassesPresent(laSeq, activeLaClasses))
            {
                const seqLookups = rule.seqLookupRecords() catch { r += 1; continue; };
                try dispatchGposSequenceLookups(gpos, seqLookups, ctx);
            }
            r += 1;
        }
    }
}

/// Apply lookup closure for `ChainedContextPos` Format 3 (coverage-based glyph contexts).
pub fn closureChainedContextPosFormat3(gpos: Gpos, f3: ChainedContextPosFormat3, ctx: *ClosureContext): void! {
    let i: usize = 0;
    while (i < @as(usize, f3.backtrackGlyphCount)) {
        const cov = f3.getBacktrackCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    i = 0;
    while (i < @as(usize, f3.inputGlyphCount)) {
        const cov = f3.getInputCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    i = 0;
    while (i < @as(usize, f3.lookaheadGlyphCount)) {
        const cov = f3.getLookaheadCoverage(i) catch return;
        if (!CoverageClosure.intersects(cov, ctx.glyphs)) return;
        i += 1;
    }
    const seqLookups = try f3.seqLookupRecords();
    try dispatchGposSequenceLookups(gpos, seqLookups, ctx);
}

/// Apply lookup closure for `ChainedContextPos` (GPOS Lookup Type 8: Formats 1, 2, and 3).
pub fn closureChainedContextPos(gpos: Gpos, subtable: ChainedContextPos, ctx: *ClosureContext): void! {
    switch (subtable.format) {
        ContextFormat.Format1 => { if (f1 := subtable.asFormat1()) try closureChainedContextPosFormat1(gpos, f1, ctx); },
        ContextFormat.Format2 => { if (f2 := subtable.asFormat2()) try closureChainedContextPosFormat2(gpos, f2, ctx); },
        ContextFormat.Format3 => { if (f3 := subtable.asFormat3()) try closureChainedContextPosFormat3(gpos, f3, ctx); },
    }
}

/// Evaluate a single GPOS lookup (unwrapping `ExtensionPos` Type 9 automatically),
/// collecting reachable nested lookups into `ctx.lookupIndices` and covered
/// positioning glyphs into `ctx.outputGlyphs`.
pub fn closureGposLookup(
    gpos: Gpos,
    lookupIndex: usize,
    ctx: *ClosureContext,
): void! {
    if (!ctx.withinVisitBudget()) return;
    const ll = try gpos.lookupList();
    if (lookupIndex >= ll.len()) return;

    const lookupIdxU32 = @as(u32, @truncate(lookupIndex));
    if (ctx.visitedLookups.contains(lookupIdxU32)) {
        return;
    }
    * = try ctx.visitedLookups.insert(ctx.allocator, lookupIdxU32);
    ctx.stats.lookupsVisited += 1;

    const lookup = try ll.getLookup(lookupIndex);
    let s: usize = 0;
    while (s < lookup.len()) {
        const resolved = gpos.resolveSubtable(lookup, s) catch {
            s += 1;
            continue;
        };
        ctx.stats.subtablesVisited += 1;
        switch (resolved.lookupType) {
            GposLookupType.Single => {
                if (st := SinglePos.read(resolved.data) catch null) {
                    * = try closureSinglePos(st, ctx);
                }
            },
            GposLookupType.Pair => {
                if (st := PairPos.read(resolved.data) catch null) {
                    * = try closurePairPos(st, ctx);
                }
            },
            GposLookupType.Cursive => {
                if (st := CursivePos.read(resolved.data) catch null) {
                    * = try closureCursivePos(st, ctx);
                }
            },
            GposLookupType.MarkToBase => {
                if (st := MarkBasePos.read(resolved.data) catch null) {
                    * = try closureMarkBasePos(st, ctx);
                }
            },
            GposLookupType.MarkToLigature => {
                if (st := MarkLigPos.read(resolved.data) catch null) {
                    * = try closureMarkLigPos(st, ctx);
                }
            },
            GposLookupType.MarkToMark => {
                if (st := MarkMarkPos.read(resolved.data) catch null) {
                    * = try closureMarkMarkPos(st, ctx);
                }
            },
            GposLookupType.Context => {
                if (st := ContextPos.read(resolved.data) catch null) {
                    try closureContextPos(gpos, st, ctx);
                }
            },
            GposLookupType.ChainedContext => {
                if (st := ChainedContextPos.read(resolved.data) catch null) {
                    try closureChainedContextPos(gpos, st, ctx);
                }
            },
            GposLookupType.Extension => {
                // Already unwrapped by `gpos.resolveSubtable`; nested extensions are invalid.
            },
        }
        s += 1;
    }
}

/// Collect all reachable GPOS lookups and covered positioning glyphs for `ctx.glyphs`
/// starting from `ctx.lookupIndices`.
///
/// Since GPOS does not introduce new glyph IDs, this computes the transitive
/// closure over nested `ContextPos`/`ChainedContextPos` lookups in `ctx.lookupIndices`
/// and records covered positioning glyphs in `ctx.outputGlyphs`.
pub fn closureGpos(gpos: Gpos, ctx: *ClosureContext): void! {
    if (ctx.glyphs.isEmpty() || ctx.lookupIndices.isEmpty()) {
        return;
    }
    ctx.visitedLookups.clear();
    ctx.outputGlyphs.clear();
    ctx.depth = 0;

    let worklist = try ctx.lookupIndices.clone(ctx.allocator);
    defer worklist.deinit(ctx.allocator);

    ctx.stats.iterations += 1;
    let it = worklist.iter();
    while (lookupIdxU32 := it.next()) {
        try closureGposLookup(gpos, @as(usize, lookupIdxU32), ctx);
        if (!ctx.withinVisitBudget()) break;
    }
}

/// High-level GPOS closure: selects features & lookups according to `filter`,
/// then runs `closureGpos`.
pub fn closureGposWithFeatures(
    gpos: Gpos,
    filter: FeatureFilter,
    varStore: ItemVariationStore?,
    ctx: *ClosureContext,
): void! {
    try collectGposFeaturesAndLookups(gpos, filter, varStore, ctx);
    try closureGpos(gpos, ctx);
}

// ============================================================================
// Combined GSUB + GPOS Layout Closure Pipeline
// ============================================================================

/// Result of running a full OpenType Layout closure across GSUB and GPOS.
pub struct LayoutClosureResult {
    /// Final closed set of reachable glyph IDs (initial glyphs ∪ GSUB outputs).
    pub glyphs: IntSet;
    /// Reachable GSUB lookup list indices.
    pub gsubLookups: IntSet;
    /// Active GSUB feature list indices.
    pub gsubFeatures: IntSet;
    /// Reachable GPOS lookup list indices.
    pub gposLookups: IntSet;
    /// Active GPOS feature list indices.
    pub gposFeatures: IntSet;
    /// Subset of `glyphs` actually covered by active GPOS positioning lookups.
    pub gposCoveredGlyphs: IntSet;
    /// GSUB closure telemetry.
    pub gsubStats: ClosureStats;
    /// GPOS closure telemetry.
    pub gposStats: ClosureStats;

    pub static fn empty(): LayoutClosureResult {
        return LayoutClosureResult {
            glyphs: IntSet.empty(),
            gsubLookups: IntSet.empty(),
            gsubFeatures: IntSet.empty(),
            gposLookups: IntSet.empty(),
            gposFeatures: IntSet.empty(),
            gposCoveredGlyphs: IntSet.empty(),
            gsubStats: ClosureStats.zero(),
            gposStats: ClosureStats.zero(),
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.glyphs.deinit(allocator);
        _.gsubLookups.deinit(allocator);
        _.gsubFeatures.deinit(allocator);
        _.gposLookups.deinit(allocator);
        _.gposFeatures.deinit(allocator);
        _.gposCoveredGlyphs.deinit(allocator);
    }
}

/// Execute a combined OpenType Layout closure across optional `Gsub`, `Gpos`,
/// and `Gdef` tables.
///
/// 1. Resolves `ItemVariationStore` from `gdef` (if v1.3+) for `ConditionFormat2`.
/// 2. Runs GSUB fixed-point closure to expand `initialGlyphs` with all reachable
///    substituted glyphs and contextual lookups.
/// 3. Runs GPOS closure over the expanded glyph set to collect all reachable
///    positioning lookups and covered glyphs.
pub fn closureLayout(
    allocator: std.mem.Allocator,
    initialGlyphs: IntSet,
    gsubOpt: Gsub?,
    gposOpt: Gpos?,
    gdefOpt: Gdef?,
    filter: FeatureFilter,
): LayoutClosureResult! {
    let result = LayoutClosureResult.empty();
    errdefer result.deinit(allocator);
    try result.glyphs.unionWith(allocator, initialGlyphs);

    // Optional ItemVariationStore from GDEF v1.3+ for ConditionFormat2 evaluation.
    let varStore: ItemVariationStore? = null;
    if (gdef := gdefOpt) {
        if (ivsData := gdef.itemVarStoreData() catch null) {
            varStore = ItemVariationStore.read(ivsData) catch null;
        }
    }

    // Phase 1: GSUB fixed-point glyph & lookup closure.
    if (gsub := gsubOpt) {
        let gsubCtx = try ClosureContext.initWithGlyphs(allocator, result.glyphs);
        defer gsubCtx.deinit();
        try closureGsubWithFeatures(gsub, filter, varStore, &gsubCtx);
        try result.glyphs.unionWith(allocator, gsubCtx.glyphs);
        try result.gsubLookups.unionWith(allocator, gsubCtx.lookupIndices);
        try result.gsubFeatures.unionWith(allocator, gsubCtx.featureIndices);
        result.gsubStats = gsubCtx.stats;
    }

    // Phase 2: GPOS lookup & covered-glyph closure over the expanded glyph set.
    if (gpos := gposOpt) {
        let gposCtx = try ClosureContext.initWithGlyphs(allocator, result.glyphs);
        defer gposCtx.deinit();
        try closureGposWithFeatures(gpos, filter, varStore, &gposCtx);
        try result.gposLookups.unionWith(allocator, gposCtx.lookupIndices);
        try result.gposFeatures.unionWith(allocator, gposCtx.featureIndices);
        try result.gposCoveredGlyphs.unionWith(allocator, gposCtx.outputGlyphs);
        result.gposStats = gposCtx.stats;
    }

    return result;
}
