// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/oof.rs | Synced: 2026-12-03
// Pure CP CSS Out-of-Flow (position: absolute / fixed) layout pass:
// static position resolution, IMCB inset constraint solving, auto-margin centering & single-edge derivation,
// min/max clamping, aspect-ratio transfer, overflow alignment safety, and OOF children layout.
// Shared positioning pass for out-of-flow (`position: absolute` / `position: fixed`) boxes.
//
// Layout algorithms do not lay out their out-of-flow children directly (unless they are the
// child's containing block). Instead they emit [`OofCandidate`] records which bubble up the tree
// via [`LayoutOutput::oof_candidates`](crate::LayoutOutput) until they reach the box's containing
// block, which lays the box out using the routine in this module.

import {
    Point,
    Size,
    Rect,
    Line,
    AvailableSpace,
    Layout,
    f32Max,
    f32Min,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    Position,
    Direction,
    Overflow,
    BoxSizing,
    AlignItems,
    AlignSelf,
    AlignmentSafety,
    Style,
    resolveRectLp,
} from "./style.cp";
import {
    NodeId,
    RunMode,
    SizingMode,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    ComputeChildFn,
    resolveScrollbarGutter,
    resolveDimBorderBox,
    applyAspectRatioToSize,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
} from "./store.cp";

/// Physical edge within a 1D interval for static-position alignment.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AxisStaticEdge {
    Start,
    End,
    Center,
}

export { AlignmentSafety };

/// Alignment descriptor for a single axis of an OOF static-position rectangle.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AxisStaticAlign {
    keyword: AxisStaticEdge = .Start;
    safety: AlignmentSafety = .Default;
    fallback: AxisStaticEdge = .Start;
}

/// Static-position rectangle and alignment in a single physical axis.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AxisStaticPosition {
    area: Line<f32> = Line<f32>{ start: 0.0, end: 0.0 };
    align_info: AxisStaticAlign = AxisStaticAlign{};

    static fn fromEdge(pos: f32, edge: AxisStaticEdge): AxisStaticPosition {
        return AxisStaticPosition{
            area: Line<f32>{ start: pos, end: pos },
            align_info: AxisStaticAlign{
                keyword: edge,
                safety: .Unsafe,
                fallback: edge,
            },
        };
    }

    static fn fromAlignment(
        self_align: AlignSelf,
        fallback_items: AlignItems?,
        area: Line<f32>,
        reversed: bool
    ): AxisStaticPosition {
        return AxisStaticPosition.fromAlignmentWithSafety(
            self_align,
            .Default,
            fallback_items,
            .Default,
            area,
            reversed
        );
    }

    static fn fromAlignmentWithSafety(
        self_align: AlignSelf,
        self_safety: AlignmentSafety,
        fallback_items: AlignItems?,
        fallback_safety: AlignmentSafety,
        area: Line<f32>,
        reversed: bool
    ): AxisStaticPosition {
        // The fallback alignment of `baseline` is `start`
        const oof_align = OofAlignment.fromAlignSelfWithFallback(self_align, fallback_items);
        const edge = oof_align.physicalEdge(reversed);
        const fallback_edge: AxisStaticEdge = if (reversed) .End else .Start;
        const safety: AlignmentSafety = if (self_align == .Auto)
            (if (fallback_items != null) fallback_safety else .Default)
        else
            self_safety;
        return AxisStaticPosition{
            area: area,
            align_info: AxisStaticAlign{
                keyword: edge,
                safety: safety,
                fallback: fallback_edge,
            },
        };
    }
}

/// An out-of-flow candidate box awaiting positioning against its containing block.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OofCandidate {
    node: NodeId = 0;
    order: u32 = 0;
    position: Position = .Absolute;
    static_position: Point<AxisStaticPosition> = Point<AxisStaticPosition>{
        x: AxisStaticPosition{},
        y: AxisStaticPosition{},
    };
}

/// The inset-resolution area of a containing block (padding box minus scrollbar gutters),
/// relative to the containing block's border box.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OofPositioningArea {
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    offset: Point<f32> = Point<f32>{ x: 0.0, y: 0.0 };
}

/// Result of laying out a single out-of-flow box.
// The result of laying out a single out-of-flow box with [`layout_oof_box`].
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OofBoxLayout {
    // The box's final layout (its `location` is relative to the containing block's border box)
    layout: Layout = Layout.zero();
    // The box's `overflow` style
    overflow: Point<Overflow> = Point<Overflow>{ x: .Visible, y: .Visible };
}

/// Position a box of `size` within `container` so that it is aligned to the given physical edge.
pub fn alignInLine(container: Line<f32>, size: f32, edge: AxisStaticEdge): f32 {
    switch (edge) {
        .Start => return container.start,
        .End => return container.end - size,
        .Center => return (container.start + container.end - size) * 0.5,
    }
}

/// Single-axis version of `resolveStaticOffset`.
// Single-axis version of [`resolve_static_offset`]
pub fn resolveStaticOffsetAxis(sp: AxisStaticPosition, size: f32, margin: Line<f32>): f32 {
    const margin_box_size = size + margin.start + margin.end;
    const overflows = sp.align_info.safety == .Safe && margin_box_size > (sp.area.end - sp.area.start);
    const keyword = if (overflows) sp.align_info.fallback else sp.align_info.keyword;
    return alignInLine(sp.area, margin_box_size, keyword) + margin.start;
}

/// Resolve the final static offset of an out-of-flow box from its static position, given the
/// box's final size and resolved margins.
// Resolve the final static offset of an out-of-flow box from its static position, given the
// box's final size and resolved margins.
//
// In each axis the box's margin box is aligned within the static-position area according to the
// recorded alignment keyword. When the alignment is `safe` and the margin box overflows the
// area, the fallback keyword is used instead (the `safe` overflow-position keyword from CSS
// Box Alignment). The returned offset locates the box's border box and is relative to whatever
// the static-position areas are relative to (the containing block's border box once a candidate
// has bubbled to its containing block).
pub fn resolveStaticOffset(
    static_position: Point<AxisStaticPosition>,
    final_size: Size<f32>,
    resolved_margin: Rect<f32>
): Point<f32> {
    return Point<f32>{
        x: resolveStaticOffsetAxis(
            static_position.x,
            final_size.width,
            Line<f32>{ start: resolved_margin.left, end: resolved_margin.right }
        ),
        y: resolveStaticOffsetAxis(
            static_position.y,
            final_size.height,
            Line<f32>{ start: resolved_margin.top, end: resolved_margin.bottom }
        ),
    };
}

/// The self-alignment of an out-of-flow box in one axis, resolved relative to the writing mode
/// of its containing block (`Start` is the logical start edge of the containing block).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum OofAlignment {
    /// `normal` (or `auto`): stretch-fit sizing for non-replaced, non-table boxes; start alignment.
    Normal,
    /// `stretch`: stretch-fit sizing; start alignment.
    Stretch,
    /// Aligned to the logical start edge.
    Start,
    /// Centered.
    Center,
    /// Aligned to the logical end edge.
    End,

    // Convert an `align-self`/`justify-self` value for an out-of-flow box into a logical
    // alignment relative to the containing block's writing mode.
    //
    // `alignment` must already have had `self-start`/`self-end` resolved against the containing
    // block's direction (see [`AlignSelf::resolve_self_relative`]).
    static fn fromAlignSelf(alignment: AlignSelf): OofAlignment {
        switch (alignment) {
            .Auto => return .Normal,
            .Stretch => return .Stretch,
            .Center => return .Center,
            .End, .FlexEnd, .LastBaseline => return .End,
            .Start, .FlexStart, .Baseline => return .Start,
        }
    }

    static fn fromAlignItems(alignment: AlignItems): OofAlignment {
        switch (alignment) {
            .Stretch => return .Stretch,
            .Center => return .Center,
            .End, .FlexEnd, .LastBaseline => return .End,
            .Start, .FlexStart, .Baseline => return .Start,
        }
    }

    static fn fromAlignSelfWithFallback(self_align: AlignSelf, fallback_items: AlignItems?): OofAlignment {
        if (self_align == .Auto) {
            if (fb := fallback_items) {
                return OofAlignment.fromAlignItems(fb);
            }
            return .Normal;
        }
        return OofAlignment.fromAlignSelf(self_align);
    }

    /// The physical edge of the containing block the box's margin box is aligned to once its
    /// size has been determined. `Normal` and `Stretch` behave as `Start`.
    fn physicalEdge(reversed: bool): AxisStaticEdge {
        if (_ == .Center) {
            return .Center;
        }
        if (_ == .End) {
            return if (reversed) .Start else .End;
        }
        return if (reversed) .End else .Start;
    }
}

fn absF32(v: f32): f32 {
    return if (v < 0.0) -v else v;
}

/// The inputs to the CSS Position 3 absolute positioning layout model in a single axis.
/// All coordinates are physical (left-to-right / top-to-bottom) and relative to the start
/// of the containing block's inset-resolution area.
// The inputs to the absolute positioning layout model
// (<https://www.w3.org/TR/css-position-3/#abspos-layout>) in a single axis. All coordinates
// are physical (left-to-right / top-to-bottom) and relative to the start of the containing
// block's inset-resolution area.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct OofAxis {
    // The size of the containing block in this axis
    cb_size: f32;
    // The box's resolved inset properties (`None` = `auto`)
    inset: Line<f32?>;
    // The box's resolved margins (`None` = `auto`)
    margin: Line<f32?>;
    // The box's static position (relative to the containing block's inset-resolution area)
    static_position: AxisStaticPosition;
    // The box's self-alignment in this axis
    alignment: OofAlignment;
    // The overflow-position modifier of the box's self-alignment in this axis
    safety: AlignmentSafety;
    // Whether this is the inline axis of the containing block
    is_inline: bool;
    // Whether the logical start edge of the containing block is the physical end edge of this
    // axis (the inline axis of an RTL containing block)
    reversed: bool;
    // Whether the containing block is a scroll container which scrolls in this axis
    is_scroll_axis: bool;
    // The original containing block, before grid placement narrowed it to a grid area
    original_cb: Line<f32>;

    /// The physical edge corresponding to the logical start edge of the containing block.
    fn startEdge(): AxisStaticEdge {
        if (_.reversed) {
            return .End;
        }
        return .Start;
    }

    /// The physical edge corresponding to the logical end edge of the containing block.
    fn endEdge(): AxisStaticEdge {
        if (_.reversed) {
            return .Start;
        }
        return .End;
    }

    /// Align a margin box that overflows its IMCB within the overflow limit rect: the bounding
    /// rect of the IMCB and the original containing block, extended to infinity in the
    /// scrollable direction of a scroll container.
    /// <https://www.w3.org/TR/css-align-3/#auto-safety-position>
    fn alignOverflowing(imcb: Line<f32>, margin_box_size: f32, edge: AxisStaticEdge): f32 {
        let limit_start = f32Min(imcb.start, _.original_cb.start);
        let limit_end = f32Max(imcb.end, _.original_cb.end);
        if (_.is_scroll_axis) {
            if (_.reversed) {
                limit_start = -std.math.inf(f32);
            } else {
                limit_end = std.math.inf(f32);
            }
        }
        if (margin_box_size <= (limit_end - limit_start)) {
            // 2. Fits within the overflow limit rect: cover the IMCB and align as specified as
            // far as possible without overflowing the limit
            const start_pos = alignInLine(imcb, margin_box_size, edge);
            return f32Max(f32Min(start_pos, limit_end - margin_box_size), limit_start);
        }
        // 3. Start-align within the overflow limit rect
        const limit_line = Line<f32>{ start: limit_start, end: limit_end };
        return alignInLine(limit_line, margin_box_size, _.startEdge());
    }

    /// The inset-modified containing block (IMCB) in this axis
    /// (https://www.w3.org/TR/css-position-3/#resolving-insets).
    fn insetModifiedContainingBlock(): Line<f32> {
        // A lone auto inset resolves to zero, and is the weaker inset
        // Overconstrained insets: the weaker inset is reduced to bring the IMCB size up to zero
        // <https://www.w3.org/TR/css-position-3/#resolving-insets>
        let imcb = Line<f32>{ start: 0.0, end: _.cb_size };
        let weaker_edge: AxisStaticEdge = _.endEdge();

        if (ins_s := _.inset.start) {
            if (ins_e := _.inset.end) {
                imcb = Line<f32>{ start: ins_s, end: _.cb_size - ins_e };
                weaker_edge = _.endEdge();
            } else {
                // Lone auto end inset resolves to zero and is weaker
                imcb = Line<f32>{ start: ins_s, end: _.cb_size };
                weaker_edge = .End;
            }
        } else if (ins_e := _.inset.end) {
            // Lone auto start inset resolves to zero and is weaker
            imcb = Line<f32>{ start: 0.0, end: _.cb_size - ins_e };
            weaker_edge = .Start;
        } else {
            // Both insets are auto: resolve from static-position rectangle and alignment
            // CSS Position 3 §resolving-insets: when both insets are auto, the inset-modified
            // containing block is reduced by the static-position rectangle according to alignment.
            // Start-aligned shrinks the start edge to static_position.start; end-aligned shrinks
            // the end edge to static_position.end; center-aligned centers within the larger side.
            const sp = _.static_position;
            switch (sp.align_info.keyword) {
                .Start => {
                    imcb = Line<f32>{ start: sp.area.start, end: _.cb_size };
                }
                .End => {
                    imcb = Line<f32>{ start: 0.0, end: sp.area.end };
                }
                .Center => {
                    // Center the IMCB on the static position rectangle's center, bounded by
                    // the nearer edge of the containing block
                    const center = (sp.area.start + sp.area.end) * 0.5;
                    const start_dist = center;
                    const end_dist = _.cb_size - center;
                    if (absF32(start_dist) <= absF32(end_dist)) {
                        imcb = Line<f32>{ start: 0.0, end: 2.0 * start_dist };
                    } else {
                        imcb = Line<f32>{ start: _.cb_size - 2.0 * end_dist, end: _.cb_size };
                    }
                }
            }
            weaker_edge = _.endEdge();
        }

        // Overconstrained insets: reduce weaker inset to bring IMCB size up to zero
        // CSS Position 3 §resolving-insets: if the IMCB would have negative size,
        // reduce the weaker inset (the auto inset, or the logical end inset if both specified).
        if (imcb.end < imcb.start) {
            if (weaker_edge == .Start) {
                imcb.start = imcb.end;
            } else {
                imcb.end = imcb.start;
            }
        }
        return imcb;
    }

    /// Size of the IMCB in this axis (space available to the box's margin box).
    // The size of the IMCB in this axis: the space available to the box's margin box
    fn insetModifiedContainingBlockSize(): f32 {
        const imcb = _.insetModifiedContainingBlock();
        return imcb.end - imcb.start;
    }

    /// Stretch-fit size of the box's border box: IMCB minus non-auto margins
    /// (https://www.w3.org/TR/css-position-3/#abspos-auto-size).
    // The stretch-fit size of the box's border box: the IMCB minus the non-auto margins (auto
    // margins are treated as zero) <https://www.w3.org/TR/css-position-3/#abspos-auto-size>
    fn stretchFitSize(): f32 {
        const m_start = _.margin.start orelse 0.0;
        const m_end = _.margin.end orelse 0.0;
        return f32Max(_.insetModifiedContainingBlockSize() - (m_start + m_end), 0.0);
    }

    /// Whether an `auto` size in this axis is the stretch-fit size (rather than fit-content).
    fn isStretchSized(is_replaced: bool, is_table: bool): bool {
        const no_auto_inset = _.inset.start != null && _.inset.end != null;
        if (!no_auto_inset) {
            return false;
        }
        if (_.alignment == .Stretch) {
            return true;
        }
        if (_.alignment == .Normal) {
            return !is_replaced && !is_table;
        }
        return false;
    }

    /// Resolve the box's auto margins given its final border-box size
    /// (https://www.w3.org/TR/css-position-3/#abspos-margins).
    fn resolveMargins(size: f32): Line<f32> {
        const both_insets = _.inset.start != null && _.inset.end != null;
        const imcb = _.insetModifiedContainingBlock();
        const free_space = imcb.end - imcb.start - size;

        if (ms := _.margin.start) {
            if (me := _.margin.end) {
                return Line<f32>{ start: ms, end: me };
            }
            // If either inset is auto then auto margins resolve to zero
            if (!both_insets) {
                return Line<f32>{ start: ms, end: 0.0 };
            }
            return Line<f32>{ start: ms, end: free_space - ms };
        }
        if (me := _.margin.end) {
            if (!both_insets) {
                return Line<f32>{ start: 0.0, end: me };
            }
            return Line<f32>{ start: free_space - me, end: me };
        }

        // Both margins are auto
        if (!both_insets) {
            return Line<f32>{ start: 0.0, end: 0.0 };
        }
        // In the inline axis, negative free space is absorbed entirely by the end margin
        if (free_space < 0.0 && _.is_inline) {
            if (_.reversed) {
                return Line<f32>{ start: free_space, end: 0.0 };
            }
            return Line<f32>{ start: 0.0, end: free_space };
        }
        return Line<f32>{ start: free_space * 0.5, end: free_space * 0.5 };
    }

    /// Compute the physical start of the box's border box given its final size and resolved margins
    /// (https://www.w3.org/TR/css-position-3/#abspos-alignment).
    fn position(size: f32, margin: Line<f32>): f32 {
        const imcb = _.insetModifiedContainingBlock();
        const has_start = _.inset.start != null;
        const has_end = _.inset.end != null;

        if (!has_start && !has_end) {
            // Both insets are auto: static alignment, with safe overflow limited as for insets
            const sp = _.static_position;
            const margin_box_size = size + margin.start + margin.end;
            let offset: f32 = 0.0;
            if (sp.align_info.safety == .Safe && margin_box_size > (imcb.end - imcb.start)) {
                offset = _.alignOverflowing(imcb, margin_box_size, sp.align_info.keyword);
            } else {
                offset = alignInLine(sp.area, margin_box_size, sp.align_info.keyword);
            }
            return offset + margin.start;
        }

        if (has_start && !has_end) {
            return imcb.start + margin.start;
        }

        if (!has_start && has_end) {
            return imcb.end - size - margin.end;
        }

        // Both insets are non-auto
        if (_.margin.start == null || _.margin.end == null) {
            // Auto margins have already absorbed all free space
            return imcb.start + margin.start;
        }

        const margin_box_size = size + margin.start + margin.end;
        const imcb_size = imcb.end - imcb.start;
        const edge = _.alignment.physicalEdge(_.reversed);
        let margin_box_start: f32 = 0.0;

        switch (_.safety) {
            .Unsafe => {
                margin_box_start = alignInLine(imcb, margin_box_size, edge);
            }
            // Default and safe overflow alignment for absolutely positioned boxes:
            // <https://www.w3.org/TR/css-align-3/#auto-safety-position>
            .Safe, .Default => {
                if (margin_box_size <= imcb_size || _.alignment == .Normal) {
                    // 1. Fits within the IMCB: align as specified
                    margin_box_start = alignInLine(imcb, margin_box_size, edge);
                } else {
                    margin_box_start = _.alignOverflowing(imcb, margin_box_size, edge);
                }
            }
        }
        return margin_box_start + margin.start;
    }
}

fn clampOpt(val: f32?, min_v: f32?, max_v: f32?): f32? {
    if (v := val) {
        return f32Clamp(v, min_v, max_v);
    }
    return null;
}

/// Size and position a single out-of-flow box against its containing block and commit its layout.
// Size and position a single out-of-flow box against its containing block, and store its layout.
//
// - `area_size`/`area_offset` describe the inset-resolution area of the containing block
//   (border box minus borders and scrollbar gutters), relative to the containing block's border box.
// - `container_overflow` is the `overflow` style of the containing block, which determines
//   whether overflowing boxes may be aligned into its scrollable overflow area.
// - `grid_owner` is the node whose detailed layout info is consulted for grid placement: if it is
//   a grid container, the box is positioned relative to the grid area determined by its
//   grid-placement properties rather than the passed area.
// - `before_layout` is called with the inputs of the final layout pass just before it runs, which
//   allows the caller to inspect the layout cache for the box.
pub fn computeAbsoluteChild(
    store: *TaffyStore,
    candidate: OofCandidate,
    area_size: Size<f32>,
    area_offset: Point<f32>,
    direction: Direction,
    container_overflow: Point<Overflow>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): OofBoxLayout {
    return computeAbsoluteChildWithOriginalArea(
        store,
        candidate,
        area_size,
        area_offset,
        area_size,
        area_offset,
        direction,
        container_overflow,
        compute_child
    );
}

/// Size and position a single out-of-flow box against `area_size`/`area_offset` (e.g. a grid area)
/// while retaining `original_area_size`/`original_area_offset` (the containing block's padding box)
/// for CSS Align 3 §4.4.1.2 safe/default overflow alignment bounds.
pub fn computeAbsoluteChildWithOriginalArea(
    store: *TaffyStore,
    candidate: OofCandidate,
    area_size: Size<f32>,
    area_offset: Point<f32>,
    original_area_size: Size<f32>,
    original_area_offset: Point<f32>,
    direction: Direction,
    container_overflow: Point<Overflow>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): OofBoxLayout {
    // Candidates claimed and laid out by this pass, in document order.
    const child_style = store.getStyle(candidate.node);
    // If the current node is a grid container then the box is positioned relative to the
    // grid area determined by its grid-placement properties (which falls back to the passed
    // area for `auto` placement)
    const area_width = area_size.width;
    const area_height = area_size.height;

    const aspect_ratio = child_style.aspect_ratio;
    const m_left = child_style.margin.left.resolve(area_width);
    const m_right = child_style.margin.right.resolve(area_width);
    const m_top = child_style.margin.top.resolve(area_width);
    const m_bottom = child_style.margin.bottom.resolve(area_width);

    const padding = resolveRectLp(child_style.padding, area_width);
    const border = resolveRectLp(child_style.border, area_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);

    // Resolve insets against area_width / area_height
    // Resolve inset
    const ins_left = child_style.inset.left.resolve(area_width);
    const ins_right = child_style.inset.right.resolve(area_width);
    const ins_top = child_style.inset.top.resolve(area_height);
    const ins_bottom = child_style.inset.bottom.resolve(area_height);

    // Resolve explicit size, min_size (floored at padding+border), and max_size with aspect_ratio
    // Resolve style size, min_size (floored at padding + border), max_size, and transfer
    // constraints through aspect_ratio when one axis is definite and the other is auto.
    const style_size = resolveNodeExplicitSize(child_style, area_width, area_height, pb_w, pb_h);
    // Compute known dimensions from min/max/inherent size styles
    const raw_min = resolveNodeMinSize(child_style, area_width, area_height, pb_w, pb_h);
    let min_w: f32 = f32Max(raw_min.width orelse pb_w, pb_w);
    let min_h: f32 = f32Max(raw_min.height orelse pb_h, pb_h);
    // Resolve any sizing keywords (min-content, max-content, fit-content, fit-content(...),
    // stretch) in the size styles. An explicitly sized axis takes precedence over the
    // automatic size below.
    const raw_max = resolveNodeMaxSize(child_style, area_width, area_height, pb_w, pb_h);
    const max_ar = applyAspectRatioToSize(raw_max, aspect_ratio, pb_w, pb_h, child_style.box_sizing);

    let known_w: f32? = clampOpt(style_size.width, min_w, max_ar.width);
    let known_h: f32? = clampOpt(style_size.height, min_h, max_ar.height);

    const is_replaced = false;
    const is_table = child_style.display == .Table;
    const is_rtl = direction == .Rtl;

    // Static positions are relative to containing block border box -> shift to inset-resolution area
    // Static positions are relative to the containing block's border box: make them relative to
    // the inset-resolution area
    const sp_x = AxisStaticPosition{
        area: Line<f32>{
            start: candidate.static_position.x.area.start - area_offset.x,
            end: candidate.static_position.x.area.end - area_offset.x,
        },
        align_info: candidate.static_position.x.align_info,
    };
    const sp_y = AxisStaticPosition{
        area: Line<f32>{
            start: candidate.static_position.y.area.start - area_offset.y,
            end: candidate.static_position.y.area.end - area_offset.y,
        },
        // Split the candidate list into an initial work list of claimed candidates and the unclaimed
        // remainder. Further claimed candidates surfaced while laying out a claimed box are appended
        // to the work list (Blink-style re-sweep).
        align_info: candidate.static_position.y.align_info,
    };

    const orig_cb_x = Line<f32>{
        start: original_area_offset.x - area_offset.x,
        end: original_area_offset.x - area_offset.x + original_area_size.width,
    };
    const orig_cb_y = Line<f32>{
        start: original_area_offset.y - area_offset.y,
        end: original_area_offset.y - area_offset.y + original_area_size.height,
    };
    const horizontal = OofAxis{
        cb_size: area_width,
        inset: Line<f32?>{ start: ins_left, end: ins_right },
        margin: Line<f32?>{ start: m_left, end: m_right },
        static_position: sp_x,
        // Taffy only supports the `horizontal-tb` writing mode, so only the inline axis can be reversed.
        // `auto` (`None`) behaves as `normal` for absolutely positioned boxes: it does not defer to the
        // `*-items` properties of the containing block.
        alignment: OofAlignment.fromAlignSelf(child_style.justify_self),
        safety: if (child_style.justify_self == .Auto) .Default else child_style.justify_self_safety,
        is_inline: true,
        reversed: is_rtl,
        is_scroll_axis: container_overflow.x.isScrollContainer(),
        original_cb: orig_cb_x,
    };
    const vertical = OofAxis{
        cb_size: area_height,
        inset: Line<f32?>{ start: ins_top, end: ins_bottom },
        margin: Line<f32?>{ start: m_top, end: m_bottom },
        static_position: sp_y,
        alignment: OofAlignment.fromAlignSelf(child_style.align_self),
        safety: if (child_style.align_self == .Auto) .Default else child_style.align_self_safety,
        is_inline: false,
        reversed: false,
        is_scroll_axis: container_overflow.y.isScrollContainer(),
        original_cb: orig_cb_y,
    };

    const stretch_fit_w = horizontal.stretchFitSize();
    // The space available to the box's border box is its stretch-fit size (the IMCB minus its
    // non-auto margins). The available space for a table never exceeds that of the containing
    // block (minus the margins) <https://www.w3.org/TR/css-tables-3/#abspos>
    const stretch_fit_h = vertical.stretchFitSize();

    // Available space for the box's border box is its stretch-fit size; tables cap at CB minus margins
    let avail_w = stretch_fit_w;
    let avail_h = stretch_fit_h;
    if (is_table) {
        const nm_h = (m_left orelse 0.0) + (m_right orelse 0.0);
        const nm_v = (m_top orelse 0.0) + (m_bottom orelse 0.0);
        avail_w = f32Min(avail_w, f32Max(area_width - nm_h, 0.0));
        avail_h = f32Min(avail_h, f32Max(area_height - nm_v, 0.0));
    }
    avail_w = f32Clamp(avail_w, min_w, max_ar.width);
    avail_h = f32Clamp(avail_h, min_h, max_ar.height);

    // Resolve automatic sizes (CSS Position 3 §abspos-auto-size)
    // If an axis is stretch-sized (both insets non-auto, non-auto margins, normal/stretch
    // alignment, non-replaced, non-table), its used size is the stretch-fit size clamped
    // by min/max; otherwise measure fit-content size capped at the available IMCB space.
    // Resolve automatic sizes <https://www.w3.org/TR/css-position-3/#abspos-auto-size>
    //
    // An auto size is the stretch-fit size (the IMCB minus margins) if the self-alignment in
    // that axis is `stretch` (or `normal` for a non-replaced, non-table box) and neither inset is
    // auto. Otherwise it is the fit-content size, which is measured below. Stretch-fit sizes are
    // resolved first so that a size in the other axis can be transferred through the aspect ratio.
    // The block axis is the ratio-dependent axis, so a stretched inline size is transferred
    // through the aspect ratio rather than also stretching the block size. An explicit
    // `stretch` in both axes stretches both and ignores the aspect ratio.
    const stretch_width = known_w == null && horizontal.isStretchSized(is_replaced, is_table);
    const stretch_height = known_h == null && vertical.isStretchSized(is_replaced, is_table);
    const both_explicit_stretch = horizontal.alignment == .Stretch && vertical.alignment == .Stretch;
    const stretch_aspect_ratio: f32? = if (stretch_width && stretch_height && both_explicit_stretch)
        null
    else
        aspect_ratio;

    if (stretch_width) {
        if (is_table) {
            // A table cannot be stretched smaller than its content: stretch-fit is a minimum
            min_w = f32Max(min_w, stretch_fit_w);
        } else {
            known_w = stretch_fit_w;
            const ar1 = applyAspectRatioToSize(
                Size<f32?>{ width: known_w, height: known_h },
                stretch_aspect_ratio,
                pb_w,
                pb_h,
                child_style.box_sizing
            );
            known_w = clampOpt(ar1.width, min_w, max_ar.width);
            known_h = clampOpt(ar1.height, min_h, max_ar.height);
        }
    }
    if (known_h == null && stretch_height) {
        if (is_table) {
            min_h = f32Max(min_h, stretch_fit_h);
        } else {
            known_h = stretch_fit_h;
            const ar2 = applyAspectRatioToSize(
                Size<f32?>{ width: known_w, height: known_h },
                stretch_aspect_ratio,
                pb_w,
                pb_h,
                child_style.box_sizing
            );
            known_w = clampOpt(ar2.width, min_w, max_ar.width);
            known_h = clampOpt(ar2.height, min_h, max_ar.height);
        }
    }

    // Measure if either axis is still auto/fit-content
    let final_w: f32 = 0.0;
    let final_h: f32 = 0.0;
    if (kw := known_w) {
        if (kh := known_h) {
            final_w = kw;
            final_h = kh;
        } else {
            const minput = LayoutInput{
                run_mode: .ComputeSize,
                sizing_mode: .ContentSize,
                known_width: known_w,
                known_height: known_h,
                parent_width: area_width,
                parent_height: area_height,
                avail_width: AvailableSpace.definite(avail_w),
                avail_height: AvailableSpace.definite(avail_h),
            };
            const mout = compute_child(store, candidate.node, minput);
            final_w = kw;
            final_h = mout.size.height;
        }
    } else {
        const minput = LayoutInput{
            run_mode: .ComputeSize,
            sizing_mode: .ContentSize,
            known_width: known_w,
            known_height: known_h,
            parent_width: area_width,
            parent_height: area_height,
            avail_width: AvailableSpace.definite(avail_w),
            avail_height: AvailableSpace.definite(avail_h),
        };
        const mout = compute_child(store, candidate.node, minput);
        final_w = mout.size.width;
        final_h = known_h orelse mout.size.height;
    }

    final_w = f32Clamp(final_w, min_w, max_ar.width);
    final_h = f32Clamp(final_h, min_h, max_ar.height);

    // Perform final layout pass
    const finput = LayoutInput{
        run_mode: .PerformLayout,
        sizing_mode: .ContentSize,
        known_width: final_w,
        known_height: final_h,
        parent_width: area_width,
        parent_height: area_height,
        avail_width: AvailableSpace.definite(avail_w),
        avail_height: AvailableSpace.definite(avail_h),
    };
    const fout = compute_child(store, candidate.node, finput);

    // Resolve auto margins
    // Resolve auto margins <https://www.w3.org/TR/css-position-3/#abspos-margins>
    const h_margin = horizontal.resolveMargins(final_w);
    const v_margin = vertical.resolveMargins(final_h);
    const resolved_margin = Rect<f32>{
        left: h_margin.start,
        right: h_margin.end,
        top: v_margin.start,
        bottom: v_margin.end,
    };

    // Align margin box within IMCB
    const loc_x = horizontal.position(final_w, h_margin) + area_offset.x;
    const loc_y = vertical.position(final_h, v_margin) + area_offset.y;

    // Note: axis intentionally switched here as scrollbars take up space in the opposite axis
    // to the axis in which scrolling is enabled.
    const scrollbar_size = resolveScrollbarGutter(child_style);
    const lay = Layout{
        // Re-sweep any candidates surfaced from within the box's subtree, translating their
        // anchors so they are relative to this node's border box
        order: candidate.order,
        // Align the margin box within the IMCB <https://www.w3.org/TR/css-position-3/#abspos-alignment>
        location: Point<f32>{ x: loc_x, y: loc_y },
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{
            width: f32Max(final_w, fout.content_size.width),
            height: f32Max(final_h, fout.content_size.height),
        },
        scrollbar_size: scrollbar_size,
        border: border,
        padding: padding,
        margin: resolved_margin,
    };
    // Run the out-of-flow positioning pass for `node_id` after its layout algorithm has produced
    // `output`: lay out the out-of-flow candidates in `output.oof_candidates` for which the node is
    // the containing block, record them as the node's hoisted children, and replace
    // `output.oof_candidates` with the unclaimed remainder (which bubble further up the tree).
    // The scrollable overflow contributed by the claimed boxes is merged into
    // `output.scrollable_overflow_rect`.
    //
    // This should be called once per `RunMode::PerformLayout` container layout, after the layout
    // algorithm (block/flexbox/grid) has run, and *inside* any layout caching wrapper (such as
    // [`compute_cached_layout`](crate::compute_cached_layout)) so that cache hits do not re-run the
    // pass. It is a no-op when `output.oof_positioning_area` is `None` (leaf and size-only outputs).
    //
    // Which candidates the node claims is determined by the node's style via
    // [`CoreStyle::is_containing_block`]. `position: fixed` boxes unclaimed by every ancestor are
    // claimed by the final root positioning pass in [`compute_root_layout`](crate::compute_root_layout).
    // Always record the hoisted child list (even when empty) so that lists recorded by previous
    // layout runs do not persist
    store.setLayout(candidate.node, lay);

    // The result of laying out out-of-flow candidates against an explicit positioning area.
    // Candidates not claimed by this pass, which must continue bubbling.
    // Lay out out-of-flow candidates against an explicit positioning area.
    //
    // Unlike [`compute_oof_layout`], this function does not update the geometry owner's hoisted
    // children or merge overflow into a [`LayoutOutput`]. This is useful when the CSS containing
    // block does not have its own layout node and another node owns the resulting geometry.
    //
    // `geometry_owner` supplies the layout tree operations, detailed layout information, and
    // scroll-container state used by the positioning pass. `direction` and `claims` describe the
    // actual CSS containing block.
    // Run the positioning pass using the containing block's algorithm-specific physical origins.
    // Out-of-flow candidates surfaced from within the box's subtree, with anchors relative to
    // the box's own border box
    return OofBoxLayout{
        layout: lay,
        // Scrollable overflow contributed by the claimed candidates, relative to the positioning
        // area's inner top-left edge, in physical coordinates (RTL is not mirrored).
        // The box's `contain` style
        overflow: child_style.overflow,
    };
}

/// Lay out a list of out-of-flow candidates against `area` in document order.
/// Returns the scrollable overflow size contributed by the claimed boxes relative to `area.offset`.
// Perform final layout on the out-of-flow candidates for which the current node is the
// containing block, and collect the remainder into `unclaimed` for further bubbling.
//
// - `node_id` is the current node. If its detailed layout info (as returned by
//   [`LayoutContainingBlock::get_detailed_layout_info`]) indicates that it is a grid container,
//   each claimed box is positioned relative to the grid area determined by its grid-placement
//   properties rather than the passed inset-resolution area.
// - `candidates` is the merged, document-ordered list of candidates held by the current node
//   (direct out-of-flow children plus candidates bubbled from in-flow children). Anchors must be
//   relative to the current node's border box.
// - `area_size`/`area_offset` describe the inset-resolution area of the current node
//   (border box minus borders and scrollbar gutters).
// - `claims` describes which out-of-flow positions the current node acts as a containing block
//   for (see [`CoreStyle::is_containing_block`]). The final root positioning pass claims all.
// - `container_overflow` is the `overflow` style of the containing block.
//
// Laying out a claimed box may surface further candidates from within its subtree (e.g. a
// `position: fixed` descendant of a `position: absolute` box). These are re-swept: claimed ones
// are appended to the work list, unclaimed ones are added to `unclaimed`.
//
// The ids of claimed boxes are appended to `hoisted` in order. Returns the scrollable overflow
// contribution of the claimed boxes.
pub fn layoutOofChildren(
    store: *TaffyStore,
    candidates: []const OofCandidate,
    area: OofPositioningArea,
    direction: Direction,
    container_overflow: Point<Overflow>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): Size<f32> {
    let max_overflow_w: f32 = 0.0;
    let max_overflow_h: f32 = 0.0;

    let i: usize = 0;
    while (i < candidates.len) {
        const res = computeAbsoluteChild(
            store,
            candidates[i],
            area.size,
            area.offset,
            direction,
            container_overflow,
            compute_child
        );
        const rel_x = res.layout.location.x - area.offset.x;
        const rel_y = res.layout.location.y - area.offset.y;
        const child_right = rel_x + f32Max(res.layout.size.width, res.layout.content_size.width);
        const child_bottom = rel_y + f32Max(res.layout.size.height, res.layout.content_size.height);
        if (child_right > max_overflow_w) {
            max_overflow_w = child_right;
        }
        if (child_bottom > max_overflow_h) {
            max_overflow_h = child_bottom;
        }
        i += 1;
    }

    return Size<f32>{ width: max_overflow_w, height: max_overflow_h };
}
