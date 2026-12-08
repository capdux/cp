const std = @import("std");
import { Align, BoxSizing, Direction, Display, Edge, FlexDirection, Gutter, Justify, MeasureMode, PositionType, Unit, Wrap, Value } from "./enums.cp";
import { Node, ComputedLayout } from "./node.cp";

fn resolveEdgeValue(vals: *const [9]Value, edge: usize, dir: Direction, owner: f32): f32 {
    const rtl = dir == Direction.RTL;
    const li: usize = if (edge == 0) (if (rtl) @intFromEnum(Edge.End) else @intFromEnum(Edge.Start)) else if (edge == 2) (if (rtl) @intFromEnum(Edge.Start) else @intFromEnum(Edge.End)) else 99;
    if (li < 9) { if (v := vals[li].resolve(owner)) return v; }
    if (v := vals[edge].resolve(owner)) return v;
    const ax: usize = if (edge == 0 or edge == 2) @intFromEnum(Edge.Horizontal) else @intFromEnum(Edge.Vertical);
    if (v := vals[ax].resolve(owner)) return v;
    return vals[@intFromEnum(Edge.All)].resolve(owner) orelse 0.0;
}

fn resolveBorderEdge(vals: *const [9]f32, edge: usize, dir: Direction): f32 {
    const rtl = dir == Direction.RTL;
    const li: usize = if (edge == 0) (if (rtl) @intFromEnum(Edge.End) else @intFromEnum(Edge.Start)) else if (edge == 2) (if (rtl) @intFromEnum(Edge.Start) else @intFromEnum(Edge.End)) else 99;
    if (li < 9 and !std.math.isNan(vals[li])) return @max(0.0, vals[li]);
    if (!std.math.isNan(vals[edge])) return @max(0.0, vals[edge]);
    const ax: usize = if (edge == 0 or edge == 2) @intFromEnum(Edge.Horizontal) else @intFromEnum(Edge.Vertical);
    if (!std.math.isNan(vals[ax])) return @max(0.0, vals[ax]);
    return if (!std.math.isNan(vals[@intFromEnum(Edge.All)])) @max(0.0, vals[@intFromEnum(Edge.All)]) else 0.0;
}

fn resolveGap(node: *const Node, is_row: bool, ow_m: f32, ow_c: f32): [2]f32 {
    const mg = (if (is_row) node.style.gap[@intFromEnum(Gutter.Column)] else node.style.gap[@intFromEnum(Gutter.Row)]).resolve(ow_m) orelse node.style.gap[@intFromEnum(Gutter.All)].resolve(ow_m) orelse 0.0;
    const cg = (if (is_row) node.style.gap[@intFromEnum(Gutter.Row)] else node.style.gap[@intFromEnum(Gutter.Column)]).resolve(ow_c) orelse node.style.gap[@intFromEnum(Gutter.All)].resolve(ow_c) orelse 0.0;
    const res: [2]f32 = [@max(0.0, mg), @max(0.0, cg)];
    return res;
}

fn clampDim(val: f32, min_v: Value, max_v: Value, owner: f32): f32 {
    let out = val;
    if (mx := max_v.resolve(owner)) { if (out > mx) out = mx; }
    if (mn := min_v.resolve(owner)) { if (out < mn) out = mn; }
    return @max(0.0, out);
}

fn roundToGrid(v: f32, scale: f32): f32 {
    return if (scale <= 0.0 or std.math.isNan(v)) v else @round(v * scale) / scale;
}

fn zeroSubtree(node: *Node) {
    node.layout = ComputedLayout{};
    node.dirty = false;
    node.has_new_layout = true;
    for (ch of node.children.items) zeroSubtree(ch);
}

pub fn computeRootLayout(root: *Node, avail_w: f32?, avail_h: f32?, root_dir: Direction) {
    const dir = if (root_dir == Direction.Inherit) Direction.LTR else root_dir;
    layoutNode(root, avail_w orelse std.math.nan(f32), avail_h orelse std.math.nan(f32), dir, true);
    const scale: f32 = if (root.config != null) root.config.?.point_scale_factor else 1.0;
    if (scale > 0.0) roundLayoutRecursive(root, scale);
}

fn roundLayoutRecursive(node: *Node, scale: f32) {
    node.layout.left = roundToGrid(node.layout.left, scale);
    node.layout.top = roundToGrid(node.layout.top, scale);
    node.layout.right = roundToGrid(node.layout.right, scale);
    node.layout.bottom = roundToGrid(node.layout.bottom, scale);
    node.layout.width = roundToGrid(node.layout.width, scale);
    node.layout.height = roundToGrid(node.layout.height, scale);
    for (ch of node.children.items) roundLayoutRecursive(ch, scale);
}

fn layoutNode(node: *Node, owner_w: f32, owner_h: f32, inherited_dir: Direction, is_root: bool) {
    if (node.style.display == Display.None) { zeroSubtree(node); return; }
    const dir = if (node.style.direction == Direction.Inherit) inherited_dir else node.style.direction;
    node.layout.direction = dir;
    const oe = if (std.math.isNan(owner_w)) 0.0 else owner_w;
    let ei: usize = 0;
    while (ei < 4) {
        node.layout.margin[ei] = resolveEdgeValue(&node.style.margin, ei, dir, oe);
        node.layout.padding[ei] = @max(0.0, resolveEdgeValue(&node.style.padding, ei, dir, oe));
        node.layout.border[ei] = resolveBorderEdge(&node.style.border, ei, dir);
        ei += 1;
    }
    const pad_h = node.layout.padding[0] + node.layout.padding[2] + node.layout.border[0] + node.layout.border[2];
    const pad_v = node.layout.padding[1] + node.layout.padding[3] + node.layout.border[1] + node.layout.border[3];

    let width_opt = node.style.width.resolve(owner_w);
    let height_opt = node.style.height.resolve(owner_h);
    if (node.style.box_sizing == BoxSizing.ContentBox) {
        if (w := width_opt) width_opt = w + pad_h;
        if (h := height_opt) height_opt = h + pad_v;
    }
    if (is_root) {
        if (width_opt == null and !std.math.isNan(owner_w)) width_opt = @max(0.0, owner_w - node.layout.margin[0] - node.layout.margin[2]);
        if (height_opt == null and !std.math.isNan(owner_h)) height_opt = @max(0.0, owner_h - node.layout.margin[1] - node.layout.margin[3]);
    }
    if (!std.math.isNan(node.style.aspect_ratio) and node.style.aspect_ratio > 0.0) {
        if (width_opt != null and height_opt == null) height_opt = width_opt.? / node.style.aspect_ratio
        else if (height_opt != null and width_opt == null) width_opt = height_opt.? * node.style.aspect_ratio;
    }
    if (mf := node.measure_func) {
        const mw = width_opt orelse (if (!std.math.isNan(owner_w)) owner_w else std.math.nan(f32));
        const mh = height_opt orelse (if (!std.math.isNan(owner_h)) owner_h else std.math.nan(f32));
        const wm = if (width_opt != null) MeasureMode.Exactly else if (!std.math.isNan(owner_w)) MeasureMode.AtMost else MeasureMode.Undefined;
        const hm = if (height_opt != null) MeasureMode.Exactly else if (!std.math.isNan(owner_h)) MeasureMode.AtMost else MeasureMode.Undefined;
        const sz = mf(mw, wm, mh, hm);
        node.layout.width = @max(clampDim(width_opt orelse (sz.width + pad_h), node.style.min_width, node.style.max_width, owner_w), pad_h);
        node.layout.height = @max(clampDim(height_opt orelse (sz.height + pad_v), node.style.min_height, node.style.max_height, owner_h), pad_v);
        node.dirty = false;
        node.has_new_layout = true;
        return;
    }

    const is_row = node.style.flex_direction == FlexDirection.Row or node.style.flex_direction == FlexDirection.RowReverse;
    const is_rev = node.style.flex_direction == FlexDirection.RowReverse or node.style.flex_direction == FlexDirection.ColumnReverse;
    const inner_w = if (width_opt != null) @max(0.0, width_opt.? - pad_h) else std.math.nan(f32);
    const inner_h = if (height_opt != null) @max(0.0, height_opt.? - pad_v) else std.math.nan(f32);
    const avail_main = if (is_row) inner_w else inner_h;
    const avail_cross = if (is_row) inner_h else inner_w;
    const gaps = resolveGap(node, is_row, avail_main, avail_cross);
    const main_gap = gaps[0];
    const cross_gap = gaps[1];

    let flow_idx = std.ArrayListUnmanaged(usize).empty;
    defer flow_idx.deinit(node.allocator);
    let base_m = std.ArrayListUnmanaged(f32).empty;
    defer base_m.deinit(node.allocator);
    let base_c = std.ArrayListUnmanaged(f32).empty;
    defer base_c.deinit(node.allocator);

    let idx: usize = 0;
    while (idx < node.children.items.len) {
        const ch = node.children.items[idx];
        if (ch.style.display == Display.None) { zeroSubtree(ch); idx += 1; continue; }
        if (ch.style.position_type == PositionType.Absolute) { idx += 1; continue; }
        layoutNode(ch, inner_w, inner_h, dir, false);
        const cm = ch.style.flex_basis.resolve(avail_main) orelse (if (is_row) ch.layout.width else ch.layout.height);
        flow_idx.append(node.allocator, idx) catch {};
        base_m.append(node.allocator, cm) catch {};
        base_c.append(node.allocator, if (is_row) ch.layout.height else ch.layout.width) catch {};
        idx += 1;
    }

    const can_wrap = node.style.flex_wrap != Wrap.NoWrap and !std.math.isNan(avail_main);
    let l_start = std.ArrayListUnmanaged(usize).empty;
    defer l_start.deinit(node.allocator);
    let l_end = std.ArrayListUnmanaged(usize).empty;
    defer l_end.deinit(node.allocator);
    let l_cross = std.ArrayListUnmanaged(f32).empty;
    defer l_cross.deinit(node.allocator);

    let i: usize = 0;
    while (i < flow_idx.items.len) {
        const start = i;
        let lm: f32 = 0.0;
        let mc: f32 = 0.0;
        while (i < flow_idx.items.len) {
            const ch = node.children.items[flow_idx.items[i]];
            const mm = if (is_row) (ch.layout.margin[0] + ch.layout.margin[2]) else (ch.layout.margin[1] + ch.layout.margin[3]);
            const cm = if (is_row) (ch.layout.margin[1] + ch.layout.margin[3]) else (ch.layout.margin[0] + ch.layout.margin[2]);
            const ga: f32 = if (i > start) main_gap else 0.0;
            if (can_wrap and i > start and lm + ga + base_m.items[i] + mm > avail_main + 0.001) break;
            lm += ga + base_m.items[i] + mm;
            mc = @max(mc, base_c.items[i] + cm);
            i += 1;
        }
        l_start.append(node.allocator, start) catch {};
        l_end.append(node.allocator, i) catch {};
        l_cross.append(node.allocator, mc) catch {};
    }

    let max_lm: f32 = 0.0;
    let tot_c: f32 = 0.0;
    let li0: usize = 0;
    while (li0 < l_start.items.len) {
        const s = l_start.items[li0];
        const e = l_end.items[li0];
        let lm: f32 = 0.0;
        let k: usize = s;
        while (k < e) {
            const ch = node.children.items[flow_idx.items[k]];
            const mm = if (is_row) (ch.layout.margin[0] + ch.layout.margin[2]) else (ch.layout.margin[1] + ch.layout.margin[3]);
            lm += base_m.items[k] + mm + (if (k > s) main_gap else 0.0);
            k += 1;
        }
        max_lm = @max(max_lm, lm);
        tot_c += l_cross.items[li0] + (if (li0 > 0) cross_gap else 0.0);
        li0 += 1;
    }

    node.layout.width = @max(clampDim(width_opt orelse ((if (is_row) max_lm else tot_c) + pad_h), node.style.min_width, node.style.max_width, owner_w), pad_h);
    node.layout.height = @max(clampDim(height_opt orelse ((if (is_row) tot_c else max_lm) + pad_v), node.style.min_height, node.style.max_height, owner_h), pad_v);
    const cont_m = @max(0.0, if (is_row) node.layout.width - pad_h else node.layout.height - pad_v);
    const cont_c = @max(0.0, if (is_row) node.layout.height - pad_v else node.layout.width - pad_h);
    const mp_s = if (is_row) (node.layout.padding[0] + node.layout.border[0]) else (node.layout.padding[1] + node.layout.border[1]);
    const cp_s = if (is_row) (node.layout.padding[1] + node.layout.border[1]) else (node.layout.padding[0] + node.layout.border[0]);

    const nlines = l_start.items.len;
    if (nlines == 1 and (!std.math.isNan(avail_cross) or cont_c > l_cross.items[0])) l_cross.items[0] = @max(l_cross.items[0], cont_c);
    const free_c = @max(0.0, cont_c - tot_c);
    let c_cur: f32 = cp_s;
    let extra_lg: f32 = 0.0;
    if (nlines > 1) {
        switch (node.style.align_content) {
            Align.Center => c_cur += free_c / 2.0,
            Align.FlexEnd => c_cur += free_c,
            Align.SpaceBetween => extra_lg = free_c / @as(f32, @floatFromInt(nlines - 1)),
            Align.SpaceAround => { const sp = free_c / @as(f32, @floatFromInt(nlines)); c_cur += sp / 2.0; extra_lg = sp; },
            else => {},
        }
    }

    const eff_rev = if (is_row and dir == Direction.RTL) !is_rev else is_rev;
    let li_raw: usize = 0;
    while (li_raw < nlines) {
        const li = if (node.style.flex_wrap == Wrap.WrapReverse) (nlines - 1 - li_raw) else li_raw;
        const s = l_start.items[li];
        const e = l_end.items[li];
        const cnt = e - s;
        const lc = l_cross.items[li];

        let used_m: f32 = if (cnt > 1) main_gap * @as(f32, @floatFromInt(cnt - 1)) else 0.0;
        let tot_grow: f32 = 0.0;
        let tot_shrink: f32 = 0.0;
        let k1: usize = s;
        while (k1 < e) {
            const ch = node.children.items[flow_idx.items[k1]];
            used_m += base_m.items[k1] + (if (is_row) (ch.layout.margin[0] + ch.layout.margin[2]) else (ch.layout.margin[1] + ch.layout.margin[3]));
            tot_grow += ch.style.flex_grow;
            tot_shrink += ch.style.flex_shrink * @max(1.0, base_m.items[k1]);
            k1 += 1;
        }

        const rem = cont_m - used_m;
        let act_m: f32 = if (cnt > 1) main_gap * @as(f32, @floatFromInt(cnt - 1)) else 0.0;
        let k2: usize = s;
        while (k2 < e) {
            const ch = node.children.items[flow_idx.items[k2]];
            let ms = base_m.items[k2];
            if (rem > 0.0 and tot_grow > 0.0) ms += rem * (ch.style.flex_grow / tot_grow)
            else if (rem < 0.0 and tot_shrink > 0.0) ms = @max(0.0, ms + rem * ((ch.style.flex_shrink * @max(1.0, base_m.items[k2])) / tot_shrink));
            ms = clampDim(ms, if (is_row) ch.style.min_width else ch.style.min_height, if (is_row) ch.style.max_width else ch.style.max_height, cont_m);

            const item_align = if (ch.style.align_self == Align.Auto) node.style.align_items else ch.style.align_self;
            const cm = if (is_row) (ch.layout.margin[1] + ch.layout.margin[3]) else (ch.layout.margin[0] + ch.layout.margin[2]);
            let cs = base_c.items[k2];
            if (item_align == Align.Stretch and (if (is_row) ch.style.height else ch.style.width).unit == Unit.Auto) {
                cs = clampDim(@max(0.0, lc - cm), if (is_row) ch.style.min_height else ch.style.min_width, if (is_row) ch.style.max_height else ch.style.max_width, cont_c);
            }
            const nw = if (is_row) ms else cs;
            const nh = if (is_row) cs else ms;
            if (ch.children.items.len > 0 and (@abs(nw - ch.layout.width) > 0.01 or @abs(nh - ch.layout.height) > 0.01)) {
                const sw = ch.style.width;
                const sh = ch.style.height;
                ch.style.width = Value.point(nw);
                ch.style.height = Value.point(nh);
                layoutNode(ch, node.layout.width - pad_h, node.layout.height - pad_v, dir, false);
                ch.style.width = sw;
                ch.style.height = sh;
            } else { ch.layout.width = nw; ch.layout.height = nh; }
            base_m.items[k2] = ms;
            base_c.items[k2] = cs;
            act_m += ms + (if (is_row) (ch.layout.margin[0] + ch.layout.margin[2]) else (ch.layout.margin[1] + ch.layout.margin[3]));
            k2 += 1;
        }

        const free_m = @max(0.0, cont_m - act_m);
        let m_cur: f32 = mp_s;
        let step_g: f32 = main_gap;
        switch (node.style.justify_content) {
            Justify.FlexStart => {},
            Justify.Center => m_cur += free_m / 2.0,
            Justify.FlexEnd => m_cur += free_m,
            Justify.SpaceBetween => { if (cnt > 1) step_g += free_m / @as(f32, @floatFromInt(cnt - 1)); },
            Justify.SpaceAround => { if (cnt > 0) { const sp = free_m / @as(f32, @floatFromInt(cnt)); m_cur += sp / 2.0; step_g += sp; } },
            Justify.SpaceEvenly => { const sp = free_m / @as(f32, @floatFromInt(cnt + 1)); m_cur += sp; step_g += sp; },
        }

        let j: usize = 0;
        while (j < cnt) {
            const k = if (eff_rev) (e - 1 - j) else (s + j);
            const ch = node.children.items[flow_idx.items[k]];
            const item_align = if (ch.style.align_self == Align.Auto) node.style.align_items else ch.style.align_self;
            const ms_m = if (is_row) ch.layout.margin[0] else ch.layout.margin[1];
            const me_m = if (is_row) ch.layout.margin[2] else ch.layout.margin[3];
            const cs_m = if (is_row) ch.layout.margin[1] else ch.layout.margin[0];
            const ce_m = if (is_row) ch.layout.margin[3] else ch.layout.margin[2];
            const cf = @max(0.0, lc - base_c.items[k] - cs_m - ce_m);
            const coff: f32 = switch (item_align) { Align.Center => cf / 2.0, Align.FlexEnd => cf, else => 0.0 };
            let x = if (is_row) (m_cur + ms_m) else (c_cur + cs_m + coff);
            let y = if (is_row) (c_cur + cs_m + coff) else (m_cur + ms_m);
            if (ch.style.position_type == PositionType.Relative) {
                if (pl := resolvePos(&ch.style.position, 0, dir, node.layout.width)) x += pl else if (pr := resolvePos(&ch.style.position, 2, dir, node.layout.width)) x -= pr;
                if (pt := resolvePos(&ch.style.position, 1, dir, node.layout.height)) y += pt else if (pb := resolvePos(&ch.style.position, 3, dir, node.layout.height)) y -= pb;
            }
            ch.layout.left = x;
            ch.layout.top = y;
            ch.layout.right = node.layout.width - (x + ch.layout.width);
            ch.layout.bottom = node.layout.height - (y + ch.layout.height);
            m_cur += ms_m + base_m.items[k] + me_m + step_g;
            j += 1;
        }
        c_cur += lc + cross_gap + extra_lg;
        li_raw += 1;
    }

    for (ch of node.children.items) {
        if (ch.style.display == Display.None or ch.style.position_type != PositionType.Absolute) continue;
        const cw = @max(0.0, node.layout.width - node.layout.border[0] - node.layout.border[2]);
        const ch_h = @max(0.0, node.layout.height - node.layout.border[1] - node.layout.border[3]);
        layoutNode(ch, cw, ch_h, dir, false);
        const pl = resolvePos(&ch.style.position, 0, dir, cw);
        const pr = resolvePos(&ch.style.position, 2, dir, cw);
        const pt = resolvePos(&ch.style.position, 1, dir, ch_h);
        const pb = resolvePos(&ch.style.position, 3, dir, ch_h);
        if (pl != null and pr != null and ch.style.width.unit == Unit.Auto) ch.layout.width = @max(0.0, cw - pl.? - pr.? - ch.layout.margin[0] - ch.layout.margin[2]);
        if (pt != null and pb != null and ch.style.height.unit == Unit.Auto) ch.layout.height = @max(0.0, ch_h - pt.? - pb.? - ch.layout.margin[1] - ch.layout.margin[3]);
        const x = if (pl != null) (node.layout.border[0] + pl.? + ch.layout.margin[0]) else if (pr != null) (node.layout.width - node.layout.border[2] - pr.? - ch.layout.margin[2] - ch.layout.width) else (node.layout.border[0] + node.layout.padding[0] + ch.layout.margin[0]);
        const y = if (pt != null) (node.layout.border[1] + pt.? + ch.layout.margin[1]) else if (pb != null) (node.layout.height - node.layout.border[3] - pb.? - ch.layout.margin[3] - ch.layout.height) else (node.layout.border[1] + node.layout.padding[1] + ch.layout.margin[1]);
        ch.layout.left = x;
        ch.layout.top = y;
        ch.layout.right = node.layout.width - (x + ch.layout.width);
        ch.layout.bottom = node.layout.height - (y + ch.layout.height);
    }
    node.dirty = false;
    node.has_new_layout = true;
}

fn resolvePos(vals: *const [9]Value, edge: usize, dir: Direction, owner: f32): f32? {
    const rtl = dir == Direction.RTL;
    const li: usize = if (edge == 0) (if (rtl) @intFromEnum(Edge.End) else @intFromEnum(Edge.Start)) else if (edge == 2) (if (rtl) @intFromEnum(Edge.Start) else @intFromEnum(Edge.End)) else 99;
    if (li < 9) { if (v := vals[li].resolve(owner)) return v; }
    return vals[edge].resolve(owner);
}
