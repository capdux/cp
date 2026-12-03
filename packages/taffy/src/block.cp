// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Pure CP CSS Block layout algorithm for @cap/taffy.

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
    Style,
    resolveRectLp,
    resolveRectLpa,
} from "./style.cp";
import {
    NodeId,
    RunMode,
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    ComputeChildFn,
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

    const exp_s = resolveNodeExplicitSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    const min_s = resolveNodeMinSize(style, input.parent_width, input.parent_height, pb_w, pb_h);
    const max_s = resolveNodeMaxSize(style, input.parent_width, input.parent_height, pb_w, pb_h);

    let known_w: f32? = input.known_width;
    if (known_w == null) {
        known_w = exp_s.width;
    }
    if (kw := known_w) {
        known_w = f32Max(pb_w, f32Clamp(kw, min_s.width, max_s.width));
    }

    let known_h: f32? = input.known_height;
    if (known_h == null) {
        known_h = exp_s.height;
    }
    if (kh := known_h) {
        known_h = f32Max(pb_h, f32Clamp(kh, min_s.height, max_s.height));
    }

    // Inner available width for in-flow children
    let inner_avail_w: f32? = null;
    if (kw := known_w) {
        inner_avail_w = f32Max(0.0, kw - pb_w);
    } else if (aw := input.avail_width.intoOption()) {
        const clamped_w = f32Max(pb_w, f32Clamp(aw, min_s.width, max_s.width));
        inner_avail_w = f32Max(0.0, clamped_w - pb_w);
    }

    let inner_avail_h: f32? = null;
    if (kh := known_h) {
        inner_avail_h = f32Max(0.0, kh - pb_h);
    } else if (ah := input.avail_height.intoOption()) {
        inner_avail_h = f32Max(0.0, ah - pb_h);
    }

    let child_avail_w = input.avail_width;
    if (iaw := inner_avail_w) {
        child_avail_w = AvailableSpace.definite(iaw);
    }
    let child_avail_h = input.avail_height;
    if (iah := inner_avail_h) {
        child_avail_h = AvailableSpace.definite(iah);
    }

    const child_count = store.nodes[node_id as usize].children_len;
    let cursor_y: f32 = border.top + padding.top;
    let max_child_outer_w: f32 = 0.0;
    let total_children_h: f32 = 0.0;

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

        // In CSS Block layout, block-level children with auto width stretch to fill parent inner width minus margins.
        let child_known_w: f32? = cexp.width;
        if (child_known_w == null) {
            if (iaw := inner_avail_w) {
                const stretched = f32Max(cpb_w, iaw - cmargin.left - cmargin.right);
                child_known_w = f32Max(cpb_w, f32Clamp(stretched, cmin.width, cmax.width));
            }
        } else if (cw := child_known_w) {
            child_known_w = f32Max(cpb_w, f32Clamp(cw, cmin.width, cmax.width));
        }

        let child_known_h: f32? = cexp.height;
        if (ch := child_known_h) {
            child_known_h = f32Max(cpb_h, f32Clamp(ch, cmin.height, cmax.height));
        }

        const cinput = LayoutInput{
            run_mode: input.run_mode,
            known_width: child_known_w,
            known_height: child_known_h,
            parent_width: inner_avail_w,
            parent_height: inner_avail_h,
            avail_width: child_avail_w,
            avail_height: child_avail_h,
        };
        const cout = compute_child(store, cid, cinput);

        const outer_w = cout.size.width + cmargin.left + cmargin.right;
        if (outer_w > max_child_outer_w) {
            max_child_outer_w = outer_w;
        }

        if (input.run_mode == .PerformLayout) {
            // Horizontal auto-margin resolution
            let x: f32 = border.left + padding.left + cmargin.left;
            if (iaw := inner_avail_w) {
                const free_x = f32Max(0.0, iaw - cout.size.width - cmargin.left - cmargin.right);
                const left_auto = cstyle.margin.left.isAuto();
                const right_auto = cstyle.margin.right.isAuto();
                if (left_auto && right_auto) {
                    x = border.left + padding.left + free_x * 0.5;
                } else if (left_auto) {
                    x = border.left + padding.left + free_x;
                }
            }
            const y: f32 = cursor_y + cmargin.top;
            store.setLocation(cid, x, y);
        }

        const outer_h = cout.size.height + cmargin.top + cmargin.bottom;
        cursor_y += outer_h;
        total_children_h += outer_h;
        i += 1;
    }

    let final_w: f32 = pb_w + max_child_outer_w;
    if (kw := known_w) {
        final_w = kw;
    }
    final_w = f32Max(pb_w, f32Clamp(final_w, min_s.width, max_s.width));

    let final_h: f32 = pb_h + total_children_h;
    if (kh := known_h) {
        final_h = kh;
    }
    final_h = f32Max(pb_h, f32Clamp(final_h, min_s.height, max_s.height));

    const content_w = f32Max(final_w, pb_w + max_child_outer_w);
    const content_h = f32Max(final_h, pb_h + total_children_h);

    if (input.run_mode == .PerformLayout) {
        let lay = Layout.zero();
        lay.size = Size<f32>{ width: final_w, height: final_h };
        lay.content_size = Size<f32>{ width: content_w, height: content_h };
        lay.padding = padding;
        lay.border = border;
        lay.margin = margin;
        store.setLayout(node_id, lay);

        layoutAbsoluteChildren(store, node_id, lay.size, border, compute_child);
    }

    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
    };
}
