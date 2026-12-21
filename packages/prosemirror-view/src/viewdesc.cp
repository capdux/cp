const std = @import("std");
import { DocNode, docTextSlice } from "prosemirror-state";
import { DomTree, DomPosition, DOM_NONE } from "./dom";
import { Decoration, DecorationSet } from "./decoration";

pub const NOT_DIRTY: u8 = 0;
pub const CHILD_DIRTY: u8 = 1;
pub const CONTENT_DIRTY: u8 = 2;
pub const NODE_DIRTY: u8 = 3;

pub const VIEW_DESC_NONE: u32 = 0xFFFF_FFFF;

pub const ViewDescKind = enum(u8) {
    doc = 0,
    block = 1,
    mark = 2,
    text = 3,
    widget = 4,
    composition = 5,
    hack_br = 6,
};

pub const ViewDesc = struct {
    pub id: u32,
    pub kind: ViewDescKind,
    pub parentId: u32,
    pub children: std.ArrayListUnmanaged(u32),
    pub domId: u32,
    pub contentDomId: u32,
    pub dirty: u8,
    pub textStart: usize,
    pub textLen: usize,
    pub widgetId: u32,
    pub widgetSide: i32,
    pub markKind: []u8,
    pub inlineClass: []u8,
    pub ignoreForCoords: bool,
    pub alive: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.children.deinit(alloc);
        unsafe { alloc.free(_.markKind); }
        unsafe { alloc.free(_.inlineClass); }
    }

    pub fn border(): usize {
        return switch (_.kind) {
            .block => 1,
            else => 0,
        };
    }

    pub fn isLeaf(): bool {
        return _.kind == .text || _.kind == .widget || _.kind == .hack_br;
    }

    pub fn matchesWidget(widgetId: u32, side: i32): bool {
        return _.kind == .widget && _.widgetId == widgetId && _.widgetSide == side;
    }

    pub fn matchesMark(markKind: []const u8): bool {
        return _.kind == .mark && std.mem.eql(u8, _.markKind, markKind);
    }

    pub fn matchesHack(): bool {
        return _.kind == .hack_br;
    }
};

pub const ViewTree = struct {
    pub alloc: std.mem.Allocator,
    pub descs: std.ArrayListUnmanaged(ViewDesc),
    pub rootDescId: u32,
    pub paragraphDescId: u32,
    pub updateCount: usize,
    pub syncCount: usize,

    pub static fn init(alloc: std.mem.Allocator, dom: *DomTree): !ViewTree {
        let vt = ViewTree{
            alloc: alloc,
            descs: std.ArrayListUnmanaged(ViewDesc).empty,
            rootDescId: VIEW_DESC_NONE,
            paragraphDescId: VIEW_DESC_NONE,
            updateCount: 0,
            syncCount: 0,
        };
        vt.rootDescId = try vt.allocDesc(.doc, VIEW_DESC_NONE, dom.rootId, dom.rootId);
        if (rootNode := dom.getNodeMut(dom.rootId)) {
            rootNode.viewDescId = vt.rootDescId;
        }
        return vt;
    }

    pub fn deinit(*_) {
        for (*d of _.descs.items) {
            d.deinit(_.alloc);
        }
        _.descs.deinit(_.alloc);
    }

    pub fn allocDesc(*_, kind: ViewDescKind, parentId: u32, domId: u32, contentDomId: u32): !u32 {
        const id = @as(u32, @intCast(_.descs.items.len));
        try _.descs.append(_.alloc, ViewDesc{
            id: id,
            kind: kind,
            parentId: parentId,
            children: std.ArrayListUnmanaged(u32).empty,
            domId: domId,
            contentDomId: contentDomId,
            dirty: NOT_DIRTY,
            textStart: 0,
            textLen: 0,
            widgetId: 0,
            widgetSide: 0,
            markKind: try unsafe { _.alloc.dupe(u8, "") },
            inlineClass: try unsafe { _.alloc.dupe(u8, "") },
            ignoreForCoords: kind == .hack_br,
            alive: true,
        });
        if (parentId != VIEW_DESC_NONE && parentId < _.descs.items.len) {
            try _.descs.items[parentId].children.append(_.alloc, id);
        }
        return id;
    }

    pub fn descSize(descId: u32): usize {
        if (descId >= _.descs.items.len) return 0;
        const d = _.descs.items[descId];
        if (d.kind == .text) return d.textLen;
        if (d.kind == .widget || d.kind == .hack_br) return 0;
        let total: usize = 0;
        for (cid of d.children.items) {
            total += _.descSize(cid);
        }
        return total;
    }

    pub fn posAtStart(descId: u32): usize {
        if (descId >= _.descs.items.len) return 0;
        const d = _.descs.items[descId];
        if (d.parentId == VIEW_DESC_NONE) return 0;
        return _.posBeforeChild(d.parentId, descId);
    }

    pub fn posAtEnd(descId: u32): usize {
        return _.posAtStart(descId) + _.descSize(descId);
    }

    pub fn posBeforeChild(parentId: u32, childId: u32): usize {
        if (parentId >= _.descs.items.len) return 0;
        let pos = _.posAtStart(parentId);
        for (cid of _.descs.items[parentId].children.items) {
            if (cid == childId) return pos;
            pos += _.descSize(cid);
        }
        return pos;
    }

    pub fn markDirty(*_, descId: u32, startPos: usize, to: usize) {
        if (descId >= _.descs.items.len) return;
        let d = &_.descs.items[descId];
        const sz = _.descSize(descId);
        if (startPos == 0 && to >= sz) {
            d.dirty = CONTENT_DIRTY;
        } else if (d.dirty < CHILD_DIRTY) {
            d.dirty = CHILD_DIRTY;
        }
        let cur = d.parentId;
        while (cur != VIEW_DESC_NONE && cur < _.descs.items.len) {
            if (_.descs.items[cur].dirty < CHILD_DIRTY) {
                _.descs.items[cur].dirty = CHILD_DIRTY;
            }
            cur = _.descs.items[cur].parentId;
        }
    }

    pub fn markParentsDirty(*_, descId: u32) {
        if (descId >= _.descs.items.len) return;
        let cur = _.descs.items[descId].parentId;
        while (cur != VIEW_DESC_NONE && cur < _.descs.items.len) {
            if (_.descs.items[cur].dirty < CHILD_DIRTY) {
                _.descs.items[cur].dirty = CHILD_DIRTY;
            }
            cur = _.descs.items[cur].parentId;
        }
    }

    /// Reconciles the DOM tree & ViewDesc hierarchy against `doc` and `decos`.
    /// Splits text into decorated inline spans and inserts widget/hack_br nodes.
    pub fn syncFromDoc(*_, dom: *DomTree, doc: *const DocNode, decos: *const DecorationSet): !void {
        _.updateCount += 1;
        const text = docTextSlice(doc);

        // Clear existing children under rootDescId & root DOM
        _.descs.items[_.rootDescId].children.clearRetainingCapacity();
        dom.clearChildren(dom.rootId);

        const pDom = try dom.createElement("p");
        try dom.appendChild(dom.rootId, pDom);
        const pDesc = try _.allocDesc(.block, _.rootDescId, pDom, pDom);
        _.paragraphDescId = pDesc;
        if (pNode := dom.getNodeMut(pDom)) {
            pNode.viewDescId = pDesc;
        }

        // Apply node decorations covering [0, text.len]
        for (d of decos.local.items) {
            if (d.isNode() && d.from == 0 && d.to >= text.len) {
                if (d.spec.className.len > 0) {
                    try dom.addClass(pDom, d.spec.className);
                }
                if (d.spec.attrName.len > 0) {
                    try dom.setAttr(pDom, d.spec.attrName, d.spec.attrValue);
                }
            }
        }

        // Collect boundary cut points from text & decorations
        let cuts = std.ArrayListUnmanaged(usize).empty;
        defer cuts.deinit(_.alloc);
        try cuts.append(_.alloc, 0);
        try cuts.append(_.alloc, text.len);
        for (d of decos.local.items) {
            if (d.isInline() || d.isWidget()) {
                const cf = @min(d.from, text.len);
                const ct = @min(d.to, text.len);
                try appendUniqueSorted(&cuts, _.alloc, cf);
                try appendUniqueSorted(&cuts, _.alloc, ct);
            }
        }

        // Emit widgets at pos 0 with side < 0
        try _.emitWidgetsAt(dom, pDom, pDesc, decos, 0, true);

        if (text.len == 0) {
            // Empty textblock gets a trailing <br class="ProseMirror-trailingBreak">
            const brDom = try dom.createElement("br");
            try dom.addClass(brDom, "ProseMirror-trailingBreak");
            try dom.appendChild(pDom, brDom);
            const brDesc = try _.allocDesc(.hack_br, pDesc, brDom, DOM_NONE);
            if (bn := dom.getNodeMut(brDom)) bn.viewDescId = brDesc;
            try _.emitWidgetsAt(dom, pDom, pDesc, decos, 0, false);
        } else {
            let ci: usize = 0;
            while (ci + 1 < cuts.items.len) : (ci += 1) {
                const segStart = cuts.items[ci];
                const segEnd = cuts.items[ci + 1];
                if (ci > 0) {
                    try _.emitWidgetsAt(dom, pDom, pDesc, decos, segStart, true);
                }
                if (segEnd > segStart) {
                    const segText = text[segStart..segEnd];
                    // Check if any inline decoration covers [segStart, segEnd]
                    let inlineDecoOpt: Decoration? = null;
                    for (d of decos.local.items) {
                        if (d.isInline() && d.from <= segStart && d.to >= segEnd) {
                            inlineDecoOpt = d;
                            break;
                        }
                    }

                    if (ideco := inlineDecoOpt) {
                        const tag = if (ideco.spec.nodeName.len > 0) ideco.spec.nodeName else "span";
                        const spanDom = try dom.createElement(tag);
                        if (ideco.spec.className.len > 0) try dom.addClass(spanDom, ideco.spec.className);
                        if (ideco.spec.style.len > 0) try dom.setAttr(spanDom, "style", ideco.spec.style);
                        if (ideco.spec.attrName.len > 0) try dom.setAttr(spanDom, ideco.spec.attrName, ideco.spec.attrValue);
                        try dom.appendChild(pDom, spanDom);

                        const markDesc = try _.allocDesc(.mark, pDesc, spanDom, spanDom);
                        if (ideco.spec.className.len > 0) {
                            unsafe { _.alloc.free(_.descs.items[markDesc].inlineClass); }
                            _.descs.items[markDesc].inlineClass = try unsafe { _.alloc.dupe(u8, ideco.spec.className) };
                        }
                        if (sn := dom.getNodeMut(spanDom)) sn.viewDescId = markDesc;

                        const txtDom = try dom.createText(segText);
                        try dom.appendChild(spanDom, txtDom);
                        const txtDesc = try _.allocDesc(.text, markDesc, txtDom, DOM_NONE);
                        _.descs.items[txtDesc].textStart = segStart;
                        _.descs.items[txtDesc].textLen = segEnd - segStart;
                        if (tn := dom.getNodeMut(txtDom)) tn.viewDescId = txtDesc;
                    } else {
                        const txtDom = try dom.createText(segText);
                        try dom.appendChild(pDom, txtDom);
                        const txtDesc = try _.allocDesc(.text, pDesc, txtDom, DOM_NONE);
                        _.descs.items[txtDesc].textStart = segStart;
                        _.descs.items[txtDesc].textLen = segEnd - segStart;
                        if (tn := dom.getNodeMut(txtDom)) tn.viewDescId = txtDesc;
                    }
                }
                try _.emitWidgetsAt(dom, pDom, pDesc, decos, segEnd, false);
            }
        }

        _.descs.items[_.rootDescId].dirty = NOT_DIRTY;
        _.syncCount += 1;
        dom.relayout();
    }

    fn emitWidgetsAt(
        *_,
        dom: *DomTree,
        parentDom: u32,
        parentDesc: u32,
        decos: *const DecorationSet,
        pos: usize,
        beforeSide: bool,
    ): !void {
        for (d of decos.local.items) {
            if (!d.isWidget() || d.from != pos) continue;
            const isBefore = d.spec.side < 0;
            if (isBefore != beforeSide) continue;
            const wDom = try dom.createElement(d.spec.widgetTag);
            try dom.addClass(wDom, "ProseMirror-widget");
            if (d.spec.className.len > 0) try dom.addClass(wDom, d.spec.className);
            if (d.spec.widgetText.len > 0) {
                const wt = try dom.createText(d.spec.widgetText);
                try dom.appendChild(wDom, wt);
            }
            try dom.appendChild(parentDom, wDom);
            const wDesc = try _.allocDesc(.widget, parentDesc, wDom, DOM_NONE);
            _.descs.items[wDesc].widgetId = d.widgetId;
            _.descs.items[wDesc].widgetSide = d.spec.side;
            if (wn := dom.getNodeMut(wDom)) wn.viewDescId = wDesc;
        }
    }

    pub fn domFromPos(pos: usize, side: i32): DomPosition {
        * = side;
        if (_.paragraphDescId == VIEW_DESC_NONE || _.paragraphDescId >= _.descs.items.len) {
            return DomPosition{ nodeId: 0, offset: 0 };
        }
        return _.domFromPosRec(_.paragraphDescId, pos);
    }

    fn domFromPosRec(descId: u32, targetPos: usize): DomPosition {
        const d = _.descs.items[descId];
        if (d.kind == .text) {
            const rel = if (targetPos >= d.textStart) @min(targetPos - d.textStart, d.textLen) else 0;
            return DomPosition{ nodeId: d.domId, offset: rel };
        }
        let walked: usize = 0;
        let idx: usize = 0;
        while (idx < d.children.items.len) : (idx += 1) {
            const cid = d.children.items[idx];
            const childSize = _.descSize(cid);
            if (targetPos <= walked + childSize && _.descs.items[cid].kind != .widget && _.descs.items[cid].kind != .hack_br) {
                return _.domFromPosRec(cid, targetPos);
            }
            walked += childSize;
        }
        return DomPosition{ nodeId: d.domId, offset: d.children.items.len };
    }

    pub fn posFromDOM(dom: *const DomTree, nodeId: u32, offset: usize, bias: i32): usize {
        * = bias;
        if (node := dom.getNode(nodeId)) {
            if (node.viewDescId != DOM_NONE && node.viewDescId < _.descs.items.len) {
                const d = _.descs.items[node.viewDescId];
                if (d.kind == .text) {
                    return d.textStart + @min(offset, d.textLen);
                }
                let pos = _.posAtStart(d.id);
                const limit = @min(offset, d.children.items.len);
                let i: usize = 0;
                while (i < limit) : (i += 1) {
                    pos += _.descSize(d.children.items[i]);
                }
                return pos;
            }
        }
        return 0;
    }

    pub fn findDescByDom(dom: *const DomTree, domId: u32): u32 {
        if (node := dom.getNode(domId)) {
            return node.viewDescId;
        }
        return VIEW_DESC_NONE;
    }
};

fn appendUniqueSorted(list: *std.ArrayListUnmanaged(usize), alloc: std.mem.Allocator, val: usize): !void {
    let i: usize = 0;
    while (i < list.items.len) : (i += 1) {
        if (list.items[i] == val) return;
        if (list.items[i] > val) {
            try list.insert(alloc, i, val);
            return;
        }
    }
    try list.append(alloc, val);
}
