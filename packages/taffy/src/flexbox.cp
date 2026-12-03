// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Pure CP CSS Flexbox layout algorithm (row/column/reverse, wrap, grow/shrink, justify, align, gap).

import {
    Point,
    Size,
    Rect,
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
    LayoutInput,
    LayoutOutput,
    TaffyStore,
    ComputeChildFn,
    resolveDimBorderBox,
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
    layoutAbsoluteChildren,
} from "./store.cp";

struct FlexItem {
    node: NodeId = 0;
    margin_main_start: f32 = 0.0;
    margin_main_end: f32 = 0.0;
    margin_cross_start: f32 = 0.0;
    margin_cross_end: f32 = 0.0;
    pb_main: f32 = 0.0;
    pb_cross: f32 = 0.0;
    flex_grow: f32 = 0.0;
    flex_shrink: f32 = 1.0;
    flex_base_size: f32 = 0.0;
    hypothetical_main_size: f32 = 0.0;
    target_main_size: f32 = 0.0;
    target_cross_size: f32 = 0.0;
    min_main: f32? = null;
    max_main: f32? = null;
    min_cross: f32? = null;
    max_cross: f32? = null;
    explicit_cross: f32? = null;
    align_self: AlignItems = .Stretch;
    frozen: bool = false;
}

struct FlexLine {
    start_idx: usize = 0;
    end_idx: usize = 0;
    cross_size: f32 = 0.0;
    cross_offset: f32 = 0.0;
}

pub fn computeFlexboxLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const is_row = style.flex_direction.isRow();
    const is_reverse = style.flex_direction.isReverse();
    const is_wrap = style.flex_wrap != .NoWrap;
    const is_wrap_reverse = style.flex_wrap == .WrapReverse;

    const padding = resolveRectLp(style.padding, input.parent_width);
    const border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const pb_main = if (is_row) pb_w else pb_h;
    const pb_cross = if (is_row) pb_h else pb_w;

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

    let inner_w: f32? = null;
    if (kw := known_w) {
        inner_w = f32Max(0.0, kw - pb_w);
    }
    let inner_h: f32? = null;
    if (kh := known_h) {
        inner_h = f32Max(0.0, kh - pb_h);
    }

    let avail_inner_w: f32? = inner_w;
    if (avail_inner_w == null) {
        if (aw := input.avail_width.intoOption()) {
            const cw = f32Max(pb_w, f32Clamp(aw, min_s.width, max_s.width));
            avail_inner_w = f32Max(0.0, cw - pb_w);
        }
    }
    let avail_inner_h: f32? = inner_h;
    if (avail_inner_h == null) {
        if (ah := input.avail_height.intoOption()) {
            const ch = f32Max(pb_h, f32Clamp(ah, min_s.height, max_s.height));
            avail_inner_h = f32Max(0.0, ch - pb_h);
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
        const fw = known_w orelse f32Max(pb_w, f32Clamp(pb_w, min_s.width, max_s.width));
        const fh = known_h orelse f32Max(pb_h, f32Clamp(pb_h, min_s.height, max_s.height));
        if (input.run_mode == .PerformLayout) {
            let lay = Layout.zero();
            lay.size = Size<f32>{ width: fw, height: fh };
            lay.content_size = Size<f32>{ width: fw, height: fh };
            lay.padding = padding;
            lay.border = border;
            lay.margin = margin;
            store.setLayout(node_id, lay);
        }
        return LayoutOutput.fromSize(fw, fh);
    }

    // 1. Collect in-flow flex items and compute hypothetical main sizes
    let items = store.allocator.alloc(FlexItem, child_count) catch return LayoutOutput.fromSize(pb_w, pb_h);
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
        item.flex_grow = f32Max(0.0, cstyle.flex_grow);
        item.flex_shrink = f32Max(0.0, cstyle.flex_shrink);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        if (is_row) {
            item.margin_main_start = cmargin.left;
            item.margin_main_end = cmargin.right;
            item.margin_cross_start = cmargin.top;
            item.margin_cross_end = cmargin.bottom;
            item.pb_main = cpb_w;
            item.pb_cross = cpb_h;
            item.min_main = cmin.width;
            item.max_main = cmax.width;
            item.min_cross = cmin.height;
            item.max_cross = cmax.height;
            item.explicit_cross = cexp.height;
        } else {
            item.margin_main_start = cmargin.top;
            item.margin_main_end = cmargin.bottom;
            item.margin_cross_start = cmargin.left;
            item.margin_cross_end = cmargin.right;
            item.pb_main = cpb_h;
            item.pb_cross = cpb_w;
            item.min_main = cmin.height;
            item.max_main = cmax.height;
            item.min_cross = cmin.width;
            item.max_cross = cmax.width;
            item.explicit_cross = cexp.width;
        }

        // Determine flex base size: flex_basis -> main-axis size -> intrinsic measurement
        let base_opt = resolveDimBorderBox(cstyle.flex_basis, inner_main, item.pb_main, cstyle.box_sizing);
        if (base_opt == null) {
            base_opt = if (is_row) cexp.width else cexp.height;
        }
        if (bv := base_opt) {
            item.flex_base_size = f32Max(item.pb_main, bv);
        } else {
            let m_aw = AvailableSpace.maxContent();
            if (aw := avail_inner_w) {
                m_aw = AvailableSpace.definite(aw);
            }
            let m_ah = AvailableSpace.maxContent();
            if (ah := avail_inner_h) {
                m_ah = AvailableSpace.definite(ah);
            }
            const minput = LayoutInput{
                run_mode: .ComputeSize,
                known_width: if (is_row) null else cexp.width,
                known_height: if (is_row) cexp.height else null,
                parent_width: inner_w,
                parent_height: inner_h,
                avail_width: m_aw,
                avail_height: m_ah,
            };
            const mout = compute_child(store, cid, minput);
            item.flex_base_size = if (is_row) mout.size.width else mout.size.height;
        }

        item.hypothetical_main_size = f32Max(item.pb_main, f32Clamp(item.flex_base_size, item.min_main, item.max_main));
        item.target_main_size = item.hypothetical_main_size;
        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    if (item_count == 0) {
        const fw = known_w orelse f32Max(pb_w, f32Clamp(pb_w, min_s.width, max_s.width));
        const fh = known_h orelse f32Max(pb_h, f32Clamp(pb_h, min_s.height, max_s.height));
        if (input.run_mode == .PerformLayout) {
            let lay = Layout.zero();
            lay.size = Size<f32>{ width: fw, height: fh };
            lay.content_size = Size<f32>{ width: fw, height: fh };
            lay.padding = padding;
            lay.border = border;
            lay.margin = margin;
            store.setLayout(node_id, lay);
            layoutAbsoluteChildren(store, node_id, lay.size, border, compute_child);
        }
        return LayoutOutput.fromSize(fw, fh);
    }

    // 2. Collect flex items into flex lines
    let lines = store.allocator.alloc(FlexLine, item_count) catch return LayoutOutput.fromSize(pb_w, pb_h);
    defer store.allocator.free(lines);
    let line_count: usize = 0;

    if (!is_wrap || avail_main == null) {
        lines[0] = FlexLine{ start_idx: 0, end_idx: item_count, cross_size: 0.0, cross_offset: 0.0 };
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
                lines[line_count] = FlexLine{ start_idx: line_start, end_idx: idx, cross_size: 0.0, cross_offset: 0.0 };
                line_count += 1;
                line_start = idx;
                line_main = outer_main;
            } else {
                line_main += gap_add + outer_main;
            }
            idx += 1;
        }
        lines[line_count] = FlexLine{ start_idx: line_start, end_idx: item_count, cross_size: 0.0, cross_offset: 0.0 };
        line_count += 1;
    }

    // 3. Resolve flexible lengths (grow / shrink) per line
    let max_line_main: f32 = 0.0;
    let li: usize = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        const count_in_line = end_i - start_i;
        const total_gaps: f32 = if (count_in_line > 1) main_gap * ((count_in_line - 1) as f32) else 0.0;

        let sum_hyp: f32 = total_gaps;
        let k: usize = start_i;
        while (k < end_i) {
            sum_hyp += items[k].hypothetical_main_size + items[k].margin_main_start + items[k].margin_main_end;
            items[k].frozen = false;
            items[k].target_main_size = items[k].flex_base_size;
            k += 1;
        }

        if (container_main := inner_main) {
            const growing = sum_hyp < container_main;
            // Freeze inflexible items initially
            k = start_i;
            while (k < end_i) {
                if (growing) {
                    if (items[k].flex_grow <= 0.0 || items[k].flex_base_size > items[k].hypothetical_main_size) {
                        items[k].frozen = true;
                        items[k].target_main_size = items[k].hypothetical_main_size;
                    }
                } else {
                    if (items[k].flex_shrink <= 0.0 || items[k].flex_base_size < items[k].hypothetical_main_size) {
                        items[k].frozen = true;
                        items[k].target_main_size = items[k].hypothetical_main_size;
                    }
                }
                k += 1;
            }

            let iter: usize = 0;
            while (iter < count_in_line + 1) {
                let unfrozen_count: usize = 0;
                let used_main: f32 = total_gaps;
                let total_factor: f32 = 0.0;
                k = start_i;
                while (k < end_i) {
                    used_main += items[k].margin_main_start + items[k].margin_main_end;
                    if (items[k].frozen) {
                        used_main += items[k].target_main_size;
                    } else {
                        used_main += items[k].flex_base_size;
                        unfrozen_count += 1;
                        if (growing) {
                            total_factor += items[k].flex_grow;
                        } else {
                            total_factor += items[k].flex_shrink * items[k].flex_base_size;
                        }
                    }
                    k += 1;
                }
                if (unfrozen_count == 0) {
                    break;
                }

                const free_space = container_main - used_main;
                let any_clamped = false;
                k = start_i;
                while (k < end_i) {
                    if (!items[k].frozen) {
                        let raw_target = items[k].flex_base_size;
                        if (total_factor > 0.0) {
                            if (growing && free_space > 0.0) {
                                raw_target = items[k].flex_base_size + free_space * (items[k].flex_grow / total_factor);
                            } else if (!growing && free_space < 0.0) {
                                const scaled = items[k].flex_shrink * items[k].flex_base_size;
                                raw_target = items[k].flex_base_size + free_space * (scaled / total_factor);
                            }
                        }
                        const clamped = f32Max(items[k].pb_main, f32Clamp(raw_target, items[k].min_main, items[k].max_main));
                        if (clamped != raw_target) {
                            items[k].frozen = true;
                            items[k].target_main_size = clamped;
                            any_clamped = true;
                        } else {
                            items[k].target_main_size = clamped;
                        }
                    }
                    k += 1;
                }
                if (!any_clamped) {
                    break;
                }
                iter += 1;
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

    // 4. Determine hypothetical cross size of each item and each flex line
    let total_lines_cross: f32 = if (line_count > 1) cross_gap * ((line_count - 1) as f32) else 0.0;
    li = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        let line_cross: f32 = 0.0;

        let k: usize = start_i;
        while (k < end_i) {
            let cross_sz: f32 = 0.0;
            if (ec := items[k].explicit_cross) {
                cross_sz = f32Max(items[k].pb_cross, f32Clamp(ec, items[k].min_cross, items[k].max_cross));
            } else {
                let c_aw = AvailableSpace.maxContent();
                if (is_row) {
                    c_aw = AvailableSpace.definite(items[k].target_main_size);
                } else if (aw := avail_inner_w) {
                    c_aw = AvailableSpace.definite(aw);
                }
                let c_ah = AvailableSpace.maxContent();
                if (!is_row) {
                    c_ah = AvailableSpace.definite(items[k].target_main_size);
                } else if (ah := avail_inner_h) {
                    c_ah = AvailableSpace.definite(ah);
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
            }
            items[k].target_cross_size = cross_sz;
            const outer_cross = cross_sz + items[k].margin_cross_start + items[k].margin_cross_end;
            if (outer_cross > line_cross) {
                line_cross = outer_cross;
            }
            k += 1;
        }

        if (line_count == 1) {
            if (ic := inner_cross) {
                line_cross = ic;
            }
        }
        lines[li].cross_size = line_cross;
        total_lines_cross += line_cross;
        li += 1;
    }

    // 5. Final container border-box size
    let final_main = max_line_main + pb_main;
    if (im := inner_main) {
        final_main = im + pb_main;
    }
    let final_cross = total_lines_cross + pb_cross;
    if (ic := inner_cross) {
        final_cross = ic + pb_cross;
    }

    let final_w = if (is_row) final_main else final_cross;
    let final_h = if (is_row) final_cross else final_main;
    final_w = f32Max(pb_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(pb_h, f32Clamp(final_h, min_s.height, max_s.height));

    const container_inner_w = f32Max(0.0, final_w - pb_w);
    const container_inner_h = f32Max(0.0, final_h - pb_h);
    const container_inner_main = if (is_row) container_inner_w else container_inner_h;
    const container_inner_cross = if (is_row) container_inner_h else container_inner_w;

    if (input.run_mode == .ComputeSize) {
        return LayoutOutput.fromSize(final_w, final_h);
    }

    // 6. Align flex lines along cross axis (align-content)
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

    let cross_cursor: f32 = 0.0;
    let extra_line_gap: f32 = 0.0;
    if (free_cross_lines > 0.0 && ac != .Stretch) {
        switch (ac) {
            .End, .FlexEnd => cross_cursor = free_cross_lines,
            .Center => cross_cursor = free_cross_lines * 0.5,
            .SpaceBetween => {
                if (line_count > 1) {
                    extra_line_gap = free_cross_lines / ((line_count - 1) as f32);
                }
            }
            .SpaceAround => {
                const step = free_cross_lines / (line_count as f32);
                cross_cursor = step * 0.5;
                extra_line_gap = step;
            }
            .SpaceEvenly => {
                const step = free_cross_lines / ((line_count + 1) as f32);
                cross_cursor = step;
                extra_line_gap = step;
            }
            else => {}
        }
    }

    li = 0;
    while (li < line_count) {
        const target_li = if (is_wrap_reverse) (line_count - 1 - li) else li;
        lines[target_li].cross_offset = cross_cursor;
        cross_cursor += lines[target_li].cross_size + cross_gap + extra_line_gap;
        li += 1;
    }

    // 7. Stretch items & perform final child layout + positioning
    const main_start_pad = if (is_row) (border.left + padding.left) else (border.top + padding.top);
    const cross_start_pad = if (is_row) (border.top + padding.top) else (border.left + padding.left);
    const jc: JustifyContent = style.justify_content orelse .FlexStart;

    li = 0;
    while (li < line_count) {
        const start_i = lines[li].start_idx;
        const end_i = lines[li].end_idx;
        const n = end_i - start_i;
        const line_cross = lines[li].cross_size;
        const line_cross_off = lines[li].cross_offset;

        let used_main: f32 = if (n > 1) main_gap * ((n - 1) as f32) else 0.0;
        let k: usize = start_i;
        while (k < end_i) {
            used_main += items[k].target_main_size + items[k].margin_main_start + items[k].margin_main_end;
            k += 1;
        }

        const free_main = container_inner_main - used_main;
        let main_cursor: f32 = 0.0;
        let extra_main_gap: f32 = 0.0;

        if (free_main > 0.0) {
            switch (jc) {
                .End, .FlexEnd => main_cursor = free_main,
                .Center => main_cursor = free_main * 0.5,
                .SpaceBetween => {
                    if (n > 1) {
                        extra_main_gap = free_main / ((n - 1) as f32);
                    }
                }
                .SpaceAround => {
                    const step = free_main / (n as f32);
                    main_cursor = step * 0.5;
                    extra_main_gap = step;
                }
                .SpaceEvenly => {
                    const step = free_main / ((n + 1) as f32);
                    main_cursor = step;
                    extra_main_gap = step;
                }
                else => {}
            }
        } else if (free_main < 0.0) {
            switch (jc) {
                .End, .FlexEnd => main_cursor = free_main,
                .Center => main_cursor = free_main * 0.5,
                else => {}
            }
        }

        let step_idx: usize = 0;
        while (step_idx < n) {
            const item_idx = if (is_reverse) (end_i - 1 - step_idx) else (start_i + step_idx);
            let item_cross = items[item_idx].target_cross_size;
            if (items[item_idx].align_self == .Stretch && items[item_idx].explicit_cross == null) {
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

            // Cross-axis item alignment within line
            const cross_avail = line_cross - actual_cross - items[item_idx].margin_cross_start - items[item_idx].margin_cross_end;
            let cross_pos = cross_start_pad + line_cross_off + items[item_idx].margin_cross_start;
            switch (items[item_idx].align_self) {
                .End, .FlexEnd => cross_pos += cross_avail,
                .Center => cross_pos += cross_avail * 0.5,
                else => {}
            }

            const main_pos = main_start_pad + main_cursor + items[item_idx].margin_main_start;
            if (is_row) {
                store.setLocation(items[item_idx].node, main_pos, cross_pos);
            } else {
                store.setLocation(items[item_idx].node, cross_pos, main_pos);
            }

            main_cursor += items[item_idx].margin_main_start + actual_main + items[item_idx].margin_main_end + main_gap + extra_main_gap;
            step_idx += 1;
        }
        li += 1;
    }

    const content_w = if (is_row) f32Max(final_w, pb_w + max_line_main) else f32Max(final_w, pb_w + total_lines_cross);
    const content_h = if (is_row) f32Max(final_h, pb_h + total_lines_cross) else f32Max(final_h, pb_h + max_line_main);

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: final_w, height: final_h };
    lay.content_size = Size<f32>{ width: content_w, height: content_h };
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    layoutAbsoluteChildren(store, node_id, lay.size, border, compute_child);

    return LayoutOutput{
        size: Size<f32>{ width: final_w, height: final_h },
        content_size: Size<f32>{ width: content_w, height: content_h },
    };
}
