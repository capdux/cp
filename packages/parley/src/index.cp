// Unified public exports for pure CP parley rich-text inline layout engine + fontique.
// Aligned with crates.io:parley 0.11.0.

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
