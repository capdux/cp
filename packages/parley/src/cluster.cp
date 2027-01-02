// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/{cluster.rs,data.rs,run.rs,style_metrics.rs,spacing.rs,whitespace.rs}
// Pure CP cluster, run, style metrics, and spacing resolution for parley.
// 1:1 port of parley::layout::{cluster.rs, data.rs, run.rs, style_metrics.rs, spacing.rs, whitespace.rs}.

import { ManagedVec } from "cap:col";
import {
    LineHeight,
    VerticalAlign,
    InlineBox,
} from "./style.cp";

import {
    StyleRange,
    ResolvedStyle,
} from "./resolve.cp";

// ============================================================================
// Whitespace, BreakReason, Affinity, ClusterSide, ClusterPath, ClusterInfo
// ============================================================================

/// Classification of whitespace characters for layout, line breaking, and spacing.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Whitespace {
    /// Not a whitespace character.
    None,
    /// ASCII space (`U+0020`).
    Space,
    /// No-break space (`U+00A0`).
    NoBreakSpace,
    /// Horizontal tab (`U+0009`).
    Tab,
    /// Other Unicode whitespace (e.g. ideographic space `U+3000`, en/em space).
    Other,
    /// Mandatory line break / newline (`\n`, `\r`, `U+2028`, `U+2029`).
    Newline,

    /// Returns `true` if this whitespace is a space or no-break space.
    fn isSpaceOrNbsp(): bool {
        return _ == .Space || _ == .NoBreakSpace;
    }

    /// Returns `true` if this value represents any kind of whitespace.
    fn isAnyWhitespace(): bool {
        return _ != .None;
    }

    /// Returns `true` if this whitespace is a CSS Text 3 § 7.1 word separator
    /// (space or no-break space, eligible for `word-spacing` and justification).
    fn isWordSeparator(): bool {
        return _ == .Space || _ == .NoBreakSpace;
    }
}

/// The cause of a line break at the end of a line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum BreakReason {
    /// The line ended at the end of the text with no break.
    None,
    /// The line broke at a regular UAX #14 soft wrap opportunity.
    Regular,
    /// The line broke at an explicit/forced line break (e.g. `\n`).
    Explicit,
    /// The line broke at an emergency break opportunity (e.g. `overflow-wrap`).
    Emergency,
}

/// Defines the visual side of the cluster for hit testing.
///
/// See `ClusterLayout.clusterFromPoint`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum ClusterSide {
    /// Cluster was hit on the left half.
    Left,
    /// Cluster was hit on the right half.
    Right,
}

/// Determines how a cursor attaches to a cluster.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum Affinity {
    /// Cursor is attached to the character that is logically following in the
    /// text stream.
    Downstream,
    /// Cursor is attached to the character that is logically preceding in the
    /// text stream.
    Upstream,

    /// Returns the opposite affinity (`Downstream` <-> `Upstream`).
    fn invert(): Affinity {
        return switch (_) {
            .Downstream => .Upstream,
            .Upstream => .Downstream,
        };
    }
}

/// Index-based path to a cluster within a layout.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClusterPath {
    /// Index of the line containing this cluster.
    line_index: u32 = 0;
    /// Index of the run (within the owning line) containing this cluster.
    run_index: u32 = 0;
    /// Index of the grapheme cluster within the owning run.
    cluster_index: u32 = 0;

    /// Creates a path from the index of a line within a layout, the index of a
    /// run within that line, and the index of a grapheme cluster within that run.
    ///
    /// The path is not validated against any layout: use `ClusterLayout.clusterAtPath`
    /// or `ClusterPath.cluster` to resolve it.
    static fn new(line_index: u32, run_index: u32, cluster_index: u32): ClusterPath {
        return ClusterPath{
            line_index: line_index,
            run_index: run_index,
            cluster_index: cluster_index,
        };
    }

    /// Returns the index of the line containing this cluster.
    fn lineIndex(): usize {
        return _.line_index as usize;
    }

    /// Returns the index of the run (within the owning line) containing this
    /// cluster.
    fn runIndex(): usize {
        return _.run_index as usize;
    }

    /// Returns the index of the cluster within its owning run.
    fn clusterIndex(): usize {
        return _.cluster_index as usize;
    }

    /// Returns the cluster for this path and the specified layout.
    fn cluster(layout: *const ClusterLayout): Cluster? {
        return layout.clusterAtPath(_);
    }

    /// Returns `true` if two `ClusterPath` values refer to the exact same indices.
    fn eql(other: ClusterPath): bool {
        return _.line_index == other.line_index &&
            _.run_index == other.run_index &&
            _.cluster_index == other.cluster_index;
    }
}

/// Bitflag indicating the cluster starts a word boundary (UAX #29).
pub const CLUSTER_FLAG_WORD_BOUNDARY: u16 = 1 << 0;
/// Bitflag indicating the cluster is the beginning of a multi-cluster ligature.
pub const CLUSTER_FLAG_LIGATURE_START: u16 = 1 << 1;
/// Bitflag indicating the cluster is a ligature continuation.
pub const CLUSTER_FLAG_LIGATURE_CONT: u16 = 1 << 2;
/// Bitflag indicating the cluster represents punctuation.
pub const CLUSTER_FLAG_PUNCTUATION: u16 = 1 << 3;
/// Bitflag indicating the cluster is an emoji sequence.
pub const CLUSTER_FLAG_EMOJI: u16 = 1 << 4;
/// Bitflag indicating the cluster starts with a default-ignorable codepoint.
pub const CLUSTER_FLAG_DEFAULT_IGNORABLE: u16 = 1 << 5;
/// Bitflag indicating a soft line break opportunity precedes this cluster.
pub const CLUSTER_FLAG_SOFT_LINE_BREAK: u16 = 1 << 6;
/// Bitflag indicating this cluster is a mandatory/hard line break.
pub const CLUSTER_FLAG_HARD_LINE_BREAK: u16 = 1 << 7;
/// Bitflag indicating this cluster is an inline box placeholder (`U+FFFC`).
pub const CLUSTER_FLAG_INLINE_BOX: u16 = 1 << 8;

/// Compact per-cluster classification flags and whitespace category.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClusterInfo {
    /// Whitespace classification for the cluster's leading character.
    whitespace: Whitespace = .None;
    /// Bitmask of `CLUSTER_FLAG_*` properties.
    flags: u16 = 0;

    /// Creates an empty `ClusterInfo` with no whitespace and no flags set.
    static fn empty(): ClusterInfo {
        return ClusterInfo{};
    }

    /// Classifies a single Unicode scalar value and word-boundary hint into `ClusterInfo`.
    static fn fromCodepoint(cp: u21, is_word_boundary: bool): ClusterInfo {
        let info = ClusterInfo{};
        if (cp == '\n' || cp == '\r' || cp == 0x2028 || cp == 0x2029) {
            info.whitespace = .Newline;
            info.flags |= CLUSTER_FLAG_HARD_LINE_BREAK;
        } else if (cp == ' ') {
            info.whitespace = .Space;
        } else if (cp == 0x00A0) {
            info.whitespace = .NoBreakSpace;
        } else if (cp == '\t') {
            info.whitespace = .Tab;
        } else if (cp == 0x3000 || cp == 0x2000 || cp == 0x2002 || cp == 0x2003) {
            info.whitespace = .Other;
        } else if (cp == 0xFFFC) {
            info.flags |= CLUSTER_FLAG_INLINE_BOX;
        } else if (isAsciiPunctuation(cp)) {
            info.flags |= CLUSTER_FLAG_PUNCTUATION;
        } else if (cp >= 0x1F300 && cp <= 0x1FAFF) {
            info.flags |= CLUSTER_FLAG_EMOJI;
        } else if (cp == 0x200B || cp == 0x200C || cp == 0x200D || cp == 0xFEFF) {
            info.flags |= CLUSTER_FLAG_DEFAULT_IGNORABLE;
        }
        if (is_word_boundary) {
            info.flags |= CLUSTER_FLAG_WORD_BOUNDARY;
        }
        return info;
    }

    /// Returns `true` if the cluster is any kind of whitespace.
    fn isWhitespace(): bool {
        return _.whitespace.isAnyWhitespace();
    }

    /// Returns `true` if the cluster is a space or no-break space.
    fn isSpaceOrNbsp(): bool {
        return _.whitespace.isSpaceOrNbsp();
    }

    /// Returns `true` if the cluster is a hard line break.
    fn isHardLineBreak(): bool {
        return _.whitespace == .Newline || (_.flags & CLUSTER_FLAG_HARD_LINE_BREAK) != 0;
    }

    /// Returns `true` if the cluster is marked as a soft line break opportunity.
    fn isSoftLineBreak(): bool {
        return (_.flags & CLUSTER_FLAG_SOFT_LINE_BREAK) != 0;
    }

    /// Returns `true` if the cluster is a word boundary.
    fn isWordBoundary(): bool {
        return (_.flags & CLUSTER_FLAG_WORD_BOUNDARY) != 0;
    }

    /// Returns `true` if the cluster is the beginning of a ligature.
    fn isLigatureStart(): bool {
        return (_.flags & CLUSTER_FLAG_LIGATURE_START) != 0;
    }

    /// Returns `true` if the cluster is a ligature continuation.
    fn isLigatureContinuation(): bool {
        return (_.flags & CLUSTER_FLAG_LIGATURE_CONT) != 0;
    }

    /// Returns `true` if the cluster is punctuation.
    fn isPunctuation(): bool {
        return (_.flags & CLUSTER_FLAG_PUNCTUATION) != 0;
    }

    /// Returns `true` if the cluster is an emoji sequence.
    fn isEmoji(): bool {
        return (_.flags & CLUSTER_FLAG_EMOJI) != 0;
    }

    /// Returns `true` if the cluster starts with a default-ignorable character.
    fn isDefaultIgnorable(): bool {
        return (_.flags & CLUSTER_FLAG_DEFAULT_IGNORABLE) != 0;
    }

    /// Returns `true` if the cluster is an inline box placeholder (`U+FFFC`).
    fn isInlineBox(): bool {
        return (_.flags & CLUSTER_FLAG_INLINE_BOX) != 0;
    }
}

fn isAsciiPunctuation(cp: u21): bool {
    return (cp >= 0x21 && cp <= 0x2F) ||
        (cp >= 0x3A && cp <= 0x40) ||
        (cp >= 0x5B && cp <= 0x60) ||
        (cp >= 0x7B && cp <= 0x7E);
}

// ============================================================================
// RunMetrics, BoxMetrics, StyleMetrics, InlineBoxPlacement (style_metrics.rs)
// ============================================================================

/// Font-derived vertical and decoration metrics for a shaped run.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RunMetrics {
    /// Distance above the baseline to the top of the font's content area.
    ascent: f32 = 12.0;
    /// Distance below the baseline to the bottom of the font's content area.
    descent: f32 = 4.0;
    /// Recommended extra line gap (leading) from the font metrics.
    leading: f32 = 0.0;
    /// Font x-height, used by `vertical-align: middle`.
    x_height: f32 = 8.0;
    /// Font cap-height.
    cap_height: f32 = 11.0;
    /// Recommended offset of the underline decoration relative to the baseline.
    underline_offset: f32 = -2.0;
    /// Recommended thickness of the underline decoration.
    underline_size: f32 = 1.0;
    /// Recommended offset of the strikethrough decoration relative to the baseline.
    strikethrough_offset: f32 = 5.0;
    /// Recommended thickness of the strikethrough decoration.
    strikethrough_size: f32 = 1.0;

    /// Synthesizes fallback `RunMetrics` from `font_size` when no concrete font is available.
    static fn fallback(font_size: f32): RunMetrics {
        const ascent = font_size * 0.8;
        const descent = font_size * 0.2;
        const line_gap = font_size * 0.15;
        return RunMetrics{
            ascent: ascent,
            descent: descent,
            leading: line_gap,
            x_height: ascent * 0.56,
            cap_height: ascent * 0.72,
            underline_offset: -(font_size * 0.1),
            underline_size: if (font_size * 0.06 < 1.0) 1.0 else font_size * 0.06,
            strikethrough_offset: ascent * 0.35,
            strikethrough_size: if (font_size * 0.06 < 1.0) 1.0 else font_size * 0.06,
        };
    }

    /// Returns the font's natural line height (`ascent + descent + leading`).
    fn lineHeight(): f32 {
        return _.ascent + _.descent + _.leading;
    }

    /// Resolves a CSS `LineHeight` value against this font's natural line height,
    /// optionally quantizing the result to whole pixels.
    fn resolveLineHeight(lh: LineHeight, font_size: f32, quantize: bool): f32 {
        const raw = lh.resolve(font_size, _.lineHeight());
        return if (quantize) @round(raw) else raw;
    }
}

/// The line-height expanded box of a font at a resolved `line-height`: the font's content area
/// (`ascent`/`descent`) with the leading distributed around it (`over`/`under`).
///
/// All distances are measured from the box's own baseline; `over`/`ascent` extend upwards,
/// `under`/`descent` downwards.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoxMetrics {
    /// Ascent of the font (the top of the content area).
    ascent: f32 = 0.0;
    /// Descent of the font (the bottom of the content area).
    descent: f32 = 0.0;
    /// Distance from the baseline to the top of the line-height expanded box.
    over: f32 = 0.0;
    /// Distance from the baseline to the bottom of the line-height expanded box.
    under: f32 = 0.0;

    /// The box of `font` expanded to `line_height`.
    ///
    /// The half-leading is distributed as in CSS 2 §10.8.1. With `quantize`, ascent and descent
    /// are rounded to whole pixels and the leading above the baseline is floored, mirroring how
    /// text runs are placed.
    static fn fromFont(font: RunMetrics, line_height: f32, quantize: bool): BoxMetrics {
        const ascent = if (quantize) @round(font.ascent) else font.ascent;
        const descent = if (quantize) @round(font.descent) else font.descent;
        const half_leading = (line_height - (ascent + descent)) * 0.5;
        const over = if (quantize) ascent + @floor(half_leading) else ascent + half_leading;
        return BoxMetrics{
            ascent: ascent,
            descent: descent,
            over: over,
            under: line_height - over,
        };
    }
}

/// Metrics of the span box generated by one style table entry.
///
/// All distances are in layout units and measured from the box's own baseline; `over`/`ascent`
/// extend upwards, `under`/`descent` downwards.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct StyleMetrics {
    /// Ascent of the first available font (the top of the content area).
    ascent: f32 = 0.0;
    /// Descent of the first available font (the bottom of the content area).
    descent: f32 = 0.0;
    /// Effective leading (`line_height - (ascent + descent)`).
    leading: f32 = 0.0;
    /// x-height of the first available font, used by `vertical-align: middle`.
    x_height: f32 = 0.0;
    /// Distance from the baseline to the top of the line-height expanded span box.
    over: f32 = 0.0;
    /// Distance from the baseline to the bottom of the line-height expanded span box.
    under: f32 = 0.0;
    /// Offset of this box's baseline above the baseline of the root of the
    /// independent aligned subtree it belongs to.
    baseline_offset: f32 = 0.0;
    /// `baseline_offset` before quantization. Children accumulate their shifts from this
    /// so that rounding never compounds along the ancestor chain.
    exact_baseline_offset: f32 = 0.0;
    /// Style index of the root of the independent aligned subtree this box belongs to: the
    /// nearest ancestor (or self) with `vertical-align: top | bottom`, or `0` (the root span box)
    /// if there is none.
    aligned_subtree_root: u16 = 0;
    /// Style index of the parent span; always less than the span's own index, except for the
    /// root (index `0`), whose parent is `0`.
    parent: u16 = 0;
    /// The style's font size, against which `sub`/`super` of children are resolved.
    font_size: f32 = 16.0;
    /// Resolved underline offset for this style.
    underline_offset: f32 = -2.0;
    /// Resolved underline thickness for this style.
    underline_size: f32 = 1.0;
    /// Resolved strikethrough offset for this style.
    strikethrough_offset: f32 = 5.0;
    /// Resolved strikethrough thickness for this style.
    strikethrough_size: f32 = 1.0;

    /// The font-derived metrics of a span box: its `BoxMetrics` and x-height. The remaining
    /// fields describe the box's place in the style tree and are filled in by
    /// `resolveStyleMetrics`.
    static fn fromFont(font: RunMetrics, line_height: f32, font_size: f32, quantize: bool): StyleMetrics {
        const bm = BoxMetrics.fromFont(font, line_height, quantize);
        // Fonts without an OS/2.sxHeight get the same 0.56 estimate Gecko and Blink use.
        const x_h = if (font.x_height > 0.0) font.x_height else bm.ascent * 0.56;
        return StyleMetrics{
            ascent: bm.ascent,
            descent: bm.descent,
            leading: line_height - (bm.ascent + bm.descent),
            x_height: if (quantize) @round(x_h) else x_h,
            over: bm.over,
            under: bm.under,
            baseline_offset: 0.0,
            exact_baseline_offset: 0.0,
            aligned_subtree_root: 0,
            parent: 0,
            font_size: font_size,
            underline_offset: font.underline_offset,
            underline_size: font.underline_size,
            strikethrough_offset: font.strikethrough_offset,
            strikethrough_size: font.strikethrough_size,
        };
    }
}

/// Returns `true` if `va` aligns relative to the line box (`Top` or `Bottom`) rather than the parent.
pub fn isLineRelativeAlign(va: VerticalAlign): bool {
    return va == .Top || va == .Bottom;
}

/// The baseline shift (positive upwards) of a box extending `over` above and `under` below its
/// baseline, relative to the baseline of its `parent` span box, for a parent-relative
/// `vertical-align` value. Line-relative values (`Top`, `Bottom`) yield no shift.
pub fn shiftFromParent(va: VerticalAlign, over: f32, under: f32, parent: StyleMetrics): f32 {
    return switch (va) {
        .Baseline => 0.0,
        .TextTop => parent.ascent - over,
        .TextBottom => under - parent.descent,
        .Middle => (parent.x_height * 0.5) - ((over - under) * 0.5),
        // Sub/Super constants as used by WebKit and Blink.
        .Sub => -(parent.font_size / 5.0),
        .Super => parent.font_size / 3.0,
        .Top => 0.0,
        .Bottom => 0.0,
        .Offset => |off| off,
    };
}

/// Resolves the `StyleMetrics` of every style in `styles`, in table order.
///
/// Relies on the style table being ordered parent-first (`style.parent <= index`), which both
/// style builders guarantee.
pub fn resolveStyleMetrics(
    allocator: std.mem.Allocator,
    styles: []const ResolvedStyle,
    quantize: bool,
    out: *ManagedVec<StyleMetrics>,
)! {
    if (out.buf.len == 0) out.alloc = allocator;
    out.clearRetainingCapacity();
    let idx: usize = 0;
    while (idx < styles.len) : (idx += 1) {
        const style = styles[idx];
        const font_metrics = RunMetrics.fallback(style.font_size);
        const lh = font_metrics.resolveLineHeight(style.line_height, style.font_size, quantize);
        let m = StyleMetrics.fromFont(font_metrics, lh, style.font_size, quantize);
        if (off := style.underline.offset) m.underline_offset = off;
        if (sz := style.underline.size) m.underline_size = sz;
        if (off := style.strikethrough.offset) m.strikethrough_offset = off;
        if (sz := style.strikethrough.size) m.strikethrough_size = sz;

        if (idx == 0) {
            // The root span box (the strut, CSS 2 §10.8).
            m.parent = 0;
            m.baseline_offset = 0.0;
            m.exact_baseline_offset = 0.0;
            m.aligned_subtree_root = 0;
        } else {
            // Never let a malformed table create an orphaned span; treat it as a child of the root.
            let parent_index: usize = style.parent as usize;
            if (parent_index >= idx) parent_index = 0;
            m.parent = @intCast(parent_index);
            const parent = out.items[parent_index];
            if (isLineRelativeAlign(style.vertical_align)) {
                m.baseline_offset = 0.0;
                m.exact_baseline_offset = 0.0;
                m.aligned_subtree_root = @intCast(idx);
            } else {
                const shift = shiftFromParent(style.vertical_align, m.over, m.under, parent);
                m.exact_baseline_offset = parent.exact_baseline_offset + shift;
                // Rounded once from the accumulated offset (not per level) so total error stays <= 0.5px.
                m.baseline_offset = if (quantize) @round(m.exact_baseline_offset) else m.exact_baseline_offset;
                m.aligned_subtree_root = parent.aligned_subtree_root;
            }
        }
        out.push(m)?;
    }
}

/// Where an in-flow `InlineBox` sits relative to the baseline of the independent aligned
/// subtree it belongs to.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct InlineBoxPlacement {
    /// Style index of the aligned subtree root (see `StyleMetrics.aligned_subtree_root`).
    aligned_subtree_root: u16 = 0;
    /// Offset of the box's baseline above the subtree root's baseline.
    baseline_offset: f32 = 0.0;
    /// Height of the box above its baseline.
    ascent: f32 = 0.0;
    /// Height of the box below its baseline.
    descent: f32 = 0.0;
}

/// Resolves the parent-relative alignment of `box` against the span box of the style
/// containing it (`parent_style`).
///
/// A box without an explicit baseline sits on the baseline, i.e. it is all ascent.
pub fn computeInlineBoxPlacement(
    box: InlineBox,
    baseline: f32?,
    parent_style: u16,
    style_metrics: []const StyleMetrics,
    quantize: bool,
): InlineBoxPlacement {
    const ascent = baseline ?? box.height;
    const descent = box.height - ascent;
    let parent = StyleMetrics{};
    const p_idx: usize = parent_style as usize;
    if (p_idx < style_metrics.len) {
        parent = style_metrics[p_idx];
    }
    const shift = shiftFromParent(box.vertical_align, ascent, descent, parent);
    const exact_offset = parent.exact_baseline_offset + shift;
    return InlineBoxPlacement{
        aligned_subtree_root: parent.aligned_subtree_root,
        baseline_offset: if (quantize) @round(exact_offset) else exact_offset,
        ascent: ascent,
        descent: descent,
    };
}

// ============================================================================
// Spacing, Gaps, Justification, SpacingResolver (spacing.rs)
// ============================================================================

/// Additional gaps to apply around a shaped advance, in visual order.
///
/// Follows CSS Text 4 § 8 spacing rules around word separators and typographic character units.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Gaps {
    /// For horizontal text, additional spacing visually to the left.
    before: f32 = 0.0;
    /// For horizontal text, additional spacing visually to the right.
    after: f32 = 0.0;

    /// Returns a zero `Gaps` value (`before = 0.0`, `after = 0.0`).
    static fn zero(): Gaps {
        return Gaps{ before: 0.0, after: 0.0 };
    }

    /// Returns the total gap (`before + after`).
    fn total(): f32 {
        return _.before + _.after;
    }
}

/// Justification to apply to a single line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Justification {
    /// The amount of additional spacing to apply per justification opportunity.
    amount_per_opportunity: f32 = 0.0;
    /// One past the line's logically last cluster eligible for justification.
    /// Clusters at or beyond this index are not justified (e.g. hanging trailing whitespace).
    justification_end_cluster: u32 = std.math.maxInt(u32);

    /// Returns a `Justification` representing no justification.
    static fn none(): Justification {
        return Justification{
            amount_per_opportunity: 0.0,
            justification_end_cluster: std.math.maxInt(u32),
        };
    }
}

/// Additional spacing to apply around clusters (letter-spacing, word-spacing, tab stops,
/// and optional line justification).
///
/// Word and letter spacing are applied visually after atoms, matching Blink and Parley.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SpacingResolver {
    /// Additional spacing inserted after every atom (CSS Text 4 § 8.2).
    letter_spacing: f32 = 0.0;
    /// Additional spacing inserted after every word separator (CSS Text 4 § 8.1).
    word_spacing: f32 = 0.0;
    /// Tab stop width expressed as a multiple of space advance.
    tab_size: f32 = 8.0;
    /// Whether the run belongs to a cursive script (CSS Text 4 § 8.2.1 skips letter-spacing).
    is_cursive: bool = false;
    /// Active justification parameters for the line.
    justification: Justification = Justification.none();

    /// Creates a `SpacingResolver` for a run.
    ///
    /// Per CSS Text 4 § 8.2.1, cursive scripts skip `letter-spacing` on glyphs while
    /// preserving it on word separators (matching Blink).
    static fn new(letter_spacing: f32, word_spacing: f32, tab_size: f32, is_cursive: bool): SpacingResolver {
        if (is_cursive) {
            return SpacingResolver{
                letter_spacing: 0.0,
                word_spacing: word_spacing + letter_spacing,
                tab_size: if (tab_size > 0.0) tab_size else 8.0,
                is_cursive: true,
                justification: Justification.none(),
            };
        }
        return SpacingResolver{
            letter_spacing: letter_spacing,
            word_spacing: word_spacing,
            tab_size: if (tab_size > 0.0) tab_size else 8.0,
            is_cursive: false,
            justification: Justification.none(),
        };
    }

    /// Returns a copy of this `SpacingResolver` with the given `Justification` applied.
    fn withJustification(justification: Justification): SpacingResolver {
        return SpacingResolver{
            letter_spacing: _.letter_spacing,
            word_spacing: _.word_spacing,
            tab_size: _.tab_size,
            is_cursive: _.is_cursive,
            justification: justification,
        };
    }

    /// Returns `true` if no letter-spacing, word-spacing, or justification is active.
    fn isZero(): bool {
        return _.letter_spacing == 0.0 && _.word_spacing == 0.0 && _.justification.amount_per_opportunity == 0.0;
    }

    /// Computes the visual `Gaps` around a cluster with `info` at `cluster_global_index`.
    ///
    /// Ignores newlines and skips `letter_spacing` for default-ignorable characters.
    fn gapsForCluster(info: ClusterInfo, cluster_global_index: u32): Gaps {
        if (info.whitespace == .Newline) {
            return Gaps.zero();
        }
        let gaps = Gaps{
            before: 0.0,
            after: if (info.isDefaultIgnorable()) 0.0 else _.letter_spacing,
        };
        if (info.whitespace.isWordSeparator()) {
            gaps.after += _.word_spacing;
            if (cluster_global_index < _.justification.justification_end_cluster) {
                gaps.after += _.justification.amount_per_opportunity;
            }
        }
        return gaps;
    }

    /// Computes the advance of a tab character from `current_x` to the next tab stop.
    fn tabAdvance(current_x: f32, space_advance: f32): f32 {
        const tab_width = (space_advance + _.letter_spacing + _.word_spacing) * _.tab_size;
        if (tab_width <= 0.0) return space_advance;
        const stops = @floor(current_x / tab_width) + 1.0;
        const next_stop = stops * tab_width;
        const adv = next_stop - current_x;
        return if (adv > 0.0) adv else tab_width;
    }

    /// Applies spacing, tab stops, and justification in-place to a slice of `ClusterData`,
    /// returning the total effective advance across all clusters.
    fn applyToClusters(clusters_list: *ManagedVec<ClusterData>, base_index: u32, space_advance: f32, start_x: f32): f32 {
        let clusters = clusters_list.items;
        let x = start_x;
        let i: usize = 0;
        while (i < clusters.len) : (i += 1) {
            if (clusters[i].info.whitespace == .Tab) {
                clusters[i].advance = _.tabAdvance(x, space_advance);
                clusters[i].gap_before = 0.0;
                clusters[i].gap_after = 0.0;
            } else {
                const g = _.gapsForCluster(clusters[i].info, base_index + @as(u32, @intCast(i)));
                clusters[i].gap_before = g.before;
                clusters[i].gap_after = g.after;
            }
            x += clusters[i].effectiveAdvance();
        }
        return x - start_x;
    }
}

// ============================================================================
// ClusterData, RunData, LineMetrics, LineData, ClusterLayout, Cluster
// ============================================================================

/// Stored per-cluster geometry, byte range, glyph range, and classification metadata.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClusterData {
    /// Start byte offset in the source UTF-8 text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source UTF-8 text.
    text_end: usize = 0;
    /// Start glyph index in the layout's glyph buffer.
    glyph_start: u32 = 0;
    /// Exclusive end glyph index in the layout's glyph buffer.
    glyph_end: u32 = 0;
    /// Shaped advance width of this cluster before additional spacing gaps.
    advance: f32 = 0.0;
    /// Additional visual gap applied before this cluster.
    gap_before: f32 = 0.0;
    /// Additional visual gap applied after this cluster.
    gap_after: f32 = 0.0;
    /// Index into the layout's style table.
    style_index: u16 = 0;
    /// Whitespace and character classification flags.
    info: ClusterInfo = ClusterInfo.empty();

    /// Returns the source text byte range covered by this cluster.
    fn textRange(): StyleRange {
        return StyleRange{ start: _.text_start, end: _.text_end };
    }

    /// Returns the total advance width including before/after spacing gaps.
    fn effectiveAdvance(): f32 {
        return _.advance + _.gap_before + _.gap_after;
    }
}

/// Stored metadata for a single visual run of clusters on a line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct RunData {
    /// Index of the owning line within `ClusterLayout.lines`.
    line_index: u32 = 0;
    /// Index of this run within its owning line.
    run_index: u32 = 0;
    /// Start index into `ClusterLayout.clusters`.
    cluster_start: usize = 0;
    /// Exclusive end index into `ClusterLayout.clusters`.
    cluster_end: usize = 0;
    /// Start byte offset in the source text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source text.
    text_end: usize = 0;
    /// Resolved UAX #9 BiDi embedding level (odd = RTL, even = LTR).
    bidi_level: u8 = 0;
    /// Font size in layout units.
    font_size: f32 = 16.0;
    /// Total horizontal advance of the run.
    advance: f32 = 0.0;
    /// Index into the layout's style table.
    style_index: u16 = 0;
    /// Font metrics for this run.
    metrics: RunMetrics = RunMetrics.fallback(16.0);

    /// Returns `true` if this run has right-to-left directionality (odd BiDi level).
    fn isRtl(): bool {
        return (_.bidi_level & 1) != 0;
    }

    /// Returns the number of clusters in this run.
    fn clusterCount(): usize {
        if (_.cluster_end <= _.cluster_start) return 0;
        return _.cluster_end - _.cluster_start;
    }

    /// Returns the source text byte range covered by this run.
    fn textRange(): StyleRange {
        return StyleRange{ start: _.text_start, end: _.text_end };
    }

    /// Maps a logical cluster index within this run to its visual index.
    fn logicalToVisual(logical_idx: usize): usize {
        const count = _.clusterCount();
        if (count == 0) return 0;
        const clamped = if (logical_idx >= count) count - 1 else logical_idx;
        return if (_.isRtl()) (count - 1) - clamped else clamped;
    }

    /// Maps a visual cluster index within this run to its logical index.
    fn visualToLogical(visual_idx: usize): usize {
        return _.logicalToVisual(visual_idx);
    }
}

/// Metrics for a single laid-out line.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineMetrics {
    /// Typographic ascent above the baseline.
    ascent: f32 = 12.0;
    /// Typographic descent below the baseline.
    descent: f32 = 4.0;
    /// Typographic leading.
    leading: f32 = 0.0;
    /// Total height of the line box.
    line_height: f32 = 16.0;
    /// Y coordinate of the line's baseline.
    baseline: f32 = 12.0;
    /// Alignment offset of the line along the inline axis.
    offset: f32 = 0.0;
    /// Horizontal advance of the line excluding trailing whitespace.
    advance: f32 = 0.0;
    /// Advance of trailing whitespace on the line.
    trailing_whitespace: f32 = 0.0;
    /// Minimum block-axis coordinate (top of the line box).
    min_coord: f32 = 0.0;
    /// Maximum block-axis coordinate (bottom of the line box).
    max_coord: f32 = 16.0;
    /// Minimum inline-axis coordinate of the line's content area.
    inline_min_coord: f32 = 0.0;
    /// Maximum inline-axis coordinate of the line's content area.
    inline_max_coord: f32 = 0.0;
}

/// Stored metadata for a single line in a `ClusterLayout`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct LineData {
    /// Start byte offset in the source text.
    text_start: usize = 0;
    /// Exclusive end byte offset in the source text.
    text_end: usize = 0;
    /// Start index into `ClusterLayout.runs`.
    run_start: usize = 0;
    /// Exclusive end index into `ClusterLayout.runs`.
    run_end: usize = 0;
    /// Vertical and horizontal metrics for the line.
    metrics: LineMetrics = LineMetrics{},
    /// The cause of the line break at the end of this line.
    break_reason: BreakReason = .None;
    /// Maximum advance for the line.
    max_advance: f32 = 0.0;
    /// The number of justification opportunities on the line.
    num_justification_opportunities: u32 = 0;

    /// Returns the number of runs on this line.
    fn runCount(): usize {
        if (_.run_end <= _.run_start) return 0;
        return _.run_end - _.run_start;
    }

    /// Returns the source text byte range covered by this line.
    fn textRange(): StyleRange {
        return StyleRange{ start: _.text_start, end: _.text_end };
    }
}

/// Hit-test result pairing a resolved `ClusterPath` with the visual `ClusterSide` hit.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct ClusterHit {
    /// Path to the hit cluster.
    path: ClusterPath = ClusterPath{},
    /// Visual side (left or right half) of the cluster that was hit.
    side: ClusterSide = .Left,
}

/// Atomic unit of text.
///
/// This spans a grapheme intersected with a run, which can be multiple characters of source
/// text (see UAX #29 § 3). Grapheme edges are caret/selection/hit-testing edges.
@[Copy, Clone]
pub struct Cluster {
    /// Borrowed pointer to the owning `ClusterLayout`.
    layout: *const ClusterLayout;
    /// Index-based path to this cluster within the layout.
    path: ClusterPath;
    /// Global index of this cluster in `ClusterLayout.clusters`.
    global_cluster_index: usize;

    /// Returns the path to reach the cluster from a layout.
    fn getPath(): ClusterPath {
        return _.path;
    }

    /// Returns the underlying `ClusterData` for this cluster.
    fn data(): ClusterData {
        return _.layout.clusters.items[_.global_cluster_index];
    }

    /// Returns the `LineData` for the line that contains this cluster.
    fn lineData(): LineData {
        return _.layout.lines.items[_.path.lineIndex()];
    }

    /// Returns the `RunData` for the run that contains this cluster.
    fn runData(): RunData {
        const line = _.lineData();
        return _.layout.runs.items[line.run_start + _.path.runIndex()];
    }

    /// Returns the range of text that defines the cluster.
    fn textRange(): StyleRange {
        return _.data().textRange();
    }

    /// Returns the style index of the character this cluster represents.
    fn styleIndex(): u16 {
        return _.data().style_index;
    }

    /// Returns the advance of the cluster including spacing gaps.
    fn advance(): f32 {
        return _.data().effectiveAdvance();
    }

    /// Returns `true` if this is a right-to-left cluster.
    fn isRtl(): bool {
        return _.runData().isRtl();
    }

    /// Returns `true` if this cluster is whitespace.
    fn isWhitespace(): bool {
        return _.data().info.isWhitespace();
    }

    /// Returns `true` if the cluster is a space or no-break space.
    fn isSpaceOrNbsp(): bool {
        return _.data().info.isSpaceOrNbsp();
    }

    /// Returns `true` if the cluster is a hard line break.
    fn isHardLineBreak(): bool {
        return _.data().info.isHardLineBreak();
    }

    /// Returns `true` if the cluster is a soft line break.
    fn isSoftLineBreak(): bool {
        const line = _.lineData();
        return _.isEndOfLine() && (line.break_reason == .Regular || line.break_reason == .Emergency);
    }

    /// Returns `true` if the cluster is a word boundary.
    fn isWordBoundary(): bool {
        return _.data().info.isWordBoundary();
    }

    /// Returns `true` if the cluster is the beginning of a ligature.
    fn isLigatureStart(): bool {
        return _.data().info.isLigatureStart();
    }

    /// Returns `true` if the cluster is a ligature continuation.
    fn isLigatureContinuation(): bool {
        return _.data().info.isLigatureContinuation();
    }

    /// Returns `true` if the cluster is punctuation.
    fn isPunctuation(): bool {
        return _.data().info.isPunctuation();
    }

    /// Returns `true` if the cluster is an emoji sequence.
    fn isEmoji(): bool {
        return _.data().info.isEmoji();
    }

    /// Returns whether this cluster is at the line-left end of the run.
    fn isLineLeftEndOfRun(): bool {
        const run = _.runData();
        const count = run.clusterCount();
        if (count == 0) return true;
        if (run.isRtl()) {
            return _.path.clusterIndex() + 1 == count;
        }
        return _.path.clusterIndex() == 0;
    }

    /// Returns whether this cluster is at the line-right end of the run.
    fn isLineRightEndOfRun(): bool {
        const run = _.runData();
        const count = run.clusterCount();
        if (count == 0) return true;
        if (run.isRtl()) {
            return _.path.clusterIndex() == 0;
        }
        return _.path.clusterIndex() + 1 == count;
    }

    /// Returns `true` if this cluster is at the beginning of a line.
    fn isStartOfLine(): bool {
        return _.path.run_index == 0 && _.isLineLeftEndOfRun();
    }

    /// Returns `true` if this cluster is at the end of a line.
    fn isEndOfLine(): bool {
        const line = _.lineData();
        const last_run = if (line.runCount() > 0) line.runCount() - 1 else 0;
        return _.path.runIndex() == last_run && _.isLineRightEndOfRun();
    }

    /// If the cluster is at the end of the line, returns the reason for the line break.
    fn isLineBreak(): BreakReason? {
        if (_.isEndOfLine()) {
            return _.lineData().break_reason;
        }
        return null;
    }

    /// Returns the cluster that follows this one in logical order.
    fn nextLogical(): Cluster? {
        // Fast path: next cluster is in the same run.
        const run = _.runData();
        const next_in_run = _.path.clusterIndex() + 1;
        if (next_in_run < run.clusterCount()) {
            return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, @intCast(next_in_run)));
        }
        const end_byte = _.textRange().end;
        if (end_byte >= _.layout.text.items.len) return null;
        return _.layout.clusterFromByteIndex(end_byte);
    }

    /// Returns the cluster that precedes this one in logical order.
    fn previousLogical(): Cluster? {
        // Fast path: previous cluster is in the same run.
        if (_.path.cluster_index > 0) {
            return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index - 1));
        }
        const start_byte = _.textRange().start;
        if (start_byte == 0) return null;
        return _.layout.clusterFromByteIndex(start_byte - 1);
    }

    /// Returns the cluster that follows this one in visual order.
    fn nextVisual(): Cluster? {
        // Fast path: next visual cluster is in the same run.
        const run = _.runData();
        if (run.isRtl()) {
            if (_.path.cluster_index > 0) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index - 1));
            }
        } else {
            if (_.path.clusterIndex() + 1 < run.clusterCount()) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index + 1));
            }
        }
        // Advance to next run / line in visual order.
        let line_idx = _.path.lineIndex();
        let run_idx = _.path.runIndex() + 1;
        while (line_idx < _.layout.lines.items.len) : (line_idx += 1) {
            const line = _.layout.lines.items[line_idx];
            while (run_idx < line.runCount()) : (run_idx += 1) {
                const r = _.layout.runs.items[line.run_start + run_idx];
                if (r.clusterCount() > 0) {
                    const logical_first = r.visualToLogical(0);
                    return _.layout.clusterAtPath(ClusterPath.new(@intCast(line_idx), @intCast(run_idx), @intCast(logical_first)));
                }
            }
            run_idx = 0;
        }
        return null;
    }

    /// Returns the cluster that precedes this one in visual order.
    fn previousVisual(): Cluster? {
        // Fast path: previous visual cluster is in the same run.
        const run = _.runData();
        if (run.isRtl()) {
            if (_.path.clusterIndex() + 1 < run.clusterCount()) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index + 1));
            }
        } else {
            if (_.path.cluster_index > 0) {
                return _.layout.clusterAtPath(ClusterPath.new(_.path.line_index, _.path.run_index, _.path.cluster_index - 1));
            }
        }
        // Step back to previous run / line in visual order.
        let line_idx: isize = @intCast(_.path.lineIndex());
        let has_run_limit = true;
        let run_limit: usize = _.path.runIndex();
        while (line_idx >= 0) : (line_idx -= 1) {
            const line = _.layout.lines.items[@as(usize, @intCast(line_idx))];
            const upper = if (has_run_limit) run_limit else line.runCount();
            has_run_limit = false;
            if (upper > 0) {
                let r_i: usize = upper;
                while (r_i > 0) {
                    r_i -= 1;
                    const r = _.layout.runs.items[line.run_start + r_i];
                    const cnt = r.clusterCount();
                    if (cnt > 0) {
                        const logical_last = r.visualToLogical(cnt - 1);
                        return _.layout.clusterAtPath(ClusterPath.new(@intCast(line_idx), @intCast(r_i), @intCast(logical_last)));
                    }
                }
            }
        }
        return null;
    }

    /// Returns the next cluster in logical order that is marked as a word boundary.
    fn nextLogicalWord(): Cluster? {
        let cur = _;
        while (nxt := cur.nextLogical()) {
            if (nxt.isWordBoundary()) return nxt;
            cur = nxt;
        }
        return null;
    }

    /// Returns the previous cluster in logical order that is marked as a word boundary.
    fn previousLogicalWord(): Cluster? {
        let cur = _;
        while (prev := cur.previousLogical()) {
            if (prev.isWordBoundary()) return prev;
            cur = prev;
        }
        return null;
    }

    /// Returns the next cluster in visual order that is marked as a word boundary.
    fn nextVisualWord(): Cluster? {
        let cur = _;
        while (nxt := cur.nextVisual()) {
            if (nxt.isWordBoundary()) return nxt;
            cur = nxt;
        }
        return null;
    }

    /// Returns the previous cluster in visual order that is marked as a word boundary.
    fn previousVisualWord(): Cluster? {
        let cur = _;
        while (prev := cur.previousVisual()) {
            if (prev.isWordBoundary()) return prev;
            cur = prev;
        }
        return null;
    }

    /// Returns the visual offset of this cluster along the direction of text flow.
    ///
    /// The cost of this function is roughly linear in the number of clusters
    /// on the containing line.
    fn visualOffset(): f32 {
        const line = _.lineData();
        let offset = line.metrics.offset + line.metrics.inline_min_coord;
        let r_i: usize = 0;
        while (r_i <= _.path.runIndex()) : (r_i += 1) {
            const r = _.layout.runs.items[line.run_start + r_i];
            if (r_i < _.path.runIndex()) {
                offset += r.advance;
            } else {
                const count = r.clusterCount();
                let v_i: usize = 0;
                while (v_i < count) : (v_i += 1) {
                    const log_i = r.visualToLogical(v_i);
                    if (log_i == _.path.clusterIndex()) break;
                    offset += _.layout.clusters.items[r.cluster_start + log_i].effectiveAdvance();
                }
            }
        }
        return offset;
    }
}

/// Complete laid-out text container holding lines, runs, clusters, styles, and metrics.
///
/// Mirrors `parley::layout::LayoutData` for hit testing, cursor navigation, and editing.
pub struct ClusterLayout {
    /// UTF-8 source text of the layout.
    text: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator);
    /// Laid-out lines in block order.
    lines: ManagedVec<LineData> = ManagedVec<LineData>.init(std.heap.page_allocator);
    /// Runs across all lines, indexed by `LineData.run_start..run_end`.
    runs: ManagedVec<RunData> = ManagedVec<RunData>.init(std.heap.page_allocator);
    /// Clusters across all runs, indexed by `RunData.cluster_start..cluster_end`.
    clusters: ManagedVec<ClusterData> = ManagedVec<ClusterData>.init(std.heap.page_allocator);
    /// Resolved style table for the layout.
    styles: ManagedVec<ResolvedStyle> = ManagedVec<ResolvedStyle>.init(std.heap.page_allocator);
    /// Resolved per-style span box metrics.
    style_metrics: ManagedVec<StyleMetrics> = ManagedVec<StyleMetrics>.init(std.heap.page_allocator);
    /// Computed width of the layout excluding hanging whitespace.
    width: f32 = 0.0;
    /// Computed total height of the layout.
    height: f32 = 0.0;
    /// Whether the base paragraph direction is right-to-left.
    is_rtl: bool = false;

    /// Initializes an empty `ClusterLayout`.
    static fn init(): ClusterLayout {
        return ClusterLayout{};
    }

    /// Releases all heap-allocated buffers owned by this layout.
    fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.text.deinit();
        _.lines.deinit();
        _.runs.deinit();
        _.clusters.deinit();
        _.styles.deinit();
        _.style_metrics.deinit();
    }

    /// Clears all layout data while retaining allocated capacities.
    fn clear(*_) {
        _.text.clearRetainingCapacity();
        _.lines.clearRetainingCapacity();
        _.runs.clearRetainingCapacity();
        _.clusters.clearRetainingCapacity();
        _.styles.clearRetainingCapacity();
        _.style_metrics.clearRetainingCapacity();
        _.width = 0.0;
        _.height = 0.0;
    }

    /// Returns the number of lines in this layout.
    fn lineCount(): usize {
        return _.lines.items.len;
    }

    /// Resolves a `ClusterPath` to a `Cluster` handle, returning `null` if out of bounds.
    fn clusterAtPath(path: ClusterPath): Cluster? {
        if (path.lineIndex() >= _.lines.items.len) return null;
        const line = _.lines.items[path.lineIndex()];
        if (path.runIndex() >= line.runCount()) return null;
        const run = _.runs.items[line.run_start + path.runIndex()];
        if (path.clusterIndex() >= run.clusterCount()) return null;
        return Cluster{
            layout: _,
            path: path,
            global_cluster_index: run.cluster_start + path.clusterIndex(),
        };
    }

    /// Returns the index of the line containing `byte_index`, if any.
    fn lineIndexForByteIndex(byte_index: usize): usize? {
        if (_.lines.items.len == 0) return null;
        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            const line = _.lines.items[i];
            if (byte_index >= line.text_start && byte_index < line.text_end) {
                return i;
            }
        }
        return null;
    }

    /// Returns the index of the line nearest to vertical offset `y`, clamping to first/last line.
    fn lineIndexForOffset(y: f32): usize? {
        if (_.lines.items.len == 0) return null;
        let i: usize = 0;
        while (i < _.lines.items.len) : (i += 1) {
            const m = _.lines.items[i].metrics;
            if (y >= m.min_coord && y <= m.max_coord) {
                return i;
            }
        }
        if (y < _.lines.items[0].metrics.min_coord) return 0;
        return _.lines.items.len - 1;
    }

    /// Returns the cluster for the given byte index in the source text.
    fn clusterFromByteIndex(byte_index: usize): Cluster? {
        let line_idx: usize = 0;
        if (li := _.lineIndexForByteIndex(byte_index)) {
            line_idx = li;
        } else {
            return null;
        }
        const line = _.lines.items[line_idx];
        let r_i: usize = 0;
        while (r_i < line.runCount()) : (r_i += 1) {
            const run = _.runs.items[line.run_start + r_i];
            if (byte_index >= run.text_start && byte_index < run.text_end) {
                let c_i: usize = 0;
                const count = run.clusterCount();
                while (c_i < count) : (c_i += 1) {
                    const c = _.clusters.items[run.cluster_start + c_i];
                    if (byte_index >= c.text_start && byte_index < c.text_end) {
                        return Cluster{
                            layout: _,
                            path: ClusterPath.new(@intCast(line_idx), @intCast(r_i), @intCast(c_i)),
                            global_cluster_index: run.cluster_start + c_i,
                        };
                    }
                }
            }
        }
        return null;
    }

    /// Returns the cluster and side at `(x, y)`, clamping to the nearest cluster when outside.
    ///
    /// This is usually the expected behaviour when hit-testing clusters for text selection
    /// or caret positioning.
    fn clusterFromPoint(x: f32, y: f32): ClusterHit? {
        return _.clusterFromPointImpl(x, y, false);
    }

    /// Returns the cluster and side strictly under `(x, y)`, or `null` if no cluster is hit.
    ///
    /// This is usually the expected behaviour when hit-testing clusters for hover or click.
    fn clusterFromPointExact(x: f32, y: f32): ClusterHit? {
        return _.clusterFromPointImpl(x, y, true);
    }

    /// Shared hit-testing implementation for `clusterFromPoint` and `clusterFromPointExact`.
    fn clusterFromPointImpl(x: f32, y: f32, exact: bool): ClusterHit? {
        if (_.lines.items.len == 0) return null;
        let line_idx: usize = 0;
        if (exact) {
            let found_line: usize? = null;
            let i: usize = 0;
            while (i < _.lines.items.len) : (i += 1) {
                const m = _.lines.items[i].metrics;
                if (y >= m.min_coord && y <= m.max_coord) {
                    found_line = i;
                    break;
                }
            }
            if (fl := found_line) {
                line_idx = fl;
            } else {
                return null;
            }
        } else {
            if (fl := _.lineIndexForOffset(y)) {
                line_idx = fl;
            } else {
                return null;
            }
        }

        const line = _.lines.items[line_idx];
        const run_count = line.runCount();
        if (run_count == 0) return null;
        const last_run_index = run_count - 1;
        let offset = line.metrics.offset + line.metrics.inline_min_coord;

        let r_i: usize = 0;
        while (r_i < run_count) : (r_i += 1) {
            const is_last_run = (r_i == last_run_index);
            const run = _.runs.items[line.run_start + r_i];
            if (x > offset + run.advance && (exact || !is_last_run)) {
                offset += run.advance;
                continue;
            }
            const count = run.clusterCount();
            let v_i: usize = 0;
            while (v_i < count) : (v_i += 1) {
                const log_i = run.visualToLogical(v_i);
                const is_last_cluster = is_last_run && (v_i + 1 == count);
                const c = _.clusters.items[run.cluster_start + log_i];
                const adv = c.effectiveAdvance();
                const edge = offset;
                offset += adv;
                if (x > offset && (exact || !is_last_cluster)) {
                    continue;
                }
                if (x < edge && exact) {
                    continue;
                }
                const side: ClusterSide = if (x <= edge + adv * 0.5) .Left else .Right;
                return ClusterHit{
                    path: ClusterPath.new(@intCast(line_idx), @intCast(r_i), @intCast(log_i)),
                    side: side,
                };
            }
        }

        if (y <= 0.0 && !exact) {
            const first_run = _.runs.items[line.run_start];
            if (first_run.clusterCount() > 0) {
                return ClusterHit{
                    path: ClusterPath.new(@intCast(line_idx), 0, 0),
                    side: .Left,
                };
            }
        }
        return null;
    }

    /// Convenience plain-text layout builder (approximate monospace/proportional advances)
    /// so `Cluster` and `PlainEditor` can operate standalone with full multi-line metrics.
    fn buildFromPlainText(
        *_,
        allocator: std.mem.Allocator,
        source: string,
        font_size: f32,
        max_advance: f32?,
        spacing: SpacingResolver,
    )! {
        _.clear();
        if (_.text.buf.len == 0) _.text.alloc = allocator;
        if (_.lines.buf.len == 0) _.lines.alloc = allocator;
        if (_.runs.buf.len == 0) _.runs.alloc = allocator;
        if (_.clusters.buf.len == 0) _.clusters.alloc = allocator;
        if (_.styles.buf.len == 0) _.styles.alloc = allocator;
        if (_.style_metrics.buf.len == 0) _.style_metrics.alloc = allocator;
        _.text.appendSlice(source)?;

        let root_style = ResolvedStyle.default();
        root_style.font_size = font_size;
        _.styles.push(root_style)?;
        resolveStyleMetrics(allocator, _.styles.items, false, &_.style_metrics)?;

        const run_metrics = RunMetrics.fallback(font_size);
        const lh = run_metrics.lineHeight();
        const char_adv = font_size * 0.6;
        const space_adv = font_size * 0.35;

        let line_y: f32 = 0.0;
        let pos: usize = 0;
        let line_idx: u32 = 0;
        let prev_is_word = false;

        // Always emit at least one line (even for empty text)
        while (true) {
            const line_text_start = pos;
            const run_start = _.runs.items.len;
            const cluster_start = _.clusters.items.len;
            let line_x: f32 = 0.0;
            let break_reason: BreakReason = .None;
            let broke_explicit = false;

            while (pos < source.len) {
                const b0 = source[pos];
                const seq_len: usize = if (b0 < 0x80) 1 else if ((b0 & 0xE0) == 0xC0) 2 else if ((b0 & 0xF0) == 0xE0) 3 else if ((b0 & 0xF8) == 0xF0) 4 else 1;
                const next_pos = if (pos + seq_len <= source.len) pos + seq_len else source.len;
                const cp: u21 = if (seq_len == 1) (b0 as u21) else (std.unicode.utf8Decode(source[pos..next_pos]) catch 0xFFFD);

                const is_word_char = (cp >= 'A' && cp <= 'Z') || (cp >= 'a' && cp <= 'z') || (cp >= '0' && cp <= '9') || cp == '_' || cp >= 0x80;
                const is_boundary = (pos == 0) || (is_word_char != prev_is_word);
                prev_is_word = is_word_char;

                const info = ClusterInfo.fromCodepoint(cp, is_boundary);
                let adv: f32 = if (cp == '\n' || cp == '\r') 0.0 else if (cp == ' ') space_adv else if (cp == '\t') spacing.tabAdvance(line_x, space_adv) else if (cp >= 0x3000) font_size else char_adv;
                const g = spacing.gapsForCluster(info, @intCast(_.clusters.items.len));
                const eff = adv + g.total();

                if (limit := max_advance) {
                    if (_.clusters.items.len > cluster_start && line_x + eff > limit && !info.isHardLineBreak()) {
                        break_reason = .Regular;
                        break;
                    }
                }

                _.clusters.push(ClusterData{
                    text_start: pos,
                    text_end: next_pos,
                    glyph_start: @intCast(_.clusters.items.len),
                    glyph_end: @intCast(_.clusters.items.len + 1),
                    advance: adv,
                    gap_before: g.before,
                    gap_after: g.after,
                    style_index: 0,
                    info: info,
                })?;

                line_x += eff;
                pos = next_pos;

                if (info.isHardLineBreak()) {
                    break_reason = .Explicit;
                    broke_explicit = true;
                    break;
                }
            }

            const cluster_end = _.clusters.items.len;
            if (cluster_end > cluster_start) {
                _.runs.push(RunData{
                    line_index: line_idx,
                    run_index: 0,
                    cluster_start: cluster_start,
                    cluster_end: cluster_end,
                    text_start: line_text_start,
                    text_end: pos,
                    bidi_level: 0,
                    font_size: font_size,
                    advance: line_x,
                    style_index: 0,
                    metrics: run_metrics,
                })?;
            }

            const lm = LineMetrics{
                ascent: run_metrics.ascent,
                descent: run_metrics.descent,
                leading: run_metrics.leading,
                line_height: lh,
                baseline: line_y + run_metrics.ascent,
                offset: 0.0,
                advance: line_x,
                trailing_whitespace: 0.0,
                min_coord: line_y,
                max_coord: line_y + lh,
                inline_min_coord: 0.0,
                inline_max_coord: line_x,
            };

            _.lines.push(LineData{
                text_start: line_text_start,
                text_end: pos,
                run_start: run_start,
                run_end: _.runs.items.len,
                metrics: lm,
                break_reason: break_reason,
                max_advance: line_x,
                num_justification_opportunities: 0,
            })?;

            if (line_x > _.width) _.width = line_x;
            line_y += lh;
            line_idx += 1;

            if (pos >= source.len) {
                if (broke_explicit) {
                    // Trailing empty line after explicit newline
                    const empty_lm = LineMetrics{
                        ascent: run_metrics.ascent,
                        descent: run_metrics.descent,
                        leading: run_metrics.leading,
                        line_height: lh,
                        baseline: line_y + run_metrics.ascent,
                        offset: 0.0,
                        advance: 0.0,
                        trailing_whitespace: 0.0,
                        min_coord: line_y,
                        max_coord: line_y + lh,
                        inline_min_coord: 0.0,
                        inline_max_coord: 0.0,
                    };
                    _.lines.push(LineData{
                        text_start: pos,
                        text_end: pos,
                        run_start: _.runs.items.len,
                        run_end: _.runs.items.len,
                        metrics: empty_lm,
                        break_reason: .None,
                        max_advance: 0.0,
                        num_justification_opportunities: 0,
                    })?;
                    line_y += lh;
                }
                break;
            }
        }
        _.height = line_y;
    }
}
