// Source: /data/dev/capsurf/vendor/parley/parley/src/editing/{cursor.rs,selection.rs,editor.rs}
// Pure CP text editing, cursor navigation, and selection geometry for parley.
// 1:1 port of parley::editing::{cursor.rs, selection.rs, editor.rs}.

import { ManagedVec } from "cap:col";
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

/// Axis-aligned 2D bounding rectangle in layout coordinates.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct BoundingBox {
    /// Minimum X coordinate (left edge).
    x0: f64 = 0.0;
    /// Minimum Y coordinate (top edge).
    y0: f64 = 0.0;
    /// Maximum X coordinate (right edge).
    x1: f64 = 0.0;
    /// Maximum Y coordinate (bottom edge).
    y1: f64 = 0.0;

    /// Creates a new `BoundingBox` from explicit corner coordinates.
    static fn new(x0: f64, y0: f64, x1: f64, y1: f64): BoundingBox {
        return BoundingBox{ x0: x0, y0: y0, x1: x1, y1: y1 };
    }

    /// Returns a zero-sized `BoundingBox` at the origin.
    static fn default(): BoundingBox {
        return BoundingBox{};
    }

    /// Returns the horizontal width (`x1 - x0`) of the box.
    fn width(): f64 {
        return _.x1 - _.x0;
    }

    /// Returns the vertical height (`y1 - y0`) of the box.
    fn height(): f64 {
        return _.y1 - _.y0;
    }

    /// Returns the smallest `BoundingBox` enclosing both this box and `other`.
    fn unionBox(other: BoundingBox): BoundingBox {
        return BoundingBox{
            x0: if (_.x0 < other.x0) _.x0 else other.x0,
            y0: if (_.y0 < other.y0) _.y0 else other.y0,
            x1: if (_.x1 > other.x1) _.x1 else other.x1,
            y1: if (_.y1 > other.y1) _.y1 else other.y1,
        };
    }
}

/// A single selection highlight rectangle paired with its owning line index.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct SelectionRect {
    /// Visual bounding box of the selected span on the line.
    rect: BoundingBox = BoundingBox.default();
    /// Index of the line to which this selection rectangle belongs.
    line_index: usize = 0;
}

/// Pair of adjacent clusters bounding a cursor position (either upstream/downstream or left/right).
@[Copy, Clone]
pub struct ClusterPair {
    /// First cluster in the pair (upstream for logical, left for visual).
    first: Cluster? = null;
    /// Second cluster in the pair (downstream for logical, right for visual).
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

/// Defines a position within a text layout.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Cursor {
    /// Logical UTF-8 byte index in the source text.
    index: usize = 0;
    /// Direction from which the cursor entered its current position.
    affinity: Affinity = .Downstream;

    /// Returns a default cursor at byte index `0` with `Downstream` affinity.
    static fn default(): Cursor {
        return Cursor{ index: 0, affinity: .Downstream };
    }

    /// Creates a new cursor from the given byte index and affinity.
    static fn fromByteIndex(layout: *const ClusterLayout, index: usize, affinity: Affinity): Cursor {
        if (cluster := layout.clusterFromByteIndex(index)) {
            const start = cluster.textRange().start;
            return Cursor{
                index: start,
                // There is no upstream cluster at position 0, so force Downstream affinity.
                affinity: if (start != 0) affinity else .Downstream,
            };
        }
        return Cursor{
            index: layout.text.items.len,
            affinity: .Upstream,
        };
    }

    /// Creates a new cursor from the given layout coordinates.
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
                    // Never position the cursor after a hard line break since that appears
                    // visually at the start of the next line.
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

    /// Creates a cursor positioned at the start of `cluster` with affinity derived from movement direction.
    static fn fromCluster(layout: *const ClusterLayout, cluster: Cluster, moving_right: bool): Cursor {
        return Cursor.fromByteIndex(
            layout,
            cluster.textRange().start,
            affinityForDir(cluster.isRtl(), moving_right),
        );
    }

    /// Returns `true` if two cursors have the same byte index and affinity.
    fn eql(other: Cursor): bool {
        return _.index == other.index && _.affinity == other.affinity;
    }

    /// Returns a new cursor that is guaranteed to be within the bounds of the given layout.
    fn refresh(layout: *const ClusterLayout): Cursor {
        return Cursor.fromByteIndex(layout, _.index, _.affinity);
    }

    /// Returns the cluster that logically precedes this cursor, if any.
    fn upstreamCluster(layout: *const ClusterLayout): Cluster? {
        if (_.index == 0) return null;
        return layout.clusterFromByteIndex(_.index - 1);
    }

    /// Returns the cluster that logically follows this cursor, if any.
    fn downstreamCluster(layout: *const ClusterLayout): Cluster? {
        return layout.clusterFromByteIndex(_.index);
    }

    /// Returns the pair of clusters that logically bound the cursor position
    /// (`first` = upstream, `second` = downstream).
    fn logicalClusters(layout: *const ClusterLayout): ClusterPair {
        return ClusterPair{
            first: _.upstreamCluster(layout),
            second: _.downstreamCluster(layout),
        };
    }

    /// Returns the pair of clusters that visually bound the cursor position
    /// (`first` = left, `second` = right).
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

    /// Returns a new cursor positioned at the previous cluster boundary in visual order.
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

    /// Returns a new cursor positioned at the next cluster boundary in visual order.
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

    /// Returns a new cursor positioned at the next word boundary in visual order.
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

    /// Returns a new cursor positioned at the previous word boundary in visual order.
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

    /// Returns a new cursor positioned at the next logical start of a word, skipping over
    /// whitespace. If there is no next word, the cursor lands at the end of the text.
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
        // Keep hopping over whitespace boundaries to land on the start of the next actual word.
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

    /// Returns a new cursor positioned at the previous logical start of a word, skipping
    /// over whitespace. If inside a word, lands at that word's logical start.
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

    /// Returns a rectangle representing the visual geometry of the cursor in layout space.
    ///
    /// The `width` parameter defines the width of the resulting caret rectangle.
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

    /// Returns the horizontal visual coordinate (`x0`) of the cursor in layout space.
    fn visualX(layout: *const ClusterLayout): f32 {
        const geom = _.geometry(layout, 0.0);
        return @floatCast(geom.x0);
    }

    /// Returns the index of the line on which this cursor is visually rendered, if any.
    fn lineIndex(layout: *const ClusterLayout): usize? {
        const geom = _.geometry(layout, 0.0);
        const mid_y: f32 = @floatCast((geom.y0 + geom.y1) * 0.5);
        return layout.lineIndexForOffset(mid_y);
    }
}

// ============================================================================
// Selection (1:1 port of editing/selection.rs)
// ============================================================================

/// Granularity at which a selection anchor was initiated (cluster, word, or line).
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AnchorBaseKind {
    /// Standard single-cluster selection anchor.
    Cluster,
    /// Word-granularity selection anchor (e.g. double-click).
    Word,
    /// Line-granularity selection anchor (e.g. triple-click).
    Line,
}

/// Given the anchor base and target selection, returns `[anchor, focus]` of the extended selection.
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

/// Defines a range (or collapsed caret) within a text layout.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Selection {
    /// Where the selection was initiated.
    anchor: Cursor = Cursor.default();
    /// Current active end of the selection.
    focus: Cursor = Cursor.default();
    /// Granularity kind of the initial selection anchor.
    anchor_base_kind: AnchorBaseKind = .Cluster;
    /// Start cursor of the anchor base (for word/line drag extension).
    anchor_base_start: Cursor = Cursor.default();
    /// End cursor of the anchor base (for word/line drag extension).
    anchor_base_end: Cursor = Cursor.default();
    /// Saved horizontal coordinate for vertical line-to-line cursor movement.
    h_pos: f32? = null;

    /// Creates a new selection from the given anchor and focus cursors.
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

    /// Creates a new collapsed selection at `cursor`.
    static fn fromCursor(cursor: Cursor): Selection {
        return Selection.new(cursor, cursor);
    }

    /// Creates a new collapsed selection from the given byte index and affinity.
    static fn fromByteIndex(layout: *const ClusterLayout, index: usize, affinity: Affinity): Selection {
        return Selection.fromCursor(Cursor.fromByteIndex(layout, index, affinity));
    }

    /// Creates a new collapsed selection from the given point.
    static fn fromPoint(layout: *const ClusterLayout, x: f32, y: f32): Selection {
        return Selection.fromCursor(Cursor.fromPoint(layout, x, y));
    }

    /// Creates a new selection bounding the word at the given coordinates.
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

    /// Creates a new selection bounding the physical line at the given coordinates.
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

    /// Creates a new selection bounding the "logical" line at the given coordinates
    /// (delimited by explicit line break characters rather than soft-wrapping).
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

    /// Returns `true` if the anchor and focus of the selection are at the same byte index.
    fn isCollapsed(): bool {
        return _.anchor.index == _.focus.index;
    }

    /// Returns a new collapsed selection at the position of the current focus.
    fn collapse(): Selection {
        return Selection.fromCursor(_.focus);
    }

    /// Returns `true` if two selections have equal anchor and focus cursors.
    fn eql(other: Selection): bool {
        return _.anchor.eql(other.anchor) && _.focus.eql(other.focus);
    }

    /// Returns the ordered `[min(anchor, focus), max(anchor, focus))` byte range.
    fn textRange(): StyleRange {
        const a = _.anchor.index;
        const f = _.focus.index;
        if (a <= f) {
            return StyleRange{ start: a, end: f };
        }
        return StyleRange{ start: f, end: a };
    }

    /// Returns a new selection guaranteed to be within the bounds of the given layout.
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

    /// Either extends the current anchor to `focus` or collapses to `focus`.
    fn maybeExtend(focus: Cursor, do_extend: bool): Selection {
        if (do_extend) {
            return Selection.new(_.anchor, focus);
        }
        return Selection.fromCursor(focus);
    }

    /// Returns a new selection with the focus at the next cluster in visual order.
    fn nextVisual(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (!_.isCollapsed() && !do_extend) {
            const ag = _.anchor.geometry(layout, 0.0);
            const fg = _.focus.geometry(layout, 0.0);
            const anchor_greater = (ag.y0 > fg.y0) || (ag.y0 == fg.y0 && ag.x0 > fg.x0);
            return Selection.fromCursor(if (anchor_greater) _.anchor else _.focus);
        }
        return _.maybeExtend(_.focus.nextVisual(layout), do_extend);
    }

    /// Returns a new selection with the focus at the previous cluster in visual order.
    fn previousVisual(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (!_.isCollapsed() && !do_extend) {
            const ag = _.anchor.geometry(layout, 0.0);
            const fg = _.focus.geometry(layout, 0.0);
            const anchor_less = (ag.y0 < fg.y0) || (ag.y0 == fg.y0 && ag.x0 < fg.x0);
            return Selection.fromCursor(if (anchor_less) _.anchor else _.focus);
        }
        return _.maybeExtend(_.focus.previousVisual(layout), do_extend);
    }

    /// Returns a new selection with the focus moved to the next word in visual order.
    fn nextVisualWord(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.maybeExtend(_.focus.nextVisualWord(layout), do_extend);
    }

    /// Returns a new selection with the focus moved to the previous word in visual order.
    fn previousVisualWord(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.maybeExtend(_.focus.previousVisualWord(layout), do_extend);
    }

    /// Returns a new selection with the focus moved to the next line, maintaining horizontal position.
    fn nextLine(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.moveLines(layout, 1, do_extend);
    }

    /// Returns a new selection with the focus moved to the previous line, maintaining horizontal position.
    fn previousLine(layout: *const ClusterLayout, do_extend: bool): Selection {
        return _.moveLines(layout, -1, do_extend);
    }

    /// Returns a new selection with the focus moved by `delta` lines (negative = up, positive = down).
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

    /// Moves the selection focus to `line_index`, preserving the saved horizontal `h_pos`.
    fn moveToLine(layout: *const ClusterLayout, line_index: usize, do_extend: bool): Selection {
        if (line_index >= layout.lines.items.len) return _;
        const line = layout.lines.items[line_index];
        const h_pos = _.h_pos ?? _.focus.visualX(layout);
        // Set `y` to the vertical midpoint of the target line.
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

    /// Returns a new selection with the focus moved to the start of the current physical line.
    fn lineStart(layout: *const ClusterLayout, do_extend: bool): Selection {
        if (li := _.focus.lineIndex(layout)) {
            const line = layout.lines.items[li];
            return _.maybeExtend(Cursor.fromByteIndex(layout, line.text_start, .Downstream), do_extend);
        }
        return _;
    }

    /// Returns a new selection with the focus moved to just after the previous hard line break.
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

    /// Returns a new selection with the focus moved to the end of the current physical line.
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

    /// Returns a new selection with the focus moved to just before the next hard line break.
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
            // Select up to before the newline character with downstream affinity.
            const before_nl = if (result_byte > 0) result_byte - 1 else 0;
            return _.maybeExtend(Cursor.fromByteIndex(layout, before_nl, .Downstream), do_extend);
        }
        return _;
    }

    /// Returns a new selection with the focus extended to `(x, y)` at the initial anchor granularity
    /// (cluster, word, or line).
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

    /// Returns a new selection with the focus extended to `(x, y)` using shift-click semantics,
    /// anchoring on the far side of any word/line anchor base.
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

    /// Returns a new selection with the current anchor and the focus set to `focus`.
    fn extend(focus: Cursor): Selection {
        return Selection.new(_.anchor, focus);
    }

    /// Populates `out` with the visual highlight rectangles and line indices representing
    /// this selection for the given layout.
    fn geometry(
        allocator: std.mem.Allocator,
        layout: *const ClusterLayout,
        out: *ManagedVec<SelectionRect>,
    )! {
        if (out.buf.len == 0) out.alloc = allocator;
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
                                out.push(SelectionRect{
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
                    out.push(SelectionRect{
                        rect: BoundingBox.new(start_x, line_min, end_x, line_max),
                        line_index: line_ix,
                    })?;
                }
            } else {
                const x: f64 = (m.offset + m.inline_min_coord) as f64;
                const w: f64 = m.advance as f64;
                out.push(SelectionRect{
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

/// Opaque representation of an editor layout generation counter.
///
/// Overflow wraps safely since generations are only compared for equality.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Generation {
    /// Monotonically wrapping revision counter.
    value: u32 = 0;

    /// Increments the generation counter so it differs from its previous value.
    fn nudge(*_) {
        _.value +%= 1;
    }

    /// Returns `true` if two `Generation` counters have the same value.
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

/// Basic plain text editor with a single style applied to the entire text.
///
/// Internally wraps a UTF-8 buffer and its corresponding `ClusterLayout`, keeping
/// selection, IME composing range, and generation counter synchronized.
fn replaceByteRange(buf: *ManagedVec<u8>, alloc: std.mem.Allocator, start: usize, del_len: usize, replacement: []const u8): void! {
    if (buf.buf.len == 0) buf.alloc = alloc;
    const old_len = buf.items.len;
    const end = start + del_len;
    const tail_len = old_len - end;
    if (replacement.len > del_len) {
        const grow = replacement.len - del_len;
        buf.reserve(grow)?;
        const new_len = old_len + grow;
        let i = tail_len;
        while (i > 0) {
            i -= 1;
            buf.buf[start + replacement.len + i] = buf.buf[end + i];
        }
        @memcpy(buf.buf[start .. start + replacement.len], replacement);
        buf.len = new_len;
        buf.items = buf.buf[0..new_len];
    } else {
        if (replacement.len > 0) {
            @memcpy(buf.buf[start .. start + replacement.len], replacement);
        }
        if (replacement.len < del_len) {
            let i: usize = 0;
            while (i < tail_len) : (i += 1) {
                buf.buf[start + replacement.len + i] = buf.buf[end + i];
            }
            const new_len = old_len - (del_len - replacement.len);
            buf.len = new_len;
            buf.items = buf.buf[0..new_len];
        }
    }
}

pub struct PlainEditor {
    /// Cached layout built from `buffer`.
    layout_data: ClusterLayout = ClusterLayout.init();
    /// Raw UTF-8 text buffer (including any active IME preedit text).
    buffer: ManagedVec<u8> = ManagedVec<u8>.init(std.heap.page_allocator);
    /// Default style set applied to the entire editor text.
    default_styles: StyleSet = StyleSet.empty();
    /// Current selection or collapsed caret position.
    selection: Selection = Selection.new(Cursor.default(), Cursor.default());
    /// Byte offsets of IME composing preedit text in `buffer`, or `null` if not composing.
    compose: StyleRange? = null;
    /// Optional wrapping width constraint for the layout.
    width: f32? = null;
    /// Base font size in logical units.
    font_size: f32 = 16.0;
    /// Display scale factor applied during layout.
    scale: f32 = 1.0;
    /// Active letter/word/tab spacing configuration.
    spacing: SpacingResolver = SpacingResolver.new(0.0, 0.0, 8.0, false);
    /// Whether `layout_data` needs to be rebuilt before geometry/selection queries.
    layout_dirty: bool = true;
    /// Current layout generation counter for dirty-checking redraws.
    generation: Generation = Generation{};
    /// Whether the caret cursor should be shown (IME may request hiding it).
    show_cursor: bool = true;

    /// Creates a new plain text editor with default font size `font_size`.
    static fn new(font_size: f32): PlainEditor {
        return PlainEditor{
            default_styles: StyleSet.new(font_size),
            font_size: font_size,
        };
    }

    /// Releases all heap-allocated buffers owned by the editor.
    fn deinit(*_, allocator: std.mem.Allocator) {
        _.layout_data.deinit(allocator);
        _.buffer.deinit();
    }

    /// Borrows the raw text content of the buffer, including any IME preedit region.
    fn rawText(): string {
        return _.buffer.items;
    }

    /// Returns `true` if the editor is currently in IME composing mode.
    fn isComposing(): bool {
        return _.compose != null;
    }

    /// Returns `true` if the caret cursor should currently be rendered.
    fn isCursorVisible(): bool {
        return _.show_cursor;
    }

    /// Returns the current layout `Generation` counter for redraw invalidation.
    fn getGeneration(): Generation {
        return _.generation;
    }

    /// Returns the current display scale factor.
    fn getScale(): f32 {
        return _.scale;
    }

    /// Returns the current base font size.
    fn getFontSize(): f32 {
        return _.font_size;
    }

    /// Replaces the entire text buffer and resets IME composing state.
    fn setText(*_, allocator: std.mem.Allocator, text: string)! {
        if (_.buffer.buf.len == 0) _.buffer.alloc = allocator;
        _.buffer.clearRetainingCapacity();
        _.buffer.appendSlice(text)?;
        _.compose = null;
        _.layout_dirty = true;
        _.generation.nudge();
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream);
    }

    /// Sets the wrapping width of the layout and marks it dirty.
    fn setWidth(*_, width: f32?) {
        _.width = width;
        _.layout_dirty = true;
    }

    /// Sets the base font size and marks the layout dirty.
    fn setFontSize(*_, font_size: f32) {
        _.font_size = font_size;
        _.layout_dirty = true;
    }

    /// Sets the spacing configuration and marks the layout dirty.
    fn setSpacing(*_, spacing: SpacingResolver) {
        _.spacing = spacing;
        _.layout_dirty = true;
    }

    /// Rebuilds the layout if it is marked dirty and refreshes the current selection.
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

    /// Replaces bytes in `[start, end)` with `replacement` and marks the layout dirty.
    fn replaceRange(*_, allocator: std.mem.Allocator, start: usize, end: usize, replacement: string)! {
        const s = if (start > _.buffer.items.len) _.buffer.items.len else start;
        const e = if (end > _.buffer.items.len) _.buffer.items.len else if (end < s) s else end;
        replaceByteRange(&_.buffer, allocator, s, e - s, replacement)?;
        _.layout_dirty = true;
        _.generation.nudge();
    }

    /// Inserts `s` at the caret or replaces the active selection / IME preedit range.
    fn insertOrReplaceSelection(*_, allocator: std.mem.Allocator, s: string)! {
        const range = _.compose ?? _.selection.textRange();
        _.compose = null;
        _.replaceRange(allocator, range.start, range.end, s)?;
        _.refreshLayout(allocator)?;
        const new_idx = range.start + s.len;
        _.selection = Selection.fromByteIndex(&_.layout_data, new_idx, .Upstream);
        _.show_cursor = true;
    }

    /// Deletes the active selection.
    fn deleteSelection(*_, allocator: std.mem.Allocator)! {
        _.insertOrReplaceSelection(allocator, "")?;
    }

    /// Deletes up to `len` bytes before the selection (clamped to a UTF-8 char boundary).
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

    /// Deletes up to `len` bytes after the selection (clamped to a UTF-8 char boundary).
    fn deleteBytesAfterSelection(*_, allocator: std.mem.Allocator, len: usize)! {
        if (len == 0) return;
        _.refreshLayout(allocator)?;
        const range = _.selection.textRange();
        const raw_end = if (range.end + len < _.buffer.items.len) range.end + len else _.buffer.items.len;
        const end = ceilCharBoundary(_.buffer.items, raw_end);
        _.replaceRange(allocator, range.end, end, "")?;
        _.refreshLayout(allocator)?;
    }

    /// Deletes the selection or the next cluster (typical Delete key behavior).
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

    /// Deletes the selection or up to the next word boundary (typical Ctrl+Delete behavior).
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

    /// Deletes the selection or the previous character (typical Backspace behavior).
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

    /// Deletes the selection or back to the previous word boundary (typical Ctrl+Backspace behavior).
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

    /// Sets the IME preedit composing text and optional preedit-relative cursor range.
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

    /// Stops IME composing, removes the preedit text, and restores the caret.
    fn clearCompose(*_, allocator: std.mem.Allocator)! {
        if (c := _.compose) {
            _.compose = null;
            _.replaceRange(allocator, c.start, c.end, "")?;
            _.refreshLayout(allocator)?;
            _.selection = Selection.fromByteIndex(&_.layout_data, c.start, .Downstream);
            _.show_cursor = true;
        }
    }

    /// Commits the IME preedit text in place and restores cursor visibility.
    fn finishCompose(*_) {
        _.compose = null;
        _.show_cursor = true;
    }

    // ---- Cursor & Selection Navigation ----

    /// Moves the cursor to the cluster boundary nearest `(x, y)` in the layout.
    fn moveToPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromPoint(&_.layout_data, x, y);
    }

    /// Moves the cursor to the given UTF-8 byte index.
    fn moveToByte(*_, allocator: std.mem.Allocator, index: usize)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, index, .Downstream);
    }

    /// Moves the cursor to the start of the buffer.
    fn moveToTextStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, 0, .Downstream);
    }

    /// Moves the cursor to the end of the buffer.
    fn moveToTextEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream);
    }

    /// Moves the cursor to the start of the current physical line.
    fn moveToLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineStart(&_.layout_data, false);
    }

    /// Moves the cursor to the end of the current physical line.
    fn moveToLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineEnd(&_.layout_data, false);
    }

    /// Moves the cursor to just after the previous hard line break.
    fn moveToHardLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineStart(&_.layout_data, false);
    }

    /// Moves the cursor to just before the next hard line break.
    fn moveToHardLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineEnd(&_.layout_data, false);
    }

    /// Moves the cursor to the next cluster left in visual order.
    fn moveLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisual(&_.layout_data, false);
    }

    /// Moves the cursor to the next cluster right in visual order.
    fn moveRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisual(&_.layout_data, false);
    }

    /// Moves the cursor to the next word boundary left in visual order.
    fn moveWordLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisualWord(&_.layout_data, false);
    }

    /// Moves the cursor to the next word boundary right in visual order.
    fn moveWordRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisualWord(&_.layout_data, false);
    }

    /// Moves up to the closest cluster boundary on the previous line, preserving horizontal position.
    fn moveUp(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousLine(&_.layout_data, false);
    }

    /// Moves down to the closest cluster boundary on the next line, preserving horizontal position.
    fn moveDown(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextLine(&_.layout_data, false);
    }

    // ---- Selection Extension ----

    /// Selects the entire text buffer.
    fn selectAll(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.new(
            Cursor.fromByteIndex(&_.layout_data, 0, .Downstream),
            Cursor.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream),
        );
    }

    /// Collapses the current selection into a caret at the focus position.
    fn collapseSelection(*_) {
        _.selection = _.selection.collapse();
    }

    /// Extends the selection focus one cluster left in visual order.
    fn selectLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisual(&_.layout_data, true);
    }

    /// Extends the selection focus one cluster right in visual order.
    fn selectRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisual(&_.layout_data, true);
    }

    /// Extends the selection focus to the next word boundary left in visual order.
    fn selectWordLeft(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousVisualWord(&_.layout_data, true);
    }

    /// Extends the selection focus to the next word boundary right in visual order.
    fn selectWordRight(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextVisualWord(&_.layout_data, true);
    }

    /// Extends the selection focus up to the previous line, preserving horizontal position.
    fn selectUp(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.previousLine(&_.layout_data, true);
    }

    /// Extends the selection focus down to the next line, preserving horizontal position.
    fn selectDown(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.nextLine(&_.layout_data, true);
    }

    /// Extends the selection focus to the start of the current physical line.
    fn selectToLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineStart(&_.layout_data, true);
    }

    /// Extends the selection focus to the end of the current physical line.
    fn selectToLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.lineEnd(&_.layout_data, true);
    }

    /// Extends the selection focus to just after the previous hard line break.
    fn selectToHardLineStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineStart(&_.layout_data, true);
    }

    /// Extends the selection focus to just before the next hard line break.
    fn selectToHardLineEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.hardLineEnd(&_.layout_data, true);
    }

    /// Extends the selection focus to the start of the buffer.
    fn selectToTextStart(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.extend(Cursor.fromByteIndex(&_.layout_data, 0, .Downstream));
    }

    /// Extends the selection focus to the end of the buffer.
    fn selectToTextEnd(*_, allocator: std.mem.Allocator)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.extend(Cursor.fromByteIndex(&_.layout_data, _.buffer.items.len, .Upstream));
    }

    /// Selects the word at layout coordinates `(x, y)`.
    fn selectWordAtPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.wordFromPoint(&_.layout_data, x, y);
    }

    /// Selects the physical line at layout coordinates `(x, y)`.
    fn selectLineAtPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.lineFromPoint(&_.layout_data, x, y);
    }

    /// Selects the logical (hard-break delimited) line at layout coordinates `(x, y)`.
    fn selectHardLineAtPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.hardLineFromPoint(&_.layout_data, x, y);
    }

    /// Extends the selection focus to `(x, y)` at the initial anchor granularity.
    fn extendSelectionToPoint(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.extendToPoint(&_.layout_data, x, y);
    }

    /// Extends the selection focus to `(x, y)` using shift-click semantics.
    fn shiftClickExtension(*_, allocator: std.mem.Allocator, x: f32, y: f32)! {
        _.refreshLayout(allocator)?;
        _.selection = _.selection.shiftClickExtension(&_.layout_data, x, y);
    }

    /// Selects the UTF-8 byte range `[start, end)`.
    fn selectByteRange(*_, allocator: std.mem.Allocator, start: usize, end: usize)! {
        _.refreshLayout(allocator)?;
        _.selection = Selection.new(
            Cursor.fromByteIndex(&_.layout_data, start, .Downstream),
            Cursor.fromByteIndex(&_.layout_data, end, .Upstream),
        );
    }

    /// Replaces the current selection wholesale.
    fn setSelection(*_, selection: Selection) {
        _.selection = selection;
    }

    /// Returns the currently selected text slice, or `null` if composing or out of bounds.
    fn selectedText(): string? {
        if (_.isComposing()) return null;
        const r = _.selection.textRange();
        if (r.start > _.buffer.items.len || r.end > _.buffer.items.len || r.start > r.end) return null;
        return _.buffer.items[r.start..r.end];
    }

    /// Returns a rectangle representing the current caret position, or `null` if hidden.
    fn cursorGeometry(*_, size: f32): BoundingBox? {
        if (!_.show_cursor) return null;
        return _.selection.focus.geometry(&_.layout_data, size);
    }

    /// Populates `out` with rectangles representing the selected portions of text.
    fn selectionGeometry(*_, allocator: std.mem.Allocator, out: *ManagedVec<SelectionRect>)! {
        _.selection.geometry(allocator, &_.layout_data, out)?;
    }
}
