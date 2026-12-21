const std = @import("std");
import { DOM_NONE, DomTree } from "./dom";
import { VIEW_DESC_NONE, ViewTree, ViewDescKind, NOT_DIRTY, CHILD_DIRTY, CONTENT_DIRTY, NODE_DIRTY } from "./viewdesc";
import { MutationRecord } from "./domobserver";

pub const NodeViewUpdateFn = *const fn (*NodeViewInstance, []const u8) bool;
pub const NodeViewHookFn = *const fn (*NodeViewInstance) void;
pub const NodeViewIgnoreMutationFn = *const fn (*const NodeViewInstance, MutationRecord) bool;
pub const NodeViewStopEventFn = *const fn (*const NodeViewInstance, []const u8) bool;

pub const NodeViewSpec = struct {
    pub nodeType: []const u8,
    pub tagName: []const u8 = "div",
    pub hasContentDom: bool = true,
    pub update: NodeViewUpdateFn? = null,
    pub selectNode: NodeViewHookFn? = null,
    pub deselectNode: NodeViewHookFn? = null,
    pub destroy: NodeViewHookFn? = null,
    pub ignoreMutation: NodeViewIgnoreMutationFn? = null,
    pub stopEvent: NodeViewStopEventFn? = null,
};

pub const NodeViewInstance = struct {
    pub id: u32,
    pub nodeType: []u8,
    pub domId: u32,
    pub contentDomId: u32,
    pub selected: bool,
    pub destroyed: bool,
    pub updateCount: usize,
    pub selectCount: usize,
    pub deselectCount: usize,
    pub spec: NodeViewSpec,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.nodeType); }
    }

    pub fn tryUpdate(*_, newText: []const u8): bool {
        _.updateCount += 1;
        if (fnUp := _.spec.update) {
            return fnUp(_, newText);
        }
        return true;
    }

    pub fn onSelect(*_, dom: *DomTree): !void {
        if (_.selected) return;
        _.selected = true;
        _.selectCount += 1;
        if (_.domId != DOM_NONE) {
            try dom.addClass(_.domId, "ProseMirror-selectednode");
        }
        if (fnSel := _.spec.selectNode) {
            fnSel(_);
        }
    }

    pub fn onDeselect(*_, dom: *DomTree) {
        if (!_.selected) return;
        _.selected = false;
        _.deselectCount += 1;
        if (_.domId != DOM_NONE) {
            * = dom.removeClass(_.domId, "ProseMirror-selectednode");
        }
        if (fnDesel := _.spec.deselectNode) {
            fnDesel(_);
        }
    }

    pub fn shouldIgnoreMutation(rec: MutationRecord): bool {
        if (fnIgn := _.spec.ignoreMutation) {
            return fnIgn(_, rec);
        }
        if (_.contentDomId == DOM_NONE) return true;
        if (rec.kind == .selection) return false;
        return rec.targetId == _.domId && _.domId != _.contentDomId;
    }

    pub fn shouldStopEvent(eventName: []const u8): bool {
        if (fnStop := _.spec.stopEvent) {
            return fnStop(_, eventName);
        }
        return false;
    }

    pub fn onDestroy(*_) {
        if (_.destroyed) return;
        _.destroyed = true;
        if (fnDest := _.spec.destroy) {
            fnDest(_);
        }
    }
};

pub const NodeViewRegistry = struct {
    pub alloc: std.mem.Allocator,
    pub specs: std.ArrayListUnmanaged(NodeViewSpec),
    pub instances: std.ArrayListUnmanaged(NodeViewInstance),

    pub static fn init(alloc: std.mem.Allocator): NodeViewRegistry {
        return NodeViewRegistry{
            alloc: alloc,
            specs: std.ArrayListUnmanaged(NodeViewSpec).empty,
            instances: std.ArrayListUnmanaged(NodeViewInstance).empty,
        };
    }

    pub fn deinit(*_) {
        for (*inst of _.instances.items) {
            inst.onDestroy();
            inst.deinit(_.alloc);
        }
        _.instances.deinit(_.alloc);
        _.specs.deinit(_.alloc);
    }

    pub fn registerSpec(*_, spec: NodeViewSpec): !void {
        for (*s of _.specs.items) {
            if (std.mem.eql(u8, s.nodeType, spec.nodeType)) {
                s = spec;
                return;
            }
        }
        try _.specs.append(_.alloc, spec);
    }

    pub fn findSpec(nodeType: []const u8): NodeViewSpec? {
        for (s of _.specs.items) {
            if (std.mem.eql(u8, s.nodeType, nodeType)) return s;
        }
        return null;
    }

    pub fn createInstance(*_, dom: *DomTree, nodeType: []const u8): !u32? {
        const specOpt = _.findSpec(nodeType);
        if (specOpt == null) return null;
        const spec = specOpt.?;
        const outerDom = try dom.createElement(spec.tagName);
        const contentDom = if (spec.hasContentDom) try dom.createElement("div") else DOM_NONE;
        if (contentDom != DOM_NONE) {
            try dom.appendChild(outerDom, contentDom);
        }
        const id = @as(u32, @intCast(_.instances.items.len));
        try _.instances.append(_.alloc, NodeViewInstance{
            id: id,
            nodeType: try unsafe { _.alloc.dupe(u8, nodeType) },
            domId: outerDom,
            contentDomId: contentDom,
            selected: false,
            destroyed: false,
            updateCount: 0,
            selectCount: 0,
            deselectCount: 0,
            spec: spec,
        });
        return id;
    }

    pub fn getInstanceMut(*_, id: u32): (*NodeViewInstance)? {
        if (id >= _.instances.items.len) return null;
        return &_.instances.items[id];
    }

    pub fn activeCount(): usize {
        let count: usize = 0;
        for (inst of _.instances.items) {
            if (!inst.destroyed) count += 1;
        }
        return count;
    }
};

pub const MarkFrame = struct {
    pub markKind: []const u8,
    pub descId: u32,
    pub domId: u32,
};

/// Incremental child reconciler matching ProseMirror's `ViewTreeUpdater`.
/// Walks an existing `ViewDesc` child list, reusing matching DOM/ViewDesc nodes
/// and destroying stale trailing nodes.
pub const ViewTreeUpdater = struct {
    pub topDescId: u32,
    pub currentDescId: u32,
    pub index: usize,
    pub lockDomId: u32,
    pub changed: bool,
    pub reusedCount: usize,
    pub createdCount: usize,
    pub destroyedCount: usize,
    pub markStack: [16]MarkFrame,
    pub markDepth: usize,

    pub static fn init(topDescId: u32, lockDomId: u32): ViewTreeUpdater {
        return ViewTreeUpdater{
            topDescId: topDescId,
            currentDescId: topDescId,
            index: 0,
            lockDomId: lockDomId,
            changed: false,
            reusedCount: 0,
            createdCount: 0,
            destroyedCount: 0,
            markStack: undefined,
            markDepth: 0,
        };
    }

    pub fn destroyBetween(*_, vt: *ViewTree, dom: *DomTree, start: usize, end: usize) {
        if (start >= end || _.currentDescId >= vt.descs.items.len) return;
        let children = &vt.descs.items[_.currentDescId].children;
        let clampedEnd = @min(end, children.items.len);
        let i = clampedEnd;
        while (i > start) {
            i -= 1;
            const cid = children.items[i];
            if (cid < vt.descs.items.len) {
                vt.descs.items[cid].alive = false;
                if (vt.descs.items[cid].domId != DOM_NONE) {
                    dom.detach(vt.descs.items[cid].domId);
                }
            }
            * = children.orderedRemove(i);
            _.destroyedCount += 1;
        }
        _.changed = true;
    }

    pub fn destroyRest(*_, vt: *ViewTree, dom: *DomTree) {
        if (_.currentDescId >= vt.descs.items.len) return;
        const len = vt.descs.items[_.currentDescId].children.items.len;
        _.destroyBetween(vt, dom, _.index, len);
    }

    pub fn findWidgetMatch(vt: *const ViewTree, widgetId: u32, side: i32): usize? {
        if (_.currentDescId >= vt.descs.items.len) return null;
        const children = vt.descs.items[_.currentDescId].children.items;
        let i = _.index;
        while (i < children.len) : (i += 1) {
            const cid = children[i];
            if (cid < vt.descs.items.len && vt.descs.items[cid].matchesWidget(widgetId, side)) {
                return i;
            }
        }
        return null;
    }

    pub fn findTextMatch(vt: *const ViewTree, dom: *const DomTree, text: []const u8): usize? {
        if (_.currentDescId >= vt.descs.items.len) return null;
        const children = vt.descs.items[_.currentDescId].children.items;
        let i = _.index;
        const scanEnd = @min(children.len, _.index + 5);
        while (i < scanEnd) : (i += 1) {
            const cid = children[i];
            if (cid < vt.descs.items.len && vt.descs.items[cid].kind == .text) {
                if (n := dom.getNode(vt.descs.items[cid].domId)) {
                    if (std.mem.eql(u8, n.textContent, text)) return i;
                }
            }
        }
        return null;
    }

    pub fn updateNextText(*_, vt: *ViewTree, dom: *DomTree, text: []const u8, startPos: usize): !bool {
        if (matchIdx := _.findTextMatch(vt, dom, text)) {
            _.destroyBetween(vt, dom, _.index, matchIdx);
            const cid = vt.descs.items[_.currentDescId].children.items[_.index];
            vt.descs.items[cid].textStart = startPos;
            vt.descs.items[cid].textLen = text.len;
            vt.descs.items[cid].dirty = NOT_DIRTY;
            _.index += 1;
            _.reusedCount += 1;
            return true;
        }
        return false;
    }

    pub fn addText(*_, vt: *ViewTree, dom: *DomTree, text: []const u8, startPos: usize): !u32 {
        const parentDom = vt.descs.items[_.currentDescId].contentDomId;
        const txtDom = try dom.createText(text);
        if (parentDom != DOM_NONE) {
            try dom.appendChild(parentDom, txtDom);
        }
        const descId = try vt.allocDesc(.text, _.currentDescId, txtDom, DOM_NONE);
        vt.descs.items[descId].textStart = startPos;
        vt.descs.items[descId].textLen = text.len;
        if (tn := dom.getNodeMut(txtDom)) tn.viewDescId = descId;
        _.index += 1;
        _.createdCount += 1;
        _.changed = true;
        return descId;
    }

    pub fn syncToMarks(*_, vt: *ViewTree, dom: *DomTree, desiredMarks: []const []const u8): !void {
        // Unwind mark frames that no longer match desiredMarks prefix
        let common: usize = 0;
        while (common < _.markDepth && common < desiredMarks.len) : (common += 1) {
            if (!std.mem.eql(u8, _.markStack[common].markKind, desiredMarks[common])) break;
        }
        while (_.markDepth > common) {
            _.destroyRest(vt, dom);
            _.markDepth -= 1;
            _.currentDescId = if (_.markDepth == 0) _.topDescId else _.markStack[_.markDepth - 1].descId;
            if (_.currentDescId < vt.descs.items.len) {
                _.index = vt.descs.items[_.currentDescId].children.items.len;
            }
        }
        // Push new mark frames
        while (common < desiredMarks.len && _.markDepth < 16) : (common += 1) {
            const mk = desiredMarks[common];
            const parentDom = vt.descs.items[_.currentDescId].contentDomId;
            const spanDom = try dom.createElement(markTagForKind(mk));
            if (parentDom != DOM_NONE) {
                try dom.appendChild(parentDom, spanDom);
            }
            const mDesc = try vt.allocDesc(.mark, _.currentDescId, spanDom, spanDom);
            unsafe { vt.alloc.free(vt.descs.items[mDesc].markKind); }
            vt.descs.items[mDesc].markKind = try unsafe { vt.alloc.dupe(u8, mk) };
            if (sn := dom.getNodeMut(spanDom)) sn.viewDescId = mDesc;
            _.markStack[_.markDepth] = MarkFrame{
                markKind: mk,
                descId: mDesc,
                domId: spanDom,
            };
            _.markDepth += 1;
            _.currentDescId = mDesc;
            _.index = 0;
            _.createdCount += 1;
            _.changed = true;
        }
    }

    pub fn finish(*_, vt: *ViewTree, dom: *DomTree) {
        while (_.markDepth > 0) {
            _.destroyRest(vt, dom);
            _.markDepth -= 1;
            _.currentDescId = if (_.markDepth == 0) _.topDescId else _.markStack[_.markDepth - 1].descId;
        }
        _.destroyRest(vt, dom);
        if (_.topDescId < vt.descs.items.len) {
            vt.descs.items[_.topDescId].dirty = NOT_DIRTY;
        }
    }

    pub fn isLocked(domId: u32): bool {
        return _.lockDomId != DOM_NONE && _.lockDomId == domId;
    }
};

pub fn markTagForKind(kind: []const u8): []const u8 {
    if (std.mem.eql(u8, kind, "strong")) return "strong";
    if (std.mem.eql(u8, kind, "em")) return "em";
    if (std.mem.eql(u8, kind, "code")) return "code";
    if (std.mem.eql(u8, kind, "link")) return "a";
    if (std.mem.eql(u8, kind, "strike")) return "s";
    if (std.mem.eql(u8, kind, "underline")) return "u";
    return "span";
}

pub fn dirtyLevelName(dirty: u8): []const u8 {
    if (dirty == NOT_DIRTY) return "NOT_DIRTY";
    if (dirty == CHILD_DIRTY) return "CHILD_DIRTY";
    if (dirty == CONTENT_DIRTY) return "CONTENT_DIRTY";
    if (dirty == NODE_DIRTY) return "NODE_DIRTY";
    return "UNKNOWN";
}
