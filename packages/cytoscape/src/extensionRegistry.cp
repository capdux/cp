// Cytoscape Extension Registry (`cytoscape.use(...)`), Element Comparators, and Undo/Redo Command History
// Ported from cytoscape/src/extension.mjs & src/collection/comparators.mjs
const std = @import("std");
import { ManagedVec } from "cap:col";
import { GraphStore, NO_ELEM } from "./element.cp";
import { Point } from "./math.cp";
import { eqlIgnoreCase, compareValues } from "./util.cp";

pub enum ExtensionType {
    Core,
    Collection,
    Layout,
    Renderer,
}

pub struct ExtensionEntry {
    pub extType: ExtensionType,
    pub name: []u8,
    pub version: []u8,
    pub handlerPtr: usize = 0,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.name); }
        unsafe { allocator.free(_.version); }
    }
}

/// Plugin / extension registry matching Cytoscape's `cytoscape(type, name, impl)` registration API.
pub struct ExtensionRegistry {
    pub entries: ManagedVec<ExtensionEntry> = ManagedVec<ExtensionEntry>.init(std.heap.page_allocator),

    pub static fn init(): ExtensionRegistry {
        return ExtensionRegistry{};
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(allocator);
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn register(*_, allocator: std.mem.Allocator, extType: ExtensionType, name: []const u8, version: []const u8, handlerPtr: usize): !void {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (_.entries.items[i].extType == extType && eqlIgnoreCase(_.entries.items[i].name, name)) {
                unsafe { allocator.free(_.entries.items[i].version); }
                _.entries.items[i].version = try unsafe { allocator.dupe(u8, version) };
                _.entries.items[i].handlerPtr = handlerPtr;
                return;
            }
            i += 1;
        }
        const nCopy = try unsafe { allocator.dupe(u8, name) };
        errdefer { unsafe { allocator.free(nCopy); } }
        const vCopy = try unsafe { allocator.dupe(u8, version) };
        if (_.entries.capacity() == 0) _.entries.alloc = allocator;
        try _.entries.push(ExtensionEntry{
            extType: extType,
            name: nCopy,
            version: vCopy,
            handlerPtr: handlerPtr,
        });
    }

    pub fn has(extType: ExtensionType, name: []const u8): bool {
        for (e of _.entries.items) {
            if (e.extType == extType && eqlIgnoreCase(e.name, name)) return true;
        }
        return false;
    }

    pub fn lookup(extType: ExtensionType, name: []const u8): usize? {
        for (e of _.entries.items) {
            if (e.extType == extType && eqlIgnoreCase(e.name, name)) return e.handlerPtr;
        }
        return null;
    }

    pub fn count(): usize {
        return _.entries.items.len;
    }
}

// ---------------------------------------------------------------------------
// Standard Element Comparators (by ID, by X/Y position, by degree, by numeric data field)
// ---------------------------------------------------------------------------

pub fn compareById(store: *const GraphStore, aIdx: usize, bIdx: usize): i32 {
    const ord = std.mem.order(u8, store.elements.items[aIdx].id, store.elements.items[bIdx].id);
    if (ord == std.math.Order.lt) return -1;
    if (ord == std.math.Order.gt) return 1;
    return 0;
}

pub fn compareByPositionX(store: *const GraphStore, aIdx: usize, bIdx: usize): i32 {
    const ax = store.elements.items[aIdx].position.x;
    const bx = store.elements.items[bIdx].position.x;
    if (ax < bx) return -1;
    if (ax > bx) return 1;
    return 0;
}

pub fn compareByPositionY(store: *const GraphStore, aIdx: usize, bIdx: usize): i32 {
    const ay = store.elements.items[aIdx].position.y;
    const by = store.elements.items[bIdx].position.y;
    if (ay < by) return -1;
    if (ay > by) return 1;
    return 0;
}

pub fn compareByDegreeDesc(store: *const GraphStore, aIdx: usize, bIdx: usize): i32 {
    const da = store.nodeDegree(aIdx, true);
    const db = store.nodeDegree(bIdx, true);
    if (da > db) return -1;
    if (da < db) return 1;
    return compareById(store, aIdx, bIdx);
}

pub fn compareByDataField(store: *const GraphStore, aIdx: usize, bIdx: usize, field: []const u8): i32 {
    const va = store.elements.items[aIdx].data.get(field);
    const vb = store.elements.items[bIdx].data.get(field);
    if (va == null && vb == null) return 0;
    if (va == null) return -1;
    if (vb == null) return 1;
    return compareValues(va.?, vb.?);
}

// ---------------------------------------------------------------------------
// Undo / Redo Graph Action History (Position & Selection Snapshots)
// ---------------------------------------------------------------------------

pub enum UndoActionKind {
    MoveNode,
    ToggleSelect,
    RemoveElement,
}

pub struct UndoEntry {
    pub kind: UndoActionKind,
    pub elemIdx: usize,
    pub oldPos: Point = Point.zero(),
    pub newPos: Point = Point.zero(),
    pub oldBool: bool = false,
    pub newBool: bool = false,
}

pub struct UndoHistory {
    pub undoStack: ManagedVec<UndoEntry> = ManagedVec<UndoEntry>.init(std.heap.page_allocator),
    pub redoStack: ManagedVec<UndoEntry> = ManagedVec<UndoEntry>.init(std.heap.page_allocator),
    pub maxDepth: usize = 100,

    pub static fn init(maxDepth: usize): UndoHistory {
        return UndoHistory{ maxDepth: if (maxDepth > 0) maxDepth else 100 };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        * = allocator;
        _.undoStack.deinit();
        _.redoStack.deinit();
    }

    pub fn record(*_, allocator: std.mem.Allocator, entry: UndoEntry): !void {
        _.redoStack.clearRetainingCapacity();
        if (_.undoStack.items.len >= _.maxDepth) {
            * = _.undoStack.orderedRemove(0);
        }
        if (_.undoStack.capacity() == 0) _.undoStack.alloc = allocator;
        try _.undoStack.push(entry);
    }

    pub fn canUndo(): bool {
        return _.undoStack.items.len > 0;
    }

    pub fn canRedo(): bool {
        return _.redoStack.items.len > 0;
    }

    pub fn undo(*_, allocator: std.mem.Allocator, store: *GraphStore): !bool {
        const entry = _.undoStack.pop() orelse return false;
        switch (entry.kind) {
            UndoActionKind.MoveNode => {
                if (entry.elemIdx < store.elements.items.len) {
                    store.elements.items[entry.elemIdx].position = entry.oldPos;
                }
            },
            UndoActionKind.ToggleSelect => {
                if (entry.elemIdx < store.elements.items.len) {
                    store.elements.items[entry.elemIdx].selected = entry.oldBool;
                }
            },
            UndoActionKind.RemoveElement => {
                * = try store.restoreElement(allocator, entry.elemIdx);
            },
        }
        if (_.redoStack.capacity() == 0) _.redoStack.alloc = allocator;
        try _.redoStack.push(entry);
        return true;
    }

    pub fn redo(*_, allocator: std.mem.Allocator, store: *GraphStore): !bool {
        const entry = _.redoStack.pop() orelse return false;
        switch (entry.kind) {
            UndoActionKind.MoveNode => {
                if (entry.elemIdx < store.elements.items.len) {
                    store.elements.items[entry.elemIdx].position = entry.newPos;
                }
            },
            UndoActionKind.ToggleSelect => {
                if (entry.elemIdx < store.elements.items.len) {
                    store.elements.items[entry.elemIdx].selected = entry.newBool;
                }
            },
            UndoActionKind.RemoveElement => {
                * = store.removeElement(entry.elemIdx);
            },
        }
        if (_.undoStack.capacity() == 0) _.undoStack.alloc = allocator;
        try _.undoStack.push(entry);
        return true;
    }
}
