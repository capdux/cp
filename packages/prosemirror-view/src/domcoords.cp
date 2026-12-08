const std = @import("std");
import { EditorState, docTextSlice, selectionFrom, selectionTo } from "prosemirror-state";
import { DomTree, DomRect, DOM_NONE } from "./dom";
import { ViewTree } from "./viewdesc";

pub const Coords = struct {
    pub left: f64,
    pub right: f64,
    pub top: f64,
    pub bottom: f64,

    pub static fn point(x: f64, y: f64): Coords {
        return Coords{ left: x, right: x, top: y, bottom: y };
    }
};

pub const PosAtCoordsResult = struct {
    pub pos: usize,
    pub inside: isize,
};

pub const ScrollMargin = struct {
    pub top: f64 = 5.0,
    pub bottom: f64 = 5.0,
    pub left: f64 = 5.0,
    pub right: f64 = 5.0,

    pub static fn uniform(v: f64): ScrollMargin {
        return ScrollMargin{ top: v, bottom: v, left: v, right: v };
    }
};

pub const ScrollDelta = struct {
    pub deltaX: f64 = 0.0,
    pub deltaY: f64 = 0.0,
    pub scrolled: bool = false,
};

pub const StoredScrollPos = struct {
    pub refDOMId: u32,
    pub refTop: f64,
    pub scrollTop: f64,
    pub scrollLeft: f64,
};

pub const TextblockDir = enum(u8) {
    up = 0,
    down = 1,
    left = 2,
    right = 3,
    forward = 4,
    backward = 5,
};

/// Computes the viewport bounding box of character position `pos` in the view.
pub fn coordsAtPos(dom: *const DomTree, viewTree: *const ViewTree, pos: usize, side: i32): Coords {
    const domPos = viewTree.domFromPos(pos, side);
    if (node := dom.getNode(domPos.nodeId)) {
        if (node.kind == .text) {
            const x = node.rect.left + @as(f64, @floatFromInt(domPos.offset)) * dom.charWidthPx;
            return Coords{
                left: x,
                right: x,
                top: node.rect.top,
                bottom: node.rect.bottom,
            };
        }
        return Coords{
            left: node.rect.left,
            right: node.rect.left,
            top: node.rect.top,
            bottom: node.rect.top + dom.lineHeightPx,
        };
    }
    return Coords{ left: 0.0, right: 0.0, top: 0.0, bottom: dom.lineHeightPx };
}

/// Finds the document position corresponding to viewport coordinates `(left, top)`.
pub fn posAtCoords(dom: *const DomTree, viewTree: *const ViewTree, left: f64, top: f64): PosAtCoordsResult? {
    const rootNode = dom.getNode(dom.rootId) ?? return null;
    if (top < rootNode.rect.top - 1.0 || top > rootNode.rect.bottom + dom.lineHeightPx) {
        return null;
    }

    let bestPos: usize = 0;
    let bestInside: isize = -1;
    let bestDist: f64 = 1e18;

    for (d of viewTree.descs.items) {
        if (d.kind != .text) continue;
        if (node := dom.getNode(d.domId)) {
            const dy = if (top < node.rect.top) (node.rect.top - top) else if (top > node.rect.bottom) (top - node.rect.bottom) else 0.0;
            const clampedX = if (left < node.rect.left) node.rect.left else if (left > node.rect.right) node.rect.right else left;
            const dx = @abs(left - clampedX);
            const dist = dy * 1000.0 + dx;
            if (dist < bestDist) {
                bestDist = dist;
                const relPx = @max(0.0, clampedX - node.rect.left);
                const charOff = @min(@as(usize, @intFromFloat(@round(relPx / dom.charWidthPx))), d.textLen);
                bestPos = d.textStart + charOff;
                bestInside = @as(isize, @intCast(d.textStart));
            }
        }
    }

    return PosAtCoordsResult{
        pos: bestPos,
        inside: bestInside,
    };
}

/// Computes whether the selection head is at the edge of its textblock in `dir`.
pub fn endOfTextblock(
    dom: *const DomTree,
    viewTree: *const ViewTree,
    state: *const EditorState,
    dir: TextblockDir,
): bool {
    const text = docTextSlice(&state.doc);
    const head = state.selection.head;
    const startPos = selectionFrom(state.selection);
    const to = selectionTo(state.selection);

    switch (dir) {
        .left, .backward => {
            if (startPos != to) return false;
            return head == 0;
        },
        .right, .forward => {
            if (startPos != to) return false;
            return head >= text.len;
        },
        .up => {
            const c = coordsAtPos(dom, viewTree, head, 1);
            const startC = coordsAtPos(dom, viewTree, 0, 1);
            return @abs(c.top - startC.top) < 1.0;
        },
        .down => {
            const c = coordsAtPos(dom, viewTree, head, -1);
            const endC = coordsAtPos(dom, viewTree, text.len, -1);
            return @abs(c.bottom - endC.bottom) < 1.0;
        },
    }
}

/// Adjusts scrollTop / scrollLeft on `dom.rootId` so `rect` is visible within
/// `threshold` and `margin` bounds.
pub fn scrollRectIntoView(
    dom: *DomTree,
    rect: Coords,
    threshold: ScrollMargin,
    margin: ScrollMargin,
): ScrollDelta {
    let delta = ScrollDelta{};
    const rootOpt = dom.getNodeMut(dom.rootId);
    if (rootOpt == null) return delta;
    let root = rootOpt.?;

    const viewTop = root.scrollTop + threshold.top;
    const viewBottom = root.scrollTop + root.rect.height() - threshold.bottom;
    const viewLeft = root.scrollLeft + threshold.left;
    const viewRight = root.scrollLeft + root.rect.width() - threshold.right;

    if (rect.top < viewTop) {
        const nextTop = @max(0.0, rect.top - margin.top);
        delta.deltaY = nextTop - root.scrollTop;
        root.scrollTop = nextTop;
        delta.scrolled = true;
    } else if (rect.bottom > viewBottom) {
        const nextTop = @max(0.0, rect.bottom - root.rect.height() + margin.bottom);
        delta.deltaY = nextTop - root.scrollTop;
        root.scrollTop = nextTop;
        delta.scrolled = true;
    }

    if (rect.left < viewLeft) {
        const nextLeft = @max(0.0, rect.left - margin.left);
        delta.deltaX = nextLeft - root.scrollLeft;
        root.scrollLeft = nextLeft;
        delta.scrolled = true;
    } else if (rect.right > viewRight) {
        const nextLeft = @max(0.0, rect.right - root.rect.width() + margin.right);
        delta.deltaX = nextLeft - root.scrollLeft;
        root.scrollLeft = nextLeft;
        delta.scrolled = true;
    }

    return delta;
}

pub fn storeScrollPos(dom: *const DomTree): StoredScrollPos {
    if (root := dom.getNode(dom.rootId)) {
        return StoredScrollPos{
            refDOMId: dom.rootId,
            refTop: root.rect.top,
            scrollTop: root.scrollTop,
            scrollLeft: root.scrollLeft,
        };
    }
    return StoredScrollPos{
        refDOMId: DOM_NONE,
        refTop: 0.0,
        scrollTop: 0.0,
        scrollLeft: 0.0,
    };
}

pub fn resetScrollPos(dom: *DomTree, stored: StoredScrollPos) {
    if (root := dom.getNodeMut(stored.refDOMId)) {
        const diff = root.rect.top - stored.refTop;
        root.scrollTop = @max(0.0, stored.scrollTop + diff);
        root.scrollLeft = stored.scrollLeft;
    }
}
