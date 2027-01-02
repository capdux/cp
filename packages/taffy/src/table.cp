// Source: Absorbed from CapSurf layoutTableCore | Synced: 2026-12-03
// Pure CP CSS Table layout algorithm: thead/tbody/tfoot ordering, captions, colspan/rowspan occupancy grid,
// TableLayout.Fixed & TableLayout.Auto sizing, border-collapse/border-spacing, and RTL column placement.

import { ManagedVec } from "cap:col";
import {
    Point,
    Size,
    Rect,
    AvailableSpace,
    Layout,
    rectZero,
    f32Max,
    f32Min,
    f32Clamp,
    rectHorizontalSum,
    rectVerticalSum,
} from "./geometry.cp";
import {
    Display,
    Direction,
    TableLayout,
    BorderCollapse,
    Position,
    Style,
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
    layoutAbsoluteChildren,
} from "./store.cp";

pub type ComputeNodeFn = ComputeChildFn;

struct TableOrderedItem {
    node_id: NodeId = 0;
    group_id: NodeId? = null;
}

struct TableRowEntry {
    node_id: NodeId? = null;
    group_id: NodeId? = null;
}

struct TableCellEntry {
    node_id: NodeId = 0;
    row: usize = 0;
    col: usize = 0;
    rowspan: usize = 1;
    colspan: usize = 1;
    min_w: f32 = 0.0;
    max_w: f32 = 0.0;
    explicit_w: f32? = null;
    measured_h: f32 = 0.0;
}

struct TableGroupBounds {
    group_id: NodeId = 0;
    min_y: f32 = 0.0;
    max_y: f32 = 0.0;
    has_rows: bool = false;
}

fn tblIsRowGroup(d: Display): bool {
    return d == .TableHeaderGroup || d == .TableRowGroup || d == .TableFooterGroup;
}

fn tblOptNodeEq(a: NodeId?, b: NodeId?): bool {
    if (va := a) {
        if (vb := b) {
            return va == vb;
        }
        return false;
    }
    return b == null;
}

fn tblUsizeToF32(v: usize): f32 {
    return @as(f32, @floatFromInt(v));
}

fn tblClampSpan(raw: u16): usize {
    if (raw == 0) {
        return 1;
    }
    return raw as usize;
}

fn tblFindGroupIndex(groups: []const TableGroupBounds, group_len: usize, gid: NodeId): usize? {
    let i: usize = 0;
    while (i < group_len) {
        if (groups[i].group_id == gid) {
            return i;
        }
        i += 1;
    }
    return null;
}

pub fn computeTableLayout(
    store: *TaffyStore,
    node_id: NodeId,
    input: LayoutInput,
    compute_child: fn (store: *TaffyStore, node: NodeId, input: LayoutInput) LayoutOutput
): LayoutOutput {
    const style = store.getStyle(node_id);
    const is_collapse = style.border_collapse == .Collapse;
    const is_fixed = style.table_layout == .Fixed;
    const is_rtl = style.direction == .Rtl;
    const h_spacing: f32 = if (is_collapse) 0.0 else f32Max(0.0, style.border_spacing_h);
    const v_spacing: f32 = if (is_collapse) 0.0 else f32Max(0.0, style.border_spacing_v);

    const raw_padding = resolveRectLp(style.padding, input.parent_width);
    const raw_border = resolveRectLp(style.border, input.parent_width);
    const margin = resolveRectLpa(style.margin, input.parent_width);
    const padding = if (is_collapse) rectZero() else raw_padding;
    const border = if (is_collapse) rectZero() else raw_border;
    const pb_w = rectHorizontalSum(padding) + rectHorizontalSum(border);
    const pb_h = rectVerticalSum(padding) + rectVerticalSum(border);
    const scrollbar = resolveScrollbarGutter(style);
    const inset_w = pb_w + scrollbar.width;
    const inset_h = pb_h + scrollbar.height;
    const eff_left = border.left + padding.left;
    const eff_right = border.right + padding.right;
    const eff_top = border.top + padding.top;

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

    let avail_w_opt: f32? = known_w;
    if (avail_w_opt == null) {
        if (aw := input.avail_width.intoOption()) {
            avail_w_opt = f32Max(inset_w, f32Clamp(aw, min_s.width, max_s.width));
        }
    }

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

    // 1. Partition direct children into captions, thead, tbody/rows/stray, tfoot
    let captions = ManagedVec<NodeId>.init(store.allocator);
    captions.reserve(child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let head_items = ManagedVec<NodeId>.init(store.allocator);
    head_items.reserve(child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let body_items = ManagedVec<NodeId>.init(store.allocator);
    body_items.reserve(child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let foot_items = ManagedVec<NodeId>.init(store.allocator);
    foot_items.reserve(child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let group_bounds = ManagedVec<TableGroupBounds>.init(store.allocator);
    group_bounds.reserve(child_count) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let ordered_cap: usize = 0;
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

        if (cstyle.display == .TableCaption) {
            captions.appendAssumeCapacity(cid);
        } else if (cstyle.display == .TableHeaderGroup) {
            head_items.appendAssumeCapacity(cid);
            group_bounds.appendAssumeCapacity(TableGroupBounds{ group_id: cid });
            ordered_cap += store.nodes[cid as usize].children_len;
        } else if (cstyle.display == .TableFooterGroup) {
            foot_items.appendAssumeCapacity(cid);
            group_bounds.appendAssumeCapacity(TableGroupBounds{ group_id: cid });
            ordered_cap += store.nodes[cid as usize].children_len;
        } else if (cstyle.display == .TableRowGroup) {
            body_items.appendAssumeCapacity(cid);
            group_bounds.appendAssumeCapacity(TableGroupBounds{ group_id: cid });
            ordered_cap += store.nodes[cid as usize].children_len;
        } else {
            body_items.appendAssumeCapacity(cid);
            ordered_cap += 1;
        }
        ci += 1;
    }

    const cap_count = captions.len;
    const group_count = group_bounds.len;

    // 2. Flatten row groups into CSS visual order (thead -> tbody/direct -> tfoot)
    const alloc_ord_cap: usize = if (ordered_cap > 0) ordered_cap else 1;
    let ordered = ManagedVec<TableOrderedItem>.init(store.allocator);
    ordered.reserve(alloc_ord_cap) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let pass: usize = 0;
    while (pass < 3) {
        const src_len = if (pass == 0) head_items.len else (if (pass == 1) body_items.len else foot_items.len);
        let si: usize = 0;
        while (si < src_len) {
            const item_id = if (pass == 0) head_items.items[si] else (if (pass == 1) body_items.items[si] else foot_items.items[si]);
            const istyle = store.getStyle(item_id);
            if (tblIsRowGroup(istyle.display)) {
                const g_children_len = store.nodes[item_id as usize].children_len;
                let gi: usize = 0;
                while (gi < g_children_len) {
                    const gcid = store.nodes[item_id as usize].children[gi];
                    const gcstyle = store.getStyle(gcid);
                    if (gcstyle.display == .None) {
                        if (input.run_mode == .PerformLayout) {
                            markHiddenSubtree(store, gcid);
                        }
                    } else if (gcstyle.position != .Absolute) {
                        ordered.appendAssumeCapacity(TableOrderedItem{
                            node_id: gcid,
                            group_id: item_id,
                        });
                    }
                    gi += 1;
                }
            } else {
                ordered.appendAssumeCapacity(TableOrderedItem{
                    node_id: item_id,
                    group_id: null,
                });
            }
            si += 1;
        }
        pass += 1;
    }

    const ord_count = ordered.len;

    // 3. Pre-scan upper bounds for rows, cells, and occupancy grid columns
    let est_rows: usize = 0;
    let est_cells: usize = 0;
    let est_cols_upper: usize = 0;
    let pre_i: usize = 0;
    while (pre_i < ord_count) {
        const item_id = ordered.items[pre_i].node_id;
        const grp_id = ordered.items[pre_i].group_id;
        const istyle = store.getStyle(item_id);
        if (istyle.display == .TableRow) {
            est_rows += 1;
            let row_span_sum: usize = 0;
            const r_len = store.nodes[item_id as usize].children_len;
            let ri: usize = 0;
            while (ri < r_len) {
                const rcid = store.nodes[item_id as usize].children[ri];
                const rcstyle = store.getStyle(rcid);
                if (rcstyle.display != .None && rcstyle.position != .Absolute) {
                    est_cells += 1;
                    row_span_sum += tblClampSpan(rcstyle.colspan);
                }
                ri += 1;
            }
            est_cols_upper += row_span_sum;
            pre_i += 1;
        } else if (istyle.display == .TableCell) {
            est_rows += 1;
            let row_span_sum: usize = 0;
            while (pre_i < ord_count) {
                if (!tblOptNodeEq(ordered.items[pre_i].group_id, grp_id)) {
                    break;
                }
                const st = store.getStyle(ordered.items[pre_i].node_id);
                if (st.display != .TableCell) {
                    break;
                }
                est_cells += 1;
                row_span_sum += tblClampSpan(st.colspan);
                pre_i += 1;
            }
            est_cols_upper += row_span_sum;
        } else {
            est_rows += 1;
            est_cells += 1;
            est_cols_upper += 1;
            pre_i += 1;
        }
    }

    const occ_rows: usize = if (est_rows > 0) est_rows else 1;
    const occ_cols: usize = if (est_cols_upper > 0) est_cols_upper else 1;
    const alloc_cells_cap: usize = if (est_cells > 0) est_cells else 1;

    let rows = ManagedVec<TableRowEntry>.init(store.allocator);
    rows.reserve(occ_rows) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let cells = ManagedVec<TableCellEntry>.init(store.allocator);
    cells.reserve(alloc_cells_cap) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let occupied = ManagedVec<bool>.init(store.allocator);
    occupied.reserve(occ_rows * occ_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    let occ_init: usize = 0;
    while (occ_init < occ_rows * occ_cols) {
        occupied.appendAssumeCapacity(false);
        occ_init += 1;
    }

    // 4. Populate rows & cells with colspan/rowspan occupancy grid
    let max_cols: usize = 0;
    let oi: usize = 0;
    while (oi < ord_count) {
        const item_id = ordered.items[oi].node_id;
        const grp_id = ordered.items[oi].group_id;
        const istyle = store.getStyle(item_id);

        if (istyle.display == .TableRow) {
            const r_idx = rows.len;
            rows.appendAssumeCapacity(TableRowEntry{ node_id: item_id, group_id: grp_id });

            let cur_col: usize = 0;
            const r_len = store.nodes[item_id as usize].children_len;
            let ri: usize = 0;
            while (ri < r_len) {
                const rcid = store.nodes[item_id as usize].children[ri];
                const rcstyle = store.getStyle(rcid);
                if (rcstyle.display == .None) {
                    if (input.run_mode == .PerformLayout) {
                        markHiddenSubtree(store, rcid);
                    }
                    ri += 1;
                    continue;
                }
                if (rcstyle.position == .Absolute) {
                    ri += 1;
                    continue;
                }

                while (cur_col < occ_cols && occupied.items[r_idx * occ_cols + cur_col]) {
                    cur_col += 1;
                }
                const cs = tblClampSpan(rcstyle.colspan);
                const rs = tblClampSpan(rcstyle.rowspan);
                if (cur_col < occ_cols && cells.len < alloc_cells_cap) {
                    cells.appendAssumeCapacity(TableCellEntry{
                        node_id: rcid,
                        row: r_idx,
                        col: cur_col,
                        rowspan: rs,
                        colspan: cs,
                    });

                    let dr: usize = 0;
                    while (dr < rs && r_idx + dr < occ_rows) {
                        let dc: usize = 0;
                        while (dc < cs && cur_col + dc < occ_cols) {
                            occupied.items[(r_idx + dr) * occ_cols + (cur_col + dc)] = true;
                            dc += 1;
                        }
                        dr += 1;
                    }
                    const end_col = cur_col + cs;
                    if (end_col > max_cols) {
                        max_cols = end_col;
                    }
                    cur_col += cs;
                }
                ri += 1;
            }
            oi += 1;
        } else if (istyle.display == .TableCell) {
            // Consecutive direct cells without a TableRow wrapper form an anonymous row
            const r_idx = rows.len;
            rows.appendAssumeCapacity(TableRowEntry{ node_id: null, group_id: grp_id });

            let cur_col: usize = 0;
            while (oi < ord_count) {
                if (!tblOptNodeEq(ordered.items[oi].group_id, grp_id)) {
                    break;
                }
                const cell_nid = ordered.items[oi].node_id;
                const cell_st = store.getStyle(cell_nid);
                if (cell_st.display != .TableCell) {
                    break;
                }

                while (cur_col < occ_cols && occupied.items[r_idx * occ_cols + cur_col]) {
                    cur_col += 1;
                }
                const cs = tblClampSpan(cell_st.colspan);
                const rs = tblClampSpan(cell_st.rowspan);
                if (cur_col < occ_cols && cells.len < alloc_cells_cap) {
                    cells.appendAssumeCapacity(TableCellEntry{
                        node_id: cell_nid,
                        row: r_idx,
                        col: cur_col,
                        rowspan: rs,
                        colspan: cs,
                    });

                    let dr: usize = 0;
                    while (dr < rs && r_idx + dr < occ_rows) {
                        let dc: usize = 0;
                        while (dc < cs && cur_col + dc < occ_cols) {
                            occupied.items[(r_idx + dr) * occ_cols + (cur_col + dc)] = true;
                            dc += 1;
                        }
                        dr += 1;
                    }
                    const end_col = cur_col + cs;
                    if (end_col > max_cols) {
                        max_cols = end_col;
                    }
                    cur_col += cs;
                }
                oi += 1;
            }
        } else {
            // Non-table direct child fallback -> anonymous row + single cell
            const r_idx = rows.len;
            rows.appendAssumeCapacity(TableRowEntry{ node_id: null, group_id: grp_id });

            let cur_col: usize = 0;
            while (cur_col < occ_cols && occupied.items[r_idx * occ_cols + cur_col]) {
                cur_col += 1;
            }
            if (cur_col < occ_cols && cells.len < alloc_cells_cap) {
                cells.appendAssumeCapacity(TableCellEntry{
                    node_id: item_id,
                    row: r_idx,
                    col: cur_col,
                    rowspan: 1,
                    colspan: 1,
                });
                occupied.items[r_idx * occ_cols + cur_col] = true;
                if (cur_col + 1 > max_cols) {
                    max_cols = cur_col + 1;
                }
            }
            oi += 1;
        }
    }

    const row_count = rows.len;
    const cell_count = cells.len;

    // Clamp rowspan to actual row_count
    let clamp_i: usize = 0;
    while (clamp_i < cell_count) {
        if (cells.items[clamp_i].row + cells.items[clamp_i].rowspan > row_count) {
            cells.items[clamp_i].rowspan = if (row_count > cells.items[clamp_i].row) (row_count - cells.items[clamp_i].row) else 1;
        }
        if (cells.items[clamp_i].rowspan == 0) {
            cells.items[clamp_i].rowspan = 1;
        }
        clamp_i += 1;
    }

    // 5. Measure captions min-content widths
    let max_cap_min_w: f32 = 0.0;
    let cap_i: usize = 0;
    while (cap_i < cap_count) {
        const cap_style = store.getStyle(captions.items[cap_i]);
        const cap_margin = resolveRectLpa(cap_style.margin, avail_w_opt);
        const cap_margin_w = cap_margin.left + cap_margin.right;
        const cap_in = LayoutInput{
            run_mode: .ComputeSize,
            known_width: null,
            known_height: null,
            parent_width: avail_w_opt,
            parent_height: known_h,
            avail_width: AvailableSpace.minContent(),
            avail_height: AvailableSpace.maxContent(),
        };
        const cap_out = compute_child(store, captions.items[cap_i], cap_in);
        max_cap_min_w = f32Max(max_cap_min_w, cap_out.size.width + cap_margin_w);
        cap_i += 1;
    }

    // 6. Compute column widths (Fixed vs Auto)
    const alloc_cols: usize = if (max_cols > 0) max_cols else 1;
    let col_min_w = ManagedVec<f32>.init(store.allocator);
    col_min_w.reserve(alloc_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    let col_max_w = ManagedVec<f32>.init(store.allocator);
    col_max_w.reserve(alloc_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    let col_w = ManagedVec<f32>.init(store.allocator);
    col_w.reserve(alloc_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    let col_fixed = ManagedVec<bool>.init(store.allocator);
    col_fixed.reserve(alloc_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    let col_has_explicit_w = ManagedVec<bool>.init(store.allocator);
    col_has_explicit_w.reserve(alloc_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);

    let col_init: usize = 0;
    while (col_init < alloc_cols) {
        col_min_w.appendAssumeCapacity(0.0);
        col_max_w.appendAssumeCapacity(0.0);
        col_w.appendAssumeCapacity(0.0);
        col_fixed.appendAssumeCapacity(false);
        col_has_explicit_w.appendAssumeCapacity(false);
        col_init += 1;
    }

    const total_h_spacing: f32 = if (max_cols > 0) (tblUsizeToF32(max_cols + 1) * h_spacing) else 0.0;
    let ref_inner_w: f32? = null;
    if (aw := avail_w_opt) {
        ref_inner_w = f32Max(0.0, aw - inset_w - total_h_spacing);
    }

    // Resolve explicit widths for each cell
    let cell_i: usize = 0;
    while (cell_i < cell_count) {
        const cstyle = store.getStyle(cells.items[cell_i].node_id);
        const cpad = resolveRectLp(cstyle.padding, ref_inner_w);
        const cbdr = resolveRectLp(cstyle.border, ref_inner_w);
        const cpb_w = rectHorizontalSum(cpad) + rectHorizontalSum(cbdr);
        const cmin = resolveNodeMinSize(cstyle, ref_inner_w, known_h, cpb_w, 0.0);
        const cmax = resolveNodeMaxSize(cstyle, ref_inner_w, known_h, cpb_w, 0.0);
        let ew = resolveDimBorderBox(cstyle.size.width, ref_inner_w, cpb_w, cstyle.box_sizing);
        if (v := ew) {
            ew = f32Max(cpb_w, f32Clamp(v, cmin.width, cmax.width));
        }
        cells.items[cell_i].explicit_w = ew;
        cell_i += 1;
    }

    let final_table_w: f32 = inset_w + total_h_spacing;

    if (is_fixed) {
        // TableLayout.Fixed: first-row explicit column widths + equal distribution for remaining columns
        cell_i = 0;
        while (cell_i < cell_count) {
            if (cells.items[cell_i].row == 0) {
                if (ew := cells.items[cell_i].explicit_w) {
                    const cs = cells.items[cell_i].colspan;
                    if (cs == 1 && cells.items[cell_i].col < max_cols) {
                        col_w.items[cells.items[cell_i].col] = f32Max(col_w.items[cells.items[cell_i].col], ew);
                        col_fixed.items[cells.items[cell_i].col] = true;
                    } else if (cs > 1) {
                        const span_sp = tblUsizeToF32(cs - 1) * h_spacing;
                        const each = f32Max(0.0, ew - span_sp) / tblUsizeToF32(cs);
                        let dc: usize = 0;
                        while (dc < cs && cells.items[cell_i].col + dc < max_cols) {
                            col_w.items[cells.items[cell_i].col + dc] = f32Max(col_w.items[cells.items[cell_i].col + dc], each);
                            col_fixed.items[cells.items[cell_i].col + dc] = true;
                            dc += 1;
                        }
                    }
                }
            }
            cell_i += 1;
        }

        let fixed_sum: f32 = 0.0;
        let auto_cols: usize = 0;
        let c_idx: usize = 0;
        while (c_idx < max_cols) {
            if (col_fixed.items[c_idx]) {
                fixed_sum += col_w.items[c_idx];
            } else {
                auto_cols += 1;
            }
            c_idx += 1;
        }

        // Fallback measurement for unfixed columns when table width is indefinite
        if (auto_cols > 0 && avail_w_opt == null) {
            cell_i = 0;
            while (cell_i < cell_count) {
                const c = cells.items[cell_i].col;
                if (cells.items[cell_i].colspan == 1 && c < max_cols && !col_fixed.items[c]) {
                    const m_in = LayoutInput{
                        run_mode: .ComputeSize,
                        known_width: null,
                        known_height: null,
                        parent_width: ref_inner_w,
                        parent_height: known_h,
                        avail_width: AvailableSpace.maxContent(),
                        avail_height: AvailableSpace.maxContent(),
                    };
                    const m_out = compute_child(store, cells.items[cell_i].node_id, m_in);
                    col_w.items[c] = f32Max(col_w.items[c], m_out.size.width);
                }
                cell_i += 1;
            }
        }

        let sum_cols: f32 = 0.0;
        c_idx = 0;
        while (c_idx < max_cols) {
            sum_cols += col_w.items[c_idx];
            c_idx += 1;
        }

        if (kw := known_w) {
            final_table_w = f32Max(kw, f32Max(inset_w + total_h_spacing, max_cap_min_w));
        } else if (aw := avail_w_opt) {
            final_table_w = f32Max(f32Max(sum_cols + total_h_spacing + inset_w, max_cap_min_w), aw);
        } else {
            final_table_w = f32Max(sum_cols + total_h_spacing + inset_w, max_cap_min_w);
        }
        final_table_w = f32Max(inset_w, f32Clamp(final_table_w, min_s.width, max_s.width));

        if (max_cols > 0) {
            const target_cols_sum = f32Max(0.0, final_table_w - inset_w - total_h_spacing);
            if (auto_cols > 0 && avail_w_opt != null) {
                const rem = f32Max(0.0, target_cols_sum - fixed_sum);
                const each_auto = rem / tblUsizeToF32(auto_cols);
                c_idx = 0;
                while (c_idx < max_cols) {
                    if (!col_fixed.items[c_idx]) {
                        col_w.items[c_idx] = each_auto;
                    }
                    c_idx += 1;
                }
                sum_cols = fixed_sum + rem;
            }

            if (sum_cols <= 0.0) {
                const each_w = target_cols_sum / tblUsizeToF32(max_cols);
                c_idx = 0;
                while (c_idx < max_cols) {
                    col_w.items[c_idx] = each_w;
                    c_idx += 1;
                }
            } else if (target_cols_sum > sum_cols) {
                const extra_each = (target_cols_sum - sum_cols) / tblUsizeToF32(max_cols);
                c_idx = 0;
                while (c_idx < max_cols) {
                    col_w.items[c_idx] += extra_each;
                    c_idx += 1;
                }
            } else if (target_cols_sum < sum_cols) {
                const scale = target_cols_sum / sum_cols;
                c_idx = 0;
                while (c_idx < max_cols) {
                    col_w.items[c_idx] *= scale;
                    c_idx += 1;
                }
            }
        }
    } else {
        // TableLayout.Auto: measure min/max content widths + explicit widths + colspan distribution
        cell_i = 0;
        while (cell_i < cell_count) {
            const min_in = LayoutInput{
                run_mode: .ComputeSize,
                known_width: null,
                known_height: null,
                parent_width: ref_inner_w,
                parent_height: known_h,
                avail_width: AvailableSpace.minContent(),
                avail_height: AvailableSpace.maxContent(),
            };
            const max_in = LayoutInput{
                run_mode: .ComputeSize,
                known_width: null,
                known_height: null,
                parent_width: ref_inner_w,
                parent_height: known_h,
                avail_width: AvailableSpace.maxContent(),
                avail_height: AvailableSpace.maxContent(),
            };
            const min_out = compute_child(store, cells.items[cell_i].node_id, min_in);
            const max_out = compute_child(store, cells.items[cell_i].node_id, max_in);

            let c_min = min_out.size.width;
            let c_max = f32Max(c_min, max_out.size.width);
            if (ew := cells.items[cell_i].explicit_w) {
                c_max = f32Max(c_min, ew);
                c_min = f32Max(c_min, f32Min(ew, c_max));
                if (cells.items[cell_i].colspan == 1 && cells.items[cell_i].col < max_cols) {
                    col_has_explicit_w.items[cells.items[cell_i].col] = true;
                }
            }
            cells.items[cell_i].min_w = c_min;
            cells.items[cell_i].max_w = c_max;

            if (cells.items[cell_i].colspan == 1 && cells.items[cell_i].col < max_cols) {
                col_min_w.items[cells.items[cell_i].col] = f32Max(col_min_w.items[cells.items[cell_i].col], c_min);
                col_max_w.items[cells.items[cell_i].col] = f32Max(col_max_w.items[cells.items[cell_i].col], c_max);
            }
            cell_i += 1;
        }

        // Distribute colspan > 1 min/max widths across spanned columns
        cell_i = 0;
        while (cell_i < cell_count) {
            const cs = cells.items[cell_i].colspan;
            if (cs > 1) {
                const span_sp = tblUsizeToF32(cs - 1) * h_spacing;
                let cur_min_sum: f32 = span_sp;
                let cur_max_sum: f32 = span_sp;
                let dc: usize = 0;
                while (dc < cs && cells.items[cell_i].col + dc < max_cols) {
                    cur_min_sum += col_min_w.items[cells.items[cell_i].col + dc];
                    cur_max_sum += col_max_w.items[cells.items[cell_i].col + dc];
                    dc += 1;
                }
                if (cells.items[cell_i].min_w > cur_min_sum) {
                    const add_min = (cells.items[cell_i].min_w - cur_min_sum) / tblUsizeToF32(cs);
                    dc = 0;
                    while (dc < cs && cells.items[cell_i].col + dc < max_cols) {
                        col_min_w.items[cells.items[cell_i].col + dc] += add_min;
                        dc += 1;
                    }
                }
                if (cells.items[cell_i].max_w > cur_max_sum) {
                    const add_max = (cells.items[cell_i].max_w - cur_max_sum) / tblUsizeToF32(cs);
                    dc = 0;
                    while (dc < cs && cells.items[cell_i].col + dc < max_cols) {
                        col_max_w.items[cells.items[cell_i].col + dc] += add_max;
                        dc += 1;
                    }
                }
            }
            cell_i += 1;
        }

        let sum_min_w: f32 = 0.0;
        let sum_max_w: f32 = 0.0;
        let c_idx: usize = 0;
        while (c_idx < max_cols) {
            if (col_max_w.items[c_idx] < col_min_w.items[c_idx]) {
                col_max_w.items[c_idx] = col_min_w.items[c_idx];
            }
            sum_min_w += col_min_w.items[c_idx];
            sum_max_w += col_max_w.items[c_idx];
            c_idx += 1;
        }

        const natural_min_w = f32Max(sum_min_w + total_h_spacing + inset_w, max_cap_min_w);
        const natural_max_w = f32Max(sum_max_w + total_h_spacing + inset_w, max_cap_min_w);

        if (kw := known_w) {
            final_table_w = f32Max(kw, natural_min_w);
        } else if (input.avail_width.isMinContent()) {
            final_table_w = natural_min_w;
        } else if (input.avail_width.isMaxContent()) {
            final_table_w = natural_max_w;
        } else if (aw := avail_w_opt) {
            final_table_w = f32Max(natural_min_w, f32Min(natural_max_w, aw));
        } else {
            final_table_w = natural_max_w;
        }
        final_table_w = f32Max(inset_w, f32Clamp(final_table_w, min_s.width, max_s.width));

        if (max_cols > 0) {
            const target_cols_sum = f32Max(0.0, final_table_w - inset_w - total_h_spacing);
            if (target_cols_sum <= sum_min_w) {
                c_idx = 0;
                while (c_idx < max_cols) {
                    col_w.items[c_idx] = col_min_w.items[c_idx];
                    c_idx += 1;
                }
            } else if (target_cols_sum < sum_max_w && sum_max_w > sum_min_w) {
                const ratio = (target_cols_sum - sum_min_w) / (sum_max_w - sum_min_w);
                c_idx = 0;
                while (c_idx < max_cols) {
                    col_w.items[c_idx] = col_min_w.items[c_idx] + (col_max_w.items[c_idx] - col_min_w.items[c_idx]) * ratio;
                    c_idx += 1;
                }
            } else if (sum_max_w <= 0.0) {
                const each_w = target_cols_sum / tblUsizeToF32(max_cols);
                c_idx = 0;
                while (c_idx < max_cols) {
                    col_w.items[c_idx] = each_w;
                    c_idx += 1;
                }
            } else {
                const extra_w = target_cols_sum - sum_max_w;
                let auto_col_count: usize = 0;
                c_idx = 0;
                while (c_idx < max_cols) {
                    if (!col_has_explicit_w.items[c_idx]) {
                        auto_col_count += 1;
                    }
                    c_idx += 1;
                }
                if (auto_col_count > 0) {
                    const extra_each = extra_w / tblUsizeToF32(auto_col_count);
                    c_idx = 0;
                    while (c_idx < max_cols) {
                        col_w.items[c_idx] = col_max_w.items[c_idx] + (if (!col_has_explicit_w.items[c_idx]) extra_each else 0.0);
                        c_idx += 1;
                    }
                } else {
                    const extra_each = extra_w / tblUsizeToF32(max_cols);
                    c_idx = 0;
                    while (c_idx < max_cols) {
                        col_w.items[c_idx] = col_max_w.items[c_idx] + extra_each;
                        c_idx += 1;
                    }
                }
            }
        }
    }

    // 7. Compute column X offsets (table coordinate space; RTL reverses column order)
    let col_x = ManagedVec<f32>.init(store.allocator);
    col_x.reserve(alloc_cols) catch return LayoutOutput.fromSize(inset_w, inset_h);
    if (max_cols > 0) {
        if (!is_rtl) {
            let cx: f32 = eff_left + h_spacing;
            let c_idx: usize = 0;
            while (c_idx < max_cols) {
                col_x.appendAssumeCapacity(cx);
                cx += col_w.items[c_idx] + h_spacing;
                c_idx += 1;
            }
        } else {
            let cx: f32 = f32Max(eff_left, final_table_w - eff_right - scrollbar.width - h_spacing);
            let c_idx: usize = 0;
            while (c_idx < max_cols) {
                cx -= col_w.items[c_idx];
                col_x.appendAssumeCapacity(cx);
                cx -= h_spacing;
                c_idx += 1;
            }
        }
    }

    // 8. Lay out / measure top captions stacked above the table grid, and pre-measure bottom captions
    let top_captions_h: f32 = 0.0;
    let bottom_captions_h: f32 = 0.0;
    cap_i = 0;
    while (cap_i < cap_count) {
        const cap_id = captions.items[cap_i];
        const cap_style = store.getStyle(cap_id);
        const cap_margin = resolveRectLpa(cap_style.margin, final_table_w);
        const cap_avail_w = f32Max(0.0, final_table_w - cap_margin.left - cap_margin.right);
        const is_bottom = cap_style.caption_side == .Bottom;
        const cap_in = LayoutInput{
            run_mode: if (!is_bottom) input.run_mode else .ComputeSize,
            known_width: cap_avail_w,
            known_height: null,
            parent_width: final_table_w,
            parent_height: known_h,
            avail_width: AvailableSpace.definite(cap_avail_w),
            avail_height: AvailableSpace.maxContent(),
        };
        const cap_out = compute_child(store, cap_id, cap_in);
        const cap_total_h = cap_margin.top + cap_out.size.height + cap_margin.bottom;
        if (!is_bottom) {
            if (input.run_mode == .PerformLayout) {
                store.setLocation(cap_id, cap_margin.left, top_captions_h + cap_margin.top);
            }
            top_captions_h += cap_total_h;
        } else {
            bottom_captions_h += cap_total_h;
        }
        cap_i += 1;
    }

    // 9. Measure cell heights at final column widths & resolve row heights (including rowspan)
    const alloc_rows: usize = if (row_count > 0) row_count else 1;
    let row_h = ManagedVec<f32>.init(store.allocator);
    row_h.reserve(alloc_rows) catch return LayoutOutput.fromSize(final_table_w, inset_h);
    let row_has_explicit_h = ManagedVec<bool>.init(store.allocator);
    row_has_explicit_h.reserve(alloc_rows) catch return LayoutOutput.fromSize(final_table_w, inset_h);
    let r_idx: usize = 0;
    while (r_idx < alloc_rows) {
        row_h.appendAssumeCapacity(0.0);
        row_has_explicit_h.appendAssumeCapacity(false);
        r_idx += 1;
    }

    // Seed explicit TableRow heights if specified
    r_idx = 0;
    while (r_idx < row_count) {
        if (rid := rows.items[r_idx].node_id) {
            const rstyle = store.getStyle(rid);
            const rpad = resolveRectLp(rstyle.padding, final_table_w);
            const rbdr = resolveRectLp(rstyle.border, final_table_w);
            const rpb_h = rectVerticalSum(rpad) + rectVerticalSum(rbdr);
            if (rh := resolveDimBorderBox(rstyle.size.height, known_h, rpb_h, rstyle.box_sizing)) {
                row_h.items[r_idx] = f32Max(row_h.items[r_idx], rh);
                row_has_explicit_h.items[r_idx] = true;
            }
        }
        r_idx += 1;
    }

    cell_i = 0;
    while (cell_i < cell_count) {
        let cell_w: f32 = 0.0;
        let dc: usize = 0;
        while (dc < cells.items[cell_i].colspan && cells.items[cell_i].col + dc < max_cols) {
            cell_w += col_w.items[cells.items[cell_i].col + dc];
            dc += 1;
        }
        if (cells.items[cell_i].colspan > 1) {
            cell_w += tblUsizeToF32(cells.items[cell_i].colspan - 1) * h_spacing;
        }

        const c_in = LayoutInput{
            run_mode: .ComputeSize,
            known_width: cell_w,
            known_height: null,
            parent_width: final_table_w,
            parent_height: known_h,
            avail_width: AvailableSpace.definite(cell_w),
            avail_height: AvailableSpace.maxContent(),
        };
        const c_out = compute_child(store, cells.items[cell_i].node_id, c_in);
        cells.items[cell_i].measured_h = c_out.size.height;

        if (cells.items[cell_i].rowspan == 1 && cells.items[cell_i].row < row_count) {
            row_h.items[cells.items[cell_i].row] = f32Max(row_h.items[cells.items[cell_i].row], cells.items[cell_i].measured_h);
            const cstyle_h = store.getStyle(cells.items[cell_i].node_id).size.height;
            if (cstyle_h.isLength() || cstyle_h.isPercent()) {
                row_has_explicit_h.items[cells.items[cell_i].row] = true;
            }
        }
        cell_i += 1;
    }

    // Distribute rowspan > 1 heights across spanned rows
    cell_i = 0;
    while (cell_i < cell_count) {
        const rs = cells.items[cell_i].rowspan;
        if (rs > 1) {
            let cur_span_h: f32 = tblUsizeToF32(rs - 1) * v_spacing;
            let dr: usize = 0;
            while (dr < rs && cells.items[cell_i].row + dr < row_count) {
                cur_span_h += row_h.items[cells.items[cell_i].row + dr];
                dr += 1;
            }
            if (cells.items[cell_i].measured_h > cur_span_h) {
                const last_r = cells.items[cell_i].row + rs - 1;
                if (last_r < row_count) {
                    row_h.items[last_r] += cells.items[cell_i].measured_h - cur_span_h;
                }
            }
        }
        cell_i += 1;
    }

    // Distribute explicit table height across rows if table height exceeds natural grid height
    const total_v_spacing: f32 = if (row_count > 0) (tblUsizeToF32(row_count + 1) * v_spacing) else 0.0;
    let sum_rows_h: f32 = 0.0;
    r_idx = 0;
    while (r_idx < row_count) {
        sum_rows_h += row_h.items[r_idx];
        r_idx += 1;
    }

    if (kh := known_h) {
        if (row_count > 0) {
            const target_grid_inner_h = f32Max(0.0, kh - top_captions_h - bottom_captions_h - inset_h);
            const cur_grid_inner_h = sum_rows_h + total_v_spacing;
            if (target_grid_inner_h > cur_grid_inner_h) {
                const extra_h = target_grid_inner_h - cur_grid_inner_h;
                let auto_row_count: usize = 0;
                r_idx = 0;
                while (r_idx < row_count) {
                    if (!row_has_explicit_h.items[r_idx]) {
                        auto_row_count += 1;
                    }
                    r_idx += 1;
                }
                if (auto_row_count > 0) {
                    const add_each = extra_h / tblUsizeToF32(auto_row_count);
                    r_idx = 0;
                    while (r_idx < row_count) {
                        if (!row_has_explicit_h.items[r_idx]) {
                            row_h.items[r_idx] += add_each;
                        }
                        r_idx += 1;
                    }
                } else {
                    const add_each = extra_h / tblUsizeToF32(row_count);
                    r_idx = 0;
                    while (r_idx < row_count) {
                        row_h.items[r_idx] += add_each;
                        r_idx += 1;
                    }
                }
                sum_rows_h += extra_h;
            }
        }
    }

    const grid_total_h: f32 = (if (row_count > 0) (sum_rows_h + total_v_spacing) else 0.0) + inset_h;
    let final_table_h: f32 = top_captions_h + grid_total_h + bottom_captions_h;
    if (kh := known_h) {
        final_table_h = f32Max(final_table_h, kh);
    }
    final_table_h = f32Max(inset_h, f32Clamp(final_table_h, min_s.height, max_s.height));

    if (input.run_mode == .ComputeSize) {
        return LayoutOutput.fromSize(final_table_w, final_table_h);
    }

    // 10. PerformLayout: compute row Y positions, group bounds, and lay out rows & cells
    let row_y = ManagedVec<f32>.init(store.allocator);
    row_y.reserve(alloc_rows) catch return LayoutOutput.fromSize(final_table_w, final_table_h);

    let ry_cur: f32 = top_captions_h + eff_top + v_spacing;
    r_idx = 0;
    while (r_idx < row_count) {
        row_y.appendAssumeCapacity(ry_cur);
        if (gid := rows.items[r_idx].group_id) {
            if (g_idx := tblFindGroupIndex(group_bounds.asSlice(), group_count, gid)) {
                const r_bottom = ry_cur + row_h.items[r_idx];
                if (!group_bounds.items[g_idx].has_rows) {
                    group_bounds.items[g_idx].min_y = ry_cur;
                    group_bounds.items[g_idx].max_y = r_bottom;
                    group_bounds.items[g_idx].has_rows = true;
                } else {
                    group_bounds.items[g_idx].min_y = f32Min(group_bounds.items[g_idx].min_y, ry_cur);
                    group_bounds.items[g_idx].max_y = f32Max(group_bounds.items[g_idx].max_y, r_bottom);
                }
            }
        }
        ry_cur += row_h.items[r_idx] + v_spacing;
        r_idx += 1;
    }

    const grid_inner_w = f32Max(0.0, final_table_w - inset_w);

    // Set Layout for row group containers (thead / tbody / tfoot)
    let g_i: usize = 0;
    while (g_i < group_count) {
        const gb = group_bounds.items[g_i];
        let glay = Layout.zero();
        const gy = if (gb.has_rows) gb.min_y else (top_captions_h + eff_top);
        const gh = if (gb.has_rows) f32Max(0.0, gb.max_y - gb.min_y) else 0.0;
        glay.location = Point<f32>{ x: eff_left, y: gy };
        glay.size = Size<f32>{ width: grid_inner_w, height: gh };
        glay.content_size = Size<f32>{ width: grid_inner_w, height: gh };
        store.setLayout(gb.group_id, glay);
        g_i += 1;
    }

    // Set Layout for explicit TableRow containers (coordinates relative to parent group or table)
    r_idx = 0;
    while (r_idx < row_count) {
        if (rid := rows.items[r_idx].node_id) {
            let rx: f32 = eff_left;
            let ry: f32 = row_y.items[r_idx];
            if (gid := rows.items[r_idx].group_id) {
                rx = 0.0;
                if (g_idx := tblFindGroupIndex(group_bounds.asSlice(), group_count, gid)) {
                    ry = row_y.items[r_idx] - group_bounds.items[g_idx].min_y;
                }
            }
            let rlay = Layout.zero();
            rlay.location = Point<f32>{ x: rx, y: ry };
            rlay.size = Size<f32>{ width: grid_inner_w, height: row_h.items[r_idx] };
            rlay.content_size = Size<f32>{ width: grid_inner_w, height: row_h.items[r_idx] };
            store.setLayout(rid, rlay);
        }
        r_idx += 1;
    }

    // PerformLayout for each cell and set its location relative to its direct parent (row, group, or table)
    cell_i = 0;
    while (cell_i < cell_count) {
        const cell = cells.items[cell_i];
        let cell_w: f32 = 0.0;
        let dc: usize = 0;
        while (dc < cell.colspan && cell.col + dc < max_cols) {
            cell_w += col_w.items[cell.col + dc];
            dc += 1;
        }
        if (cell.colspan > 1) {
            cell_w += tblUsizeToF32(cell.colspan - 1) * h_spacing;
        }

        let cell_h: f32 = 0.0;
        let dr: usize = 0;
        while (dr < cell.rowspan && cell.row + dr < row_count) {
            cell_h += row_h.items[cell.row + dr];
            dr += 1;
        }
        if (cell.rowspan > 1) {
            cell_h += tblUsizeToF32(cell.rowspan - 1) * v_spacing;
        }

        const c_in = LayoutInput{
            run_mode: .PerformLayout,
            known_width: cell_w,
            known_height: cell_h,
            parent_width: final_table_w,
            parent_height: final_table_h,
            avail_width: AvailableSpace.definite(cell_w),
            avail_height: AvailableSpace.definite(cell_h),
        };
        * = compute_child(store, cell.node_id, c_in);

        let cell_table_x: f32 = eff_left;
        if (max_cols > 0) {
            if (!is_rtl) {
                if (cell.col < max_cols) {
                    cell_table_x = col_x.items[cell.col];
                }
            } else {
                const right_col = if (cell.col + cell.colspan - 1 < max_cols) (cell.col + cell.colspan - 1) else (max_cols - 1);
                cell_table_x = col_x.items[right_col];
            }
        }
        const cell_table_y: f32 = if (cell.row < row_count) row_y.items[cell.row] else (top_captions_h + eff_top);

        let rel_x: f32 = cell_table_x;
        let rel_y: f32 = cell_table_y;
        if (cell.row < row_count) {
            if (rows.items[cell.row].node_id != null) {
                // Direct parent is TableRow at (eff_left, row_y[row])
                rel_x = cell_table_x - eff_left;
                rel_y = 0.0;
            } else if (gid := rows.items[cell.row].group_id) {
                // Direct parent is row group at (eff_left, group.min_y)
                rel_x = cell_table_x - eff_left;
                if (g_idx := tblFindGroupIndex(group_bounds.asSlice(), group_count, gid)) {
                    rel_y = cell_table_y - group_bounds.items[g_idx].min_y;
                }
            }
        }
        store.setLocation(cell.node_id, rel_x, rel_y);
        cell_i += 1;
    }

    // Lay out bottom captions below the table grid
    if (cap_count > 0) {
        let bot_y: f32 = top_captions_h + grid_total_h;
        cap_i = 0;
        while (cap_i < cap_count) {
            const cap_id = captions.items[cap_i];
            const cap_style = store.getStyle(cap_id);
            if (cap_style.caption_side == .Bottom) {
                const cap_margin = resolveRectLpa(cap_style.margin, final_table_w);
                const cap_avail_w = f32Max(0.0, final_table_w - cap_margin.left - cap_margin.right);
                const cap_in = LayoutInput{
                    run_mode: .PerformLayout,
                    known_width: cap_avail_w,
                    known_height: null,
                    parent_width: final_table_w,
                    parent_height: known_h,
                    avail_width: AvailableSpace.definite(cap_avail_w),
                    avail_height: AvailableSpace.maxContent(),
                };
                const cap_out = compute_child(store, cap_id, cap_in);
                store.setLocation(cap_id, cap_margin.left, bot_y + cap_margin.top);
                bot_y += cap_margin.top + cap_out.size.height + cap_margin.bottom;
            }
            cap_i += 1;
        }
    }

    let lay = Layout.zero();
    lay.size = Size<f32>{ width: final_table_w, height: final_table_h };
    lay.content_size = Size<f32>{ width: final_table_w, height: final_table_h };
    lay.scrollbar_size = scrollbar;
    lay.padding = padding;
    lay.border = border;
    lay.margin = margin;
    store.setLayout(node_id, lay);

    layoutAbsoluteChildren(store, node_id, lay.size, border, compute_child);

    return LayoutOutput.fromSize(final_table_w, final_table_h);
}
