const std = @import("std");

pub const DOM_NONE: u32 = 0xFFFF_FFFF;

pub const DomNodeKind = enum(u8) {
    element = 1,
    text = 3,
    comment = 8,
    document_fragment = 11,
};

pub const DomRect = struct {
    pub left: f64 = 0.0,
    pub top: f64 = 0.0,
    pub right: f64 = 0.0,
    pub bottom: f64 = 0.0,

    pub static fn init(left: f64, top: f64, w: f64, h: f64): DomRect {
        return DomRect{
            left: left,
            top: top,
            right: left + w,
            bottom: top + h,
        };
    }

    pub fn width(): f64 {
        return _.right - _.left;
    }

    pub fn height(): f64 {
        return _.bottom - _.top;
    }

    pub fn containsPoint(x: f64, y: f64): bool {
        return x >= _.left && x <= _.right && y >= _.top && y <= _.bottom;
    }
};

pub const DomAttr = struct {
    pub name: []u8,
    pub value: []u8,
};

pub const DomNode = struct {
    pub id: u32,
    pub kind: DomNodeKind,
    pub tagName: []u8,
    pub textContent: []u8,
    pub parentId: u32,
    pub children: std.ArrayListUnmanaged(u32),
    pub attrs: std.ArrayListUnmanaged(DomAttr),
    pub classList: std.ArrayListUnmanaged([]u8),
    pub contentEditable: bool,
    pub rect: DomRect,
    pub scrollTop: f64,
    pub scrollLeft: f64,
    pub scrollHeight: f64,
    pub scrollWidth: f64,
    pub viewDescId: u32,
    pub alive: bool,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.tagName); }
        unsafe { alloc.free(_.textContent); }
        _.children.deinit(alloc);
        for (a of _.attrs.items) {
            unsafe { alloc.free(a.name); }
            unsafe { alloc.free(a.value); }
        }
        _.attrs.deinit(alloc);
        for (c of _.classList.items) {
            unsafe { alloc.free(c); }
        }
        _.classList.deinit(alloc);
    }

    pub fn isElement(): bool {
        return _.kind == .element;
    }

    pub fn isText(): bool {
        return _.kind == .text;
    }

    pub fn childCount(): usize {
        return _.children.items.len;
    }

    pub fn nodeSize(): usize {
        return if (_.kind == .text) _.textContent.len else _.children.items.len;
    }

    pub fn getAttr(name: []const u8): ([]const u8)? {
        for (a of _.attrs.items) {
            if (std.mem.eql(u8, a.name, name)) return a.value;
        }
        return null;
    }

    pub fn hasClass(cls: []const u8): bool {
        for (c of _.classList.items) {
            if (std.mem.eql(u8, c, cls)) return true;
        }
        return false;
    }
};

pub const DomPosition = struct {
    pub nodeId: u32,
    pub offset: usize,

    pub fn eq(other: DomPosition): bool {
        return _.nodeId == other.nodeId && _.offset == other.offset;
    }
};

pub const DomTree = struct {
    pub alloc: std.mem.Allocator,
    pub nodes: std.ArrayListUnmanaged(DomNode),
    pub rootId: u32,
    pub activeElementId: u32,
    pub anchorNodeId: u32,
    pub anchorOffset: usize,
    pub focusNodeId: u32,
    pub focusOffset: usize,
    pub hasSelection: bool,
    pub charWidthPx: f64,
    pub lineHeightPx: f64,

    pub static fn init(alloc: std.mem.Allocator): !DomTree {
        let tree = DomTree{
            alloc: alloc,
            nodes: std.ArrayListUnmanaged(DomNode).empty,
            rootId: DOM_NONE,
            activeElementId: DOM_NONE,
            anchorNodeId: DOM_NONE,
            anchorOffset: 0,
            focusNodeId: DOM_NONE,
            focusOffset: 0,
            hasSelection: false,
            charWidthPx: 8.0,
            lineHeightPx: 20.0,
        };
        tree.rootId = try tree.createElement("div");
        try tree.addClass(tree.rootId, "ProseMirror");
        tree.nodes.items[tree.rootId].contentEditable = true;
        tree.nodes.items[tree.rootId].rect = DomRect.init(0.0, 0.0, 800.0, 600.0);
        return tree;
    }

    pub fn deinit(*_) {
        for (*n of _.nodes.items) {
            n.deinit(_.alloc);
        }
        _.nodes.deinit(_.alloc);
    }

    pub fn createElement(*_, tag: []const u8): !u32 {
        const id = @as(u32, @intCast(_.nodes.items.len));
        try _.nodes.append(_.alloc, DomNode{
            id: id,
            kind: .element,
            tagName: try unsafe { _.alloc.dupe(u8, tag) },
            textContent: try unsafe { _.alloc.dupe(u8, "") },
            parentId: DOM_NONE,
            children: std.ArrayListUnmanaged(u32).empty,
            attrs: std.ArrayListUnmanaged(DomAttr).empty,
            classList: std.ArrayListUnmanaged([]u8).empty,
            contentEditable: false,
            rect: DomRect{},
            scrollTop: 0.0,
            scrollLeft: 0.0,
            scrollHeight: 0.0,
            scrollWidth: 0.0,
            viewDescId: DOM_NONE,
            alive: true,
        });
        return id;
    }

    pub fn createText(*_, text: []const u8): !u32 {
        const id = @as(u32, @intCast(_.nodes.items.len));
        try _.nodes.append(_.alloc, DomNode{
            id: id,
            kind: .text,
            tagName: try unsafe { _.alloc.dupe(u8, "#text") },
            textContent: try unsafe { _.alloc.dupe(u8, text) },
            parentId: DOM_NONE,
            children: std.ArrayListUnmanaged(u32).empty,
            attrs: std.ArrayListUnmanaged(DomAttr).empty,
            classList: std.ArrayListUnmanaged([]u8).empty,
            contentEditable: false,
            rect: DomRect.init(0.0, 0.0, @as(f64, @floatFromInt(text.len)) * _.charWidthPx, _.lineHeightPx),
            scrollTop: 0.0,
            scrollLeft: 0.0,
            scrollHeight: 0.0,
            scrollWidth: 0.0,
            viewDescId: DOM_NONE,
            alive: true,
        });
        return id;
    }

    pub fn getNode(id: u32): (*const DomNode)? {
        if (id == DOM_NONE || id >= _.nodes.items.len) return null;
        return &_.nodes.items[id];
    }

    pub fn getNodeMut(*_, id: u32): (*DomNode)? {
        if (id == DOM_NONE || id >= _.nodes.items.len) return null;
        return &_.nodes.items[id];
    }

    pub fn setText(*_, id: u32, text: []const u8): !void {
        if (id >= _.nodes.items.len) return;
        const dup = try unsafe { _.alloc.dupe(u8, text) };
        unsafe { _.alloc.free(_.nodes.items[id].textContent); }
        _.nodes.items[id].textContent = dup;
        _.nodes.items[id].rect.right = _.nodes.items[id].rect.left + @as(f64, @floatFromInt(text.len)) * _.charWidthPx;
    }

    pub fn setAttr(*_, id: u32, name: []const u8, value: []const u8): !void {
        if (id >= _.nodes.items.len) return;
        let node = &_.nodes.items[id];
        for (*a of node.attrs.items) {
            if (std.mem.eql(u8, a.name, name)) {
                const vDup = try unsafe { _.alloc.dupe(u8, value) };
                unsafe { _.alloc.free(a.value); }
                a.value = vDup;
                return;
            }
        }
        try node.attrs.append(_.alloc, DomAttr{
            name: try unsafe { _.alloc.dupe(u8, name) },
            value: try unsafe { _.alloc.dupe(u8, value) },
        });
    }

    pub fn removeAttr(*_, id: u32, name: []const u8): bool {
        if (id >= _.nodes.items.len) return false;
        let node = &_.nodes.items[id];
        let i: usize = 0;
        while (i < node.attrs.items.len) : (i += 1) {
            if (std.mem.eql(u8, node.attrs.items[i].name, name)) {
                unsafe { _.alloc.free(node.attrs.items[i].name); }
                unsafe { _.alloc.free(node.attrs.items[i].value); }
                * = node.attrs.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn addClass(*_, id: u32, cls: []const u8): !void {
        if (id >= _.nodes.items.len) return;
        if (_.nodes.items[id].hasClass(cls)) return;
        try _.nodes.items[id].classList.append(_.alloc, try unsafe { _.alloc.dupe(u8, cls) });
    }

    pub fn removeClass(*_, id: u32, cls: []const u8): bool {
        if (id >= _.nodes.items.len) return false;
        let node = &_.nodes.items[id];
        let i: usize = 0;
        while (i < node.classList.items.len) : (i += 1) {
            if (std.mem.eql(u8, node.classList.items[i], cls)) {
                unsafe { _.alloc.free(node.classList.items[i]); }
                * = node.classList.orderedRemove(i);
                return true;
            }
        }
        return false;
    }

    pub fn detach(*_, childId: u32) {
        if (childId >= _.nodes.items.len) return;
        const pid = _.nodes.items[childId].parentId;
        if (pid == DOM_NONE || pid >= _.nodes.items.len) return;
        let parent = &_.nodes.items[pid];
        let i: usize = 0;
        while (i < parent.children.items.len) : (i += 1) {
            if (parent.children.items[i] == childId) {
                * = parent.children.orderedRemove(i);
                break;
            }
        }
        _.nodes.items[childId].parentId = DOM_NONE;
    }

    pub fn appendChild(*_, parentId: u32, childId: u32): !void {
        if (parentId >= _.nodes.items.len || childId >= _.nodes.items.len) return;
        _.detach(childId);
        try _.nodes.items[parentId].children.append(_.alloc, childId);
        _.nodes.items[childId].parentId = parentId;
    }

    pub fn insertBefore(*_, parentId: u32, childId: u32, refId: u32): !void {
        if (parentId >= _.nodes.items.len || childId >= _.nodes.items.len) return;
        _.detach(childId);
        if (refId == DOM_NONE) {
            try _.nodes.items[parentId].children.append(_.alloc, childId);
            _.nodes.items[childId].parentId = parentId;
            return;
        }
        let i: usize = 0;
        while (i < _.nodes.items[parentId].children.items.len) : (i += 1) {
            if (_.nodes.items[parentId].children.items[i] == refId) {
                try _.nodes.items[parentId].children.insert(_.alloc, i, childId);
                _.nodes.items[childId].parentId = parentId;
                return;
            }
        }
        try _.nodes.items[parentId].children.append(_.alloc, childId);
        _.nodes.items[childId].parentId = parentId;
    }

    pub fn clearChildren(*_, parentId: u32) {
        if (parentId >= _.nodes.items.len) return;
        for (cid of _.nodes.items[parentId].children.items) {
            if (cid < _.nodes.items.len) {
                _.nodes.items[cid].parentId = DOM_NONE;
            }
        }
        _.nodes.items[parentId].children.clearRetainingCapacity();
    }

    pub fn domIndex(nodeId: u32): usize {
        if (nodeId >= _.nodes.items.len) return 0;
        const pid = _.nodes.items[nodeId].parentId;
        if (pid == DOM_NONE || pid >= _.nodes.items.len) return 0;
        let i: usize = 0;
        while (i < _.nodes.items[pid].children.items.len) : (i += 1) {
            if (_.nodes.items[pid].children.items[i] == nodeId) return i;
        }
        return 0;
    }

    pub fn contains(ancestorId: u32, descendantId: u32): bool {
        let cur = descendantId;
        while (cur != DOM_NONE && cur < _.nodes.items.len) {
            if (cur == ancestorId) return true;
            cur = _.nodes.items[cur].parentId;
        }
        return false;
    }

    pub fn isEquivalentPosition(nodeA: u32, offA: usize, nodeB: u32, offB: usize): bool {
        if (nodeA == nodeB && offA == offB) return true;
        if (nodeA >= _.nodes.items.len || nodeB >= _.nodes.items.len) return false;
        // Walk from boundary of text node to parent element offset
        let aNode = nodeA;
        let aOff = offA;
        if (_.nodes.items[aNode].kind == .text && aOff == 0 && _.nodes.items[aNode].parentId != DOM_NONE) {
            aOff = _.domIndex(aNode);
            aNode = _.nodes.items[aNode].parentId;
        }
        let bNode = nodeB;
        let bOff = offB;
        if (_.nodes.items[bNode].kind == .text && bOff == 0 && _.nodes.items[bNode].parentId != DOM_NONE) {
            bOff = _.domIndex(bNode);
            bNode = _.nodes.items[bNode].parentId;
        }
        return aNode == bNode && aOff == bOff;
    }

    pub fn setSelection(*_, anchorNode: u32, anchorOff: usize, focusNode: u32, focusOff: usize) {
        _.anchorNodeId = anchorNode;
        _.anchorOffset = anchorOff;
        _.focusNodeId = focusNode;
        _.focusOffset = focusOff;
        _.hasSelection = anchorNode != DOM_NONE && focusNode != DOM_NONE;
    }

    pub fn clearSelection(*_) {
        _.anchorNodeId = DOM_NONE;
        _.anchorOffset = 0;
        _.focusNodeId = DOM_NONE;
        _.focusOffset = 0;
        _.hasSelection = false;
    }

    pub fn selectionCollapsed(): bool {
        return !_.hasSelection || (_.anchorNodeId == _.focusNodeId && _.anchorOffset == _.focusOffset);
    }

    pub fn collectTextAlloc(nodeId: u32, alloc: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(alloc);
        try _.collectTextRec(nodeId, alloc, &out);
        return try out.toOwnedSlice(alloc);
    }

    fn collectTextRec(nodeId: u32, alloc: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8)): !void {
        if (nodeId >= _.nodes.items.len) return;
        const node = _.nodes.items[nodeId];
        if (node.kind == .text) {
            try out.appendSlice(alloc, node.textContent);
            return;
        }
        for (cid of node.children.items) {
            try _.collectTextRec(cid, alloc, out);
        }
    }

    pub fn relayout(*_) {
        let y: f64 = 0.0;
        _.relayoutNode(_.rootId, 0.0, &y);
    }

    fn relayoutNode(*_, nodeId: u32, xStart: f64, cursorY: *f64) {
        if (nodeId >= _.nodes.items.len) return;
        let x = xStart;
        const startY = cursorY.*;
        if (_.nodes.items[nodeId].kind == .text) {
            const w = @as(f64, @floatFromInt(_.nodes.items[nodeId].textContent.len)) * _.charWidthPx;
            _.nodes.items[nodeId].rect = DomRect.init(x, startY, w, _.lineHeightPx);
            return;
        }
        let childCount = _.nodes.items[nodeId].children.items.len;
        let i: usize = 0;
        while (i < childCount) : (i += 1) {
            const cid = _.nodes.items[nodeId].children.items[i];
            if (_.nodes.items[cid].kind == .text) {
                _.relayoutNode(cid, x, cursorY);
                x = _.nodes.items[cid].rect.right;
            } else {
                const isBlock = std.mem.eql(u8, _.nodes.items[cid].tagName, "p") ||
                    std.mem.eql(u8, _.nodes.items[cid].tagName, "div") ||
                    std.mem.eql(u8, _.nodes.items[cid].tagName, "h1") ||
                    std.mem.eql(u8, _.nodes.items[cid].tagName, "li");
                _.relayoutNode(cid, if (isBlock) xStart else x, cursorY);
                if (isBlock) {
                    cursorY.* += _.lineHeightPx;
                    x = xStart;
                } else {
                    x = _.nodes.items[cid].rect.right;
                }
            }
        }
        const h = if (cursorY.* > startY) cursorY.* - startY else _.lineHeightPx;
        _.nodes.items[nodeId].rect = DomRect.init(xStart, startY, @max(x - xStart, 800.0), h);
    }
};
