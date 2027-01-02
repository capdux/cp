// Copyright 2026 the Parley Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
//
// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/style_metrics.rs
// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/whitespace.rs
// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/spacing.rs
// Source: /data/dev/capsurf/vendor/parley/parley/src/layout/alignment.rs
//
// Pure CP 1:1 port of parley::layout::{style_metrics, whitespace, spacing, alignment}.
// Provides full StyleMetrics & InlineBox baseline alignment, CSS Text 3/4
// WhitespaceCollapser state machine & hanging analysis, SpacingProcessor
// (letter-spacing / word-spacing / ligature distribution), and AlignmentSolver
// (LTR/RTL mirroring, text-indent each-line/hanging, CJK/Latin weighted justify).

import { ManagedVec } from "cap:col";
import {
    Alignment,
    BaseDirection,
    IndentOptions,
    InlineBox,
    LineHeight,
    TextWrapMode,
    VerticalAlign,
    WhiteSpaceCollapse,
} from "./style.cp";

import { ManagedVec } from "cap:col";
import {
    BreakReason,
    Whitespace,
} from "./cluster.cp";

/// Compile-time feature flag matching Parley's `std` crate feature.
pub const FEATURE_STD: bool = true;
/// Compile-time feature flag matching Parley's `libm` crate feature for `no_std` float math.
pub const FEATURE_LIBM: bool = false;

/// Round `x` to the nearest integer (using standard library intrinsics when `FEATURE_STD` is enabled).
@cfg(FEATURE_STD)
pub fn roundLayoutFloat(x: f32): f32 {
    return @round(x);
}

/// Floor `x` to the greatest integer less than or equal to `x` (when `FEATURE_STD` is enabled).
@cfg(FEATURE_STD)
pub fn floorLayoutFloat(x: f32): f32 {
    return @floor(x);
}

/// Fallback rounding helper when compiled under `FEATURE_LIBM` (`no_std`).
@cfg(FEATURE_LIBM)
pub fn roundLayoutFloat(x: f32): f32 {
    return @round(x);
}

/// Fallback flooring helper when compiled under `FEATURE_LIBM` (`no_std`).
@cfg(FEATURE_LIBM)
pub fn floorLayoutFloat(x: f32): f32 {
    return @floor(x);
}

// ============================================================================
// Section 1: Per-style span box metrics (layout/style_metrics.rs)
// ============================================================================

/// Font-level metrics used to resolve span box metrics and CSS `line-height`.
///
/// All distances are in layout units and measured from the alphabetic baseline;
/// `ascent` extends upwards, `descent` extends downwards.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct FontFaceMetrics {
    /// Ascent of the font (the top of the content area).
    pub ascent: f32 = 0.0;
    /// Descent of the font (the bottom of the content area, positive downwards).
    pub descent: f32 = 0.0;
    /// Recommended extra line gap (leading) from font OS/2 or hhea table.
    pub leading: f32 = 0.0;
    /// Natural line height (`ascent + descent + leading`).
    pub line_height: f32 = 0.0;
    /// Optional x-height from `OS/2.sxHeight`. When `null`, estimated as `ascent * 0.56`.
    pub x_height: f32? = null;
    /// Optional cap-height from `OS/2.sCapHeight`. When `null`, estimated as `ascent * 0.72`.
    pub cap_height: f32? = null;
    /// Distance from baseline to the underline center (typically negative / below baseline).
    pub underline_offset: f32 = 0.0;
    /// Thickness of the underline stroke.
    pub underline_size: f32 = 0.0;
    /// Distance from baseline to the strikethrough center (typically positive / above baseline).
    pub strikethrough_offset: f32 = 0.0;
    /// Thickness of the strikethrough stroke.
    pub strikethrough_size: f32 = 0.0;
    /// Font units per em (for scaling diagnostics).
    pub units_per_em: u16 = 1000;

    /// Fallback font metrics synthesized from `font_size` when no font face is available.
    pub static fn fallback(font_size: f32): FontFaceMetrics {
        const ascent = font_size * 0.8;
        const descent = font_size * 0.2;
        const leading = font_size * 0.2;
        const thickness = if (font_size * 0.0625 > 1.0) font_size * 0.0625 else 1.0;
        return FontFaceMetrics{
            ascent: ascent,
            descent: descent,
            leading: leading,
            line_height: ascent + descent + leading,
            x_height: ascent * 0.56,
            cap_height: ascent * 0.72,
            underline_offset: -(descent * 0.5),
            underline_size: thickness,
            strikethrough_offset: ascent * 0.35,
            strikethrough_size: thickness,
            units_per_em: 1000,
        };
    }

    /// Resolve a CSS [`LineHeight`] against this font's metrics and `font_size`.
    ///
    /// When `quantize` is `true`, the resulting line height is rounded to whole pixels.
    pub fn resolveLineHeight(line_height: LineHeight, font_size: f32, quantize: bool): f32 {
        const metrics_lh = if (_.line_height > 0.0) _.line_height else (_.ascent + _.descent + _.leading);
        const raw = line_height.resolve(font_size, metrics_lh);
        return if (quantize) @round(raw) else raw;
    }
}

/// The public, font-derived subset of [`StyleMetrics`].
@[Copy, Clone, PartialEq, Debug, Default]
pub struct SpanMetrics {
    /// Ascent of the first available font (the top of the content area).
    pub ascent: f32 = 0.0;
    /// Descent of the first available font (the bottom of the content area).
    pub descent: f32 = 0.0;
    /// x-height of the first available font, used by `vertical-align: middle`.
    pub x_height: f32 = 0.0;
    /// cap-height of the first available font.
    pub cap_height: f32 = 0.0;
    /// Underline offset from baseline.
    pub underline_offset: f32 = 0.0;
    /// Underline stroke thickness.
    pub underline_size: f32 = 0.0;
    /// Strikethrough offset from baseline.
    pub strikethrough_offset: f32 = 0.0;
    /// Strikethrough stroke thickness.
    pub strikethrough_size: f32 = 0.0;
}

/// The line-height expanded box of a font at a resolved `line-height`: the font's content area
/// (`ascent`/`descent`) with the leading distributed around it (`over`/`under`).
///
/// All distances are measured from the box's own baseline; `over`/`ascent` extend upwards,
/// `under`/`descent` downwards.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct BoxMetrics {
    /// Ascent of the font (the top of the content area).
    pub ascent: f32 = 0.0;
    /// Descent of the font (the bottom of the content area).
    pub descent: f32 = 0.0;
    /// Distance from the baseline to the top of the line-height expanded box.
    pub over: f32 = 0.0;
    /// Distance from the baseline to the bottom of the line-height expanded box.
    pub under: f32 = 0.0;

    /// The box of `font` expanded to `line_height`.
    ///
    /// The half-leading is distributed as in CSS 2 §10.8.1. With `quantize`, ascent and descent
    /// are rounded to whole pixels and the leading above the baseline is floored, mirroring how
    /// text runs are placed.
    pub static fn fromFont(font: FontFaceMetrics, line_height: f32, quantize: bool): BoxMetrics {
        const ascent = if (quantize) @round(font.ascent) else font.ascent;
        const descent = if (quantize) @round(font.descent) else font.descent;
        const half_leading = (line_height - (ascent + descent)) / 2.0;
        const over = if (quantize) ascent + @floor(half_leading) else ascent + half_leading;
        return BoxMetrics{
            ascent: ascent,
            descent: descent,
            over: over,
            under: line_height - over,
        };
    }

    /// Total line-height of this expanded box (`over + under`).
    pub fn totalHeight(): f32 {
        return _.over + _.under;
    }
}

/// Parent-relative alignment baseline component of CSS `vertical-align`.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub enum AlignmentBaseline: u8 {
    /// Align box baseline with parent's alphabetic baseline.
    Baseline,
    /// Align top of box with top of parent's font content area (`parent.ascent`).
    TextTop,
    /// Align bottom of box with bottom of parent's font content area (`parent.descent`).
    TextBottom,
    /// Align vertical midpoint of box with `parent.x_height / 2` above parent's baseline.
    Middle,
}

/// Baseline shift component of CSS `vertical-align`.
@[Copy, Clone, PartialEq, Debug]
pub enum BaselineShift {
    /// Explicit length shift (positive upwards).
    Length: f32,
    /// Subscript shift (`-(parent.font_size / 5.0)`, matching WebKit/Blink).
    Sub,
    /// Superscript shift (`parent.font_size / 3.0`, matching WebKit/Blink).
    Super,
    /// Line-relative top alignment (starts a new independent aligned subtree).
    Top,
    /// Line-relative bottom alignment (starts a new independent aligned subtree).
    Bottom,
}

/// Decomposed CSS `vertical-align` representation pairing [`AlignmentBaseline`] and [`BaselineShift`].
@[Copy, Clone, PartialEq, Debug, Default]
pub struct DetailedVerticalAlign {
    /// Alignment baseline relative to parent span box.
    pub alignment: AlignmentBaseline = .Baseline;
    /// Additional baseline shift or line-relative anchor.
    pub shift: BaselineShift = BaselineShift{ Length: 0.0 };

    /// Convert from Parley's compact [`VerticalAlign`] enum.
    pub static fn fromVerticalAlign(va: VerticalAlign): DetailedVerticalAlign {
        return switch (va) {
            .Baseline => DetailedVerticalAlign{
                alignment: .Baseline,
                shift: BaselineShift{ Length: 0.0 },
            },
            .Top => DetailedVerticalAlign{
                alignment: .Baseline,
                shift: .Top,
            },
            .Bottom => DetailedVerticalAlign{
                alignment: .Baseline,
                shift: .Bottom,
            },
            .Middle => DetailedVerticalAlign{
                alignment: .Middle,
                shift: BaselineShift{ Length: 0.0 },
            },
            .TextTop => DetailedVerticalAlign{
                alignment: .TextTop,
                shift: BaselineShift{ Length: 0.0 },
            },
            .TextBottom => DetailedVerticalAlign{
                alignment: .TextBottom,
                shift: BaselineShift{ Length: 0.0 },
            },
            .Sub => DetailedVerticalAlign{
                alignment: .Baseline,
                shift: .Sub,
            },
            .Super => DetailedVerticalAlign{
                alignment: .Baseline,
                shift: .Super,
            },
            .Offset => |len| DetailedVerticalAlign{
                alignment: .Baseline,
                shift: BaselineShift{ Length: len },
            },
        };
    }

    /// Returns `true` if this alignment is line-relative (`top` or `bottom`),
    /// which roots a new independent aligned subtree per CSS Inline Layout 3 §4.2.3.
    pub fn isLineRelative(): bool {
        return switch (_.shift) {
            .Top, .Bottom => true,
            else => false,
        };
    }
}

/// Metrics of the span box generated by one style table entry.
///
/// Every entry of the style table is a *span*: a styled range of text nested inside its parent
/// span, the root style being the outermost. On each line it intersects, a span generates a *span
/// box* (what CSS calls an inline box; Parley uses "inline box" for [`InlineBox`], an atomic box
/// embedded in the text). The root span box is the block container's "strut" (CSS 2 §10.8).
///
/// All distances are in layout units and measured from the box's own baseline; `over`/`ascent`
/// extend upwards, `under`/`descent` downwards.
///
/// # Aligned subtrees
///
/// CSS Inline Layout 3 §4.2.3 defines the *aligned subtree* of a span box recursively.
/// Independent aligned subtrees are rooted at the root span box (index `0`, the strut)
/// and at every box with `vertical-align: top | bottom`. Within an independent aligned
/// subtree all baselines are fixed relative to each other.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct StyleMetrics {
    /// Ascent of the first available font (the top of the content area).
    pub ascent: f32 = 0.0;
    /// Descent of the first available font (the bottom of the content area).
    pub descent: f32 = 0.0;
    /// Distributed leading (`(over + under) - (ascent + descent)`).
    pub leading: f32 = 0.0;
    /// x-height of the first available font, used by `vertical-align: middle`.
    pub x_height: f32 = 0.0;
    /// cap-height of the first available font.
    pub cap_height: f32 = 0.0;
    /// Underline offset from baseline.
    pub underline_offset: f32 = 0.0;
    /// Underline thickness.
    pub underline_size: f32 = 0.0;
    /// Strikethrough offset from baseline.
    pub strikethrough_offset: f32 = 0.0;
    /// Strikethrough thickness.
    pub strikethrough_size: f32 = 0.0;
    /// Distance from the baseline to the top of the line-height expanded span box.
    pub over: f32 = 0.0;
    /// Distance from the baseline to the bottom of the line-height expanded span box.
    pub under: f32 = 0.0;
    /// Offset of this box's baseline above the baseline of the root of the
    /// independent aligned subtree it belongs to.
    pub baseline_offset: f32 = 0.0;
    /// `baseline_offset` before quantization. Children accumulate their shifts from this
    /// so that rounding never compounds along the ancestor chain.
    pub exact_baseline_offset: f32 = 0.0;
    /// Style index of the root of the independent aligned subtree this box belongs to: the
    /// nearest ancestor (or self) with `vertical-align: top | bottom`, or `0` (the root span box)
    /// if there is none.
    pub aligned_subtree_root: u16 = 0;
    /// Style index of the parent span; always less than the span's own index, except for the
    /// root (index `0`), whose parent is `0`.
    pub parent: u16 = 0;
    /// The style's font size, against which `sub`/`super` of children are resolved.
    pub font_size: f32 = 0.0;

    /// The public, font-derived subset of these metrics.
    pub fn spanMetrics(): SpanMetrics {
        return SpanMetrics{
            ascent: _.ascent,
            descent: _.descent,
            x_height: _.x_height,
            cap_height: _.cap_height,
            underline_offset: _.underline_offset,
            underline_size: _.underline_size,
            strikethrough_offset: _.strikethrough_offset,
            strikethrough_size: _.strikethrough_size,
        };
    }

    /// The font-derived metrics of a span box: its [`BoxMetrics`], x-height, cap-height,
    /// and decoration metrics. The remaining fields describe the box's place in the style tree
    /// and are filled in by [`resolveStyleMetricsTable`].
    pub static fn fromFont(font: FontFaceMetrics, line_height: f32, quantize: bool): StyleMetrics {
        const box_metrics = BoxMetrics.fromFont(font, line_height, quantize);
        // Fonts without an `OS/2.sxHeight` get the same estimate Gecko and Blink use
        // (`DEFAULT_XHEIGHT_FACTOR`); css-inline-3 §A.2 suggests measuring the `x` glyph or
        // `0.5em` instead, but this keeps us in line with browsers.
        const raw_x_height = font.x_height ?? (box_metrics.ascent * 0.56);
        const raw_cap_height = font.cap_height ?? (box_metrics.ascent * 0.72);
        const leading = (box_metrics.over + box_metrics.under) - (box_metrics.ascent + box_metrics.descent);
        return StyleMetrics{
            ascent: box_metrics.ascent,
            descent: box_metrics.descent,
            leading: leading,
            x_height: if (quantize) @round(raw_x_height) else raw_x_height,
            cap_height: if (quantize) @round(raw_cap_height) else raw_cap_height,
            underline_offset: if (quantize) @round(font.underline_offset) else font.underline_offset,
            underline_size: if (quantize) @max(1.0, @round(font.underline_size)) else font.underline_size,
            strikethrough_offset: if (quantize) @round(font.strikethrough_offset) else font.strikethrough_offset,
            strikethrough_size: if (quantize) @max(1.0, @round(font.strikethrough_size)) else font.strikethrough_size,
            over: box_metrics.over,
            under: box_metrics.under,
            baseline_offset: 0.0,
            exact_baseline_offset: 0.0,
            aligned_subtree_root: 0,
            parent: 0,
            font_size: 0.0,
        };
    }
}

/// Input entry describing one style in the parent-first style table for [`resolveStyleMetricsTable`].
@[Copy, Clone, PartialEq, Debug, Default]
pub struct StyleMetricsInput {
    /// Metrics of the style's first available font (or `FontFaceMetrics.fallback(font_size)`).
    pub font_metrics: FontFaceMetrics = FontFaceMetrics.fallback(16.0);
    /// Font size in layout units.
    pub font_size: f32 = 16.0;
    /// CSS `line-height` specification.
    pub line_height: LineHeight = LineHeight{ MetricsRelative: 1.0 };
    /// CSS `vertical-align` specification.
    pub vertical_align: DetailedVerticalAlign = DetailedVerticalAlign.default();
    /// Style index of the parent span (`parent < index`, except `0` for root).
    pub parent: u16 = 0;
}

/// The baseline shift (positive upwards) of a box extending `over` above and `under` below its
/// baseline, relative to the baseline of its `parent` span box, for a parent-relative
/// `vertical-align` value: the `alignment-baseline` offset plus the `baseline-shift`.
/// Line-relative values (`top`, `bottom`) yield no shift.
pub fn shiftFromParent(
    align: DetailedVerticalAlign,
    over: f32,
    under: f32,
    parent: StyleMetrics,
): f32 {
    const alignment: f32 = switch (align.alignment) {
        .Baseline => 0.0,
        .TextTop => parent.ascent - over,
        .TextBottom => under - parent.descent,
        .Middle => parent.x_height / 2.0 - (over - under) / 2.0,
    };
    const shift: f32 = switch (align.shift) {
        .Length => |length| length,
        // Constants as used by WebKit and Blink.
        .Sub => -(parent.font_size / 5.0),
        .Super => parent.font_size / 3.0,
        .Top, .Bottom => 0.0,
    };
    return alignment + shift;
}

/// Resolve the [`StyleMetrics`] of every style in `styles`, in table order.
///
/// Relies on the style table being ordered parent-first (`style.parent <= index`), which both
/// style builders guarantee.
pub fn resolveStyleMetricsTable(
    allocator: std.mem.Allocator,
    styles: []const StyleMetricsInput,
    quantize: bool,
    out: *ManagedVec<StyleMetrics>,
)! {
    if (out.buf.len == 0) out.alloc = allocator;
    out.clearRetainingCapacity();
    out.reserve(styles.len)?;

    let index: usize = 0;
    while (index < styles.len) : (index += 1) {
        const style = styles[index];
        const resolved_lh = style.font_metrics.resolveLineHeight(
            style.line_height,
            style.font_size,
            quantize,
        );
        let metrics = StyleMetrics.fromFont(style.font_metrics, resolved_lh, quantize);
        metrics.font_size = style.font_size;

        if (index == 0) {
            // The root span box (the strut).
            metrics.parent = 0;
            metrics.baseline_offset = 0.0;
            metrics.exact_baseline_offset = 0.0;
            metrics.aligned_subtree_root = 0;
        } else {
            // Never let a malformed table create an orphaned span; treat it as a child of the root.
            const raw_parent = style.parent as usize;
            const parent_index = if (raw_parent < index) raw_parent else 0;
            metrics.parent = parent_index as u16;
            const parent = out.items[parent_index];
            const align_val = style.vertical_align;
            if (align_val.isLineRelative()) {
                metrics.baseline_offset = 0.0;
                metrics.exact_baseline_offset = 0.0;
                metrics.aligned_subtree_root = index as u16;
            } else {
                const shift = shiftFromParent(align_val, metrics.over, metrics.under, parent);
                metrics.exact_baseline_offset = parent.exact_baseline_offset + shift;
                // Rounded once from the accumulated offset (not per level) so the total error
                // stays within half a pixel.
                metrics.baseline_offset = if (quantize)
                    @round(metrics.exact_baseline_offset)
                else
                    metrics.exact_baseline_offset;
                metrics.aligned_subtree_root = parent.aligned_subtree_root;
            }
        }

        out.push(metrics)?;
    }
}

/// Where an in-flow [`InlineBox`] sits relative to the baseline of the independent aligned
/// subtree it belongs to.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct InlineBoxPlacement {
    /// Style index of the aligned subtree root (see [`StyleMetrics.aligned_subtree_root`]).
    pub aligned_subtree_root: u16 = 0;
    /// Offset of the box's baseline above the subtree root's baseline.
    pub baseline_offset: f32 = 0.0;
    /// Height of the box above its baseline.
    pub ascent: f32 = 0.0;
    /// Height of the box below its baseline.
    pub descent: f32 = 0.0;
}

/// Resolve the parent-relative alignment of `inline_box` against the span box of the style
/// containing it (`parent_style`).
///
/// A box without an explicit `explicit_baseline` sits on the baseline, i.e. it is all ascent.
/// For `vertical-align: top | bottom` the returned offset is relative to the subtree the parent
/// belongs to, but such boxes are positioned against the line box instead (see
/// [`computeInlineBoxTop`]).
pub fn computeInlineBoxPlacement(
    inline_box: InlineBox,
    explicit_baseline: f32?,
    parent_style: u16,
    style_metrics: []const StyleMetrics,
    quantize: bool,
): InlineBoxPlacement {
    const ascent = explicit_baseline ?? inline_box.height;
    const descent = inline_box.height - ascent;
    const p_idx = parent_style as usize;
    const parent = if (p_idx < style_metrics.len) style_metrics[p_idx] else StyleMetrics.default();
    const detailed = DetailedVerticalAlign.fromVerticalAlign(inline_box.vertical_align);
    const shift = shiftFromParent(detailed, ascent, descent, parent);
    const baseline_offset = parent.exact_baseline_offset + shift;
    return InlineBoxPlacement{
        aligned_subtree_root: parent.aligned_subtree_root,
        baseline_offset: if (quantize) @round(baseline_offset) else baseline_offset,
        ascent: ascent,
        descent: descent,
    };
}

/// Compute the final vertical `y` top coordinate of an [`InlineBox`] on a line given the line box
/// top (`line_min_coord`), line box bottom (`line_max_coord`), and subtree baseline (`baseline_y`).
pub fn computeInlineBoxTop(
    inline_box: InlineBox,
    placement: InlineBoxPlacement,
    line_min_coord: f32,
    line_max_coord: f32,
    baseline_y: f32,
): f32 {
    return switch (inline_box.vertical_align) {
        .Top => line_min_coord,
        .Bottom => line_max_coord - inline_box.height,
        else => baseline_y - placement.baseline_offset - placement.ascent,
    };
}

// ============================================================================
// Section 2: Whitespace collapsing & hanging (layout/whitespace.rs + CSS Text 3)
// ============================================================================

/// CSS Text 3 / 4 combined white-space processing mode.
///
/// Encompasses the five standard modes: `Normal`, `Pre`, `PreWrap`, `PreLine`, and `BreakSpaces`.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub enum WhitespaceMode: u8 {
    /// `white-space: normal` — collapse spaces/tabs/newlines, allow soft wrapping.
    Normal,
    /// `white-space: pre` — preserve all whitespace and newlines, disallow soft wrapping.
    Pre,
    /// `white-space: pre-wrap` — preserve all whitespace and newlines, allow soft wrapping;
    /// trailing preserved spaces hang conditionally/unconditionally.
    PreWrap,
    /// `white-space: pre-line` — collapse spaces and tabs, preserve explicit line breaks, allow wrapping.
    PreLine,
    /// `white-space: break-spaces` — preserve all whitespace, spaces never hang and may wrap anywhere.
    BreakSpaces,

    /// Derive [`WhitespaceMode`] from Parley's [`WhiteSpaceCollapse`] and [`TextWrapMode`].
    pub static fn fromCssProperties(collapse: WhiteSpaceCollapse, wrap: TextWrapMode): WhitespaceMode {
        return switch (collapse) {
            .Collapse => .Normal,
            .Preserve => if (wrap == .Wrap) .PreWrap else .Pre,
            .PreserveBreaks => .PreLine,
        };
    }

    /// Whether wrapping is enabled under this mode.
    pub fn wraps(): bool {
        return switch (_) {
            .Pre => false,
            else => true,
        };
    }

    /// Whether `cp` (Unicode scalar value) is whitespace that this mode collapses.
    ///
    /// Directly mirrors `WhiteSpaceCollapse::is_collapsible`.
    pub fn isCollapsible(cp: u32): bool {
        return switch (_) {
            .Normal => cp == 0x20 || cp == 0x09 || cp == 0x0A || cp == 0x0C || cp == 0x0D,
            .Pre, .PreWrap, .BreakSpaces => false,
            .PreLine => cp == 0x20 || cp == 0x09,
        };
    }

    /// Whether explicit line breaks (`\n`, `\r`, U+2028, U+2029) are preserved as forced breaks.
    pub fn preservesLineBreaks(): bool {
        return switch (_) {
            .Normal => false,
            .Pre, .PreWrap, .PreLine, .BreakSpaces => true,
        };
    }
}

/// Whether `cp` (Unicode scalar value) is whitespace collapsed by `collapse`.
///
/// Direct 1:1 port of `WhiteSpaceCollapse::is_collapsible`.
pub fn isCollapsibleWhitespace(collapse: WhiteSpaceCollapse, cp: u32): bool {
    return switch (collapse) {
        .Collapse => cp == 0x20 || cp == 0x09 || cp == 0x0A || cp == 0x0C || cp == 0x0D,
        .Preserve => false,
        .PreserveBreaks => cp == 0x20 || cp == 0x09,
    };
}

/// Whether whitespace with the given [`WhitespaceMode`] hangs past the line's end edge.
///
/// Following CSS Text 4 § 4.3.2, non-breaking spaces don't hang, preserved whitespace only hangs
/// when wrapping is enabled, `break-spaces` never hangs, and whitespace in a collapsing mode
/// always hangs.
pub fn whitespaceHangs(whitespace: Whitespace, mode: WhitespaceMode): bool {
    return switch (whitespace) {
        .Newline => true,
        .Space, .IdeographicSpace, .Tab => switch (mode) {
            .BreakSpaces => false,
            .Pre => false,
            .PreWrap => true,
            .Normal, .PreLine => true,
        },
        else => false,
    };
}

/// Classification of how trailing whitespace hangs at the end of a line per CSS Text 4 § 4.3.2 & § 9.2.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub enum HangingKind: u8 {
    /// Does not hang (e.g. non-whitespace, NBSP, or `break-spaces`).
    None,
    /// Unconditionally hangs past the line end edge.
    Unconditional,
    /// Conditionally hangs only if it overflows the line (preserved wrap whitespace directly
    /// followed by a forced line break or end of layout).
    Conditional,
}

/// Classify a single cluster's hanging kind given `whitespace`, `mode`, and whether a forced
/// break immediately follows this trailing sequence.
pub fn classifyWhitespaceHanging(
    whitespace: Whitespace,
    mode: WhitespaceMode,
    followed_by_forced_break: bool,
): HangingKind {
    if (!whitespaceHangs(whitespace, mode)) return .None;
    if (mode == .PreWrap && followed_by_forced_break) {
        if (whitespace == .Space || whitespace == .Tab || whitespace == .IdeographicSpace) {
            return .Conditional;
        }
    }
    return .Unconditional;
}

/// Per-cluster advance and whitespace metadata for [`atomHangingAdvance`].
@[Copy, Clone, PartialEq, Debug, Default]
pub struct AtomClusterMetrics {
    /// Shaped advance of this cluster.
    pub advance: f32 = 0.0;
    /// Whitespace class of the cluster.
    pub whitespace: Whitespace = .None;
    /// Whitespace processing mode effective for this cluster.
    pub mode: WhitespaceMode = .Normal;
    /// Whether this cluster is default-ignorable.
    pub is_default_ignorable: bool = false;
}

/// Result of [`atomHangingAdvance`].
@[Copy, Clone, PartialEq, Debug, Default]
pub struct AtomHangingResult {
    /// Advance of the logically trailing clusters of the atom that hang past the line's end.
    pub hanging_advance: f32 = 0.0;
    /// Whether the entire atom hangs (in which case the atom's spacing gaps also hang).
    pub all_hang: bool = false;
}

/// The advance of the logically trailing clusters of an atom that hang past the line's end, and
/// whether that is the atom in its entirety.
///
/// An atom can hang partially: e.g., a prepend character followed by a space is a single atom (as
/// it's a grapheme), but may consist of multiple shaped clusters, of which the spaces can hang.
/// The atom's spacing hangs only if the atom hangs in its entirety.
pub fn atomHangingAdvance(
    clusters: []const AtomClusterMetrics,
    atom_gap_total: f32,
): AtomHangingResult {
    if (clusters.len == 0) {
        return AtomHangingResult{ hanging_advance: 0.0, all_hang: true };
    }
    let all_hang = true;
    let hanging: f32 = 0.0;
    let idx: usize = clusters.len;
    while (idx > 0) {
        idx -= 1;
        const c = clusters[idx];
        if (!whitespaceHangs(c.whitespace, c.mode)) {
            all_hang = false;
            break;
        }
        hanging += c.advance;
    }
    if (all_hang) {
        hanging += atom_gap_total;
    }
    return AtomHangingResult{
        hanging_advance: hanging,
        all_hang: all_hang,
    };
}

/// Summary of trailing hanging whitespace on a line, separating unconditional and conditional
/// suffixes per CSS Text 4 § 9.2.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct TrailingHangingMetrics {
    /// Unconditionally hanging advance.
    pub unconditional_advance: f32 = 0.0;
    /// Conditionally hanging advance (hangs only when overflowing line width).
    pub conditional_advance: f32 = 0.0;
    /// Number of trailing clusters that hang.
    pub hanging_cluster_count: usize = 0;

    /// Effective hanging advance given the total line advance and available line width.
    pub fn effectiveHanging(total_advance: f32, max_width: f32): f32 {
        if (_.conditional_advance == 0.0) {
            return _.unconditional_advance;
        }
        const non_hanging = total_advance - _.unconditional_advance - _.conditional_advance;
        if (non_hanging + _.conditional_advance > max_width) {
            // Conditionally hanging whitespace overflows: both suffixes hang in full.
            return _.unconditional_advance + _.conditional_advance;
        }
        return _.unconditional_advance;
    }
}

/// CSS Text 3 whitespace collapsing state machine, line-edge trimmer, soft-wrap hanger,
/// and tab-stop aligner.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct WhitespaceCollapser {
    /// Active CSS white-space processing mode.
    pub mode: WhitespaceMode = .Normal;
    /// Tab stop width expressed in multiples of space advance (CSS `tab-size`, default `8.0`).
    pub tab_size: f32 = 8.0;
    /// Whether the state machine is currently at the start of a line (leading spaces collapse).
    pub at_line_start: bool = true;
    /// Whether the immediately preceding emitted byte was a collapsible space.
    pub prev_was_space: bool = false;

    /// Create a new [`WhitespaceCollapser`] with the specified `mode` and `tab_size`.
    pub static fn new(mode: WhitespaceMode, tab_size: f32): WhitespaceCollapser {
        return WhitespaceCollapser{
            mode: mode,
            tab_size: if (tab_size > 0.0) tab_size else 8.0,
            at_line_start: true,
            prev_was_space: false,
        };
    }

    /// Reset internal line-start and previous-space tracking state.
    pub fn reset(*_) {
        _.at_line_start = true;
        _.prev_was_space = false;
    }

    /// Collapse `input` according to CSS Text 3 Phase I rules for `_.mode` and write the
    /// normalized UTF-8 text into `out`.
    ///
    /// - `Normal`: `\r\n`/`\r`/`\n`/`\t` become spaces; runs of collapsible whitespace collapse
    ///   to a single ASCII space; leading whitespace at line start is suppressed.
    /// - `PreLine`: spaces/tabs collapse to a single space, while explicit line breaks are
    ///   preserved and trim adjacent collapsible spaces before/after the break.
    /// - `Pre`, `PreWrap`, `BreakSpaces`: all spaces/tabs preserved; `\r\n` and `\r` normalized to `\n`.
    pub fn collapseText(
        *_,
        allocator: std.mem.Allocator,
        input: string,
        out: *ManagedVec<u8>,
    )! {
        if (out.buf.len == 0) out.alloc = allocator;
        out.clearRetainingCapacity();
        out.reserve(input.len)?;
        _.reset();

        let i: usize = 0;
        while (i < input.len) {
            const b = input[i];

            // Normalize CRLF -> LF
            if (b == 0x0D) {
                if (i + 1 < input.len && input[i + 1] == 0x0A) {
                    i += 2;
                } else {
                    i += 1;
                }
                if (_.mode.preservesLineBreaks()) {
                    // Trim trailing collapsible space immediately before a forced break in PreLine.
                    if (_.mode == .PreLine && _.prev_was_space && out.items.len > 0 && out.items[out.items.len - 1] == 0x20) {
                        * = out.pop();
                    }
                    out.push(0x0A)?;
                    _.at_line_start = true;
                    _.prev_was_space = false;
                } else {
                    if (!_.at_line_start && !_.prev_was_space) {
                        out.push(0x20)?;
                        _.prev_was_space = true;
                    }
                }
                continue;
            }

            if (b == 0x0A) {
                i += 1;
                if (_.mode.preservesLineBreaks()) {
                    if (_.mode == .PreLine && _.prev_was_space && out.items.len > 0 && out.items[out.items.len - 1] == 0x20) {
                        * = out.pop();
                    }
                    out.push(0x0A)?;
                    _.at_line_start = true;
                    _.prev_was_space = false;
                } else {
                    if (!_.at_line_start && !_.prev_was_space) {
                        out.push(0x20)?;
                        _.prev_was_space = true;
                    }
                }
                continue;
            }

            if (b == 0x20 || b == 0x09 || b == 0x0C) {
                i += 1;
                if (_.mode.isCollapsible(b as u32)) {
                    if (!_.at_line_start && !_.prev_was_space) {
                        out.push(0x20)?;
                        _.prev_was_space = true;
                    }
                } else {
                    out.push(b)?;
                    _.at_line_start = false;
                    _.prev_was_space = false;
                }
                continue;
            }

            out.push(b)?;
            _.at_line_start = false;
            _.prev_was_space = false;
            i += 1;
        }

        // Trim trailing collapsible space at end of block for collapsing modes.
        if ((_.mode == .Normal || _.mode == .PreLine) && out.items.len > 0 && out.items[out.items.len - 1] == 0x20) {
            * = out.pop();
        }
    }

    /// Trim collapsible leading and trailing whitespace on a single laid-out line
    /// according to CSS Text 3 Phase II (§ 4.1.2).
    pub fn trimLineEdges(line: string): string {
        if (_.mode != .Normal && _.mode != .PreLine) {
            return line;
        }
        let start: usize = 0;
        while (start < line.len && _.mode.isCollapsible(line[start] as u32)) {
            start += 1;
        }
        let end: usize = line.len;
        while (end > start && _.mode.isCollapsible(line[end - 1] as u32)) {
            end -= 1;
        }
        return line[start..end];
    }

    /// Compute the advance of a tab character starting at `current_x` given the font's
    /// `space_advance`, aligned to the next multiple of `tab_size * space_advance`
    /// per CSS Text 3 § 4.2.
    pub fn advanceTabStop(current_x: f32, space_advance: f32): f32 {
        const unit = if (space_advance > 0.0) space_advance else 1.0;
        const tab_width = _.tab_size * unit;
        if (tab_width <= 0.0) return unit;
        const stops = @floor(current_x / tab_width) + 1.0;
        const next_stop = stops * tab_width;
        const delta = next_stop - current_x;
        // CSS Text 3 § 4.2: if the distance to the next tab stop is less than 0.5ch,
        // advance to the following tab stop.
        if (delta < unit * 0.5) {
            return delta + tab_width;
        }
        return delta;
    }

    /// Align all `.Tab` clusters in `clusters` in-place along a line starting at `line_start_x`.
    /// Returns the total line advance after tab stop expansion.
    pub fn alignTabsInLine(
        clusters: *[]AtomClusterMetrics,
        line_start_x: f32,
        space_advance: f32,
    ): f32 {
        let cursor_x = line_start_x;
        let i: usize = 0;
        while (i < clusters.len) : (i += 1) {
            if (clusters[i].whitespace == .Tab && !clusters[i].mode.isCollapsible(0x09)) {
                const tab_adv = _.advanceTabStop(cursor_x - line_start_x, space_advance);
                clusters[i].advance = tab_adv;
                cursor_x += tab_adv;
            } else {
                cursor_x += clusters[i].advance;
            }
        }
        return cursor_x - line_start_x;
    }

    /// Analyze trailing hanging whitespace at the end of a line, separating unconditional
    /// hanging advance from conditional hanging advance per CSS Text 4 § 4.3.2 & § 9.2.
    pub fn computeTrailingHanging(
        clusters: []const AtomClusterMetrics,
        followed_by_forced_break: bool,
    ): TrailingHangingMetrics {
        let result = TrailingHangingMetrics{};
        let idx = clusters.len;
        let in_conditional_suffix = followed_by_forced_break;
        while (idx > 0) {
            idx -= 1;
            const c = clusters[idx];
            const kind = classifyWhitespaceHanging(c.whitespace, c.mode, in_conditional_suffix);
            if (kind == .None) {
                break;
            }
            if (kind == .Conditional) {
                result.conditional_advance += c.advance;
            } else {
                // Once an unconditional cluster is encountered, preceding clusters are also unconditional.
                in_conditional_suffix = false;
                result.unconditional_advance += c.advance;
            }
            result.hanging_cluster_count += 1;
        }
        return result;
    }
}

// ============================================================================
// Section 3: Spacing & Cluster Gaps (layout/spacing.rs)
// ============================================================================

/// Whether the whitespace is a word separator.
///
/// This mostly follows CSS Text 3 § 7.1, in that fixed-width spaces are not
/// considered word separators (and do not get stretched). Unicode's segmentation does consider
/// such fixed-width spaces to be word boundaries.
pub fn isWordSeparator(whitespace: Whitespace): bool {
    return whitespace.isSpaceOrNbsp();
}

/// Additional gaps to apply around a shaped advance.
///
/// This spacing is in visual order.
///
/// CSS Text 4 § 8 says to apply spacing around word separators and "typographic character units."
/// Such a typographic character unit is an extended grapheme cluster. Word separators form their
/// own graphemes. As ligatures should not be broken up, spacing is applied at the boundaries of
/// an atom (and in case of letter spacing, optional ligation is disabled when shaping).
@[Copy, Clone, PartialEq, Debug, Default]
pub struct SpacingGaps {
    /// For horizontal text, additional spacing visually to the left.
    /// For vertical text, this is to the top.
    pub before: f32 = 0.0;
    /// For horizontal text, additional spacing visually to the right.
    /// For vertical text, this is to the bottom.
    pub after: f32 = 0.0;

    /// Zero spacing gap.
    pub const ZERO: SpacingGaps = SpacingGaps{ before: 0.0, after: 0.0 };

    /// The total gap (`before + after`).
    pub fn total(): f32 {
        return _.before + _.after;
    }

    /// Returns `true` if both `before` and `after` gaps are zero.
    pub fn isZero(): bool {
        return _.before == 0.0 && _.after == 0.0;
    }

    /// Return the component-wise sum of `this` and `other`.
    pub fn add(other: SpacingGaps): SpacingGaps {
        return SpacingGaps{
            before: _.before + other.before,
            after: _.after + other.after,
        };
    }
}

/// Additional spacing to apply.
///
/// Word and letter spacing are applied visually after atoms (following Blink's visual-after model).
@[Copy, Clone, PartialEq, Debug, Default]
pub struct Spacing {
    /// Additional spacing inserted after every word (CSS Text 4 § 8.1).
    pub word: f32 = 0.0;
    /// Additional spacing inserted after every atom (CSS Text 4 § 8.2).
    pub letter: f32 = 0.0;

    /// Create [`Spacing`] for a run shaped with a script whose cursive nature is `is_cursive`.
    ///
    /// Per CSS Text 4 § 8.2.1, cursive scripts skip `letter-spacing`. In Blink, word separators
    /// in cursive runs still receive letter spacing folded into `word`.
    pub static fn new(word: f32, letter: f32, is_cursive: bool): Spacing {
        if (is_cursive) {
            return Spacing{
                word: word + letter,
                letter: 0.0,
            };
        }
        return Spacing{
            word: word,
            letter: letter,
        };
    }

    /// Returns `true` when both `word` and `letter` spacing are zero.
    pub fn isZero(): bool {
        return _.word == 0.0 && _.letter == 0.0;
    }

    /// The gaps around an atom whose first character:
    /// - has the given `whitespace` class, and
    /// - has the given value for `is_default_ignorable`.
    ///
    /// This is [`EffectiveSpacing.gaps`] under [`SpacingJustification.NONE`].
    ///
    /// In CSS `letter-spacing` ignores "invisible zero-width formatting characters"; following
    /// Blink we skip letter spacing for clusters starting with a default-ignorable character.
    pub fn gaps(whitespace: Whitespace, is_default_ignorable: bool): SpacingGaps {
        if (whitespace == .Newline) {
            return SpacingGaps.ZERO;
        }
        let g = SpacingGaps{
            before: 0.0,
            after: if (is_default_ignorable) 0.0 else _.letter,
        };
        if (isWordSeparator(whitespace)) {
            g.after += _.word;
        }
        return g;
    }
}

/// Justification to apply to a single line.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct SpacingJustification {
    /// The amount of additional spacing to apply per justification opportunity.
    pub amount_per_opportunity: f32 = 0.0;
    /// One past the line's logically last character eligible for justification. Atoms with
    /// characters at or beyond this index are not justified, as they hang past the line's end,
    /// or are the last atom that doesn't fully hang (e.g., an NBSP closing the line).
    pub justification_end_char: u32 = 0xFFFFFFFF;

    /// No justification.
    pub const NONE: SpacingJustification = SpacingJustification{
        amount_per_opportunity: 0.0,
        justification_end_char: 0xFFFFFFFF,
    };
}

/// Metadata describing one shaped atom (a grapheme cluster or indivisible ligature)
/// within a shaped slice.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub struct ShapedAtomSpan {
    /// Start index of this atom's shaped clusters (global index).
    pub cluster_start: u32 = 0;
    /// Exclusive end index of this atom's shaped clusters (global index).
    pub cluster_end: u32 = 0;
    /// Exclusive logical character end index of this atom.
    pub char_end: u32 = 0;
    /// Whitespace class of the atom's first cluster.
    pub whitespace: Whitespace = .None;
    /// Whether the atom's first cluster starts with a default-ignorable character.
    pub is_default_ignorable: bool = false;
    /// Number of grapheme components inside a ligature atom (`1` for a single grapheme).
    pub ligature_components: u16 = 1;
}

/// Additional spacing to apply, including justification (if any).
@[Copy, Clone, PartialEq, Debug, Default]
pub struct EffectiveSpacing {
    /// Base word & letter spacing for the run.
    pub spacing: Spacing = Spacing{};
    /// Line-level justification parameters.
    pub justification: SpacingJustification = SpacingJustification.NONE;

    /// The combined [`Spacing`] and [`SpacingJustification`] effective for a run.
    ///
    /// To measure text for purposes like line breaking, pass [`SpacingJustification.NONE`].
    pub static fn new(spacing: Spacing, justification: SpacingJustification): EffectiveSpacing {
        return EffectiveSpacing{
            spacing: spacing,
            justification: justification,
        };
    }

    /// Returns `true` if neither base spacing nor justification adds any gap.
    pub fn isZero(): bool {
        return _.spacing.isZero() && _.justification.amount_per_opportunity == 0.0;
    }

    /// The gaps around `atom`.
    pub fn gapsForAtom(atom: ShapedAtomSpan): SpacingGaps {
        let g = _.spacing.gaps(atom.whitespace, atom.is_default_ignorable);
        if (isWordSeparator(atom.whitespace) && atom.char_end <= _.justification.justification_end_char) {
            g.after += _.justification.amount_per_opportunity;
        }
        return g;
    }
}

/// A slice of the [`SpacingGaps`] for the shaped clusters with global indices
/// `run_cluster_start..run_cluster_start + entries.len`.
@[Copy, Clone, Debug, Default]
pub struct RunGaps {
    /// Borrowed gap entries for the run.
    pub entries: []const SpacingGaps = &.{},
    /// The global index of the first shaped cluster whose gap is in `entries`.
    pub run_cluster_start: u32 = 0;

    /// Construct a [`RunGaps`] view over `entries` starting at global cluster index `run_cluster_start`.
    pub static fn new(entries: []const SpacingGaps, run_cluster_start: u32): RunGaps {
        return RunGaps{
            entries: entries,
            run_cluster_start: run_cluster_start,
        };
    }

    /// Return the sub-slice of gaps for global cluster range `[start, end)`.
    pub fn forClusterRange(start: u32, end: u32): []const SpacingGaps {
        if (end <= start || start < _.run_cluster_start) {
            return &.{};
        }
        const lo = (start - _.run_cluster_start) as usize;
        const hi = (end - _.run_cluster_start) as usize;
        if (lo >= _.entries.len) return &.{};
        const clamped_hi = if (hi > _.entries.len) _.entries.len else hi;
        return _.entries[lo..clamped_hi];
    }

    /// Aggregate the total [`SpacingGaps`] across all shaped clusters belonging to `atom`.
    pub fn forAtom(atom: ShapedAtomSpan): SpacingGaps {
        const slice = _.forClusterRange(atom.cluster_start, atom.cluster_end);
        let total = SpacingGaps.ZERO;
        let i: usize = 0;
        while (i < slice.len) : (i += 1) {
            total.before += slice[i].before;
            total.after += slice[i].after;
        }
        return total;
    }
}

/// Write the [`SpacingGaps`] for the shaped clusters in `atoms` into `cluster_gaps`,
/// given that `spacing` applies.
///
/// If `split_off_by_l1` is `true`, the first atom gets no gaps (matching Parley's UAX #9 L1
/// trailing-whitespace split semantics).
pub fn pushClusterGaps(
    allocator: std.mem.Allocator,
    cluster_gaps: *ManagedVec<SpacingGaps>,
    atoms: []const ShapedAtomSpan,
    slice_cluster_start: u32,
    slice_cluster_count: usize,
    spacing: EffectiveSpacing,
    is_rtl: bool,
    split_off_by_l1: bool,
)! {
    if (cluster_gaps.buf.len == 0) cluster_gaps.alloc = allocator;
    const start = cluster_gaps.items.len;
    cluster_gaps.ensureUnusedCapacity(slice_cluster_count)?;
    let pad: usize = 0;
    while (pad < slice_cluster_count) : (pad += 1) {
        cluster_gaps.push(SpacingGaps.ZERO)?;
    }

    const skip_first: usize = if (split_off_by_l1) 1 else 0;
    let a_idx: usize = skip_first;
    while (a_idx < atoms.len) : (a_idx += 1) {
        const atom = atoms[a_idx];
        const g = spacing.gapsForAtom(atom);
        if (g.before == 0.0 && g.after == 0.0) {
            continue;
        }
        if (atom.cluster_end <= atom.cluster_start || atom.cluster_start < slice_cluster_start) {
            continue;
        }
        const cluster_len = (atom.cluster_end - atom.cluster_start) as usize;
        const offset = (atom.cluster_start - slice_cluster_start) as usize;
        if (offset + cluster_len > slice_cluster_count) {
            continue;
        }
        const first: usize = if (is_rtl) cluster_len - 1 else 0;
        const last: usize = if (is_rtl) 0 else cluster_len - 1;
        cluster_gaps.items[start + offset + first].before += g.before;
        cluster_gaps.items[start + offset + last].after += g.after;
    }
}

/// High-level spacing processor for applying `letter-spacing`, `word-spacing`, and
/// ligature-aware grapheme cluster distribution.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct SpacingProcessor {
    /// Base word & letter spacing configuration.
    pub spacing: Spacing = Spacing{};
    /// Active line justification parameters.
    pub justification: SpacingJustification = SpacingJustification.NONE;

    /// Construct a [`SpacingProcessor`] for a run.
    pub static fn new(word: f32, letter: f32, is_cursive: bool): SpacingProcessor {
        return SpacingProcessor{
            spacing: Spacing.new(word, letter, is_cursive),
            justification: SpacingJustification.NONE,
        };
    }

    /// Attach line-level justification to this processor.
    pub fn withJustification(justification: SpacingJustification): SpacingProcessor {
        return SpacingProcessor{
            spacing: _.spacing,
            justification: justification,
        };
    }

    /// Build the [`EffectiveSpacing`] snapshot for this processor.
    pub fn effective(): EffectiveSpacing {
        return EffectiveSpacing.new(_.spacing, _.justification);
    }

    /// Push cluster gaps for a shaped slice into `cluster_gaps`.
    pub fn applyToSlice(
        allocator: std.mem.Allocator,
        cluster_gaps: *ManagedVec<SpacingGaps>,
        atoms: []const ShapedAtomSpan,
        slice_cluster_start: u32,
        slice_cluster_count: usize,
        is_rtl: bool,
        split_off_by_l1: bool,
    )! {
        const eff = _.effective();
        if (eff.isZero()) return;
        pushClusterGaps(
            allocator,
            cluster_gaps,
            atoms,
            slice_cluster_start,
            slice_cluster_count,
            eff,
            is_rtl,
            split_off_by_l1,
        )?;
    }

    /// Distribute `letter-spacing` across a multi-component ligature atom's caret/advance
    /// slots when ligature carets are interpolated, returning the per-component advance
    /// increment (preserving total advance `base_advance + gaps.total()`).
    pub fn distributeLigatureComponentAdvance(
        atom: ShapedAtomSpan,
        base_advance: f32,
    ): f32 {
        const comps = if (atom.ligature_components > 0) atom.ligature_components else 1;
        const g = _.effective().gapsForAtom(atom);
        return (base_advance + g.total()) / (comps as f32);
    }
}

// ============================================================================
// Section 4: Alignment Solver (layout/alignment.rs + text-indent & CJK justify)
// ============================================================================

/// Additional options to fine tune alignment, including CSS `text-align-last`,
/// `text-indent` (`each-line` / `hanging`), and CJK/Latin justification weights.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct LayoutAlignmentOptions {
    /// If set to `true`, "end" and "center" alignment will apply even if the line contents are
    /// wider than the alignment width. If it is set to `false`, all overflowing lines will be
    /// [`Alignment.Start`] aligned.
    pub align_when_overflowing: bool = false;
    /// The alignment of the last line of each paragraph: the last line of the layout and every
    /// line that ends in an explicit line break. This corresponds to the CSS `text-align-last`
    /// property.
    ///
    /// If set to `null`, those lines use the layout's alignment, except that [`Alignment.Justify`]
    /// falls back to [`Alignment.Start`] (`text-align-last: auto`).
    pub last_line_alignment: Alignment? = null;
    /// CSS `text-indent` length in layout units (may be negative for hanging outdents).
    pub text_indent: f32 = 0.0;
    /// CSS `text-indent` modifiers (`each-line`, `hanging`).
    pub indent_options: IndentOptions = IndentOptions.default();
    /// Relative elastic weight for Latin / ASCII word separators during `Justify`.
    pub latin_space_weight: f32 = 1.0;
    /// Relative elastic weight for CJK inter-character justification opportunities during `Justify`.
    pub cjk_inter_char_weight: f32 = 0.35;
}

/// Kind of justification expansion opportunity on a line.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub enum JustifyOpportunityKind: u8 {
    /// Not a justification opportunity.
    None,
    /// Standard word separator (space / NBSP).
    WordSeparator,
    /// Inter-character CJK boundary (Han / Hiragana / Katakana / Hangul).
    CjkInterCharacter,
    /// Cursive elongation / kashida opportunity.
    Kashida,
}

/// One candidate justification slot in a line for weighted CJK/Latin justification.
@[Copy, Clone, PartialEq, Eq, Hash, Debug, Default]
pub struct JustifySlot {
    /// Global shaped cluster index receiving the extra gap.
    pub cluster_index: u32 = 0;
    /// Exclusive logical character index of the atom.
    pub char_end: u32 = 0;
    /// Classification of this justification opportunity.
    pub kind: JustifyOpportunityKind = .None;
    /// Whether this cluster belongs to an RTL run.
    pub is_rtl: bool = false;
}

/// Per-line input metrics consumed by [`AlignmentSolver`].
@[Copy, Clone, PartialEq, Debug, Default]
pub struct LineAlignInput {
    /// Inline start coordinate of the container line box.
    pub inline_min_coord: f32 = 0.0;
    /// Inline end coordinate of the container line box.
    pub inline_max_coord: f32 = 0.0;
    /// Total shaped advance of items on this line (including hanging whitespace).
    pub advance: f32 = 0.0;
    /// Advance of trailing hanging whitespace on this line.
    pub hanging_advance: f32 = 0.0;
    /// Pre-computed line indent (overridden when using `computeLineIndent`).
    pub indent: f32 = 0.0;
    /// Reason this line terminated (`None` / `Explicit` mark paragraph last lines).
    pub break_reason: BreakReason = .None;
    /// Number of uniform justification opportunities on this line.
    pub num_justification_opportunities: usize = 0;
    /// Logical character index one past the last eligible justification character.
    pub justification_end_char: u32 = 0xFFFFFFFF;
    /// Whether any run on this line carries non-zero letter/word spacing.
    pub has_spacing: bool = false;
}

/// Computed alignment result for a single line.
@[Copy, Clone, PartialEq, Debug, Default]
pub struct LineAlignResult {
    /// Visual inline offset of the line's first item from `inline_min_coord`.
    pub offset: f32 = 0.0;
    /// Effective `text-indent` applied to this line.
    pub effective_indent: f32 = 0.0;
    /// Remaining free space before alignment (`line_width - indent - advance + hanging_advance`).
    pub free_space: f32 = 0.0;
    /// Effective alignment resolved for this line (accounting for `text-align-last`).
    pub applied_alignment: Alignment = .Start;
    /// Line-level justification parameters.
    pub justification: SpacingJustification = SpacingJustification.NONE;
}

/// Complete line and layout alignment solver.
///
/// Mirrors `parley::layout::alignment::align` with full support for:
/// - `Start` / `End` / `Left` / `Right` / `Center` / `Justify`
/// - LTR / RTL base direction mirroring
/// - `text-indent` with `each-line` and `hanging` modifiers
/// - `text-align-last` (`last_line_alignment`) and `align_when_overflowing`
/// - Weighted CJK / Latin mixed justification distribution into `cluster_gaps`
@[Copy, Clone, PartialEq, Debug, Default]
pub struct AlignmentSolver {
    /// Requested alignment mode.
    pub alignment: Alignment = .Start;
    /// Fine-grained alignment and indentation options.
    pub options: LayoutAlignmentOptions = LayoutAlignmentOptions.default();
    /// Base paragraph direction (`Ltr`, `Rtl`, or `Auto`).
    pub base_direction: BaseDirection = .Ltr;

    /// Construct a new [`AlignmentSolver`].
    pub static fn new(
        alignment: Alignment,
        options: LayoutAlignmentOptions,
        base_direction: BaseDirection,
    ): AlignmentSolver {
        return AlignmentSolver{
            alignment: alignment,
            options: options,
            base_direction: base_direction,
        };
    }

    /// Resolve whether the paragraph base direction is right-to-left.
    pub fn isRtl(inferred_rtl: bool): bool {
        return switch (_.base_direction) {
            .Ltr => false,
            .Rtl => true,
            .Auto => inferred_rtl,
        };
    }

    /// Compute the effective `text-indent` for a line at `line_index`, given whether the
    /// previous line ended with an explicit hard break (`is_after_hard_break`).
    ///
    /// Implements CSS Text 3 § 9.1 `text-indent` with `each-line` and `hanging`:
    /// - Normally applies to line 0 (or any line after a hard break if `each_line` is `true`).
    /// - When `hanging` is `true`, the set of indented lines is inverted.
    pub fn computeLineIndent(line_index: usize, is_after_hard_break: bool): f32 {
        if (_.options.text_indent == 0.0) return 0.0;
        const is_first_line = (line_index == 0) || (_.options.indent_options.each_line && is_after_hard_break);
        const should_indent = if (_.options.indent_options.hanging) !is_first_line else is_first_line;
        return if (should_indent) _.options.text_indent else 0.0;
    }

    /// Resolve the effective alignment for a line given its [`BreakReason`].
    pub fn resolveLineAlignment(break_reason: BreakReason): Alignment {
        const is_last_line = break_reason == .None || break_reason == .Explicit;
        if (!is_last_line) {
            return _.alignment;
        }
        if (last_align := _.options.last_line_alignment) {
            return last_align;
        }
        if (_.alignment == .Justify) {
            return .Start;
        }
        return _.alignment;
    }

    /// Solve alignment for a single line, returning its visual offset and justification.
    pub fn alignLine(input: LineAlignInput, is_rtl: bool): LineAlignResult {
        const indent = input.indent;
        let offset: f32 = if (is_rtl) -input.hanging_advance else indent;

        const line_width = input.inline_max_coord - input.inline_min_coord;
        const free_space = line_width - indent - input.advance + input.hanging_advance;

        let justification = SpacingJustification{
            amount_per_opportunity: 0.0,
            justification_end_char: input.justification_end_char,
        };

        if (!_.options.align_when_overflowing && free_space <= 0.0) {
            if (is_rtl) {
                // In RTL text, right-align on overflow.
                offset += free_space;
            }
            return LineAlignResult{
                offset: offset,
                effective_indent: indent,
                free_space: free_space,
                applied_alignment: .Start,
                justification: justification,
            };
        }

        const line_alignment = _.resolveLineAlignment(input.break_reason);

        switch (line_alignment) {
            .Left => {
                // Visual left: offset unchanged.
            },
            .Right => {
                offset += free_space;
            },
            .Start => {
                if (is_rtl) {
                    offset += free_space;
                }
            },
            .End => {
                if (!is_rtl) {
                    offset += free_space;
                }
            },
            .Center => {
                offset += free_space * 0.5;
            },
            .Justify => {
                // Justified alignment doesn't apply if the line overflows or if there are no
                // whitespace gaps to adjust. In that case, start-align, i.e., left-align for LTR
                // text and right-align for RTL text.
                if (free_space <= 0.0 || input.num_justification_opportunities == 0) {
                    if (is_rtl) {
                        offset += free_space;
                    }
                } else {
                    justification.amount_per_opportunity =
                        free_space / (input.num_justification_opportunities as f32);
                }
            },
        }

        return LineAlignResult{
            offset: offset,
            effective_indent: indent,
            free_space: free_space,
            applied_alignment: line_alignment,
            justification: justification,
        };
    }

    /// Solve alignment across all lines in a layout, automatically computing per-line
    /// `text-indent` (including `each-line` and `hanging` rules) when `apply_indent_rules`
    /// is `true`.
    pub fn alignAllLines(
        allocator: std.mem.Allocator,
        lines: []const LineAlignInput,
        inferred_rtl: bool,
        apply_indent_rules: bool,
        out: *ManagedVec<LineAlignResult>,
    )! {
        if (out.buf.len == 0) out.alloc = allocator;
        out.clearRetainingCapacity();
        out.reserve(lines.len)?;
        const is_rtl = _.isRtl(inferred_rtl);

        let prev_hard_break = false;
        let i: usize = 0;
        while (i < lines.len) : (i += 1) {
            let line_in = lines[i];
            if (apply_indent_rules) {
                line_in.indent = _.computeLineIndent(i, prev_hard_break);
            }
            const res = _.alignLine(line_in, is_rtl);
            out.push(res)?;
            prev_hard_break = (line_in.break_reason == .Explicit);
        }
    }

    /// Distribute `free_space` across mixed CJK / Latin justification `slots` using elastic
    /// weights (`latin_space_weight` vs `cjk_inter_char_weight`) and accumulate the resulting
    /// gaps directly into `cluster_gaps`.
    ///
    /// Returns the total distributed width (`0.0` if `free_space <= 0` or no eligible slots).
    pub fn distributeWeightedJustification(
        free_space: f32,
        justification_end_char: u32,
        slots: []const JustifySlot,
        cluster_gaps: *[]SpacingGaps,
    ): f32 {
        if (free_space <= 0.0 || slots.len == 0) {
            return 0.0;
        }

        let total_weight: f32 = 0.0;
        let i: usize = 0;
        while (i < slots.len) : (i += 1) {
            const s = slots[i];
            if (s.char_end > justification_end_char) continue;
            total_weight += _.weightForKind(s.kind);
        }
        if (total_weight <= 0.0) {
            return 0.0;
        }

        const unit_space = free_space / total_weight;
        let distributed: f32 = 0.0;
        i = 0;
        while (i < slots.len) : (i += 1) {
            const s = slots[i];
            if (s.char_end > justification_end_char) continue;
            const w = _.weightForKind(s.kind);
            if (w <= 0.0) continue;
            const idx = s.cluster_index as usize;
            if (idx >= cluster_gaps.len) continue;
            const add = unit_space * w;
            if (s.kind == .CjkInterCharacter) {
                // Distribute CJK inter-character expansion symmetrically before/after.
                cluster_gaps[idx].before += add * 0.5;
                cluster_gaps[idx].after += add * 0.5;
            } else {
                cluster_gaps[idx].after += add;
            }
            distributed += add;
        }
        return distributed;
    }

    /// Elastic weight lookup for a [`JustifyOpportunityKind`].
    pub fn weightForKind(kind: JustifyOpportunityKind): f32 {
        return switch (kind) {
            .None => 0.0,
            .WordSeparator => _.options.latin_space_weight,
            .CjkInterCharacter => _.options.cjk_inter_char_weight,
            .Kashida => _.options.latin_space_weight * 0.75,
        };
    }

    /// Classify whether a Unicode code point is a CJK ideograph / Kana / Hangul character
    /// eligible for inter-character justification.
    pub static fn isCjkJustifiableCodepoint(cp: u32): bool {
        // CJK Unified Ideographs + Extension A + Compatibility Ideographs
        if ((cp >= 0x4E00 && cp <= 0x9FFF) || (cp >= 0x3400 && cp <= 0x4DBF) || (cp >= 0xF900 && cp <= 0xFAFF)) {
            return true;
        }
        // Hiragana & Katakana
        if (cp >= 0x3040 && cp <= 0x30FF) {
            return true;
        }
        // Hangul Syllables
        if (cp >= 0xAC00 && cp <= 0xD7AF) {
            return true;
        }
        return false;
    }
}
