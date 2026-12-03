// Pure CP text editing, cursor navigation, and selection geometry for parley.
// 1:1 port of parley::editing::{cursor.rs, selection.rs, editor.rs}.

import {
    StyleRange,
    StyleSet,
} from "./resolve.cp";

import {
    Affinity,
    BreakReason,
    Cluster,
    ClusterSide,
    ClusterLayout,
    SpacingResolver,
} from "./cluster.cp";

// ============================================================================
// BoundingBox & SelectionRect
// ============================================================================

pub struct BoundingBox {
    x0: f64 = 0.0;
    y0: f64 = 0.0;
    x1: f64 = 0.0;
    y1: f64 = 0.0;

    static fn new(x0: f64, y0: f64, x1: f64, y1: f64): BoundingBox {
        return BoundingBox{ x0: x0, y0: y0, x1: x1, y1: y1 };
    }

    static fn default(): BoundingBox {
        return BoundingBox{};
    }

    fn width(): f64 {
        return _.x1 - _.x0;
    }

    fn height(): f64 {
        return _.y1 - _.y0;
    }
}

pub struct SelectionRect {
    rect: BoundingBox = BoundingBox.default();
    line_index: usize = 0;
}

pub struct ClusterPair {
    first: Cluster? = null;
    second: Cluster? = null;
}

// ============================================================================
// Cursor (1:1 port of editing/cursor.rs)
// ============================================================================

fn affinityForDir(is_rtl: bool, moving_right: bool): Affinity {
    if ((is_rtl && moving_right) || (!is_rtl && !moving_right)) {
        return .Downstream;
    }
    return .Upstream;
}

fn cursorRect(cluster: Cluster, at_end: bool, size: f32): BoundingBox {
    let line_x = cluster.visualOffset();
    if (at_end) {
        line_x += cluster.advance();
    }
    const line = cluster.lineData();
    const m = line.metrics;
    return BoundingBox.new(
        line_x as f64,
        m.min_coord as f64,
        (line_x + size) as f64,
        m.max_coord as f64,
    );
}

fn lastLineCursorRect(layout: *const ClusterLayout, size: f32): BoundingBox {
    if (layout.lines.items.len == 0) return BoundingBox.default();
    const last = layout.lines.items[layout.lines.items.len - 1];
    const m = last.metrics;
    return BoundingBox.new(
        m.offset as f64,
        m.min_coord as f64,
        (m.offset + size) as f64,
        m.max_coord as f64,
    );
}

pub struct Cursor {
    index: usize = 0;
    affinity: Affinity = .Downstream;

    static fn default(): Cursor {
        return Cursor{ index: 0, affinity: .Downstream };
    }

    static fn fromByteIndex(layout: *const ClusterLayout, index: usize, affinity: Affinity): Cursor {
        if (cluster := layout.clusterFromByteIndex(index)) {
            const start = cluster.textRange().start;
            return Cursor{
                index: start,
                affinity: if (start != 0) affinity else .Downstream,
            };
        }
        return Cursor{
            index: layout.text.items.len,
            affinity: .Upstream,
        };
    }

    static fn fromPoint(layout: *const ClusterLayout, x: f32, y: f32): Cursor {
        if (hit := layout.clusterFromPoint(x, y)) {
            if (cluster := layout.clusterAtPath(hit.path)) {
                const is_leading = (hit.side == .Left);
                if (cluster.isRtl()) {
                    if (is_leading) {
                        return Cursor{ index: cluster.textRange().end, affinity: .Upstream };
                    }
                    return Cursor{ index: cluster.textRange().start, affinity: .Downstream };
                } else {
                    let is_explicit = false;
                    if (br := cluster.isLineBreak()) {
                        is_explicit = (br == .Explicit);
                    }
                    if (is_leading || is_explicit) {
                        return Cursor{ index: cluster.textRange().start, affinity: .Downstream };
                    }
                    return Cursor{ index: cluster.textRange().end, affinity: .Upstream };
                }
            }
        }
        return Cursor{
            index: layout.text.items.len,
            affinity: .Downstream,
        };
    }

    static fn fromCluster(layout: *const ClusterLayout, cluster: Cluster, moving_right: bool): Cursor {
        return Cursor.fromByteIndex(
            layout,
            cluster.textRange().start,
            affinityForDir(cluster.isRtl(), moving_right),
        );
    }

    fn eql(other: Cursor): bool {
        return _.index == other.index && _.affinity == other.affinity;
    }

    fn refresh(layout: *const ClusterLayout): Cursor {
        return Cursor.fromByteIndex(layout, _.index, _.affinity);
    }

    fn upstreamCluster(layout: *const ClusterLayout): Cluster? {
        if (_.index == 0) return null;
        return layout.clusterFromByteIndex(_.index - 1);
    }

    fn downstreamCluster(layout: *const ClusterLayout): Cluster? {
        return layout.clusterFromByteIndex(_.index);
    }

    fn logicalClusters(layout: *const ClusterLayout): ClusterPair {
        return ClusterPair{
            first: _.upstreamCluster(layout),
            second: _.downstreamCluster(layout),
        };
    }

    fn visualClusters(layout: *const ClusterLayout): ClusterPair {
        if (_.affinity == .Upstream) {
            if (cluster := _.upstreamCluster(layout)) {
                if (cluster.isRtl()) {
                    return ClusterPair{ first: cluster.previousVisual(), second: cluster };
                }
                return ClusterPair{ first: cluster, second: cluster.nextVisual() };
            } else if (cluster := _.downstreamCluster(layout)) {
                if (cluster.isRtl()) {
                    return ClusterPair{ first: null, second: cluster };
                }
                return ClusterPair{ first: cluster, second: null };
            }
            return ClusterPair{};
        } else {
            if (cluster := _.downstreamCluster(layout)) {
                if (cluster.isRtl()) {
                    return ClusterPair{ first: cluster, second: cluster.nextVisual() };
                }
                return ClusterPair{ first: cluster.previousVisual(), second: cluster };
            } else if (cluster := _.upstreamCluster(layout)) {
                if (cluster.isRtl()) {
                    return ClusterPair{ first: null, second: cluster };
                }
                return ClusterPair{ first: cluster, second: null };
            }
            return ClusterPair{};
        }
    }

    fn previousVisual(layout: *const ClusterLayout): Cursor {
        const pair = _.visualClusters(layout);
        if (left := pair.first) {
            if (right := pair.second) {
                if (left.isSoftLineBreak()) {
                    if (left.isRtl() && _.affinity == .Upstream) {
                        const idx = if (right.isRtl()) left.textRange().start else left.textRange().end;
                        return Cursor.fromByteIndex(layout, idx, .Downstream);
                    } else if (!left.isRtl() && _.affinity == .Downstream) {
                        const idx = if (right.isRtl()) right.textRange().end else right.textRange().start;
                        return Cursor.fromByteIndex(layout, idx, .Upstream);
                    }
                }
            }
            const idx = if (left.isRtl()) left.textRange().end else left.textRange().start;
            return Cursor.fromByteIndex(layout, idx, affinityForDir(left.isRtl(), false));
        }
        return _;
    }

    fn nextVisual(layout: *const ClusterLayout): Cursor {
        const pair = _.visualClusters(layout);
        if (left := pair.first) {
            if (right := pair.second) {
                if (left.isSoftLineBreak()) {
                    if (left.isRtl() && _.affinity == .Downstream) {
                        const idx = if (right.isRtl()) right.textRange().end else right.textRange().start;
                        return Cursor.fromByteIndex(layout, idx, .Upstream);
                    } else if (!left.isRtl() && _.affinity == .Upstream) {
                        const idx = if (right.isRtl()) right.textRange().end else right.textRange().start;
                        return Cursor.fromByteIndex(layout, idx, .Downstream);
                    }
                }
                const idx = if (right.isRtl()) right.textRange().start else right.textRange().end;
                return Cursor.fromByteIndex(layout, idx, affinityForDir(right.isRtl(), true));
            }
        }
        if (right := pair.second) {
            const idx = if (right.isRtl()) right.textRange().start else right.textRange().end;
            return Cursor.fromByteIndex(layout, idx, affinityForDir(right.isRtl(), true));
        }
        return _;
    }

    fn nextVisualWord(layout: *const ClusterLayout): Cursor {
        let cur = _;
        while (true) {
            const next = cur.nextVisual(layout);
            if (next.eql(cur)) break;
            cur = next;
            const pair = cur.visualClusters(layout);
            let left: Cluster = undefined;
            if (l := pair.first) {
                left = l;
            } else {
                break;
            }
            let right: Cluster = undefined;
            if (r := pair.second) {
                right = r;
            } else {
                break;
            }
            if (left.isRtl()) {
                if (left.isWordBoundary() && !left.isSpaceOrNbsp()) break;
            } else if (right.isWordBoundary() && !left.isSpaceOrNbsp()) {
                break;
            }
        }
        return cur;
    }

    fn previousVisualWord(layout: *const ClusterLayout): Cursor {
        let cur = _;
        while (true) {
            const next = cur.previousVisual(layout);
            if (next.eql(cur)) break;
            cur = next;
            const pair = cur.visualClusters(layout);
            let left: Cluster = undefined;
            if (l := pair.first) {
                left = l;
            } else {
                break;
            }
            let right: Cluster = undefined;
            if (r := pair.second) {
                right = r;
            } else {
                break;
            }
            if (left.isRtl()) {
                if (left.isWordBoundary() && (left.isSpaceOrNbsp() || (right.isWordBoundary() && !right.isSpaceOrNbsp()))) {
                    break;
                }
            } else if (right.isWordBoundary() && !right.isSpaceOrNbsp()) {
                break;
            }
        }
        return cur;
    }

    fn nextLogicalWord(layout: *const ClusterLayout): Cursor {
        const pair = _.logicalClusters(layout);
        let cluster: Cluster = undefined;
        if (d := pair.second) {
            cluster = d;
        } else if (u := pair.first) {
            cluster = u;
        } else {
            return _;
        }
        while (true) {
            if (next := cluster.nextLogicalWord()) {
                cluster = next;
                if (!cluster.isWhitespace()) break;
            } else {
                return Cursor.fromByteIndex(layout, std.math.maxInt(usize), .Downstream);
            }
        }
        return Cursor.fromByteIndex(layout, cluster.textRange().start, .Downstream);
    }

    fn previousLogicalWord(layout: *const ClusterLayout): Cursor {
        const pair = _.logicalClusters(layout);
        let cluster: Cluster = undefined;
        if (d := pair.second) {
            cluster = d;
        } else if (u := pair.first) {
            cluster = u;
        } else {
            return _;
        }
        while (prev := cluster.previousLogicalWord()) {
            cluster = prev;
            if (!cluster.isWhitespace()) break;
        }
        return Cursor.fromByteIndex(layout, cluster.textRange().start, .Downstream);
    }

    fn geometry(layout: *const ClusterLayout, width: f32): BoundingBox {
        const pair = _.visualClusters(layout);
        if (left := pair.first) {
            if (right := pair.second) {
                if (left.isEndOfLine()) {
                    if (left.isSoftLineBreak()) {
                        const at_left_end = (left.isRtl() && _.affinity == .Downstream) || (!left.isRtl() && _.affinity == .Upstream);
                        if (at_left_end) {
                            return cursorRect(left, true, width);
                        }
                        return cursorRect(right, false, width);
                    }
                    return cursorRect(right, false, width);
                }
                return cursorRect(left, true, width);
            }
            if (left.isHardLineBreak()) {
                return lastLineCursorRect(layout, width);
            }
            return cursorRect(left, true, width);
        }
        if (right := pair.second) {
            return cursorRect(right, false, width);
        }
        return lastLineCursorRect(layout, width);
    }

    fn visualX(layout: *const ClusterLayout): f32 {
        const geom = _.geometry(layout, 0.0);
        return @floatCast(geom.x0);
    }

    fn lineIndex(layout: *const ClusterLayout): usize? {
        const geom = _.geometry(layout, 0.0);
        const mid_y: f32 = @floatCast((geom.y0 + geom.y1) * 0.5);
        return layout.lineIndexForOffset(mid_y);
    }
}

// ============================================================================
// Selection (1:1 port of editing/selection.rs)
// ============================================================================

pub enum AnchorBaseKind {
    Cluster,
    Word,
    Line,
}

fn extendSelectionEndpoints(target: Selection, base_start: Cursor, base_end: Cursor): [2]Cursor {
    const extending_right = target.anchor.index >= base_start.index;
    const cursors: [4]Cursor = [target.anchor, target.focus, base_start, base_end];
    let min_c = cursors[0];
    let max_c = cursors[0];
    let i: usize = 1;
    while (i < 4) : (i += 1) {
        if (cursors[i].index < min_c.index) min_c = cursors[i];
        if (cursors[i].index > max_c.index) max_c = cursors[i];
    }
    if (extending_right) {
        return [min_c, max_c];
    }
    return [max_c, min_c];
}

pub struct Selection {
    anchor: Cursor = Cursor.default();
    focus: Cursor = Cursor.default();
    anchor_base_kind: AnchorBaseKind = .Cluster;
    anchor_base_start: Cursor = Cursor.default();
    anchor_base_end: Cursor = Cursor.default();
    h_pos: f32? = null;

    static fn new(anchor: Cursor, focus: Cursor): Selection {
        return Selection{
            anchor: anchor,
            focus: focus,
            anchor_base_kind: .Cluster,
            anchor_base_start: anchor,
            anchor_base_end: focus,
            h_pos: null,
        };
    }

    static fn fromCursor(cursor: Cursor): Selection {
        return Selection.new(cursor, cursor);
    }

    static fn fromByteIndex(layout: *const ClusterLayout, index: usize, affinity: Affinity): Selection {
        return Selection.fromCursor(Cursor.fromByteIndex(layout, index, affinity));
    }

    static fn fromPoint(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        return Selection.fromCursor(Cursor.fromPoint(layout, x, y));
    }

    static fn wordFromPoint(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        if (hit := layout.clusterFromPoint(x, y)) {
            if (initial := layout.clusterAtPath(hit.path)) {
                let cluster = initial;
                if (!cluster.isWordBoundary()) {
                    if (prev := cluster.previousLogicalWord()) {
                        cluster = prev;
                    }
                }
                const anchor = Cursor.fromCluster(layout, cluster, !cluster.isRtl());
                let focus = Cursor.fromByteIndex(layout, std.math.maxInt(usize), .Downstream);
                if (end_c := cluster.nextLogicalWord()) {
                    focus = Cursor.fromCluster(layout, end_c, !cluster.isRtl());
                }
                return Selection{
                    anchor: anchor,
                    focus: focus,
                    anchor_base_kind: .Word,
                    anchor_base_start: anchor,
                    anchor_base_end: focus,
                    h_pos: null,
                };
            }
        }
        return Selection.fromCursor(Cursor.fromByteIndex(layout, layout.text.items.len, .Upstream));
    }

    static fn lineFromPoint(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        const s0 = Selection.fromPoint(layout, x, y);
        const s1 = s0.lineStart(layout, false);
        const s2 = s1.lineEnd(layout, true);
        return Selection{
            anchor: s2.anchor,
            focus: s2.focus,
            anchor_base_kind: .Line,
            anchor_base_start: s2.anchor,
            anchor_base_end: s2.focus,
            h_pos: null,
        };
    }

    static fn hardLineFromPoint(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        const s0 = Selection.fromPoint(layout, x, y);
        const s1 = s0.hardLineStart(layout, false);
        const s2 = s1.hardLineEnd(layout, true);
        return Selection{
            anchor: s2.anchor,
            focus: s2.focus,
            anchor_base_kind: .Line,
            anchor_base_start: s2.anchor,
            anchor_base_end: s2.focus,
            h_pos: null,
        };
    }

    fn isCollapsed(): bool {
        return _.anchor.index == _.focus.index;
    }

    fn collapse(): Selection {
        return Selection.fromCursor(_.focus);
    }

    fn eql(other: Selection): bool {
        return _.anchor.eql(other.anchor) && _.focus.eql(other.focus);
    }

    fn textRange(): StyleRange {
        const a = _.anchor.index;
        const f = _.focus.index;
        if (a <= f) {
            return StyleRange{ start: a, end: f };
        }
        return StyleRange{ start: f, end: a };
    }

    fn refresh(layout: *const ClusterLayout): Selection {
        return Selection{
            anchor: _.anchor.refresh(layout),
            focus: _.focus.refresh(layout),
            anchor_base_kind: _.anchor_base_kind,
            anchor_base_start: _.anchor_base_start.refresh(layout),
            anchor_base_end: _.anchor_base_end.refresh(layout),
            h_pos: _.h_pos,
        };
    }

    fn maybeExtend(focus: Cursor, do_extend: bool): Selection {
        if (do_extend) {
            return Selection.new(_.anchor, focus);
        }
        return Selection.fromCursor(focus);
    }

    fn nextVisual(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (!_.isCollapsed() && !do_extend) {
            const ag = _.anchor.geometry(layout, 0.0);
            const fg = _.focus.geometry(layout, 0.0);
            const anchor_greater = (ag.y0 > fg.y0) || (ag.y0 == fg.y0 && ag.x0 > fg.x0);
            return Selection.fromCursor(if (anchor_greater) _.anchor else _.focus);
        }
        return _.maybeExtend(_.focus.nextVisual(layout), do_extend);
    }

    fn previousVisual(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (!_.isCollapsed() && !do_extend) {
            const ag = _.anchor.geometry(layout, 0.0);
            const fg = _.focus.geometry(layout, 0.0);
            const anchor_less = (ag.y0 < fg.y0) || (ag.y0 == fg.y0 && ag.x0 < fg.x0);
            return Selection.fromCursor(if (anchor_less) _.anchor else _.focus);
        }
        return _.maybeExtend(_.focus.previousVisual(layout), do_extend);
    }

    fn nextVisualWord(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.maybeExtend(_.focus.nextVisualWord(layout), do_extend);
    }

    fn previousVisualWord(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.maybeExtend(_.focus.previousVisualWord(layout), do_extend);
    }

    fn nextLine(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.moveLines(layout, 1, do_extend);
    }

    fn previousLine(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.moveLines(layout, -1, do_extend);
    }

    fn moveLines(layout: *const ClusterLayout, delta: isize, do_extend: bool): Selection {
        if (delta == 0 || layout.lines.items.len == 0) return _;
        const line_limit = layout.lines.items.len - 1;
        const cur_line = _.focus.lineIndex(layout) ?? line_limit;
        const signed_target: isize = @as(isize, @intCast(cur_line)) + delta;
        if (signed_target < 0) {
            const moved = _.moveToLine(layout, 0, do_extend);
            return moved.lineStart(layout, do_extend);
        }
        const target_idx: usize = @intCast(signed_target);
        if (target_idx > line_limit) {
            const moved = _.moveToLine(layout, line_limit, do_extend);
            return moved.lineEnd(layout, do_extend);
        }
        return _.moveToLine(layout, target_idx, do_extend);
    }

    fn moveToLine(layout: *const ClusterLayout, line_index: usize, do_extend: bool): Selection {
        if (line_index >= layout.lines.items.len) return _;
        const line = layout.lines.items[line_index];
        const h_pos = _.h_pos ?? _.focus.visualX(layout);
        const y = (line.metrics.min_coord + line.metrics.max_coord) * 0.5;
        const new_focus = Cursor.fromPoint(layout, h_pos, y);
        return Selection{
            anchor: if (do_extend) _.anchor else new_focus,
            focus: new_focus,
            anchor_base_kind: .Cluster,
            anchor_base_start: if (do_extend) _.anchor else new_focus,
            anchor_base_end: new_focus,
            h_pos: h_pos,
        };
    }

    fn lineStart(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (li := _.focus.lineIndex(layout)) {
            const line = layout.lines.items[li];
            return _.maybeExtend(Cursor.fromByteIndex(layout, line.text_start, .Downstream), do_extend);
        }
        return _;
    }

    fn hardLineStart(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (li := _.focus.lineIndex(layout)) {
            let cur_idx = li;
            let result_byte = layout.lines.items[cur_idx].text_start;
            while (cur_idx > 0) {
                const prev_idx = cur_idx - 1;
                const prev_line = layout.lines.items[prev_idx];
                if (prev_line.break_reason == .Explicit) break;
                result_byte = prev_line.text_start;
                cur_idx = prev_idx;
            }
            return _.maybeExtend(Cursor.fromByteIndex(layout, result_byte, .Downstream), do_extend);
        }
        return _;
    }

    fn lineEnd(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (li := _.focus.lineIndex(layout)) {
            const line = layout.lines.items[li];
            if (line.break_reason == .Explicit && line.text_end > 0) {
                if (c := layout.clusterFromByteIndex(line.text_end - 1)) {
                    return _.maybeExtend(Cursor.fromByteIndex(layout, c.textRange().start, .Downstream), do_extend);
                }
            }
            return _.maybeExtend(Cursor.fromByteIndex(layout, line.text_end, .Upstream), do_extend);
        }
        return _;
    }

    fn hardLineEnd(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (li := _.focus.lineIndex(layout)) {
            let cur_idx = li;
            let result_byte = layout.lines.items[cur_idx].text_end;
            if (layout.lines.items[cur_idx].break_reason != .Explicit) {
                while (true) {
                    const next_idx = cur_idx + 1;
                    if (next_idx < layout.lines.items.len) {
                        const next_line = layout.lines.items[next_idx];
                        result_byte = next_line.text_end;
                        cur_idx = next_idx;
                        if (next_line.break_reason == .Explicit) break;
                    } else {
                        return _.maybeExtend(Cursor.fromByteIndex(layout, result_byte, .Upstream), do_extend);
                    }
                }
            }
            const before_nl = if (result_byte > 0) result_byte - 1 else 0;
            return _.maybeExtend(Cursor.fromByteIndex(layout, before_nl, .Downstream), do_extend);
        }
        return _;
    }

    fn extendToPoint(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        switch (_.anchor_base_kind) {
            .Cluster => return Selection.new(_.anchor, Cursor.fromPoint(layout, x, y)),
            .Word => {
                const target = Selection.wordFromPoint(layout, x, y);
                const pair = extendSelectionEndpoints(target, _.anchor_base_start, _.anchor_base_end);
                return Selection{
                    anchor: pair[0],
                    focus: pair[1],
                    anchor_base_kind: .Word,
                    anchor_base_start: _.anchor_base_start,
                    anchor_base_end: _.anchor_base_end,
                    h_pos: null,
                };
            },
            .Line => {
                const target = Selection.lineFromPoint(layout, x, y);
                const pair = extendSelectionEndpoints(target, _.anchor_base_start, _.anchor_base_end);
                return Selection{
                    anchor: pair[0],
                    focus: pair[1],
                    anchor_base_kind: .Line,
                    anchor_base_start: _.anchor_base_start,
                    anchor_base_end: _.anchor_base_end,
                    h_pos: null,
                };
            },
        }
    }

    fn shiftClickExtension(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        const target = Cursor.fromPoint(layout, x, y);
        if (_.anchor_base_kind == .Cluster) {
            return Selection.new(_.anchor, target);
        }
        const anchor = if (target.index < _.anchor_base_start.index) _.anchor_base_end else _.anchor_base_start;
        return Selection{
            anchor: anchor,
            focus: target,
            anchor_base_kind: _.anchor_base_kind,
            anchor_base_start: _.anchor_base_start,
            anchor_base_end: _.anchor_base_end,
            h_pos: null,
        };
    }

    fn extend(focus: Cursor): Selection {
        return Selection.new(_.anchor, focus);
    }

    fn geometry(
        allocator: std.mem.Allocator,
        layout: *const ClusterLayout,
        out: *std.ArrayList(SelectionRect),
    )! {
        out.clearRetainingCapacity();
        if (_.isCollapsed() || layout.lines.items.len == 0) return;

        let start = _.anchor;
        let end = _.focus;
        if (start.index > end.index) {
            const tmp = start;
            start = end;
            end = tmp;
        }
        const range = StyleRange{ start: start.index, end: end.index };
        const line_start_ix = start.lineIndex(layout) ?? 0;
        const line_end_ix = end.lineIndex(layout) ?? (layout.lines.items.len - 1);

        let line_ix = line_start_ix;
        while (line_ix <= line_end_ix && line_ix < layout.lines.items.len) : (line_ix += 1) {
            const line = layout.lines.items[line_ix];
            const m = line.metrics;
            const line_min: f64 = m.min_coord as f64;
            const line_max: f64 = m.max_coord as f64;
            let newline_ws: f64 = 0.0;
            if (line.break_reason == .Explicit) {
                newline_ws = ((m.ascent + m.descent) as f64) * 0.25;
            }

            if (line_ix == line_start_ix || line_ix == line_end_ix) {
                let start_x: f64 = (m.offset + m.inline_min_coord) as f64;
                let cur_x: f64 = start_x;
                let cluster_count: usize = 0;

                let r_i: usize = 0;
                while (r_i < line.runCount()) : (r_i += 1) {
                    const run = layout.runs.items[line.run_start + r_i];
                    const count = run.clusterCount();
                    let v_i: usize = 0;
                    while (v_i < count) : (v_i += 1) {
                        const log_i = run.visualToLogical(v_i);
                        const c = layout.clusters.items[run.cluster_start + log_i];
                        const adv: f64 = c.effectiveAdvance() as f64;
                        if (range.contains(c.text_start)) {
                            cluster_count += 1;
                            cur_x += adv;
                        } else {
                            if (cur_x != start_x) {
                                out.append(allocator, SelectionRect{
                                    rect: BoundingBox.new(start_x, line_min, cur_x, line_max),
                                    line_index: line_ix,
                                })?;
                            }
                            cur_x += adv;
                            start_x = cur_x;
                        }
                    }
                }

                let end_x = cur_x;
                if (line_ix != line_end_ix || (cluster_count != 0 && m.advance == 0.0)) {
                    end_x += newline_ws;
                }
                if (end_x != start_x) {
                    out.append(allocator, SelectionRect{
                        rect: BoundingBox.new(start_x, line_min, end_x, line_max),
                        line_index: line_ix,
                    })?;
                }
            } else {
                const x: f64 = (m.offset + m.inline_min_coord) as f64;
                const w: f64 = m.advance as f64;
                out.append(allocator, SelectionRect{
                    rect: BoundingBox.new(x, line_min, x + w + newline_ws, line_max),
                    line_index: line_ix,
                })?;
            }
        }
    }
}

// ============================================================================
// Generation & PlainEditor (1:1 port of editing/editor.rs)
// ============================================================================

pub struct Generation {
    value: u32 = 0;

    fn nudge(*_) {
        _.value +%= 1;
    }

    fn eql(other: Generation): bool {
        return _.value == other.value;
    }
}

fn floorCharBoundary(bytes: []const u8, index: usize): usize {
    if (index >= bytes.len) return bytes.len;
    let i = index;
    while (i > 0 && (bytes[i] & 0xC0) == 0x80) {
        i -= 1;
    }
    return i;
}

fn ceilCharBoundary(bytes: []const u8, index: usize): usize {
    if (index >= bytes.len) return bytes.len;
    let i = index;
    while (i < bytes.len && (bytes[i] & 0xC0) == 0x80) {
        i += 1;
    }
    return i;
}

pub struct PlainEditor {
    layout_data: ClusterLayout = ClusterLayout.init();
    buffer: std.ArrayList(u8) = .empty;
    default_styles: StyleSet = StyleSet.empty();
    selection: Selection = Selection.new(Cursor.default(), Cursor.default());
    compose: StyleRange? = null;
    width: f32? = null;
    font_size: f32 = 16.0;
    scale: f32 = 1.0;
    spacing: SpacingResolver = SpacingResolver.new(0.0, 0.0, 8.0, false);
    layout_dirty: bool = true;
    generation: Generation = Generation{};
    show_cursor: bool = true;

    static fn new(font_size: f32): PlainEditor {
        return PlainEditor{
            default_styles: StyleSet.new(font_size),
            font_size: font_size,
        };
    }

    fn deinit(*_, allocator: std.mem.Allocator) {
        _.layout_data.deinit(allocator);
        _.buffer.deinit(allocator);
    }

    fn rawText(): string {
        return _.buffer.items;
    }

    fn isComposing(): bool {
        return _.compose != null;
    }

    fn setText(*_, allocator: std.mem.Allocator, text: string)! {
        _.buffer.clearRetainingCapacity();
        _.buffer.appendSlice(allocator, text)?;
        _.compose = null;
        _.layout_dirty = true;
        _.generation.nudge();
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream);
    }

    fn setWidth(*_, width: f32?) {
        _.width = width;
        _.layout_dirty = true;
    }

    fn setFontSize(*_, font_size: f32) {
        _.font_size = font_size;
        _.layout_dirty = true;
    }

    fn setSpacing(*_, spacing: SpacingResolver) {
        _.spacing = spacing;
        _.layout_dirty = true;
    }

    fn refreshLayout(*_, allocator: std.mem.Allocator)! {
        if (!_.layout_dirty) return;
        _.layout_data.buildFromPlainText(
            allocator,
            _.buffer.items,
            _.font_size * _.scale,
            _.width,
            _.spacing,
        )?;
        _.selection = _.selection.refresh(&_.layout_data);
        _.layout_dirty = false;
    }

    fn replaceRange(*_, allocator: std.mem.Allocator, start: usize, end: usize, replacement: string)! {
        const s = if (start > _.buffer.items.len) _.buffer.items.len else start;
        const e = if (end > _.buffer.items.len) _.buffer.items.len else if (end < s) s else end;
        _.buffer.replaceRange(allocator, s, e - s, replacement)?;
        _.layout_dirty = true;
        _.generation.nudge();
    }

    fn insertOrReplaceSelection(*_, allocator: std.mem.Allocator, s: string)! {
        const range = _.compose ?? _.selection.textRange();
        _.compose = null;
        _.replaceRange(allocator, range.start, range.end, s)?;
        _.refreshLayout(allocator)?;
        const new_idx = range.start + s.len;
        _.selection = Selection.fromByteIndex(&_.layout_data, new_idx, .Upstream);
        _.show_cursor = true;
    }

    fn deleteSelection(*_, allocator: std.mem.Allocator)! {
        _.insertOrReplaceSelection(allocator, "")?;
    }

    fn deleteBytesBeforeSelection(*_, allocator: std.mem.Allocator, len: usize)! {
        if (len == 0) return;
        _.refreshLayout(allocator)?;
        const range = _.selection.textRange();
        const raw_start = if (range.start > len) range.start - len else 0;
        const start = floorCharBoundary(_.buffer.items, raw_start);
        _.replaceRange(allocator, start, range.start, "")?;
        _.refreshLayout(allocator)?;
        const removed = range.start - start;
        _.selection = Selection.new(
            Cursor.fromByteIndex(&_.layout_data, _.selection.anchor.index - removed, _.selection.anchor.affinity),
            Cursor.fromByteIndex(&_.layout_data, _.selection.focus.index - removed, _.selection.focus.affinity),
        );
    }

    fn deleteBytesAfterSelection(*_, allocator: std.mem.Allocator, len: usize)! {
        if (len == 0) return;
        _.refreshLayout(allocator)?;
        const range = _.selection.textRange();
        const raw_end = if (range.end + len < _.buffer.items.len) range.end + len else _.buffer.items.len;
        const end = ceilCharBoundary(_.buffer.items, raw_end);
        _.replaceRange(allocator, range.end, end, "")?;
        _.refreshLayout(allocator)?;
    }

    fn delete(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (!_.selection.isCollapsed()) {
            _.deleteSelection(allocator)?;
            return;
        }
        const range = _.selection.textRange();
        if (cluster := _.selection.focus.downstreamCluster(&_.layout_data)) {
            const c_end = cluster.textRange().end;
            _.replaceRange(allocator, range.start, c_end, "")?;
            _.refreshLayout(allocator)?;
            _.selection = Selection.fromByteIndex(&_.layout_data, range.start, .Downstream);
        }
    }

    fn deleteWord(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (!_.selection.isCollapsed()) {
            _.deleteSelection(allocator)?;
            return;
        }
        const start = _.selection.focus.index;
        const end = _.selection.focus.nextLogicalWord(&_.layout_data).index;
        if (end > start) {
            _.replaceRange(allocator, start, end, "")?;
            _.refreshLayout(allocator)?;
            _.selection = Selection.fromByteIndex(&_.layout_data, start, .Downstream);
        }
    }

    fn backdelete(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (!_.selection.isCollapsed()) {
            _.deleteSelection(allocator)?;
            return;
        }
        const range = _.selection.textRange();
        if (range.start == 0) return;
        const prev_start = floorCharBoundary(_.buffer.items, range.start - 1);
        _.replaceRange(allocator, prev_start, range.start, "")?;
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, prev_start, .Upstream);
    }

    fn backdeleteWord(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        if (!_.selection.isCollapsed()) {
            _.deleteSelection(allocator)?;
            return;
        }
        const end = _.selection.focus.index;
        const start = _.selection.focus.previousLogicalWord(&_.layout_data).index;
        if (end > start) {
            _.replaceRange(allocator, start, end, "")?;
            _.refreshLayout(allocator)?;
            _.selection = Selection.fromByteIndex(&_.layout_data, start, .Upstream);
        }
    }

    fn setCompose(*_, allocator: std.mem.Allocator, text: string, cursor_start: usize?, cursor_end: usize?)! {
        const range = _.compose ?? _.selection.textRange();
        _.replaceRange(allocator, range.start, range.end, text)?;
        _.refreshLayout(allocator)?;
        if (text.len == 0) {
            _.compose = null;
            _.selection = Selection.fromByteIndex(&_.layout_data, range.start, .Downstream);
            _.show_cursor = true;
            return;
        }
        const new_end = range.start + text.len;
        _.compose = StyleRange{ start: range.start, end: new_end };
        if (cs := cursor_start) {
            const ce = cursor_end ?? cs;
            _.selection = Selection.new(
                Cursor.fromByteIndex(&_.layout_data, range.start + cs, .Upstream),
                Cursor.fromByteIndex(&_.layout_data, range.start + ce, .Upstream),
            );
            _.show_cursor = true;
        } else {
            _.selection = Selection.fromByteIndex(&_.layout_data, new_end, .Upstream);
            _.show_cursor = false;
        }
    }

    fn clearCompose(*_, allocator: std.mem.Allocator)! {
        if (c := _.compose) {
            _.compose = null;
            _.replaceRange(allocator, c.start, c.end, "")?;
            _.refreshLayout(allocator)?;
            _.selection = Selection.fromByteIndex(&_.layout_data, c.start, .Downstream);
            _.show_cursor = true;
        }
    }

    fn finishCompose(*_) {
        _.compose = null;
        _.show_cursor = true;
    }

    // ---- Cursor & Selection Navigation ----

    fn moveToPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromPoint(&_.layout_data, x, y);
    }

    fn moveToByte(*_, allocator: std.mem.Allocator, index: usize)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, index, .Downstream);
    }

    fn moveToTextStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, 0, .Downstream);
    }

    fn moveToTextEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream);
    }

    fn moveToLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineStart(&_.layout_data, false);
    }

    fn moveToLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineEnd(&_.layout_data, false);
    }

    fn moveToHardLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineStart(&_.layout_data, false);
    }

    fn moveToHardLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineEnd(&_.layout_data, false);
    }

    fn moveLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisual(&_.layout_data, false);
    }

    fn moveRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisual(&_.layout_data, false);
    }

    fn moveWordLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisualWord(&_.layout_data, false);
    }

    fn moveWordRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisualWord(&_.layout_data, false);
    }

    fn moveUp(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousLine(&_.layout_data, false);
    }

    fn moveDown(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextLine(&_.layout_data, false);
    }

    // ---- Selection Extension ----

    fn selectAll(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.new(
            Cursor.fromByteIndex(&_.layout_data, 0, .Downstream),
            Cursor.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream),
        );
    }

    fn collapseSelection(*_) {
        _.selection = _.selection.collapse();
    }

    fn selectLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisual(&_.layout_data, true);
    }

    fn selectRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisual(&_.layout_data, true);
    }

    fn selectWordLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisualWord(&_.layout_data, true);
    }

    fn selectWordRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisualWord(&_.layout_data, true);
    }

    fn selectUp(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousLine(&_.layout_data, true);
    }

    fn selectDown(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextLine(&_.layout_data, true);
    }

    fn selectToLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineStart(&_.layout_data, true);
    }

    fn selectToLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineEnd(&_.layout_data, true);
    }

    fn selectToHardLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineStart(&_.layout_data, true);
    }

    fn selectToHardLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineEnd(&_.layout_data, true);
    }

    fn selectToTextStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.extend(Cursor.fromByteIndex(&_.layout_data, 0, .Downstream));
    }

    fn selectToTextEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.extend(Cursor.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream));
    }

    fn selectWordAtPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.wordFromPoint(&_.layout_data, x, y);
    }

    fn selectLineAtPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.lineFromPoint(&_.layout_data, x, y);
    }

    fn selectHardLineAtPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.hardLineFromPoint(&_.layout_data, x, y);
    }

    fn extendSelectionToPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.extendToPoint(&_.layout_data, x, y);
    }

    fn shiftClickExtension(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.shiftClickExtension(&_.layout_data, x, y);
    }

    fn selectByteRange(*_, allocator: std.mem.Allocator, start: usize, end: usize)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.new(
            Cursor.fromByteIndex(&_.layout_data, start, .Downstream),
            Cursor.fromByteIndex(&_.layout_data, end, .Upstream),
        );
    }

    fn setSelection(*_, selection: Selection) {
        _.selection = selection;
    }

    fn selectedText(): string? {
        if (_.isComposing()) return null;
        const r = _.selection.textRange();
        if (r.start > _.buffer.items.len || r.end > _.buffer.items.len || r.start > r.end) return null;
        return _.buffer.items[r.start..r.end];
    }

    fn cursorGeometry(*_, size: f32): BoundingBox? {
        if (!_.show_cursor) return null;
        return _.selection.focus.geometry(&_.layout_data, size);
    }

    fn selectionGeometry(*_, allocator: std.mem.Allocator, out: *std.ArrayList(SelectionRect))! {
        _.selection.geometry(allocator, &_.layout_data, out)?;
    }
}
