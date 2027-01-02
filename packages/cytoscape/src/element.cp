// Cytoscape Element (Node & Edge) and GraphStore (arena, adjacency lists, compound hierarchy, style cache)
// Ported from cytoscape/src/collection/element.mjs & src/core/add-remove.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { Point, BoundingBox } from "./math.cp";
import { PropertyMap, StringSet, Value, IdGenerator, trimAscii, splitWhitespace } from "./util.cp";
import { StringIndexMap } from "./hash.cp";
import { ComputedStyle, StyleSheet } from "./styleSheet.cp";
import { StyleDecl, parseStyleValue } from "./styleParser.cp";

pub const NO_ELEM: usize = std.math.maxInt(usize);

pub enum ElementGroup {
    Nodes,
    Edges,
}

pub struct ElementSpec {
    pub group: ElementGroup = ElementGroup.Nodes,
    pub id: []const u8 = "",
    pub source: []const u8 = "",
    pub target: []const u8 = "",
    pub parent: []const u8 = "",
    pub classes: []const u8 = "",
    pub position: Point = Point.zero(),
    pub selected: bool = false,
    pub selectable: bool = true,
    pub locked: bool = false,
    pub grabbable: bool = true,
    pub pannable: bool = false,
}

pub struct Element {
    pub index: usize = 0,
    pub group: ElementGroup = ElementGroup.Nodes,
    pub id: []u8 = "",
    pub data: PropertyMap = PropertyMap.init(),
    pub scratch: PropertyMap = PropertyMap.init(),
    pub classes: StringSet = StringSet.init(),
    pub position: Point = Point.zero(),
    pub width: f64 = 30.0,
    pub height: f64 = 30.0,
    // State flags
    pub selected: bool = false,
    pub selectable: bool = true,
    pub locked: bool = false,
    pub grabbable: bool = true,
    pub grabbed: bool = false,
    pub active: bool = false,
    pub pannable: bool = false,
    pub removed: bool = false,
    pub animated: bool = false,
    // Edge endpoints (only valid when group == Edges)
    pub sourceIdx: usize = NO_ELEM,
    pub targetIdx: usize = NO_ELEM,
    // Compound parent/child hierarchy (only valid when group == Nodes)
    pub parentIdx: usize = NO_ELEM,
    pub children: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    // Adjacency lists for nodes (edge indices)
    pub incidentEdges: ManagedVec<usize> = ManagedVec<usize>.init(std.heap.page_allocator),
    // Per-element bypass style declarations & computed style cache
    pub bypassStyle: ManagedVec<StyleDecl> = ManagedVec<StyleDecl>.init(std.heap.page_allocator),
    pub style: ComputedStyle = ComputedStyle.defaultNode(),

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.id.len > 0) unsafe { allocator.free(_.id); }
        _.id = "";
        _.data.deinit(allocator);
        _.scratch.deinit(allocator);
        _.classes.deinit(allocator);
        _.children.deinit();
        _.incidentEdges.deinit();
        let i: usize = 0;
        while (i < _.bypassStyle.items.len) {
            _.bypassStyle.items[i].deinit(allocator);
            i += 1;
        }
        _.bypassStyle.deinit();
        _.style.deinit(allocator);
    }

    pub fn isNode(): bool {
        return _.group == ElementGroup.Nodes;
    }

    pub fn isEdge(): bool {
        return _.group == ElementGroup.Edges;
    }

    pub fn isLoop(): bool {
        return _.isEdge() && _.sourceIdx != NO_ELEM && _.sourceIdx == _.targetIdx;
    }

    pub fn isSimple(): bool {
        return _.isEdge() && !_.isLoop();
    }

    pub fn isParent(): bool {
        return _.isNode() && _.children.items.len > 0;
    }

    pub fn isChildless(): bool {
        return _.isNode() && _.children.items.len == 0;
    }

    pub fn isChild(): bool {
        return _.isNode() && _.parentIdx != NO_ELEM;
    }

    pub fn isOrphan(): bool {
        return _.isNode() && _.parentIdx == NO_ELEM;
    }

    pub fn isInside(): bool {
        return !_.removed;
    }

    pub fn isVisible(): bool {
        return !_.removed && _.style.isVisible();
    }

    pub fn isHidden(): bool {
        return !_.isVisible();
    }

    pub fn hasClass(name: []const u8): bool {
        return _.classes.has(name);
    }

    pub fn addClass(*_, allocator: std.mem.Allocator, classStr: []const u8): !void {
        const parts = try splitWhitespace(allocator, classStr);
        defer { unsafe { allocator.free(parts); } }
        for (p of parts) {
            * = try _.classes.add(allocator, p);
        }
    }

    pub fn removeClass(*_, allocator: std.mem.Allocator, classStr: []const u8): !void {
        const parts = try splitWhitespace(allocator, classStr);
        defer { unsafe { allocator.free(parts); } }
        for (p of parts) {
            * = _.classes.remove(allocator, p);
        }
    }

    pub fn toggleClass(*_, allocator: std.mem.Allocator, classStr: []const u8): !void {
        const parts = try splitWhitespace(allocator, classStr);
        defer { unsafe { allocator.free(parts); } }
        for (p of parts) {
            * = try _.classes.toggle(allocator, p);
        }
    }

    pub fn setBypassStyle(*_, allocator: std.mem.Allocator, propName: []const u8, valStr: []const u8): !void {
        const parsed = try parseStyleValue(allocator, valStr);
        let i: usize = 0;
        while (i < _.bypassStyle.items.len) {
            if (std.mem.eql(u8, _.bypassStyle.items[i].name, propName)) {
                _.bypassStyle.items[i].value.deinit(allocator);
                _.bypassStyle.items[i].value = parsed;
                try _.style.applyDecl(allocator, _.bypassStyle.items[i], _.data, _.isEdge());
                if (_.isNode()) {
                    _.width = _.style.width;
                    _.height = _.style.height;
                }
                return;
            }
            i += 1;
        }
        const nameCopy = try unsafe { allocator.dupe(u8, propName) };
        if (_.bypassStyle.capacity() == 0) _.bypassStyle.alloc = allocator;
        try _.bypassStyle.push(StyleDecl{ name: nameCopy, value: parsed });
        try _.style.applyDecl(allocator, _.bypassStyle.items[_.bypassStyle.items.len - 1], _.data, _.isEdge());
        if (_.isNode()) {
            _.width = _.style.width;
            _.height = _.style.height;
        }
    }

    pub fn removeBypassStyle(*_, allocator: std.mem.Allocator, propName: []const u8) {
        if (propName.len == 0) {
            let i: usize = 0;
            while (i < _.bypassStyle.items.len) {
                _.bypassStyle.items[i].deinit(allocator);
                i += 1;
            }
            _.bypassStyle.clearRetainingCapacity();
            return;
        }
        let i: usize = 0;
        while (i < _.bypassStyle.items.len) {
            if (std.mem.eql(u8, _.bypassStyle.items[i].name, propName)) {
                _.bypassStyle.items[i].deinit(allocator);
                * = _.bypassStyle.orderedRemove(i);
                return;
            }
            i += 1;
        }
    }

    pub fn nodeBoundingBox(): BoundingBox {
        const halfBorder = _.style.borderWidth * 0.5;
        return BoundingBox.fromCenter(
            _.position.x,
            _.position.y,
            _.width + 2.0 * halfBorder,
            _.height + 2.0 * halfBorder,
        );
    }
}

/// Central storage for all nodes and edges in a Cytoscape graph instance.
pub struct GraphStore {
    pub elements: ManagedVec<Element> = ManagedVec<Element>.init(std.heap.page_allocator),
    pub idIndex: StringIndexMap = StringIndexMap.init(),
    pub idGen: IdGenerator = IdGenerator.init(),
    pub activeNodeCount: usize = 0,
    pub activeEdgeCount: usize = 0,
    pub batchDepth: usize = 0,

    pub static fn init(): GraphStore {
        return GraphStore{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.elements.items.len) {
            _.elements.items[i].deinit(allocator);
            i += 1;
        }
        _.elements.deinit();
        _.idIndex.deinit(allocator);
    }

    pub fn getIndexById(id: []const u8): usize? {
        if (idx := _.idIndex.get(id)) {
            if (idx < _.elements.items.len && !_.elements.items[idx].removed) {
                return idx;
            }
        }
        return null;
    }

    pub fn getElement(*_, idx: usize): (*const Element)? {
        if (idx >= _.elements.items.len) return null;
        return &_.elements.items[idx];
    }

    pub fn getElementMut(*_, idx: usize): (*Element)? {
        if (idx >= _.elements.items.len) return null;
        return &_.elements.items[idx];
    }

    pub fn addNode(*_, allocator: std.mem.Allocator, idIn: []const u8, pos: Point, parentId: []const u8, classesStr: []const u8): !usize {
        let ownedId: []u8 = undefined;
        if (idIn.len > 0) {
            if (existing := _.getIndexById(idIn)) {
                return existing;
            }
            ownedId = try unsafe { allocator.dupe(u8, idIn) };
        } else {
            ownedId = try _.idGen.next(allocator, "n");
        }
        errdefer { unsafe { allocator.free(ownedId); } }

        const idx = _.elements.items.len;
        let elem = Element{
            index: idx,
            group: ElementGroup.Nodes,
            id: ownedId,
            position: pos,
            width: 30.0,
            height: 30.0,
            style: ComputedStyle.defaultNode(),
        };
        errdefer elem.deinit(allocator);

        try elem.data.setStr(allocator, "id", ownedId);
        if (classesStr.len > 0) {
            try elem.addClass(allocator, classesStr);
        }

        let parentIdx = NO_ELEM;
        if (parentId.len > 0) {
            if (pIdx := _.getIndexById(parentId)) {
                if (_.elements.items[pIdx].isNode()) {
                    parentIdx = pIdx;
                    elem.parentIdx = pIdx;
                    try elem.data.setStr(allocator, "parent", parentId);
                }
            }
        }

        if (_.elements.capacity() == 0) _.elements.alloc = allocator;
        try _.elements.push(elem);
        try _.idIndex.put(allocator, _.elements.items[idx].id, idx);
        _.activeNodeCount += 1;

        if (parentIdx != NO_ELEM) {
            if (_.elements.items[parentIdx].children.capacity() == 0) _.elements.items[parentIdx].children.alloc = allocator;
            try _.elements.items[parentIdx].children.push(idx);
        }

        return idx;
    }

    pub fn addEdge(*_, allocator: std.mem.Allocator, idIn: []const u8, sourceId: []const u8, targetId: []const u8, classesStr: []const u8): !usize {
        const srcIdx = _.getIndexById(sourceId) orelse return error.MissingSourceNode;
        const tgtIdx = _.getIndexById(targetId) orelse return error.MissingTargetNode;
        if (!_.elements.items[srcIdx].isNode() || !_.elements.items[tgtIdx].isNode()) {
            return error.EdgeEndpointsMustBeNodes;
        }

        let ownedId: []u8 = undefined;
        if (idIn.len > 0) {
            if (existing := _.getIndexById(idIn)) {
                return existing;
            }
            ownedId = try unsafe { allocator.dupe(u8, idIn) };
        } else {
            ownedId = try _.idGen.next(allocator, "e");
        }
        errdefer { unsafe { allocator.free(ownedId); } }

        const idx = _.elements.items.len;
        let elem = Element{
            index: idx,
            group: ElementGroup.Edges,
            id: ownedId,
            sourceIdx: srcIdx,
            targetIdx: tgtIdx,
            width: 3.0,
            height: 3.0,
            style: ComputedStyle.defaultEdge(),
        };
        errdefer elem.deinit(allocator);

        try elem.data.setStr(allocator, "id", ownedId);
        try elem.data.setStr(allocator, "source", sourceId);
        try elem.data.setStr(allocator, "target", targetId);
        if (classesStr.len > 0) {
            try elem.addClass(allocator, classesStr);
        }

        if (_.elements.capacity() == 0) _.elements.alloc = allocator;
        try _.elements.push(elem);
        try _.idIndex.put(allocator, _.elements.items[idx].id, idx);
        _.activeEdgeCount += 1;

        if (_.elements.items[srcIdx].incidentEdges.capacity() == 0) _.elements.items[srcIdx].incidentEdges.alloc = allocator;
        try _.elements.items[srcIdx].incidentEdges.push(idx);
        if (tgtIdx != srcIdx) {
            if (_.elements.items[tgtIdx].incidentEdges.capacity() == 0) _.elements.items[tgtIdx].incidentEdges.alloc = allocator;
            try _.elements.items[tgtIdx].incidentEdges.push(idx);
        }

        return idx;
    }

    pub fn addElementSpec(*_, allocator: std.mem.Allocator, spec: ElementSpec): !usize {
        if (spec.group == ElementGroup.Nodes) {
            const idx = try _.addNode(allocator, spec.id, spec.position, spec.parent, spec.classes);
            _.elements.items[idx].selected = spec.selected;
            _.elements.items[idx].selectable = spec.selectable;
            _.elements.items[idx].locked = spec.locked;
            _.elements.items[idx].grabbable = spec.grabbable;
            _.elements.items[idx].pannable = spec.pannable;
            return idx;
        }
        const idx = try _.addEdge(allocator, spec.id, spec.source, spec.target, spec.classes);
        _.elements.items[idx].selected = spec.selected;
        _.elements.items[idx].selectable = spec.selectable;
        _.elements.items[idx].locked = spec.locked;
        _.elements.items[idx].grabbable = spec.grabbable;
        _.elements.items[idx].pannable = spec.pannable;
        return idx;
    }

    /// Soft-remove an element (matching Cytoscape's `ele.remove()` so `ele.restore()` can bring it back).
    pub fn removeElement(*_, idx: usize): bool {
        if (idx >= _.elements.items.len) return false;
        if (_.elements.items[idx].removed) return false;

        if (_.elements.items[idx].isNode()) {
            // Also remove incident edges
            let i: usize = 0;
            while (i < _.elements.items[idx].incidentEdges.items.len) {
                const eIdx = _.elements.items[idx].incidentEdges.items[i];
                if (!_.elements.items[eIdx].removed) {
                    _.elements.items[eIdx].removed = true;
                    if (_.activeEdgeCount > 0) _.activeEdgeCount -= 1;
                }
                i += 1;
            }
            // Remove from parent's children list
            const pIdx = _.elements.items[idx].parentIdx;
            if (pIdx != NO_ELEM && pIdx < _.elements.items.len) {
                let ci: usize = 0;
                while (ci < _.elements.items[pIdx].children.items.len) {
                    if (_.elements.items[pIdx].children.items[ci] == idx) {
                        * = _.elements.items[pIdx].children.orderedRemove(ci);
                        break;
                    }
                    ci += 1;
                }
            }
            _.elements.items[idx].removed = true;
            if (_.activeNodeCount > 0) _.activeNodeCount -= 1;
        } else {
            _.elements.items[idx].removed = true;
            if (_.activeEdgeCount > 0) _.activeEdgeCount -= 1;
        }
        return true;
    }

    /// Restore a previously removed element (matching Cytoscape's `ele.restore()`).
    pub fn restoreElement(*_, allocator: std.mem.Allocator, idx: usize): !bool {
        if (idx >= _.elements.items.len) return false;
        if (!_.elements.items[idx].removed) return false;

        if (_.elements.items[idx].isNode()) {
            _.elements.items[idx].removed = false;
            _.activeNodeCount += 1;
            const pIdx = _.elements.items[idx].parentIdx;
            if (pIdx != NO_ELEM && pIdx < _.elements.items.len && !_.elements.items[pIdx].removed) {
                if (_.elements.items[pIdx].children.capacity() == 0) _.elements.items[pIdx].children.alloc = allocator;
                try _.elements.items[pIdx].children.push(idx);
            }
        } else {
            const src = _.elements.items[idx].sourceIdx;
            const tgt = _.elements.items[idx].targetIdx;
            if (src == NO_ELEM || tgt == NO_ELEM || _.elements.items[src].removed || _.elements.items[tgt].removed) {
                return false;
            }
            _.elements.items[idx].removed = false;
            _.activeEdgeCount += 1;
        }
        return true;
    }

    /// Reparent a node (`ele.move({ parent })`) with cycle detection.
    pub fn setParent(*_, allocator: std.mem.Allocator, nodeIdx: usize, newParentIdx: usize): !bool {
        if (nodeIdx >= _.elements.items.len || !_.elements.items[nodeIdx].isNode()) return false;
        if (newParentIdx == nodeIdx) return false;

        // Cycle check: ensure newParentIdx is not a descendant of nodeIdx
        if (newParentIdx != NO_ELEM) {
            if (newParentIdx >= _.elements.items.len || !_.elements.items[newParentIdx].isNode()) return false;
            let cur = newParentIdx;
            let guard: usize = 0;
            while (cur != NO_ELEM && guard < _.elements.items.len) {
                if (cur == nodeIdx) return false;
                cur = _.elements.items[cur].parentIdx;
                guard += 1;
            }
        }

        // Remove from old parent
        const oldParent = _.elements.items[nodeIdx].parentIdx;
        if (oldParent != NO_ELEM && oldParent < _.elements.items.len) {
            let i: usize = 0;
            while (i < _.elements.items[oldParent].children.items.len) {
                if (_.elements.items[oldParent].children.items[i] == nodeIdx) {
                    * = _.elements.items[oldParent].children.orderedRemove(i);
                    break;
                }
                i += 1;
            }
        }

        _.elements.items[nodeIdx].parentIdx = newParentIdx;
        if (newParentIdx != NO_ELEM) {
            if (_.elements.items[newParentIdx].children.capacity() == 0) _.elements.items[newParentIdx].children.alloc = allocator;
            try _.elements.items[newParentIdx].children.push(nodeIdx);
            try _.elements.items[nodeIdx].data.setStr(allocator, "parent", _.elements.items[newParentIdx].id);
        } else {
            * = _.elements.items[nodeIdx].data.remove(allocator, "parent");
        }
        return true;
    }

    /// Compute degree of a node (active incident edges).
    pub fn nodeDegree(nodeIdx: usize, includeLoops: bool): usize {
        if (nodeIdx >= _.elements.items.len || !_.elements.items[nodeIdx].isNode()) return 0;
        let deg: usize = 0;
        for (eIdx of _.elements.items[nodeIdx].incidentEdges.items) {
            const e = &_.elements.items[eIdx];
            if (e.removed) continue;
            if (e.isLoop()) {
                if (includeLoops) deg += 2;
            } else {
                deg += 1;
            }
        }
        return deg;
    }

    pub fn nodeIndegree(nodeIdx: usize, includeLoops: bool): usize {
        if (nodeIdx >= _.elements.items.len || !_.elements.items[nodeIdx].isNode()) return 0;
        let deg: usize = 0;
        for (eIdx of _.elements.items[nodeIdx].incidentEdges.items) {
            const e = &_.elements.items[eIdx];
            if (e.removed) continue;
            if (e.targetIdx == nodeIdx) {
                if (!e.isLoop() || includeLoops) deg += 1;
            }
        }
        return deg;
    }

    pub fn nodeOutdegree(nodeIdx: usize, includeLoops: bool): usize {
        if (nodeIdx >= _.elements.items.len || !_.elements.items[nodeIdx].isNode()) return 0;
        let deg: usize = 0;
        for (eIdx of _.elements.items[nodeIdx].incidentEdges.items) {
            const e = &_.elements.items[eIdx];
            if (e.removed) continue;
            if (e.sourceIdx == nodeIdx) {
                if (!e.isLoop() || includeLoops) deg += 1;
            }
        }
        return deg;
    }

    /// Compute compound bounding box of a node (for parent nodes, union of descendants + padding).
    pub fn elementBoundingBox(idx: usize): BoundingBox {
        if (idx >= _.elements.items.len || _.elements.items[idx].removed) return BoundingBox.empty();
        const elem = &_.elements.items[idx];
        if (elem.isNode()) {
            if (elem.children.items.len == 0) {
                return elem.nodeBoundingBox();
            }
            let bb = BoundingBox.empty();
            for (cIdx of elem.children.items) {
                if (!_.elements.items[cIdx].removed) {
                    bb.includeBox(_.elementBoundingBox(cIdx));
                }
            }
            if (bb.isEmpty()) return elem.nodeBoundingBox();
            const pad = elem.style.padding;
            if (pad > 0.0) bb.expand(pad);
            return bb;
        } else {
            let bb = BoundingBox.empty();
            if (elem.sourceIdx != NO_ELEM && !_.elements.items[elem.sourceIdx].removed) {
                const sp = _.elements.items[elem.sourceIdx].position;
                bb.includePoint(sp.x, sp.y);
            }
            if (elem.targetIdx != NO_ELEM && !_.elements.items[elem.targetIdx].removed) {
                const tp = _.elements.items[elem.targetIdx].position;
                bb.includePoint(tp.x, tp.y);
            }
            return bb;
        }
    }
}
