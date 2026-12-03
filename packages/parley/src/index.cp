// Source: /data/dev/capsurf/vendor/parley/{parley,fontique,parley_engine,parlance,attributed_text,parley_data,parley_emoji}/src/lib.rs
// Unified public exports for pure CP parley 7-crate rich-text inline layout workspace + fontique.
// Aligned 1:1 with crates.io:parley 0.11.0 workspace.

// Legacy core modules (100% backward-compatible star exports).
export * from "./style.cp";
export * from "./fontique.cp";
export * from "./bidi.cp";
export * from "./layout.cp";

// Extended fontique matching & charmap modules.
export * from "./fontique_matching.cp";
export * from "./fontique_charmap.cp";

// Style resolution (explicit export list to avoid `StyleRange` collision with layout.cp).
export {
    FontVariation,
    FontFeature,
    LineBreak,
    CollapsedSpace,
    TextTransform,
    nearlyEqF32,
    nearlyEqOptF32,
    StyleProperty,
    INVALID_RESOLVED_ID,
    ResolvedDecoration,
    ResolvedStyle,
    STYLE_PROPERTY_COUNT,
    StyleSet,
    StyleSpan,
    StyleRun,
    RangedStyle,
    RangedProperty,
    ResolveContext,
    isSegmentBreak,
    isCollapsibleWhitespace,
    applyTextTransform,
    normalizeWhiteSpace,
    RangedStyleStack,
    RangedStyleBuilder,
    TreeInlineBox,
    TreeStyleBuilder,
} from "./resolve.cp";

// Cluster, run metrics, spacing & layout data (explicit export list to avoid `BreakReason`/`LineMetrics` collision with layout.cp).
export {
    Whitespace,
    ClusterSide,
    Affinity,
    ClusterPath,
    CLUSTER_FLAG_WORD_BOUNDARY,
    CLUSTER_FLAG_LIGATURE_START,
    CLUSTER_FLAG_LIGATURE_CONT,
    CLUSTER_FLAG_PUNCTUATION,
    CLUSTER_FLAG_EMOJI,
    CLUSTER_FLAG_DEFAULT_IGNORABLE,
    CLUSTER_FLAG_SOFT_LINE_BREAK,
    CLUSTER_FLAG_HARD_LINE_BREAK,
    CLUSTER_FLAG_INLINE_BOX,
    ClusterInfo,
    RunMetrics,
    BoxMetrics,
    StyleMetrics,
    isLineRelativeAlign,
    shiftFromParent,
    resolveStyleMetrics,
    InlineBoxPlacement,
    computeInlineBoxPlacement,
    Gaps,
    Justification,
    SpacingResolver,
    ClusterData,
    RunData,
    LineData,
    ClusterHit,
    Cluster,
    ClusterLayout,
} from "./cluster.cp";

// Disambiguated aliases for colliding symbols from resolve.cp & cluster.cp.
import * as resolve_mod from "./resolve.cp";
import * as cluster_mod from "./cluster.cp";

pub const ResolveStyleRange = resolve_mod.StyleRange;
pub const ClusterBreakReason = cluster_mod.BreakReason;
pub const ClusterLineMetrics = cluster_mod.LineMetrics;

// Editing, selection, cursor, and PlainEditor.
export * from "./editing.cp";

// Itemization, font selection, and text shaping engine.
export * from "./shaper.cp";

// UAX #14 line breaking, inline box placement, hanging whitespace, and full alignment.
export * from "./line_break.cp";

// Parlance OpenType tags, BCP-47 languages, ISO 15924 scripts, CSS font settings/stacks, BiDi levels.
export * from "./parlance_types.cp";

// Parley Data: PackTab compressed Unicode property tables (GeneralCategory, GraphemeClusterBreak, BidiClass).
export * from "./parley_data.cp";

// AttributedText: multi-track attributed text storage & sweep-line attribute segmentation.
export * from "./attributed_text.cp";

// Parley Emoji: UTS #51 13x14 DFA emoji sequence segmentation.
export * from "./emoji_dfa.cp";

// Parley Engine: text analysis, UAX #14 break overrides, itemization, LRU cache, and full UAX #9 BiDi.
export * from "./engine_analysis.cp";
export * from "./engine_bidi.cp";

// Parley Engine shaping atoms & cache (explicit export to avoid `EngineTextRange` collision with engine_analysis.cp).
export {
    AtomRange,
    EngineUsizeRange,
    EngineWhitespace,
    AtomKind,
    EngineNormalizedCoord,
    EngineFontInstance,
    utf8LenForCodepoint,
    EngineCharacterFlags,
    EngineCharacter,
    ShapedClusterFlags,
    ShapedGlyphData,
    ShapedClusterData,
    EngineFontMetrics,
    ShapedRunData,
    EngineShapeData,
    ShapedClusterGlyphs,
    ShapedSlice,
    ShapingAtoms,
    ShapingAtom,
    EngineGraphemeFlags,
    EngineGrapheme,
    EngineGraphemes,
    ShapeDataKey,
    ShapeInstanceKey,
    ShapeInstanceId,
    fnv1aHashBytes,
    hashFontFeatures,
    hashFontVariations,
    ShapeCacheKey,
    ShapeCacheEntry,
    EngineShapeCache,
} from "./engine_atom.cp";

// Parley Engine incremental reshaper & shaped text (explicit export to avoid `EngineCharInfo` collision with engine_analysis.cp).
export {
    EngineSegment,
    EngineShapeOptions,
    EngineGlyphInfo,
    EngineGlyphPosition,
    EngineBufferInputChar,
    EngineGlyphBuffer,
    PushGlyphBufferResult,
    pushGlyphBuffer,
    ShapedText,
    ReshapedTextMark,
    ReshapedRun,
    ReshapedText,
    ReshapeEdit,
    ReshapeSpliceMode,
    ReshapeFragment,
    ReshapeLineStart,
    MeasureStartResult,
    ReshapeLineEnd,
    ReshapePendingLine,
    ReshapedLine,
    ReshapePlan,
    CachedEditSignature,
    ReshapeCachedFragment,
    ReshapeFragmentCache,
    EngineReshaper,
} from "./engine_reshape.cp";

// Fontique full collection/query/fallback/scanner/source cache & pure-CP cross-platform OS font backends.
export * from "./fontique_collection.cp";
export * from "./fontique_backends.cp";

// Parley high-order layout spacing, style metrics, whitespace collapser & alignment solver
// (explicit export to avoid `BoxMetrics`/`StyleMetrics`/`InlineBoxPlacement`/`shiftFromParent`/`computeInlineBoxPlacement` collision with cluster.cp).
export {
    FontFaceMetrics,
    SpanMetrics,
    AlignmentBaseline,
    BaselineShift,
    DetailedVerticalAlign,
    StyleMetricsInput,
    resolveStyleMetricsTable,
    computeInlineBoxTop,
    WhitespaceMode,
    whitespaceHangs,
    HangingKind,
    classifyWhitespaceHanging,
    AtomClusterMetrics,
    AtomHangingResult,
    atomHangingAdvance,
    TrailingHangingMetrics,
    WhitespaceCollapser,
    isWordSeparator,
    SpacingGaps,
    Spacing,
    SpacingJustification,
    ShapedAtomSpan,
    EffectiveSpacing,
    RunGaps,
    pushClusterGaps,
    SpacingProcessor,
    LayoutAlignmentOptions,
    JustifyOpportunityKind,
    JustifySlot,
    LineAlignInput,
    LineAlignResult,
    AlignmentSolver,
} from "./layout_spacing.cp";

// Parley PlainEditor & PlainEditorDriver (IME compose, pointer hit-testing, word/line/text editing).
export * from "./editor_driver.cp";

// Disambiguated aliases for colliding symbols across engine_atom, engine_reshape, and layout_spacing.
import * as engine_atom_mod from "./engine_atom.cp";
import * as engine_reshape_mod from "./engine_reshape.cp";
import * as layout_spacing_mod from "./layout_spacing.cp";

pub const AtomTextRange = engine_atom_mod.EngineTextRange;
pub const ReshapeCharInfo = engine_reshape_mod.EngineCharInfo;
pub const SpacingBoxMetrics = layout_spacing_mod.BoxMetrics;
pub const SpacingStyleMetrics = layout_spacing_mod.StyleMetrics;
pub const SpacingInlineBoxPlacement = layout_spacing_mod.InlineBoxPlacement;
pub const spacingShiftFromParent = layout_spacing_mod.shiftFromParent;
pub const spacingComputeInlineBoxPlacement = layout_spacing_mod.computeInlineBoxPlacement;
