// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/flexbox.rs | Synced: 2026-12-03
// Pure CP CSS Flexbox layout algorithm: aspect_ratio transfer, automatic minimum size (overflow == Visible),
// box_sizing, two-phase intrinsic sizing, CSS §9.7 iterative grow/shrink freezing,
// multi-line wrap/wrap-reverse + all align_content modes, full baseline alignment & wrap-reverse fallback,
// scrollable_overflow content_size computation, and OOF static-position alignment via oof.cp.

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
    Direction,
    Overflow,
    BoxSizing,
    Position,
    FlexDirection,
    FlexWrap,
    JustifyContent,
    AlignItems,
    AlignSelf,
    AlignContent,
    Style,
    resolveAlignSelf,
    resolveRectLp,
    resolveRectLpa,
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
    applyAspectRatioToSize,
    resolveDimBorderBox,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
} from "./store.cp";
import {
    AxisStaticEdge,
    AlignmentSafety,
    AxisStaticAlign,
    AxisStaticPosition,
    OofCandidate,
    OofPositioningArea,
    layoutOofChildren,
} from "./oof.cp";

struct FlexItem {
    node: NodeId = 0;
    margin_main_start: f32 = 0.0;
    margin_main_end: f32 = 0.0;
    margin_cross_start: f32 = 0.0;
    margin_cross_end: f32 = 0.0;
    margin_main_start_auto: bool = false;
    margin_main_end_auto: bool = false;
    margin_cross_start_auto: bool = false;
    margin_cross_end_auto: bool = false;
    pb_main: f32 = 0.0;
    pb_cross: f32 = 0.0;
    box_sizing: BoxSizing = .BorderBox;
    overflow_main: Overflow = .Visible;
    overflow_cross: Overflow = .Visible;
    overflow_x: Overflow = .Visible;
    overflow_y: Overflow = .Visible;
    aspect_ratio: f32? = null;
    flex_grow: f32 = 0.0;
    flex_shrink: f32 = 1.0;
    flex_base_size: f32 = 0.0;
    inner_flex_base_size: f32 = 0.0;
    resolved_min_main: f32 = 0.0;
    hypothetical_main_size: f32 = 0.0;
    target_main_size: f32 = 0.0;
    target_cross_size: f32 = 0.0;
    baseline: f32 = 0.0;
    min_main: f32? = null;
    max_main: f32? = null;
    min_cross: f32? = null;
    max_cross: f32? = null;
    explicit_main: f32? = null;
    explicit_cross: f32? = null;
    align_self: AlignItems = .Stretch;
    frozen: bool = false;
    violation: f32 = 0.0;
}

struct FlexLine {
    start_idx: usize = 0;
    end_idx: usize = 0;
    cross_size: f32 = 0.0;
    cross_offset: f32 = 0.0;
    max_baseline: f32 = 0.0;
    max_baseline_to_bottom: f32 = 0.0;
    has_baseline: bool = false;
    baseline_item_count: usize = 0;
}

fn deriveCrossFromMainRatio(
    main_val: f32,
    is_row: bool,
    aspect_ratio: f32,
    pb_main: f32,
    pb_cross: f32,
    box_sizing: BoxSizing
): f32 {
    if (box_sizing == .ContentBox) {
        const content_main = f32Max(0.0, main_val - pb_main);
        const content_cross = if (is_row) (content_main / aspect_ratio) else (content_main * aspect_ratio);
        return content_cross + pb_cross;
    }
    return if (is_row) (main_val / aspect_ratio) else (main_val * aspect_ratio);
}

fn deriveMainFromCrossRatio(
    cross_val: f32,
    is_row: bool,
    aspect_ratio: f32,
    pb_main: f32,
    pb_cross: f32,
    box_sizing: BoxSizing
): f32 {
    if (box_sizing == .ContentBox) {
        const content_cross = f32Max(0.0, cross_val - pb_cross);
        const content_main = if (is_row) (content_cross * aspect_ratio) else (content_cross / aspect_ratio);
        return content_main + pb_main;
    }
    return if (is_row) (cross_val * aspect_ratio) else (cross_val / aspect_ratio);
}

fn flexChildFirstBaseline(measured_bl: f32?, height: f32, overflow_y: Overflow): f32 {
    // Scroll containers (overflow != visible) synthesize their baseline at the bottom margin edge.
    if (overflow_y != .Visible) {
        return height;
    }
    return measured_bl orelse height;
}

fn flexOofMainEdge(jc: JustifyContent, main_is_rtl: bool, main_axis_flex_start_reversed: bool): AxisStaticEdge {
    switch (jc) {
        .Start, .Stretch => return if (main_is_rtl) .End else .Start,
        .End => return if (main_is_rtl) .Start else .End,
        .FlexStart, .SpaceBetween => return if (main_axis_flex_start_reversed) .End else .Start,
        .FlexEnd => return if (main_axis_flex_start_reversed) .Start else .End,
        .Center, .SpaceAround, .SpaceEvenly => return .Center,
    }
}

fn flexOofCrossEdge(align_val: AlignItems, cross_is_rtl: bool, cross_axis_flex_start_reversed: bool): AxisStaticEdge {
    switch (align_val) {
        .Start, .Baseline => return if (cross_is_rtl) .End else .Start,
        .End => return if (cross_is_rtl) .Start else .End,
        .Stretch, .FlexStart => return if (cross_axis_flex_start_reversed) .End else .Start,
        .FlexEnd => return if (cross_axis_flex_start_reversed) .Start else .End,
        .Center => return .Center,
    }
}

fn layoutFlexAbsoluteChildren(
    store: *TaffyStore,
    node_id: NodeId,
    style: Style,
    final_w: f32,
    final_h: f32,
    border: Rect<f32>,
    padding: Rect<f32>,
    scrollbar: Size<f32>,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): Size<f32> {
    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        return Size<f32>{ width: 0.0, height: 0.0 };
    }

    let candidates: std.ArrayList(OofCandidate) = .empty;
    defer candidates.deinit(store.allocator);

    const is_row = style.flex_direction.isRow();
    const is_wrap_reverse = style.flex_wrap == .WrapReverse;
    const is_rtl = style.direction == .Rtl;
    const main_is_rtl = is_row && is_rtl;
    const cross_is_rtl = (!is_row) && is_rtl;
    const main_axis_flex_start_reversed = style.flex_direction.isReverse() != main_is_rtl;
    const cross_axis_flex_start_reversed = is_wrap_reverse != cross_is_rtl;

    const cb_x_start = border.left + padding.left;
    const cb_x_end = f32Max(cb_x_start, final_w - border.right - padding.right - scrollbar.width);
    const cb_y_start = border.top + padding.top;
    const cb_y_end = f32Max(cb_y_start, final_h - border.bottom - padding.bottom - scrollbar.height);

    const main_area = if (is_row)
        Line<f32>{ start: cb_x_start, end: cb_x_end }
    else
        Line<f32>{ start: cb_y_start, end: cb_y_end };
    const cross_area = if (is_row)
        Line<f32>{ start: cb_y_start, end: cb_y_end }
    else
        Line<f32>{ start: cb_x_start, end: cb_x_end };

    const jc: JustifyContent = style.justify_content orelse .FlexStart;
    const main_edge = flexOofMainEdge(jc, main_is_rtl, main_axis_flex_start_reversed);
    const main_sp = AxisStaticPosition{
        area: main_area,
        align_info: AxisStaticAlign{
            keyword: main_edge,
            safety: .Default,
            fallback: main_edge,
        },
    };

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None || cstyle.position != .Absolute) {
            ci += 1;
            continue;
        }
        const resolved_align = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);
        const cross_edge = flexOofCrossEdge(resolved_align, cross_is_rtl, cross_axis_flex_start_reversed);
        const cross_fallback: AxisStaticEdge = if (cross_axis_flex_start_reversed) .End else .Start;
        const cross_sp = AxisStaticPosition{
            area: cross_area,
            align_info: AxisStaticAlign{
                keyword: cross_edge,
                safety: .Default,
                fallback: cross_fallback,
            },
        };

        const sp = if (is_row)
            Point<AxisStaticPosition>{ x: main_sp, y: cross_sp }
        else
            Point<AxisStaticPosition>{ x: cross_sp, y: main_sp };

        candidates.append(store.allocator, OofCandidate{
            node: cid,
            order: ci as u32,
            position: cstyle.position,
            static_position: sp,
        }) catch {};
        ci += 1;
    }

    if (candidates.items.len == 0) {
        return Size<f32>{ width: 0.0, height: 0.0 };
    }

    const area_w = f32Max(0.0, final_w - border.left - border.right - scrollbar.width);
    const area_h = f32Max(0.0, final_h - border.top - border.bottom - scrollbar.height);
    const oof_area = OofPositioningArea{
        size: Size<f32>{ width: area_w, height: area_h },
        offset: Point<f32>{ x: border.left, y: border.top },
    };

    const oof_overflow = layoutOofChildren(
        store,
        candidates.items,
        oof_area,
        style.direction,
        style.overflow,
        compute_child
    );
    return Size<f32>{
        width: oof_area.offset.x + oof_overflow.width,
        height: oof_area.offset.y + oof_overflow.height,
    };
}

pub fn computeFlexboxLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const is_row = style.flex_direction.isRow();
    const is_rtl = style.direction == .Rtl;
    const is_main_rtl = is_row && is_rtl;
    const is_cross_rtl = (!is_row) && is_rtl;
    const is_reverse = if (is_main_rtl) (!style.flex_direction.isReverse()) else style.flex_direction.isReverse();
    const is_wrap = style.flex_wrap != .NoWrap;
    const is_wrap_reverse = style.flex_wrap == .WrapReverse;

    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;
    const inset_main = if (is_row) inset_w else inset_h;
    const inset_cross = if (is_row) inset_h else inset_w;

    let exp_s = Size<f32?>{ width: null, height: null };
    let min_s = Size<f32?>{ width: null, height: null };
    let max_s = Size<f32?>{ width: null, height: null };
    let aspect_ratio: f32? = null;
    if (input.sizing_mode == .InherentSize) {
        aspect_ratio = style.aspect_ratio;
        exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
        max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    }

    let known_w: f32? = input.known_width orelse exp_s.width;
    let known_h: f32? = input.known_height orelse exp_s.height;
    const ar_known = applyAspectRatioToSize(
        Size<f32?>{ width: known_w, height: known_h },
        aspect_ratio,
        pb_w,
        pb_h,
        style.box_sizing
    );
    known_w = ar_known.width;
    known_h = ar_known.height;

    if (kw := known_w) {
        known_w = f32Max(inset_w, f32Clamp(kw, min_s.width, max_s.width));
    }
    if (kh := known_h) {
        known_h = f32Max(inset_h, f32Clamp(kh, min_s.height, max_s.height));
    }

    let inner_w: f32? = null;
    if (kw := known_w) {
        inner_w = f32Max(0.0, kw - inset_w);
    }
    let inner_h: f32? = null;
    if (kh := known_h) {
        inner_h = f32Max(0.0, kh - inset_h);
    }

    let avail_inner_w: f32? = inner_w;
    if (avail_inner_w == null) {
        if (aw := input.avail_width.intoOption()) {
            const cw = f32Max(inset_w, f32Clamp(aw, min_s.width, max_s.width));
            avail_inner_w = f32Max(0.0, cw - inset_w);
        }
    }
    let avail_inner_h: f32? = inner_h;
    if (avail_inner_h == null) {
        if (ah := input.avail_height.intoOption()) {
            const ch = f32Max(inset_h, f32Clamp(ah, min_s.height, max_s.height));
            avail_inner_h = f32Max(0.0, ch - inset_h);
        }
    }

    const inner_main: f32? = if (is_row) inner_w else inner_h;
    const inner_cross: f32? = if (is_row) inner_h else inner_w;
    const avail_main: f32? = if (is_row) avail_inner_w else avail_inner_h;

    const gap_w = style.gap.width.resolveOrZero(inner_w);
    const gap_h = style.gap.height.resolveOrZero(inner_h);
    const main_gap = if (is_row) gap_w else gap_h;
    const cross_gap = if (is_row) gap_h else gap_w;

    const child_count = store.nodes[node_id as usize].children_len;
    if (child_count == 0) {
        const fw = known_w orelse f32Max(inset_w, f32Clamp(inset_w, min_s.width, max_s.width));
        const fh = known_h orelse f32Max(inset_h, f32Clamp(inset_h, min_s.height, max_s.height));
        if (input.run_mode == .PerformLayout) {
            let lay = Layout.zero();
            lay.size = Size<f32>{ width: fw, height: fh };
            lay.content_size = Size<f32>{ width: fw, height: fh };
            lay.scrollbar_size = scrollbar;
            lay.padding = padding;
            lay.border = border;
            lay.margin = margin;
            store.setLayout(node_id, lay);
        }
        return LayoutOutput.fromSize(fw, fh);
    }

    // 1. Collect in-flow flex items and compute flex base, automatic min size & hypothetical main sizes
    let items = store.allocator.alloc(FlexItem, child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(items);
    let item_count: usize = 0;

    let ci: usize = 0;
    while (ci < child_count) {
        const cid = store.nodes[node_id as usize].children[ci];
        const cstyle = store.getStyle(cid);
        if (cstyle.display == .None) {
            if (input.run_mode == .PerformLayout) {
                markHiddenSubtree(store, cid);
            }
            ci += 1;
            continue;
        }
        if (cstyle.position == .Absolute) {
            ci += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, inner_w);
        const cborder = resolveRectLp(cstyle.border, inner_w);
        const cmargin = resolveRectLpa(cstyle.margin, inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);

        let item = FlexItem{};
        item.node = cid;
        item.box_sizing = cstyle.box_sizing;
        item.overflow_x = cstyle.overflow.x;
        item.overflow_y = cstyle.overflow.y;
        item.overflow_main = if (is_row) cstyle.overflow.x else cstyle.overflow.y;
        item.overflow_cross = if (is_row) cstyle.overflow.y else cstyle.overflow.x;
        item.aspect_ratio = cstyle.aspect_ratio;
        item.flex_grow = f32Max(0.0, cstyle.flex_grow);
        item.flex_shrink = f32Max(0.0, cstyle.flex_shrink);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        if (is_row) {
            item.margin_main_start = cmargin.left;
            item.margin_main_end = cmargin.right;
            item.margin_cross_start = cmargin.top;
            item.margin_cross_end = cmargin.bottom;
            item.margin_main_start_auto = cstyle.margin.left.isAuto();
            item.margin_main_end_auto = cstyle.margin.right.isAuto();
            item.margin_cross_start_auto = cstyle.margin.top.isAuto();
            item.margin_cross_end_auto = cstyle.margin.bottom.isAuto();
            item.pb_main = cpb_w;
            item.pb_cross = cpb_h;
            item.min_main = cmin.width;
            item.max_main = cmax.width;
            item.min_cross = cmin.height;
            item.max_cross = cmax.height;
            item.explicit_main = cexp.width;
            item.explicit_cross = cexp.height;
        } else {
            item.margin_main_start = cmargin.top;
            item.margin_main_end = cmargin.bottom;
            item.margin_cross_start = cmargin.left;
            item.margin_cross_end = cmargin.right;
            item.margin_main_start_auto = cstyle.margin.top.isAuto();
            item.margin_main_end_auto = cstyle.margin.bottom.isAuto();
            item.margin_cross_start_auto = cstyle.margin.left.isAuto();
            item.margin_cross_end_auto = cstyle.margin.right.isAuto();
            item.pb_main = cpb_h;
            item.pb_cross = cpb_w;
            item.min_main = cmin.height;
            item.max_main = cmax.height;
            item.min_cross = cmin.width;
            item.max_cross = cmax.width;
            item.explicit_main = cexp.height;
            item.explicit_cross = cexp.width;
        }

        // Compute transferred min/max sizes through aspect_ratio (CSS Flexbox §9.2 & CSSWG #10997)
        let transferred_min_main: f32? = item.min_main;
        let transferred_max_main: f32? = item.max_main;
        if (ar := item.aspect_ratio) {
            if (ar > 0.0) {
                if (mc := item.min_cross) {
                    const t_min = deriveMainFromCrossRatio(mc, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                    if (cur_min := transferred_min_main) {
                        transferred_min_main = f32Max(cur_min, t_min);
                    } else {
                        transferred_min_main = t_min;
                    }
                }
                if (xc := item.max_cross) {
                    const t_max = deriveMainFromCrossRatio(xc, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                    if (cur_max := transferred_max_main) {
                        transferred_max_main = f32Min(cur_max, t_max);
                    } else {
                        transferred_max_main = t_max;
                    }
                }
                // Also transfer main-axis min/max onto cross-axis when cross is auto
                if (item.explicit_cross == null) {
                    if (mm := item.min_main) {
                        const tc_min = deriveCrossFromMainRatio(mm, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                        if (cur_cmin := item.min_cross) {
                            item.min_cross = f32Max(cur_cmin, tc_min);
                        } else {
                            item.min_cross = tc_min;
                        }
                    }
                    if (xm := item.max_main) {
                        const tc_max = deriveCrossFromMainRatio(xm, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                        if (cur_cmax := item.max_cross) {
                            item.max_cross = f32Min(cur_cmax, tc_max);
                        } else {
                            item.max_cross = tc_max;
                        }
                    }
                }
            }
        }

        // Determine flex base size: flex_basis -> main-axis size -> aspect_ratio from definite cross -> intrinsic measurement
        let base_opt = resolveDimBorderBox(cstyle.flex_basis, inner_main, item.pb_main, cstyle.box_sizing);
        if (base_opt == null) {
            base_opt = item.explicit_main;
        }
        if (base_opt == null) {
            if (ar := item.aspect_ratio) {
                if (ar > 0.0) {
                    let definite_cross = item.explicit_cross;
                    // Single-line stretch with definite container cross size gives definite cross for aspect-ratio
                    if (definite_cross == null && !is_wrap && item.align_self == .Stretch
                        && !item.margin_cross_start_auto && !item.margin_cross_end_auto)
                    {
                        if (ic := inner_cross) {
                            definite_cross = f32Max(item.pb_cross, ic - item.margin_cross_start - item.margin_cross_end);
                        }
                    }
                    if (ec := definite_cross) {
                        const clamped_ec = f32Max(item.pb_cross, f32Clamp(ec, item.min_cross, item.max_cross));
                        base_opt = deriveMainFromCrossRatio(clamped_ec, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                    }
                }
            }
        }

        let cross_avail_space = AvailableSpace.maxContent();
        if (is_row) {
            if (ah := avail_inner_h) {
                cross_avail_space = AvailableSpace.definite(f32Max(0.0, ah - item.margin_cross_start - item.margin_cross_end));
            }
        } else {
            if (aw := avail_inner_w) {
                cross_avail_space = AvailableSpace.definite(f32Max(0.0, aw - item.margin_cross_start - item.margin_cross_end));
            }
        }

        if (bv := base_opt) {
            item.flex_base_size = f32Max(item.pb_main, bv);
        } else {
            const main_avail_for_base = if (is_row)
                (if (input.avail_width.isMinContent()) AvailableSpace.minContent() else AvailableSpace.maxContent())
            else
                (if (input.avail_height.isMinContent()) AvailableSpace.minContent() else AvailableSpace.maxContent());
            const minput = LayoutInput{
                run_mode: .ComputeSize,
                sizing_mode: .ContentSize,
                known_width: if (is_row) null else item.explicit_cross,
                known_height: if (is_row) item.explicit_cross else null,
                parent_width: inner_w,
                parent_height: inner_h,
                avail_width: if (is_row) main_avail_for_base else cross_avail_space,
                avail_height: if (is_row) cross_avail_space else main_avail_for_base,
            };
            const mout = compute_child(store, cid, minput);
            item.flex_base_size = f32Max(item.pb_main, if (is_row) mout.size.width else mout.size.height);
        }
        item.inner_flex_base_size = f32Max(0.0, item.flex_base_size - item.pb_main);

        // CSS Flexbox §4.5: Automatic Minimum Size of Flex Items (when min-size is auto & overflow == Visible)
        if (explicit_min := item.min_main) {
            item.resolved_min_main = f32Max(item.pb_main, explicit_min);
        } else if (item.overflow_main != .Visible) {
            // Scroll containers (overflow != visible) have automatic minimum size of 0 (floored at padding+border)
            item.resolved_min_main = item.pb_main;
        } else {
            // Measure min-content size along main axis and clamp by specified size and transferred max size
            let min_content_main: f32 = item.pb_main;
            const has_children = store.nodes[cid as usize].children_len > 0;
            const has_measure = store.active_measure_fn != null && store.getNodeContext(cid) != null;
            if (has_children || has_measure) {
                const mc_input = LayoutInput{
                    run_mode: .ComputeSize,
                    sizing_mode: .ContentSize,
                    known_width: if (is_row) null else item.explicit_cross,
                    known_height: if (is_row) item.explicit_cross else null,
                    parent_width: if (is_row) null else inner_w,
                    parent_height: if (is_row) inner_h else null,
                    avail_width: if (is_row) AvailableSpace.minContent() else cross_avail_space,
                    avail_height: if (is_row) cross_avail_space else AvailableSpace.minContent(),
                };
                const mc_out = compute_child(store, cid, mc_input);
                min_content_main = if (is_row) mc_out.size.width else mc_out.size.height;
            }
            let auto_min = min_content_main;
            if (em := item.explicit_main) {
                auto_min = f32Min(auto_min, em);
            }
            if (tmax := transferred_max_main) {
                auto_min = f32Min(auto_min, tmax);
            }
            if (ar := item.aspect_ratio) {
                if (ar > 0.0 && item.explicit_main == null) {
                    if (ec := item.explicit_cross) {
                        const clamped_ec = f32Max(item.pb_cross, f32Clamp(ec, item.min_cross, item.max_cross));
                        const transferred_spec = deriveMainFromCrossRatio(clamped_ec, is_row, ar, item.pb_main, item.pb_cross, item.box_sizing);
                        auto_min = f32Min(auto_min, transferred_spec);
                    }
                }
            }
            item.resolved_min_main = f32Max(item.pb_main, auto_min);
        }

        // Hypothetical main size uses resolved_min_main combined with transferred min/max (CSSWG #10997)
        let hyp_min = item.resolved_min_main;
        if (tmin := transferred_min_main) {
            hyp_min = f32Max(hyp_min, tmin);
        }
        item.hypothetical_main_size = f32Max(item.pb_main, f32Clamp(item.flex_base_size, hyp_min, transferred_max_main));
        item.target_main_size = item.hypothetical_main_size;
        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    if (item_count == 0) {
        const fw = known_w orelse f32Max(inset_w, f32Clamp(inset_w, min_s.width, max_s.width));
        const fh = known_h orelse f32Max(inset_h, f32Clamp(inset_h, min_s.height, max_s.height));
        if (input.run_mode == .PerformLayout) {
            let lay = Layout.zero();
            lay.size = Size<f32>{ width: fw, height: fh };
            lay.content_size = Size<f32>{ width: fw, height: fh };
            lay.scrollbar_size = scrollbar;
            lay.padding = padding;
            lay.border = border;
            lay.margin = margin;
            store.setLayout(node_id, lay);
            const oof_ov = layoutFlexAbsoluteChildren(
                store,
                node_id,
                style,
                fw,
                fh,
                border,
                padding,
                scrollbar,
                compute_child
            );
            lay.content_size = Size<f32>{
                width: f32Max(fw, oof_ov.width),
                height: f32Max(fh, oof_ov.height),
            };
            store.setLayout(node_id, lay);
            return LayoutOutput{
                size: lay.size,
                content_size: lay.content_size,
                first_baseline_y: null,
            };
        }
        return LayoutOutput.fromSize(fw, fh);
    }

    // 2. Collect flex items into flex lines
    let lines = store.allocator.alloc(FlexLine, item_count) catch return LayoutOutput.fromSize(inset_w, inset_h);
    defer store.allocator.free(lines);
    let line_count: usize = 0;

    if (!is_wrap || avail_main == null) {
        lines[0] = FlexLine{ start_idx: 0, end_idx: item_count };
        line_count = 1;
    } else {
        const limit = avail_main orelse 0.0;
        let line_start: usize = 0;
        let line_main: f32 = 0.0;
        let idx: usize = 0;
        while (idx < item_count) {
            const outer_main = items[idx].hypothetical_main_size + items[idx].margin_main_start + items[idx].margin_main_end;
            const gap_add: f32 = if (idx > line_start) main_gap else 0.0;
            if (idx > line_start && line_main + gap_add + outer_main > limit + 0.001) {
                lines[line_count] = FlexLine{ start_idx: line_start, end_idx: idx };
                line_count += 1;
                line_start = idx;
                line_main = outer_main;
            } else {
                line_main += gap_add + outer_main;
            }
            idx += 1;
        }
        lines[line_count] = FlexLine{ start_idx: line_start, end_idx: item_count };
        line_count += 1;
    }

    // 3. Resolve flexible lengths (CSS Flexbox §9.7 iterative freezing loop + container min/max backtracking) per line
    const container_min_main: f32? = if (is_row) min_s.width else min_s.height;
    const container_max_main: f32? = if (is_row) max_s.width else max_s.height;
    let max_line_main: f32 = 0.0;
    let li: usize = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        const count_in_line = end_i - start_i;
        const line_gap_n: usize = if (count_in_line > 1) count_in_line - 1 else 0;
        const total_gaps: f32 = main_gap * (line_gap_n as f32);

        let sum_hyp: f32 = total_gaps;
        let k: usize = start_i;
        while (k < end_i) {
            sum_hyp += items[k].hypothetical_main_size + items[k].margin_main_start + items[k].margin_main_end;
            items[k].frozen = false;
            items[k].violation = 0.0;
            items[k].target_main_size = items[k].flex_base_size;
            k += 1;
        }

        // Determine effective container main size (including container min/max backtracking when inner_main is auto)
        let effective_container_main: f32? = inner_main;
        if (effective_container_main == null) {
            const raw_outer = sum_hyp + inset_main;
            const clamped_outer = f32Max(inset_main, f32Clamp(raw_outer, container_min_main, container_max_main));
            const clamped_inner = f32Max(0.0, clamped_outer - inset_main);
            const diff = clamped_inner - sum_hyp;
            const abs_diff = if (diff >= 0.0) diff else -diff;
            if (abs_diff > 0.0001) {
                effective_container_main = clamped_inner;
            }
        }

        if (container_main := effective_container_main) {
            const growing = sum_hyp < container_main;
            const shrinking = sum_hyp > container_main;
            const exactly_sized = (!growing) && (!shrinking);

            // Freeze inflexible items initially and compute initial free space
            let initial_used: f32 = total_gaps;
            k = start_i;
            while (k < end_i) {
                initial_used += items[k].margin_main_start + items[k].margin_main_end;
                if (exactly_sized) {
                    items[k].frozen = true;
                    items[k].target_main_size = items[k].hypothetical_main_size;
                    initial_used += items[k].target_main_size;
                } else if (growing) {
                    if (items[k].flex_grow <= 0.0 || items[k].flex_base_size > items[k].hypothetical_main_size) {
                        items[k].frozen = true;
                        items[k].target_main_size = items[k].hypothetical_main_size;
                        initial_used += items[k].target_main_size;
                    } else {
                        initial_used += items[k].flex_base_size;
                    }
                } else {
                    if (items[k].flex_shrink <= 0.0 || items[k].flex_base_size < items[k].hypothetical_main_size) {
                        items[k].frozen = true;
                        items[k].target_main_size = items[k].hypothetical_main_size;
                        initial_used += items[k].target_main_size;
                    } else {
                        initial_used += items[k].flex_base_size;
                    }
                }
                k += 1;
            }
            const initial_free_space = container_main - initial_used;

            if (!exactly_sized) {
                let iter: usize = 0;
                while (iter < count_in_line + 2) {
                    let unfrozen_count: usize = 0;
                    let used_main: f32 = total_gaps;
                    let sum_flex_factors: f32 = 0.0;
                    let sum_scaled_shrink: f32 = 0.0;
                    k = start_i;
                    while (k < end_i) {
                        used_main += items[k].margin_main_start + items[k].margin_main_end;
                        if (items[k].frozen) {
                            used_main += items[k].target_main_size;
                        } else {
                            used_main += items[k].flex_base_size;
                            unfrozen_count += 1;
                            if (growing) {
                                sum_flex_factors += items[k].flex_grow;
                            } else {
                                sum_flex_factors += items[k].flex_shrink;
                                // CSS Flexbox §9.7: scaled flex shrink factor uses inner flex base size
                                sum_scaled_shrink += items[k].flex_shrink * items[k].inner_flex_base_size;
                            }
                        }
                        k += 1;
                    }
                    if (unfrozen_count == 0) {
                        break;
                    }

                    let remaining_free = container_main - used_main;
                    if (sum_flex_factors < 1.0) {
                        const scaled_init = initial_free_space * sum_flex_factors;
                        if (growing && scaled_init < remaining_free) {
                            remaining_free = scaled_init;
                        } else if (!growing && scaled_init > remaining_free) {
                            remaining_free = scaled_init;
                        }
                    }

                    let total_violation: f32 = 0.0;
                    k = start_i;
                    while (k < end_i) {
                        if (!items[k].frozen) {
                            let raw_target = items[k].flex_base_size;
                            if (growing && remaining_free > 0.0 && sum_flex_factors > 0.0) {
                                raw_target = items[k].flex_base_size + remaining_free * (items[k].flex_grow / sum_flex_factors);
                            } else if (!growing && remaining_free < 0.0 && sum_scaled_shrink > 0.0) {
                                const scaled = items[k].flex_shrink * items[k].inner_flex_base_size;
                                raw_target = items[k].flex_base_size + remaining_free * (scaled / sum_scaled_shrink);
                            }
                            const clamped = f32Max(
                                items[k].pb_main,
                                f32Clamp(raw_target, items[k].resolved_min_main, items[k].max_main)
                            );
                            items[k].target_main_size = clamped;
                            items[k].violation = clamped - raw_target;
                            total_violation += items[k].violation;
                        }
                        k += 1;
                    }

                    // Freeze according to sign of total_violation (CSS Flexbox §9.7 step 4e)
                    const abs_viol = if (total_violation >= 0.0) total_violation else -total_violation;
                    if (abs_viol < 0.0001) {
                        k = start_i;
                        while (k < end_i) {
                            items[k].frozen = true;
                            k += 1;
                        }
                        break;
                    }
                    let froze_any = false;
                    k = start_i;
                    while (k < end_i) {
                        if (!items[k].frozen) {
                            if ((total_violation > 0.0 && items[k].violation > 0.0) || (total_violation < 0.0 && items[k].violation < 0.0)) {
                                items[k].frozen = true;
                                froze_any = true;
                            }
                        }
                        k += 1;
                    }
                    if (!froze_any) {
                        break;
                    }
                    iter += 1;
                }
            }
        } else {
            k = start_i;
            while (k < end_i) {
                items[k].target_main_size = items[k].hypothetical_main_size;
                k += 1;
            }
        }

        // Compute final line main size
        let line_used: f32 = total_gaps;
        k = start_i;
        while (k < end_i) {
            line_used += items[k].target_main_size + items[k].margin_main_start + items[k].margin_main_end;
            k += 1;
        }
        if (line_used > max_line_main) {
            max_line_main = line_used;
        }
        li += 1;
    }

    // 4. Determine hypothetical cross size, full first-baseline collection, and line cross size
    const cross_gap_n: usize = if (line_count > 1) line_count - 1 else 0;
    let total_lines_cross: f32 = cross_gap * (cross_gap_n as f32);
    li = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        let line_cross: f32 = 0.0;
        let max_ascent: f32 = 0.0;
        let max_descent: f32 = 0.0;
        let baseline_count: usize = 0;

        let k: usize = start_i;
        while (k < end_i) {
            let cross_sz: f32 = 0.0;
            let measured_baseline: f32? = null;
            const participates_baseline = is_row
                && items[k].align_self == .Baseline
                && !items[k].margin_cross_start_auto
                && !items[k].margin_cross_end_auto;
            const needs_baseline_probe = participates_baseline
                || (li == 0 && k == start_i && store.nodes[items[k].node as usize].children_len > 0);
            if (ec := items[k].explicit_cross) {
                cross_sz = f32Max(items[k].pb_cross, f32Clamp(ec, items[k].min_cross, items[k].max_cross));
                if (needs_baseline_probe && items[k].overflow_y == .Visible) {
                    const b_w = if (is_row) items[k].target_main_size else cross_sz;
                    const b_h = if (is_row) cross_sz else items[k].target_main_size;
                    const binput = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: b_w,
                        known_height: b_h,
                        parent_width: inner_w,
                        parent_height: inner_h,
                        avail_width: AvailableSpace.definite(b_w),
                        avail_height: AvailableSpace.definite(b_h),
                    };
                    const bout = compute_child(store, items[k].node, binput);
                    measured_baseline = bout.first_baseline_y;
                }
            } else if (ar := items[k].aspect_ratio) {
                if (ar > 0.0) {
                    const derived = deriveCrossFromMainRatio(
                        items[k].target_main_size,
                        is_row,
                        ar,
                        items[k].pb_main,
                        items[k].pb_cross,
                        items[k].box_sizing
                    );
                    cross_sz = f32Max(items[k].pb_cross, f32Clamp(derived, items[k].min_cross, items[k].max_cross));
                    if (needs_baseline_probe && items[k].overflow_y == .Visible) {
                        const b_w = if (is_row) items[k].target_main_size else cross_sz;
                        const b_h = if (is_row) cross_sz else items[k].target_main_size;
                        const binput = LayoutInput{
                            run_mode: .ComputeSize,
                            known_width: b_w,
                            known_height: b_h,
                            parent_width: inner_w,
                            parent_height: inner_h,
                            avail_width: AvailableSpace.definite(b_w),
                            avail_height: AvailableSpace.definite(b_h),
                        };
                        const bout = compute_child(store, items[k].node, binput);
                        measured_baseline = bout.first_baseline_y;
                    }
                }
            } else {
                let c_aw = AvailableSpace.maxContent();
                if (is_row) {
                    c_aw = AvailableSpace.definite(items[k].target_main_size);
                } else if (aw := avail_inner_w) {
                    c_aw = AvailableSpace.definite(f32Max(0.0, aw - items[k].margin_cross_start - items[k].margin_cross_end));
                }
                let c_ah = AvailableSpace.maxContent();
                if (!is_row) {
                    c_ah = AvailableSpace.definite(items[k].target_main_size);
                } else if (ah := avail_inner_h) {
                    c_ah = AvailableSpace.definite(f32Max(0.0, ah - items[k].margin_cross_start - items[k].margin_cross_end));
                }
                const cinput = LayoutInput{
                    run_mode: .ComputeSize,
                    known_width: if (is_row) items[k].target_main_size else null,
                    known_height: if (is_row) null else items[k].target_main_size,
                    parent_width: inner_w,
                    parent_height: inner_h,
                    avail_width: c_aw,
                    avail_height: c_ah,
                };
                const cout = compute_child(store, items[k].node, cinput);
                const measured = if (is_row) cout.size.height else cout.size.width;
                cross_sz = f32Max(items[k].pb_cross, f32Clamp(measured, items[k].min_cross, items[k].max_cross));
                measured_baseline = cout.first_baseline_y;
            }
            items[k].target_cross_size = cross_sz;
            const item_h_for_bl = if (is_row) cross_sz else items[k].target_main_size;
            const item_bl = flexChildFirstBaseline(measured_baseline, item_h_for_bl, items[k].overflow_y);
            items[k].baseline = item_bl;

            const outer_cross = cross_sz + items[k].margin_cross_start + items[k].margin_cross_end;
            if (participates_baseline) {
                baseline_count += 1;
                const ascent = items[k].margin_cross_start + item_bl;
                const descent = outer_cross - ascent;
                if (ascent > max_ascent) {
                    max_ascent = ascent;
                }
                if (descent > max_descent) {
                    max_descent = descent;
                }
            } else if (outer_cross > line_cross) {
                line_cross = outer_cross;
            }
            k += 1;
        }

        lines[li].baseline_item_count = baseline_count;
        if (baseline_count > 0) {
            lines[li].has_baseline = true;
            lines[li].max_baseline = max_ascent;
            lines[li].max_baseline_to_bottom = max_descent;
            const baseline_line_h = max_ascent + max_descent;
            if (baseline_line_h > line_cross) {
                line_cross = baseline_line_h;
            }
        }

        if (!is_wrap && line_count == 1) {
            if (ic := inner_cross) {
                line_cross = ic;
            }
        }
        lines[li].cross_size = line_cross;
        total_lines_cross += line_cross;
        li += 1;
    }

    // 5. Final container border-box size
    let final_main = max_line_main + inset_main;
    if (im := inner_main) {
        final_main = im + inset_main;
    }
    let final_cross = total_lines_cross + inset_cross;
    if (ic := inner_cross) {
        final_cross = ic + inset_cross;
    }

    let final_w = if (is_row) final_main else final_cross;
    let final_h = if (is_row) final_cross else final_main;
    final_w = f32Max(inset_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(inset_h, f32Clamp(final_h, min_s.height, max_s.height));

    const container_inner_w = f32Max(0.0, final_w - inset_w);
    const container_inner_h = f32Max(0.0, final_h - inset_h);
    const container_inner_main = if (is_row) container_inner_w else container_inner_h;
    const container_inner_cross = if (is_row) container_inner_h else container_inner_w;

    if (input.run_mode == .ComputeSize) {
        // Propagate first baseline even during ComputeSize so outer baseline alignment works accurately
        let est_bl: f32? = null;
        if (item_count > 0 && style.overflow.y == .Visible) {
            if (is_row) {
                const first_line_idx: usize = if (is_wrap_reverse && line_count > 0) (line_count - 1) else 0;
                if (lines[first_line_idx].has_baseline) {
                    est_bl = border.top + padding.top + lines[first_line_idx].max_baseline;
                } else {
                    const fi = lines[first_line_idx].start_idx;
                    est_bl = border.top + padding.top + items[fi].margin_cross_start + items[fi].baseline;
                }
            } else {
                est_bl = border.top + padding.top + items[0].margin_main_start + items[0].baseline;
            }
        }
        return LayoutOutput{
            size: Size<f32>{ width: final_w, height: final_h },
            content_size: Size<f32>{ width: final_w, height: final_h },
            first_baseline_y: est_bl,
        };
    }

    // 6. Align flex lines along cross axis (align-content: all modes + WrapReverse + cross RTL)
    const ac: AlignContent = style.align_content orelse .Stretch;
    const free_cross_lines = container_inner_cross - total_lines_cross;
    if (ac == .Stretch && free_cross_lines > 0.0 && line_count > 0) {
        const extra_per_line = free_cross_lines / (line_count as f32);
        li = 0;
        while (li < line_count) {
            lines[li].cross_size += extra_per_line;
            li += 1;
        }
    }

    const cross_flex_reversed = is_wrap_reverse != is_cross_rtl;
    let cross_cursor: f32 = 0.0;
    let extra_line_gap: f32 = 0.0;
    if (ac != .Stretch) {
        if (free_cross_lines > 0.0) {
            switch (ac) {
                .Start, .Stretch => cross_cursor = if (is_cross_rtl) free_cross_lines else 0.0,
                .End => cross_cursor = if (is_cross_rtl) 0.0 else free_cross_lines,
                .FlexStart => cross_cursor = if (cross_flex_reversed) free_cross_lines else 0.0,
                .FlexEnd => cross_cursor = if (cross_flex_reversed) 0.0 else free_cross_lines,
                .Center => cross_cursor = free_cross_lines * 0.5,
                .SpaceBetween => {
                    if (line_count > 1) {
                        const sb_n: usize = line_count - 1;
                        extra_line_gap = free_cross_lines / (sb_n as f32);
                    } else {
                        cross_cursor = if (cross_flex_reversed) free_cross_lines else 0.0;
                    }
                }
                .SpaceAround => {
                    if (line_count > 1) {
                        const step = free_cross_lines / (line_count as f32);
                        cross_cursor = step * 0.5;
                        extra_line_gap = step;
                    } else {
                        cross_cursor = free_cross_lines * 0.5;
                    }
                }
                .SpaceEvenly => {
                    if (line_count > 1) {
                        const se_n: usize = line_count + 1;
                        const step = free_cross_lines / (se_n as f32);
                        cross_cursor = step;
                        extra_line_gap = step;
                    } else {
                        cross_cursor = free_cross_lines * 0.5;
                    }
                }
            }
        } else if (free_cross_lines < 0.0) {
            switch (ac) {
                .Start, .Stretch => cross_cursor = if (is_cross_rtl) free_cross_lines else 0.0,
                .End => cross_cursor = if (is_cross_rtl) 0.0 else free_cross_lines,
                .FlexStart, .SpaceBetween => cross_cursor = if (cross_flex_reversed) free_cross_lines else 0.0,
                .FlexEnd => cross_cursor = if (cross_flex_reversed) 0.0 else free_cross_lines,
                .Center, .SpaceAround, .SpaceEvenly => cross_cursor = free_cross_lines * 0.5,
            }
        }
    }

    li = 0;
    while (li < line_count) {
        const target_li = if (cross_flex_reversed) (line_count - 1 - li) else li;
        lines[target_li].cross_offset = cross_cursor;
        cross_cursor += lines[target_li].cross_size + cross_gap + extra_line_gap;
        li += 1;
    }

    // 7. Stretch items & perform final child layout + positioning + baseline + scrollable overflow
    const main_start_pad = if (is_row) (border.left + padding.left) else (border.top + padding.top);
    const cross_start_pad = if (is_row) (border.top + padding.top) else (border.left + padding.left);
    const jc: JustifyContent = style.justify_content orelse .FlexStart;
    let first_baseline_y: f32? = null;
    let found_explicit_baseline = false;
    let max_overflow_x: f32 = final_w;
    let max_overflow_y: f32 = final_h;

    li = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        const n: usize = end_i - start_i;
        const line_cross = lines[li].cross_size;
        const line_cross_off = lines[li].cross_offset;

        const n_gap_cnt: usize = if (n > 1) n - 1 else 0;
        let used_main: f32 = main_gap * (n_gap_cnt as f32);
        let auto_main_margin_count: usize = 0;
        let k: usize = start_i;
        while (k < end_i) {
            used_main += items[k].target_main_size + items[k].margin_main_start + items[k].margin_main_end;
            if (items[k].margin_main_start_auto) {
                auto_main_margin_count += 1;
            }
            if (items[k].margin_main_end_auto) {
                auto_main_margin_count += 1;
            }
            k += 1;
        }

        const free_main = container_inner_main - used_main;
        const auto_margin_each: f32 = if (free_main > 0.0 && auto_main_margin_count > 0) (free_main / (auto_main_margin_count as f32)) else 0.0;
        let main_cursor: f32 = 0.0;
        let extra_main_gap: f32 = 0.0;

        if (auto_main_margin_count == 0) {
            if (!is_main_rtl) {
                if (free_main > 0.0) {
                    switch (jc) {
                        .Start, .Stretch => main_cursor = 0.0,
                        .End => main_cursor = free_main,
                        .FlexStart => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center => main_cursor = free_main * 0.5,
                        .SpaceBetween => {
                            if (n > 1) {
                                const n_sb: usize = n - 1;
                                extra_main_gap = free_main / (n_sb as f32);
                            } else {
                                main_cursor = if (is_reverse) free_main else 0.0;
                            }
                        }
                        .SpaceAround => {
                            if (n > 1) {
                                const step = free_main / (n as f32);
                                main_cursor = step * 0.5;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                        .SpaceEvenly => {
                            if (n > 1) {
                                const n_se: usize = n + 1;
                                const step = free_main / (n_se as f32);
                                main_cursor = step;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                    }
                } else if (free_main < 0.0) {
                    switch (jc) {
                        .End => main_cursor = free_main,
                        .FlexStart, .SpaceBetween => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center, .SpaceAround, .SpaceEvenly => main_cursor = free_main * 0.5,
                        else => {}
                    }
                }
            } else {
                if (free_main > 0.0) {
                    switch (jc) {
                        .Start, .Stretch => main_cursor = free_main,
                        .End => main_cursor = 0.0,
                        .FlexStart => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center => main_cursor = free_main * 0.5,
                        .SpaceBetween => {
                            if (n > 1) {
                                const n_sb: usize = n - 1;
                                extra_main_gap = free_main / (n_sb as f32);
                            } else {
                                main_cursor = if (is_reverse) free_main else 0.0;
                            }
                        }
                        .SpaceAround => {
                            if (n > 1) {
                                const step = free_main / (n as f32);
                                main_cursor = step * 0.5;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                        .SpaceEvenly => {
                            if (n > 1) {
                                const n_se: usize = n + 1;
                                const step = free_main / (n_se as f32);
                                main_cursor = step;
                                extra_main_gap = step;
                            } else {
                                main_cursor = free_main * 0.5;
                            }
                        }
                    }
                } else if (free_main < 0.0) {
                    switch (jc) {
                        .Start, .Stretch => main_cursor = free_main,
                        .End => main_cursor = 0.0,
                        .FlexStart, .SpaceBetween => main_cursor = if (is_reverse) free_main else 0.0,
                        .FlexEnd => main_cursor = if (is_reverse) 0.0 else free_main,
                        .Center, .SpaceAround, .SpaceEvenly => main_cursor = free_main * 0.5,
                    }
                }
            }
        }

        let step_idx: usize = 0;
        while (step_idx < n) {
            const item_idx = if (is_reverse) (end_i - 1 - step_idx) else (start_i + step_idx);
            let item_cross = items[item_idx].target_cross_size;
            if (items[item_idx].align_self == .Stretch
                && items[item_idx].explicit_cross == null
                && items[item_idx].aspect_ratio == null
                && !items[item_idx].margin_cross_start_auto
                && !items[item_idx].margin_cross_end_auto)
            {
                const stretched = f32Max(
                    items[item_idx].pb_cross,
                    line_cross - items[item_idx].margin_cross_start - items[item_idx].margin_cross_end
                );
                item_cross = f32Max(items[item_idx].pb_cross, f32Clamp(stretched, items[item_idx].min_cross, items[item_idx].max_cross));
            }

            const final_w_child = if (is_row) items[item_idx].target_main_size else item_cross;
            const final_h_child = if (is_row) item_cross else items[item_idx].target_main_size;

            const cinput = LayoutInput{
                run_mode: .PerformLayout,
                known_width: final_w_child,
                known_height: final_h_child,
                parent_width: container_inner_w,
                parent_height: container_inner_h,
                avail_width: AvailableSpace.definite(final_w_child),
                avail_height: AvailableSpace.definite(final_h_child),
            };
            const cout = compute_child(store, items[item_idx].node, cinput);
            const actual_main = if (is_row) cout.size.width else cout.size.height;
            const actual_cross = if (is_row) cout.size.height else cout.size.width;
            const actual_bl = flexChildFirstBaseline(cout.first_baseline_y, cout.size.height, items[item_idx].overflow_y);

            // Cross-axis item alignment within line (including Baseline, wrap-reverse fallback, cross RTL & auto cross margins)
            const cross_avail = line_cross - actual_cross - items[item_idx].margin_cross_start - items[item_idx].margin_cross_end;
            let cross_pos = cross_start_pad + line_cross_off + items[item_idx].margin_cross_start;
            if (items[item_idx].margin_cross_start_auto && items[item_idx].margin_cross_end_auto) {
                cross_pos += f32Max(0.0, cross_avail) * 0.5;
            } else if (items[item_idx].margin_cross_start_auto) {
                cross_pos += f32Max(0.0, cross_avail);
            } else if (!items[item_idx].margin_cross_end_auto) {
                switch (items[item_idx].align_self) {
                    .Start => {
                        if (is_cross_rtl) {
                            cross_pos += cross_avail;
                        }
                    }
                    .End => {
                        if (!is_cross_rtl) {
                            cross_pos += cross_avail;
                        }
                    }
                    .FlexStart, .Stretch => {
                        if (cross_flex_reversed) {
                            cross_pos += cross_avail;
                        }
                    }
                    .FlexEnd => {
                        if (!cross_flex_reversed) {
                            cross_pos += cross_avail;
                        }
                    }
                    .Center => cross_pos += cross_avail * 0.5,
                    .Baseline => {
                        if (is_row) {
                            const item_bl = items[item_idx].baseline;
                            if (is_wrap_reverse) {
                                // In wrap-reverse, baseline group aligns to the cross-start (bottom) edge of the line
                                cross_pos = cross_start_pad + line_cross_off + line_cross - lines[li].max_baseline_to_bottom - item_bl;
                            } else {
                                cross_pos = cross_start_pad + line_cross_off + (lines[li].max_baseline - item_bl);
                            }
                        } else {
                            // Column flex containers fall back baseline to flex-start
                            const bl_col_rev = is_cross_rtl && !is_wrap;
                            if (is_wrap_reverse != bl_col_rev) {
                                cross_pos += cross_avail;
                            }
                        }
                    }
                }
            }

            const m_start_eff = items[item_idx].margin_main_start + (if (items[item_idx].margin_main_start_auto) auto_margin_each else 0.0);
            const m_end_eff = items[item_idx].margin_main_end + (if (items[item_idx].margin_main_end_auto) auto_margin_each else 0.0);
            const main_pos = main_start_pad + main_cursor + m_start_eff;

            const final_x = if (is_row) main_pos else cross_pos;
            const final_y = if (is_row) cross_pos else main_pos;
            store.setLocation(items[item_idx].node, final_x, final_y);

            // Accumulate scrollable overflow contribution (CSS Overflow 3 §2.2)
            const child_ov_w = if (items[item_idx].overflow_x == .Visible)
                f32Max(cout.size.width, cout.content_size.width)
            else
                cout.size.width;
            const child_ov_h = if (items[item_idx].overflow_y == .Visible)
                f32Max(cout.size.height, cout.content_size.height)
            else
                cout.size.height;
            const child_right_edge = final_x + child_ov_w + (if (style.overflow.x.isScrollContainer()) padding.right else 0.0);
            const child_bottom_edge = final_y + child_ov_h + (if (style.overflow.y.isScrollContainer()) padding.bottom else 0.0);
            if (child_right_edge > max_overflow_x) {
                max_overflow_x = child_right_edge;
            }
            if (child_bottom_edge > max_overflow_y) {
                max_overflow_y = child_bottom_edge;
            }

            // Propagate container first baseline (from top-most line unless container is scroll container)
            const is_first_visual_line = if (is_wrap_reverse) (li == line_count - 1) else (li == 0);
            if (is_first_visual_line && style.overflow.y == .Visible) {
                if (is_row && items[item_idx].align_self == .Baseline && !found_explicit_baseline) {
                    first_baseline_y = final_y + actual_bl;
                    found_explicit_baseline = true;
                } else if (first_baseline_y == null) {
                    first_baseline_y = final_y + actual_bl;
                }
            }

            main_cursor += m_start_eff + actual_main + m_end_eff + main_gap + extra_main_gap;
            step_idx += 1;
        }
        li += 1;
    }

    // 8. Lay out absolute children via oof.cp using flexbox static-position rules & merge scrollable overflow
    const oof_overflow = layoutFlexAbsoluteChildren(
        store,
        node_id,
        style,
        final_w,
        final_h,
        border,
        padding,
        scrollbar,
        compute_child
    );
    if (oof_overflow.width > max_overflow_x) {
        max_overflow_x = oof_overflow.width;
    }
    if (oof_overflow.height > max_overflow_y) {
        max_overflow_y = oof_overflow.height;
    }

    const fallback_content_w = if (is_row) f32Max(final_w, inset_w + max_line_main) else f32Max(final_w, inset_w + total_lines_cross);
    const fallback_content_h = if (is_row) f32Max(final_h, inset_h + total_lines_cross) else f32Max(final_h, inset_h + max_line_main);
    const content_w = f32Max(fallback_content_w, max_overflow_x);
    const content_h = f32Max(fallback_content_h, max_overflow_y);

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: final_w, height: final_h };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_y: first_baseline_y,
    };
}
