// Source: Absorbed from /data/dev/capsurf/vendor/taffy/src/compute/block.rs | Synced: 2026-12-03
// Pure CP CSS Block layout algorithm with full vertical margin-collapse, parent-child penetration/blocking, scrollbar gutters, and baseline propagation.

import {
    Point,
    Size,
    Rect,
    AvailableSpace,
    Layout,
    f32Max,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    Position,
    TextAlign,
    Style,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import {
    NodeId,
    RunMode,
    SizingMode,
    CollapsibleMarginSet,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    ComputeChildFn,
    resolveScrollbarGutter,
    applyAspectRatioToSize,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
    layoutAbsoluteChildren,
} from "./store.cp";

pub fn computeBlockLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;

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

    // Inner available width/height for in-flow children (excludes padding, border, and scrollbar gutter)
    let inner_avail_w: f32? = null;
    if (kw := known_w) {
        inner_avail_w = f32Max(0.0, kw - inset_w);
    } else if (aw := input.avail_width.intoOption()) {
        const clamped_w = f32Max(inset_w, f32Clamp(aw, min_s.width, max_s.width));
        inner_avail_w = f32Max(0.0, clamped_w - inset_w);
    }

    let inner_avail_h: f32? = null;
    if (kh := known_h) {
        inner_avail_h = f32Max(0.0, kh - inset_h);
    } else if (ah := input.avail_height.intoOption()) {
        inner_avail_h = f32Max(0.0, ah - inset_h);
    }

    let child_avail_w = input.avail_width;
    if (iaw := inner_avail_w) {
        child_avail_w = AvailableSpace.definite(iaw);
    }
    let child_avail_h = input.avail_height;
    if (iah := inner_avail_h) {
        child_avail_h = AvailableSpace.definite(iah);
    }

    const establishes_new_bfc = style.overflow.x.establishesBfc()
        || style.overflow.y.establishesBfc()
        || style.position == .Absolute;
    const own_margins_collapse_start = input.vertical_margins_collapsible_start
        && !establishes_new_bfc
        && padding.top == 0.0
        && border.top == 0.0;
    const own_margins_collapse_end = input.vertical_margins_collapsible_end
        && !establishes_new_bfc
        && padding.bottom == 0.0
        && border.bottom == 0.0
        && known_h == null
        && (min_s.height == null || (min_s.height orelse 0.0) <= 0.0);
    const can_collapse_through_self = !establishes_new_bfc
        && padding.top == 0.0
        && padding.bottom == 0.0
        && border.top == 0.0
        && border.bottom == 0.0
        && known_h == null
        && (min_s.height == null || (min_s.height orelse 0.0) <= 0.0);

    const child_count = store.nodes[node_id as usize].children_len;
    let cursor_y: f32 = border.top + padding.top;
    let max_child_outer_w: f32 = 0.0;
    let total_children_h: f32 = 0.0;

    let active_margin_set = CollapsibleMarginSet.zero();
    let first_child_top_margin = CollapsibleMarginSet.zero();
    let last_child_bottom_margin = CollapsibleMarginSet.zero();
    let is_collapsing_with_first = true;
    let first_baseline_y: f32? = null;

    let i: usize = 0;
    while (i < child_count) {
        const cid = store.nodes[node_id as usize].children[i];
        const cstyle = store.getStyle(cid);

        if (cstyle.display == .None) {
            if (input.run_mode == .PerformLayout) {
                markHiddenSubtree(store, cid);
            }
            i += 1;
            continue;
        }
        if (cstyle.position == .Absolute) {
            i += 1;
            continue;
        }

        const cpad = resolveRectLp(cstyle.padding, inner_avail_w);
        const cborder = resolveRectLp(cstyle.border, inner_avail_w);
        const cmargin = resolveRectLpa(cstyle.margin, inner_avail_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cborder);
        const cpb_h = rectVerticalSum(cpad) + rectVerticalSum(cborder);

        const cexp = resolveNodeExplicitSize(cstyle, inner_avail_w, inner_avail_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_avail_w, inner_avail_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_avail_w, inner_avail_h, cpb_w, cpb_h);

        let child_known_w: f32? = cexp.width;
        let child_known_h: f32? = cexp.height;
        if (child_known_w == null && child_known_h != null && cstyle.aspect_ratio != null) {
            const c_ar = applyAspectRatioToSize(
                Size<f32?>{ width: null, height: child_known_h },
                cstyle.aspect_ratio,
                cpb_w,
                cpb_h,
                cstyle.box_sizing
            );
            child_known_w = c_ar.width;
        }

        // Block-level children with auto width stretch to fill parent inner width minus margins.
        if (child_known_w == null) {
            if (iaw := inner_avail_w) {
                const stretched = f32Max(cpb_w, iaw - cmargin.left - cmargin.right);
                child_known_w = f32Max(cpb_w, f32Clamp(stretched, cmin.width, cmax.width));
            }
        } else if (cw := child_known_w) {
            child_known_w = f32Max(cpb_w, f32Clamp(cw, cmin.width, cmax.width));
        }

        if (ch := child_known_h) {
            child_known_h = f32Max(cpb_h, f32Clamp(ch, cmin.height, cmax.height));
        }

        const child_is_block = cstyle.display == .Block
            && !cstyle.overflow.x.establishesBfc()
            && !cstyle.overflow.y.establishesBfc();
        const cinput = LayoutInput{
            run_mode: input.run_mode,
            sizing_mode: .InherentSize,
            known_width: child_known_w,
            known_height: child_known_h,
            parent_width: inner_avail_w,
            parent_height: inner_avail_h,
            avail_width: child_avail_w,
            avail_height: child_avail_h,
            vertical_margins_collapsible_start: child_is_block,
            vertical_margins_collapsible_end: child_is_block,
        };
        const cout = compute_child(store, cid, cinput);

        const outer_w = cout.size.width + cmargin.left + cmargin.right;
        if (outer_w > max_child_outer_w) {
            max_child_outer_w = outer_w;
        }

        // CSS vertical margin collapsing (full nested empty-block penetration + mixed positive/negative)
        const child_top_set = CollapsibleMarginSet.fromMargin(cmargin.top).collapseWithSet(cout.top_margin);
        const child_bottom_set = CollapsibleMarginSet.fromMargin(cmargin.bottom).collapseWithSet(cout.bottom_margin);

        if (cout.margins_can_collapse_through) {
            const through_top = active_margin_set.collapseWithSet(child_top_set);
            const empty_y = if (is_collapsing_with_first && own_margins_collapse_start) cursor_y else (cursor_y + through_top.resolve());
            active_margin_set = through_top.collapseWithSet(child_bottom_set);
            if (input.run_mode == .PerformLayout) {
                store.setLocation(cid, border.left + padding.left + cmargin.left, empty_y);
            }
            i += 1;
            continue;
        }

        active_margin_set = active_margin_set.collapseWithSet(child_top_set);
        if (is_collapsing_with_first) {
            is_collapsing_with_first = false;
            if (own_margins_collapse_start) {
                first_child_top_margin = active_margin_set;
            } else {
                const resolved_top = active_margin_set.resolve();
                cursor_y += resolved_top;
                total_children_h += resolved_top;
            }
        } else {
            const resolved_gap = active_margin_set.resolve();
            cursor_y += resolved_gap;
            total_children_h += resolved_gap;
        }

        const child_y = cursor_y;
        if (input.run_mode == .PerformLayout) {
            store.setLocation(cid, border.left + padding.left + cmargin.left, child_y);
        }

        if (first_baseline_y == null) {
            const cb = cout.first_baseline_y orelse cout.size.height;
            first_baseline_y = child_y + cb;
        }

        cursor_y += cout.size.height;
        total_children_h += cout.size.height;
        active_margin_set = child_bottom_set;
        i += 1;
    }

    // Finalize trailing collapsible margin set
    let out_can_collapse_through = false;
    if (is_collapsing_with_first) {
        if (can_collapse_through_self) {
            out_can_collapse_through = true;
            first_child_top_margin = active_margin_set;
            last_child_bottom_margin = CollapsibleMarginSet.zero();
        } else if (own_margins_collapse_start) {
            first_child_top_margin = active_margin_set;
        } else if (own_margins_collapse_end) {
            last_child_bottom_margin = active_margin_set;
        } else {
            total_children_h += active_margin_set.resolve();
        }
    } else {
        if (own_margins_collapse_end) {
            last_child_bottom_margin = active_margin_set;
        } else {
            total_children_h += active_margin_set.resolve();
        }
    }

    let final_w: f32 = inset_w + max_child_outer_w;
    if (kw := known_w) {
        final_w = kw;
    }
    final_w = f32Max(inset_w, f32Clamp(final_w, min_s.width, max_s.width));

    let final_h: f32 = inset_h + f32Max(0.0, total_children_h);
    if (kh := known_h) {
        final_h = kh;
    } else if (ar := aspect_ratio) {
        if (ar > 0.0) {
            const ar_h = if (style.box_sizing == .ContentBox) (f32Max(0.0, final_w - pb_w) / ar + pb_h) else (final_w / ar);
            final_h = f32Max(final_h, ar_h);
        }
    }
    final_h = f32Max(inset_h, f32Clamp(final_h, min_s.height, max_s.height));

    const content_w = f32Max(final_w, inset_w + max_child_outer_w);
    const content_h = f32Max(final_h, inset_h + f32Max(0.0, total_children_h));

    if (input.run_mode == .PerformLayout) {
        const container_inner_w = f32Max(0.0, final_w - inset_w);
        const container_inner_h = f32Max(0.0, final_h - inset_h);

        // Finalize horizontal alignment (auto margins + legacy text_align) and relative inset offsets
        let hi: usize = 0;
        while (hi < child_count) {
            const cid = store.nodes[node_id as usize].children[hi];
            const cstyle = store.getStyle(cid);
            if (cstyle.display != .None && cstyle.position != .Absolute) {
                const clay = store.getLayout(cid);
                const cmargin = resolveRectLpa(cstyle.margin, container_inner_w);
                const item_outer_w = clay.size.width + cmargin.left + cmargin.right;
                const free_x = f32Max(0.0, container_inner_w - item_outer_w);
                const left_auto = cstyle.margin.left.isAuto();
                const right_auto = cstyle.margin.right.isAuto();

                let child_x = border.left + padding.left + cmargin.left;
                if (left_auto && right_auto) {
                    child_x = border.left + padding.left + free_x * 0.5;
                } else if (left_auto) {
                    child_x = border.left + padding.left + free_x;
                } else if (!right_auto && item_outer_w < container_inner_w) {
                    switch (style.text_align) {
                        .LegacyRight => child_x += free_x,
                        .LegacyCenter => child_x += free_x * 0.5,
                        .Auto, .LegacyLeft => {}
                    }
                }

                let rel_dx: f32 = 0.0;
                let rel_dy: f32 = 0.0;
                if (cstyle.position == .Relative) {
                    if (il := cstyle.inset.left.resolve(container_inner_w)) {
                        rel_dx = il;
                    } else if (ir := cstyle.inset.right.resolve(container_inner_w)) {
                        rel_dx = -ir;
                    }
                    if (it := cstyle.inset.top.resolve(container_inner_h)) {
                        rel_dy = it;
                    } else if (ib := cstyle.inset.bottom.resolve(container_inner_h)) {
                        rel_dy = -ib;
                    }
                }
                store.setLocation(cid, child_x + rel_dx, clay.location.y + rel_dy);
            }
            hi += 1;
        }

        let lay = Layout.zero();
        lay.size = Size<f32>{ width: final_w, height: final_h };
        lay.content_size = Size<f32>{ width: content_w, height: content_h };
        lay.scrollbar_size = scrollbar;
        lay.padding = padding;
        lay.border = border;
        lay.margin = margin;
        store.setLayout(node_id, lay);

        layoutAbsoluteChildren(store, node_id, lay.size, border, compute_child);
    }

    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
        first_baseline_y: first_baseline_y,
        top_margin: first_child_top_margin,
        bottom_margin: last_child_bottom_margin,
        margins_can_collapse_through: out_can_collapse_through && final_h == 0.0,
    };
}
