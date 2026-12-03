// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Pure CP CSS Grid layout algorithm (fixed/percent/fr/auto/minmax tracks, placement, span, gap).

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
    AlignItems,
    TrackSizingKind,
    TrackSizingFunction,
    GridPlacement,
    GridAutoFlow,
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
    resolveNodeExplicitSize,
    resolveNodeMinSize,
    resolveNodeMaxSize,
    markHiddenSubtree,
    layoutAbsoluteChildren,
} from "./store.cp";

struct GridItem {
    node: NodeId = 0;
    col_start: usize = 0;
    col_end: usize = 1;
    row_start: usize = 0;
    row_end: usize = 1;
    has_col: bool = false;
    has_row: bool = false;
    col_span: usize = 1;
    row_span: usize = 1;
    margin: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    pb_w: f32 = 0.0;
    pb_h: f32 = 0.0;
    exp_w: f32? = null;
    exp_h: f32? = null;
    min_w: f32? = null;
    max_w: f32? = null;
    min_h: f32? = null;
    max_h: f32? = null;
    justify_self: AlignItems = .Stretch;
    align_self: AlignItems = .Stretch;
}

struct GridTrack {
    func: TrackSizingFunction = TrackSizingFunction.auto();
    base_size: f32 = 0.0;
    offset: f32 = 0.0;
}

fn resolveExplicitLine(p: GridPlacement, explicit_count: usize): usize? {
    if (!p.isLine()) {
        return null;
    }
    const raw = p.value;
    if (raw > 0) {
        return (raw - 1) as usize;
    }
    if (raw < 0) {
        const lines_total: i32 = (explicit_count as i32) + 1;
        const resolved: i32 = lines_total + (raw as i32);
        if (resolved >= 0) {
            return resolved as usize;
        }
        return 0;
    }
    return 0;
}

fn resolvePlacementSpan(line: Line<GridPlacement>): usize {
    if (line.start.isSpan()) {
        return line.start.value as usize;
    }
    if (line.end.isSpan()) {
        return line.end.value as usize;
    }
    return 1;
}

fn isRegionFree(
    occ: []const bool,
    cols: usize,
    rows: usize,
    c0: usize,
    r0: usize,
    cspan: usize,
    rspan: usize
): bool {
    if (c0 + cspan > cols || r0 + rspan > rows) {
        return false;
    }
    let r = r0;
    while (r < r0 + rspan) {
        let c = c0;
        while (c < c0 + cspan) {
            if (occ[r * cols + c]) {
                return false;
            }
            c += 1;
        }
        r += 1;
    }
    return true;
}

fn markRegion(
    occ: *[]bool,
    cols: usize,
    c0: usize,
    r0: usize,
    cspan: usize,
    rspan: usize
) {
    let r = r0;
    while (r < r0 + rspan) {
        let c = c0;
        while (c < c0 + cspan) {
            occ[r * cols + c] = true;
            c += 1;
        }
        r += 1;
    }
}

fn resolveSingleTrackBase(func: TrackSizingFunction, container_inner: f32?): f32 {
    switch (func.kind) {
        .Length => return f32Max(0.0, func.value),
        .Percent => {
            if (ci := container_inner) {
                return f32Max(0.0, ci * func.value);
            }
            return 0.0;
        }
        .MinMax => {
            if (func.min_kind == .Length) {
                return f32Max(0.0, func.min_value);
            }
            if (func.min_kind == .Percent) {
                if (ci := container_inner) {
                    return f32Max(0.0, ci * func.min_value);
                }
            }
            return 0.0;
        }
        else => return 0.0,
    }
}

fn isIntrinsicTrack(func: TrackSizingFunction): bool {
    if (func.kind == .Auto || func.kind == .MinContent || func.kind == .MaxContent) {
        return true;
    }
    if (func.kind == .MinMax) {
        if (func.min_kind == .Auto || func.min_kind == .MinContent || func.min_kind == .MaxContent) {
            return true;
        }
        if (func.max_kind == .Auto || func.max_kind == .MinContent || func.max_kind == .MaxContent) {
            return true;
        }
    }
    return false;
}

fn clampTrackMax(func: TrackSizingFunction, val: f32, container_inner: f32?): f32 {
    if (func.kind == .MinMax) {
        if (func.max_kind == .Length) {
            return f32Min(val, func.max_value);
        }
        if (func.max_kind == .Percent) {
            if (ci := container_inner) {
                return f32Min(val, ci * func.max_value);
            }
        }
    }
    return val;
}

fn resolveFrTracks(tracks: *[]GridTrack, container_inner: f32?, gap: f32) {
    if (tracks.len == 0) {
        return;
    }
    let total_fr: f32 = 0.0;
    let used_non_fr: f32 = if (tracks.len > 1) gap * ((tracks.len - 1) as f32) else 0.0;

    let i: usize = 0;
    while (i < tracks.len) {
        if (tracks[i].func.isFlexible()) {
            total_fr += tracks[i].func.frValue();
        } else {
            used_non_fr += tracks[i].base_size;
        }
        i += 1;
    }

    if (total_fr <= 0.0) {
        return;
    }

    if (ci := container_inner) {
        const free_space = f32Max(0.0, ci - used_non_fr);
        const denom = f32Max(1.0, total_fr);
        const fr_unit = free_space / denom;
        i = 0;
        while (i < tracks.len) {
            if (tracks[i].func.isFlexible()) {
                const candidate = fr_unit * tracks[i].func.frValue();
                if (candidate > tracks[i].base_size) {
                    tracks[i].base_size = candidate;
                }
            }
            i += 1;
        }
    }
}

fn computeTrackOffsets(tracks: *[]GridTrack, gap: f32): f32 {
    let cursor: f32 = 0.0;
    let i: usize = 0;
    while (i < tracks.len) {
        tracks[i].offset = cursor;
        cursor += tracks[i].base_size;
        if (i + 1 < tracks.len) {
            cursor += gap;
        }
        i += 1;
    }
    return cursor;
}

pub fn computeGridLayout(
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

    let inner_w: f32? = null;
    if (kw := known_w) {
        inner_w = f32Max(0.0, kw - pb_w);
    }
    let inner_h: f32? = null;
    if (kh := known_h) {
        inner_h = f32Max(0.0, kh - pb_h);
    }

    const col_gap = style.gap.width.resolveOrZero(inner_w);
    const row_gap = style.gap.height.resolveOrZero(inner_h);

    const child_count = store.nodes[node_id as usize].children_len;

    // 1. Collect in-flow grid items and parse explicit placements
    let items = store.allocator.alloc(GridItem, if (child_count > 0) child_count else 1) catch return LayoutOutput.fromSize(pb_w, pb_h);
    defer store.allocator.free(items);
    let item_count: usize = 0;

    const explicit_cols = style.grid_template_columns.len;
    const explicit_rows = style.grid_template_rows.len;
    let num_cols: usize = if (explicit_cols > 0) explicit_cols else 1;
    let num_rows: usize = if (explicit_rows > 0) explicit_rows else 1;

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

        let item = GridItem{};
        item.node = cid;
        item.margin = cmargin;
        item.pb_w = cpb_w;
        item.pb_h = cpb_h;
        const cexp = resolveNodeExplicitSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmin = resolveNodeMinSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        const cmax = resolveNodeMaxSize(cstyle, inner_w, inner_h, cpb_w, cpb_h);
        item.exp_w = cexp.width;
        item.exp_h = cexp.height;
        item.min_w = cmin.width;
        item.max_w = cmax.width;
        item.min_h = cmin.height;
        item.max_h = cmax.height;
        item.justify_self = resolveAlignSelf(cstyle.justify_self, style.justify_items, .Stretch);
        item.align_self = resolveAlignSelf(cstyle.align_self, style.align_items, .Stretch);

        // Resolve column placement
        const cs_opt = resolveExplicitLine(cstyle.grid_column.start, explicit_cols);
        const ce_opt = resolveExplicitLine(cstyle.grid_column.end, explicit_cols);
        item.col_span = resolvePlacementSpan(cstyle.grid_column);
        if (cs := cs_opt) {
            item.col_start = cs;
            if (ce := ce_opt) {
                item.col_end = if (ce > cs) ce else (cs + 1);
            } else {
                item.col_end = cs + item.col_span;
            }
            item.col_span = item.col_end - item.col_start;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (ce := ce_opt) {
            const span = item.col_span;
            item.col_start = if (ce >= span) (ce - span) else 0;
            item.col_end = item.col_start + span;
            item.has_col = true;
            if (item.col_end > num_cols) {
                num_cols = item.col_end;
            }
        } else if (item.col_span > num_cols) {
            num_cols = item.col_span;
        }

        // Resolve row placement
        const rs_opt = resolveExplicitLine(cstyle.grid_row.start, explicit_rows);
        const re_opt = resolveExplicitLine(cstyle.grid_row.end, explicit_rows);
        item.row_span = resolvePlacementSpan(cstyle.grid_row);
        if (rs := rs_opt) {
            item.row_start = rs;
            if (re := re_opt) {
                item.row_end = if (re > rs) re else (rs + 1);
            } else {
                item.row_end = rs + item.row_span;
            }
            item.row_span = item.row_end - item.row_start;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (re := re_opt) {
            const span = item.row_span;
            item.row_start = if (re >= span) (re - span) else 0;
            item.row_end = item.row_start + span;
            item.has_row = true;
            if (item.row_end > num_rows) {
                num_rows = item.row_end;
            }
        } else if (item.row_span > num_rows) {
            num_rows = item.row_span;
        }

        items[item_count] = item;
        item_count += 1;
        ci += 1;
    }

    // Estimate upper bound for implicit rows/cols during auto-placement
    const is_col_flow = style.grid_auto_flow.isColumn();
    let max_cols = num_cols;
    let max_rows = num_rows;
    if (is_col_flow) {
        let sum_cspan: usize = 0;
        let k: usize = 0;
        while (k < item_count) {
            sum_cspan += items[k].col_span;
            k += 1;
        }
        if (num_cols + sum_cspan > max_cols) {
            max_cols = num_cols + sum_cspan;
        }
    } else {
        let sum_rspan: usize = 0;
        let k: usize = 0;
        while (k < item_count) {
            sum_rspan += items[k].row_span;
            k += 1;
        }
        if (num_rows + sum_rspan > max_rows) {
            max_rows = num_rows + sum_rspan;
        }
    }

    // 2. Occupancy-based Grid Placement
    let occ = store.allocator.alloc(bool, max_cols * max_rows) catch return LayoutOutput.fromSize(pb_w, pb_h);
    defer store.allocator.free(occ);
    let oi: usize = 0;
    while (oi < occ.len) {
        occ[oi] = false;
        oi += 1;
    }

    // Pass 2a: Definite both axes
    let k: usize = 0;
    while (k < item_count) {
        if (items[k].has_col && items[k].has_row) {
            markRegion(*occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
        }
        k += 1;
    }

    // Pass 2b: Definite one axis
    k = 0;
    while (k < item_count) {
        if (items[k].has_row && !items[k].has_col) {
            let c: usize = 0;
            while (c + items[k].col_span <= max_cols) {
                if (isRegionFree(occ, max_cols, max_rows, c, items[k].row_start, items[k].col_span, items[k].row_span)) {
                    items[k].col_start = c;
                    items[k].col_end = c + items[k].col_span;
                    items[k].has_col = true;
                    markRegion(*occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
                    if (items[k].col_end > num_cols) {
                        num_cols = items[k].col_end;
                    }
                    break;
                }
                c += 1;
            }
        } else if (items[k].has_col && !items[k].has_row) {
            let r: usize = 0;
            while (r + items[k].row_span <= max_rows) {
                if (isRegionFree(occ, max_cols, max_rows, items[k].col_start, r, items[k].col_span, items[k].row_span)) {
                    items[k].row_start = r;
                    items[k].row_end = r + items[k].row_span;
                    items[k].has_row = true;
                    markRegion(*occ, max_cols, items[k].col_start, items[k].row_start, items[k].col_span, items[k].row_span);
                    if (items[k].row_end > num_rows) {
                        num_rows = items[k].row_end;
                    }
                    break;
                }
                r += 1;
            }
        }
        k += 1;
    }

    // Pass 2c: Auto-placed items
    let cur_c: usize = 0;
    let cur_r: usize = 0;
    k = 0;
    while (k < item_count) {
        if (!items[k].has_col && !items[k].has_row) {
            if (style.grid_auto_flow.isDense()) {
                cur_c = 0;
                cur_r = 0;
            }
            let placed = false;
            if (!is_col_flow) {
                let r = cur_r;
                while (r + items[k].row_span <= max_rows && !placed) {
                    let c: usize = if (r == cur_r) cur_c else 0;
                    while (c + items[k].col_span <= num_cols) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(*occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].row_end > num_rows) {
                                num_rows = items[k].row_end;
                            }
                            cur_r = r;
                            cur_c = items[k].col_end;
                            if (cur_c >= num_cols) {
                                cur_c = 0;
                                cur_r += 1;
                            }
                            placed = true;
                            break;
                        }
                        c += 1;
                    }
                    r += 1;
                }
            } else {
                let c = cur_c;
                while (c + items[k].col_span <= max_cols && !placed) {
                    let r: usize = if (c == cur_c) cur_r else 0;
                    while (r + items[k].row_span <= num_rows) {
                        if (isRegionFree(occ, max_cols, max_rows, c, r, items[k].col_span, items[k].row_span)) {
                            items[k].col_start = c;
                            items[k].col_end = c + items[k].col_span;
                            items[k].row_start = r;
                            items[k].row_end = r + items[k].row_span;
                            items[k].has_col = true;
                            items[k].has_row = true;
                            markRegion(*occ, max_cols, c, r, items[k].col_span, items[k].row_span);
                            if (items[k].col_end > num_cols) {
                                num_cols = items[k].col_end;
                            }
                            cur_c = c;
                            cur_r = items[k].row_end;
                            if (cur_r >= num_rows) {
                                cur_r = 0;
                                cur_c += 1;
                            }
                            placed = true;
                            break;
                        }
                        r += 1;
                    }
                    c += 1;
                }
            }
        }
        k += 1;
    }

    // 3. Build column and row track lists
    let col_tracks = store.allocator.alloc(GridTrack, num_cols) catch return LayoutOutput.fromSize(pb_w, pb_h);
    defer store.allocator.free(col_tracks);
    let row_tracks = store.allocator.alloc(GridTrack, num_rows) catch return LayoutOutput.fromSize(pb_w, pb_h);
    defer store.allocator.free(row_tracks);

    let ci_t: usize = 0;
    while (ci_t < num_cols) {
        const tf = if (ci_t < explicit_cols) style.grid_template_columns[ci_t] else style.grid_auto_columns;
        col_tracks[ci_t] = GridTrack{
            func: tf,
            base_size: resolveSingleTrackBase(tf, inner_w),
            offset: 0.0,
        };
        ci_t += 1;
    }

    let ri_t: usize = 0;
    while (ri_t < num_rows) {
        const tf = if (ri_t < explicit_rows) style.grid_template_rows[ri_t] else style.grid_auto_rows;
        row_tracks[ri_t] = GridTrack{
            func: tf,
            base_size: resolveSingleTrackBase(tf, inner_h),
            offset: 0.0,
        };
        ri_t += 1;
    }

    // 4. Size intrinsic column tracks from item contributions
    k = 0;
    while (k < item_count) {
        const c0 = items[k].col_start;
        const c1 = items[k].col_end;
        let has_intrinsic = false;
        let t = c0;
        while (t < c1) {
            if (isIntrinsicTrack(col_tracks[t].func)) {
                has_intrinsic = true;
            }
            t += 1;
        }
        if (has_intrinsic) {
            let need_w: f32 = 0.0;
            if (ew := items[k].exp_w) {
                need_w = f32Max(items[k].pb_w, f32Clamp(ew, items[k].min_w, items[k].max_w));
            } else {
                const minput = LayoutInput{
                    run_mode: .ComputeSize,
                    known_width: null,
                    known_height: items[k].exp_h,
                    parent_width: inner_w,
                    parent_height: inner_h,
                    avail_width: AvailableSpace.maxContent(),
                    avail_height: AvailableSpace.maxContent(),
                };
                const mout = compute_child(store, items[k].node, minput);
                need_w = f32Max(items[k].pb_w, f32Clamp(mout.size.width, items[k].min_w, items[k].max_w));
            }
            need_w += items[k].margin.left + items[k].margin.right;

            let span_gaps: f32 = if (c1 - c0 > 1) col_gap * ((c1 - c0 - 1) as f32) else 0.0;
            let cur_sum: f32 = span_gaps;
            let intr_count: usize = 0;
            t = c0;
            while (t < c1) {
                cur_sum += col_tracks[t].base_size;
                if (isIntrinsicTrack(col_tracks[t].func)) {
                    intr_count += 1;
                }
                t += 1;
            }
            if (need_w > cur_sum && intr_count > 0) {
                const add_each = (need_w - cur_sum) / (intr_count as f32);
                t = c0;
                while (t < c1) {
                    if (isIntrinsicTrack(col_tracks[t].func)) {
                        col_tracks[t].base_size = clampTrackMax(col_tracks[t].func, col_tracks[t].base_size + add_each, inner_w);
                    }
                    t += 1;
                }
            }
        }
        k += 1;
    }

    // Resolve flexible (fr) column tracks & compute column offsets
    resolveFrTracks(*col_tracks, inner_w, col_gap);
    const total_cols_w = computeTrackOffsets(*col_tracks, col_gap);

    // 5. Size intrinsic row tracks using resolved column area widths
    k = 0;
    while (k < item_count) {
        const r0 = items[k].row_start;
        const r1 = items[k].row_end;
        let has_intrinsic = false;
        let t = r0;
        while (t < r1) {
            if (isIntrinsicTrack(row_tracks[t].func)) {
                has_intrinsic = true;
            }
            t += 1;
        }
        if (has_intrinsic) {
            const c0 = items[k].col_start;
            const c1 = items[k].col_end;
            const area_w = (col_tracks[c1 - 1].offset + col_tracks[c1 - 1].base_size) - col_tracks[c0].offset;
            let known_child_w: f32? = items[k].exp_w;
            if (known_child_w == null && items[k].justify_self == .Stretch) {
                const stretched_w = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
                known_child_w = f32Max(items[k].pb_w, f32Clamp(stretched_w, items[k].min_w, items[k].max_w));
            }

            let need_h: f32 = 0.0;
            if (eh := items[k].exp_h) {
                need_h = f32Max(items[k].pb_h, f32Clamp(eh, items[k].min_h, items[k].max_h));
            } else {
                const minput = LayoutInput{
                    run_mode: .ComputeSize,
                    known_width: known_child_w,
                    known_height: null,
                    parent_width: area_w,
                    parent_height: inner_h,
                    avail_width: AvailableSpace.definite(area_w),
                    avail_height: AvailableSpace.maxContent(),
                };
                const mout = compute_child(store, items[k].node, minput);
                need_h = f32Max(items[k].pb_h, f32Clamp(mout.size.height, items[k].min_h, items[k].max_h));
            }
            need_h += items[k].margin.top + items[k].margin.bottom;

            let span_gaps: f32 = if (r1 - r0 > 1) row_gap * ((r1 - r0 - 1) as f32) else 0.0;
            let cur_sum: f32 = span_gaps;
            let intr_count: usize = 0;
            t = r0;
            while (t < r1) {
                cur_sum += row_tracks[t].base_size;
                if (isIntrinsicTrack(row_tracks[t].func)) {
                    intr_count += 1;
                }
                t += 1;
            }
            if (need_h > cur_sum && intr_count > 0) {
                const add_each = (need_h - cur_sum) / (intr_count as f32);
                t = r0;
                while (t < r1) {
                    if (isIntrinsicTrack(row_tracks[t].func)) {
                        row_tracks[t].base_size = clampTrackMax(row_tracks[t].func, row_tracks[t].base_size + add_each, inner_h);
                    }
                    t += 1;
                }
            }
        }
        k += 1;
    }

    // Resolve flexible (fr) row tracks & compute row offsets
    resolveFrTracks(*row_tracks, inner_h, row_gap);
    const total_rows_h = computeTrackOffsets(*row_tracks, row_gap);

    // 6. Final container size
    let final_w = known_w orelse (pb_w + total_cols_w);
    let final_h = known_h orelse (pb_h + total_rows_h);
    final_w = f32Max(pb_w, f32Clamp(final_w, min_s.width, max_s.width));
    final_h = f32Max(pb_h, f32Clamp(final_h, min_s.height, max_s.height));

    if (input.run_mode == .ComputeSize) {
        return LayoutOutput.fromSize(final_w, final_h);
    }

    // 7. Layout and position each grid item inside its resolved grid area
    const origin_x = border.left + padding.left;
    const origin_y = border.top + padding.top;

    k = 0;
    while (k < item_count) {
        const c0 = items[k].col_start;
        const c1 = items[k].col_end;
        const r0 = items[k].row_start;
        const r1 = items[k].row_end;

        const area_x = origin_x + col_tracks[c0].offset;
        const area_y = origin_y + row_tracks[r0].offset;
        const area_w = (col_tracks[c1 - 1].offset + col_tracks[c1 - 1].base_size) - col_tracks[c0].offset;
        const area_h = (row_tracks[r1 - 1].offset + row_tracks[r1 - 1].base_size) - row_tracks[r0].offset;

        let child_known_w: f32? = items[k].exp_w;
        if (child_known_w == null && items[k].justify_self == .Stretch) {
            const stretched = f32Max(items[k].pb_w, area_w - items[k].margin.left - items[k].margin.right);
            child_known_w = f32Max(items[k].pb_w, f32Clamp(stretched, items[k].min_w, items[k].max_w));
        } else if (cw := child_known_w) {
            child_known_w = f32Max(items[k].pb_w, f32Clamp(cw, items[k].min_w, items[k].max_w));
        }

        let child_known_h: f32? = items[k].exp_h;
        if (child_known_h == null && items[k].align_self == .Stretch) {
            const stretched = f32Max(items[k].pb_h, area_h - items[k].margin.top - items[k].margin.bottom);
            child_known_h = f32Max(items[k].pb_h, f32Clamp(stretched, items[k].min_h, items[k].max_h));
        } else if (ch := child_known_h) {
            child_known_h = f32Max(items[k].pb_h, f32Clamp(ch, items[k].min_h, items[k].max_h));
        }

        const cinput = LayoutInput{
            run_mode: .PerformLayout,
            known_width: child_known_w,
            known_height: child_known_h,
            parent_width: area_w,
            parent_height: area_h,
            avail_width: AvailableSpace.definite(area_w),
            avail_height: AvailableSpace.definite(area_h),
        };
        const cout = compute_child(store, items[k].node, cinput);

        const free_x = area_w - cout.size.width - items[k].margin.left - items[k].margin.right;
        let x = area_x + items[k].margin.left;
        switch (items[k].justify_self) {
            .End, .FlexEnd => x += free_x,
            .Center => x += free_x * 0.5,
            else => {}
        }

        const free_y = area_h - cout.size.height - items[k].margin.top - items[k].margin.bottom;
        let y = area_y + items[k].margin.top;
        switch (items[k].align_self) {
            .End, .FlexEnd => y += free_y,
            .Center => y += free_y * 0.5,
            else => {}
        }

        store.setLocation(items[k].node, x, y);
        k += 1;
    }

    const content_w = f32Max(final_w, pb_w + total_cols_w);
    const content_h = f32Max(final_h, pb_h + total_rows_h);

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
