const std = @import("std");

pub struct NodeTypeSpec {
    isAtom: bool = false,
    isText: bool = false,
    isTextblock: bool = false,
    inlineContent: bool = false,
    isolating: bool = false,
    selectable: bool = true,
    createGapCursor: bool = false,
    allowGapCursor: bool? = null,
    defaultChildIsTextblock: bool = true,
}

const emptyGapNodes: [0]GapNode = [];

pub struct GapNode {
    name: string,
    spec: NodeTypeSpec = NodeTypeSpec {},
    children: []const GapNode = emptyGapNodes[0..],
    textLen: usize = 0,
}

pub fn gapNodeSize(node: *const GapNode): usize {
    if (node.spec.isText) return node.textLen;
    if (node.spec.isAtom) return 1;
    let total: usize = 2;
    for (child of node.children) {
        total += gapNodeSize(&child);
    }
    return total;
}

pub struct PathEntry {
    node: *const GapNode,
    index: usize,
    offset: usize,
}

pub struct ResolvedPos {
    doc: *const GapNode,
    pos: usize,
    depth: usize,
    path: [16]PathEntry,
}

pub fn resolvePos(doc: *const GapNode, targetPos: usize): ResolvedPos {
    let rp = ResolvedPos { doc: doc, pos: targetPos, depth: 0, path: undefined };
    let cur: *const GapNode = doc;
    let rem = targetPos;
    let depth: usize = 0;
    while (depth < 15) {
        let idx: usize = 0;
        let offset: usize = 0;
        let descended = false;
        while (idx < cur.children.len) {
            const child = &cur.children[idx];
            const sz = gapNodeSize(child);
            if (rem < offset + sz) {
                if (rem == offset || child.spec.isAtom || child.spec.isText) {
                    rp.path[depth] = PathEntry { node: cur, index: idx, offset: offset };
                    rp.depth = depth;
                    return rp;
                }
                rp.path[depth] = PathEntry { node: cur, index: idx, offset: offset };
                cur = child;
                rem = rem - offset - 1;
                depth += 1;
                descended = true;
                break;
            }
            offset += sz;
            idx += 1;
        }
        if (!descended) {
            rp.path[depth] = PathEntry { node: cur, index: idx, offset: offset };
            rp.depth = depth;
            return rp;
        }
    }
    return rp;
}

pub fn rpParent(rp: *const ResolvedPos): *const GapNode {
    return rp.path[rp.depth].node;
}

pub fn rpIndex(rp: *const ResolvedPos, d: usize): usize {
    return rp.path[d].index;
}

pub fn rpIndexAfter(rp: *const ResolvedPos, d: usize): usize {
    return rp.path[d].index + (if (d < rp.depth) @as(usize, 1) else @as(usize, 0));
}

pub fn needsGap(spec: NodeTypeSpec): bool {
    return spec.isAtom || spec.isolating || spec.createGapCursor;
}

pub fn closedBefore(rp: *const ResolvedPos): bool {
    let d: i64 = rp.depth as i64;
    while (d >= 0) {
        const du = d as usize;
        const index = rpIndex(rp, du);
        const parent = rp.path[du].node;
        if (index == 0) {
            if (parent.spec.isolating) return true;
            d -= 1;
            continue;
        }
        let before: *const GapNode = &parent.children[index - 1];
        while (true) {
            if ((before.children.len == 0 && !before.spec.inlineContent) || needsGap(before.spec)) return true;
            if (before.spec.inlineContent) return false;
            if (before.children.len == 0) return true;
            before = &before.children[before.children.len - 1];
        }
    }
    return true;
}

pub fn closedAfter(rp: *const ResolvedPos): bool {
    let d: i64 = rp.depth as i64;
    while (d >= 0) {
        const du = d as usize;
        const index = rpIndexAfter(rp, du);
        const parent = rp.path[du].node;
        if (index >= parent.children.len) {
            if (parent.spec.isolating) return true;
            d -= 1;
            continue;
        }
        let after: *const GapNode = &parent.children[index];
        while (true) {
            if ((after.children.len == 0 && !after.spec.inlineContent) || needsGap(after.spec)) return true;
            if (after.spec.inlineContent) return false;
            if (after.children.len == 0) return true;
            after = &after.children[0];
        }
    }
    return true;
}

pub struct GapCursor {
    anchor: usize,
    head: usize,
    visible: bool = false,
}

pub struct GapBookmark {
    pos: usize,
}

pub fn gapCursorNew(pos: usize): GapCursor {
    return GapCursor { anchor: pos, head: pos, visible: false };
}

pub fn gapCursorEq(a: GapCursor, b: GapCursor): bool {
    return a.head == b.head;
}

pub fn gapCursorToJson(gc: GapCursor, buf: []u8): !string {
    return std.fmt.bufPrint(buf, "{{\"type\":\"gapcursor\",\"pos\":{d}}}", .{gc.head});
}

pub fn gapCursorFromJson(posVal: i64): !GapCursor {
    if (posVal < 0) return error.RangeError;
    return gapCursorNew(posVal as usize);
}

pub fn gapCursorGetBookmark(gc: GapCursor): GapBookmark {
    return GapBookmark { pos: gc.anchor };
}

pub fn gapBookmarkMap(bm: GapBookmark, delta: i64): GapBookmark {
    const next = (bm.pos as i64) + delta;
    return GapBookmark { pos: if (next < 0) 0 else (next as usize) };
}

pub fn gapCursorValid(rp: *const ResolvedPos): bool {
    const parent = rpParent(rp);
    if (parent.spec.inlineContent || !closedBefore(rp) || !closedAfter(rp)) return false;
    if (overrideVal := parent.spec.allowGapCursor) return overrideVal;
    return parent.spec.defaultChildIsTextblock;
}

pub fn findGapCursorFrom(doc: *const GapNode, startPos: usize, dir: i32, mustMoveInit: bool): usize? {
    const totalContent = if (gapNodeSize(doc) >= 2) gapNodeSize(doc) - 2 else 0;
    let cur = startPos;
    let mustMove = mustMoveInit;
    let steps: usize = 0;
    while (steps <= totalContent + 1) {
        const rp = resolvePos(doc, cur);
        if (!mustMove && gapCursorValid(&rp)) return cur;
        mustMove = false;
        if (dir > 0) {
            if (cur >= totalContent) return null;
            cur += 1;
        } else {
            if (cur == 0) return null;
            cur -= 1;
        }
        steps += 1;
    }
    return null;
}
