// Tree traversal: Visit interface, Recorder, breadthfirst, and depthfirst.

const std = @import("std");
import { Kind as HashKind, Oid, ObjectId } from "gix-hash";
import { EntryMode, TreeEntryRef, TreeRefIter } from "gix-object";
import { ObjectFinder, TraverseError, findTreeBytes } from "./commit_common.cp";

/// Control flow returned by `Visit.visitTree` / `Visit.visitNontree`.
pub enum VisitAction {
    /// Continue traversal and descend into subtrees.
    ContinueDescend,
    /// Continue traversal, skipping descent into this subtree.
    ContinueSkip,
    /// Stop traversal immediately (cancellation).
    Break,
}

/// Describes how `Recorder` tracks the location of each visited entry.
pub enum Location {
    /// Track the entire slash-separated path relative to the repository root.
    Path,
    /// Keep only the entry filename without parent directories.
    FileName,
}

/// An owned tree entry recorded by `Recorder`.
pub struct RecordedEntry {
    pub mode: EntryMode,
    pub filepath: []u8,
    pub oid: ObjectId,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.filepath);
    }
}

/// Function table for dynamic tree visitors.
pub struct VisitVTable {
    pub pop_back_tracked_path: *const fn (*anyopaque, std.mem.Allocator) void,
    pub pop_front_tracked_path: *const fn (*anyopaque, std.mem.Allocator) void,
    pub push_back_tracked_path: *const fn (*anyopaque, std.mem.Allocator, []const u8) !void,
    pub push_path_component: *const fn (*anyopaque, std.mem.Allocator, []const u8) !void,
    pub pop_path_component: *const fn (*anyopaque) void,
    pub visit_tree: *const fn (*anyopaque, std.mem.Allocator, TreeEntryRef) VisitAction,
    pub visit_nontree: *const fn (*anyopaque, std.mem.Allocator, TreeEntryRef) VisitAction,
}

/// Dynamic tree visitor handle pairing a context pointer with its vtable.
pub struct DynVisit {
    pub ctx: *anyopaque,
    pub vtable: *const VisitVTable,

    pub fn popBackTrackedPathAndSetCurrent(alloc: std.mem.Allocator) {
        _.vtable.pop_back_tracked_path(_.ctx, alloc);
    }

    pub fn popFrontTrackedPathAndSetCurrent(alloc: std.mem.Allocator) {
        _.vtable.pop_front_tracked_path(_.ctx, alloc);
    }

    pub fn pushBackTrackedPathComponent(alloc: std.mem.Allocator, component: []const u8): !void {
        try _.vtable.push_back_tracked_path(_.ctx, alloc, component);
    }

    pub fn pushPathComponent(alloc: std.mem.Allocator, component: []const u8): !void {
        try _.vtable.push_path_component(_.ctx, alloc, component);
    }

    pub fn popPathComponent() {
        _.vtable.pop_path_component(_.ctx);
    }

    pub fn visitTree(alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction {
        return _.vtable.visit_tree(_.ctx, alloc, entry);
    }

    pub fn visitNontree(alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction {
        return _.vtable.visit_nontree(_.ctx, alloc, entry);
    }
}

/// A `Visit` implementation that records every visited tree entry and tracks paths.
pub struct Recorder {
    pub path_deque: std.ArrayList([]u8),
    pub path_deque_head: usize,
    pub current_path: std.ArrayList(u8),
    pub location: Location?,
    pub records: std.ArrayList(RecordedEntry),

    pub static fn init(): Recorder {
        return Recorder {
            path_deque: std.ArrayList([]u8).empty,
            path_deque_head: 0,
            current_path: std.ArrayList(u8).empty,
            location: Location.Path,
            records: std.ArrayList(RecordedEntry).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i = _.path_deque_head;
        while (i < _.path_deque.items.len) {
            alloc.free(_.path_deque.items[i]);
            i += 1;
        }
        _.path_deque.deinit(alloc);
        _.current_path.deinit(alloc);
        for (rec of _.records.items) {
            alloc.free(rec.filepath);
        }
        _.records.deinit(alloc);
    }

    /// Configures how entry locations are tracked (`Path`, `FileName`, or `null`).
    pub fn trackLocation(*_, loc: Location?) {
        _.location = loc;
    }

    /// Returns the currently tracked path slice.
    pub fn path(): []const u8 {
        return _.current_path.items;
    }

    /// Returns an owned copy of the currently tracked path.
    pub fn pathClone(alloc: std.mem.Allocator): ![]u8 {
        return alloc.dupe(u8, _.current_path.items);
    }

    fn popElement(*_) {
        let idx = _.current_path.items.len;
        while (idx > 0) {
            idx -= 1;
            if (_.current_path.items[idx] == '/') {
                _.current_path.shrinkRetainingCapacity(idx);
                return;
            }
        }
        _.current_path.clearRetainingCapacity();
    }

    fn pushElement(*_, alloc: std.mem.Allocator, component: []const u8): !void {
        if (component.len == 0) return;
        if (_.current_path.items.len > 0) {
            _.current_path.append(alloc, '/') catch return error.OutOfMemory;
        }
        _.current_path.appendSlice(alloc, component) catch return error.OutOfMemory;
    }

    pub fn popBackTrackedPathAndSetCurrent(*_, alloc: std.mem.Allocator) {
        if (loc := _.location) {
            if (loc == Location.Path) {
                _.current_path.clearRetainingCapacity();
                if (_.path_deque.items.len > _.path_deque_head) {
                    const last = _.path_deque.pop().?;
                    defer alloc.free(last);
                    _.current_path.appendSlice(alloc, last) catch {};
                }
            }
        }
    }

    pub fn popFrontTrackedPathAndSetCurrent(*_, alloc: std.mem.Allocator) {
        if (loc := _.location) {
            if (loc == Location.Path) {
                _.current_path.clearRetainingCapacity();
                if (_.path_deque_head < _.path_deque.items.len) {
                    const front = _.path_deque.items[_.path_deque_head];
                    _.path_deque_head += 1;
                    defer alloc.free(front);
                    _.current_path.appendSlice(alloc, front) catch {};
                    if (_.path_deque_head == _.path_deque.items.len) {
                        _.path_deque.clearRetainingCapacity();
                        _.path_deque_head = 0;
                    }
                }
            }
        }
    }

    pub fn pushBackTrackedPathComponent(*_, alloc: std.mem.Allocator, component: []const u8): !void {
        if (loc := _.location) {
            if (loc == Location.Path) {
                try _.pushElement(alloc, component);
                const dup = alloc.dupe(u8, _.current_path.items) catch return error.OutOfMemory;
                _.path_deque.append(alloc, dup) catch {
                    alloc.free(dup);
                    return error.OutOfMemory;
                };
            }
        }
    }

    pub fn pushPathComponent(*_, alloc: std.mem.Allocator, component: []const u8): !void {
        if (loc := _.location) {
            switch (loc) {
                Location.Path => try _.pushElement(alloc, component),
                Location.FileName => {
                    _.current_path.clearRetainingCapacity();
                    _.current_path.appendSlice(alloc, component) catch return error.OutOfMemory;
                },
            }
        }
    }

    pub fn popPathComponent(*_) {
        if (loc := _.location) {
            if (loc == Location.Path) {
                _.popElement();
            }
        }
    }

    pub fn recordEntry(*_, alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction {
        const fp = alloc.dupe(u8, _.current_path.items) catch return VisitAction.Break;
        _.records.append(alloc, RecordedEntry {
            mode: entry.mode,
            filepath: fp,
            oid: entry.oid,
        }) catch {
            alloc.free(fp);
            return VisitAction.Break;
        };
        return VisitAction.ContinueDescend;
    }

    /// Returns a `DynVisit` handle referencing this recorder.
    pub fn asVisit(*_): DynVisit {
        return DynVisit {
            ctx: _,
            vtable: &RECORDER_VTABLE,
        };
    }
}

fn recPopBack(ctx: *anyopaque, alloc: std.mem.Allocator) {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    r.popBackTrackedPathAndSetCurrent(alloc);
}

fn recPopFront(ctx: *anyopaque, alloc: std.mem.Allocator) {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    r.popFrontTrackedPathAndSetCurrent(alloc);
}

fn recPushBack(ctx: *anyopaque, alloc: std.mem.Allocator, comp: []const u8): !void {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    try r.pushBackTrackedPathComponent(alloc, comp);
}

fn recPushComp(ctx: *anyopaque, alloc: std.mem.Allocator, comp: []const u8): !void {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    try r.pushPathComponent(alloc, comp);
}

fn recPopComp(ctx: *anyopaque) {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    r.popPathComponent();
}

fn recVisitTree(ctx: *anyopaque, alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    return r.recordEntry(alloc, entry);
}

fn recVisitNontree(ctx: *anyopaque, alloc: std.mem.Allocator, entry: TreeEntryRef): VisitAction {
    let r: *Recorder = unsafe { @ptrCast(@alignCast(ctx)) };
    return r.recordEntry(alloc, entry);
}

const RECORDER_VTABLE = VisitVTable {
    pop_back_tracked_path: recPopBack,
    pop_front_tracked_path: recPopFront,
    push_back_tracked_path: recPushBack,
    push_path_component: recPushComp,
    pop_path_component: recPopComp,
    visit_tree: recVisitTree,
    visit_nontree: recVisitNontree,
};

/// Reusable state for breadth-first tree traversals.
pub struct BreadthFirstState {
    pub next: std.ArrayList(ObjectId),
    pub next_head: usize,
    pub buf: std.ArrayList(u8),

    pub static fn init(): BreadthFirstState {
        return BreadthFirstState {
            next: std.ArrayList(ObjectId).empty,
            next_head: 0,
            buf: std.ArrayList(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.next.deinit(alloc);
        _.buf.deinit(alloc);
    }

    pub fn clear(*_) {
        _.next.clearRetainingCapacity();
        _.next_head = 0;
        _.buf.clearRetainingCapacity();
    }

    fn pushBack(*_, alloc: std.mem.Allocator, id: ObjectId): !void {
        _.next.append(alloc, id) catch return error.OutOfMemory;
    }

    fn popFront(*_): ObjectId? {
        if (_.next_head >= _.next.items.len) return null;
        const item = _.next.items[_.next_head];
        _.next_head += 1;
        if (_.next_head == _.next.items.len) {
            _.next.clearRetainingCapacity();
            _.next_head = 0;
        }
        return item;
    }
}

/// Performs a breadth-first traversal over `root` tree entries, invoking `delegate`.
pub fn breadthfirst(
    alloc: std.mem.Allocator,
    root: TreeRefIter,
    state: *BreadthFirstState,
    finder: ObjectFinder,
    delegate: DynVisit,
): !void {
    state.clear();
    let tree = TreeRefIter.fromBytes(root.data, root.hash_kind);

    while (true) {
        while (item := tree.next()) {
            if (!item.ok) return error.CorruptObject;
            const entry = item.entry;
            if (entry.mode.isTree()) {
                try delegate.pushPathComponent(alloc, entry.filename);
                const action = delegate.visitTree(alloc, entry);
                switch (action) {
                    VisitAction.ContinueSkip => {},
                    VisitAction.ContinueDescend => {
                        delegate.popPathComponent();
                        try delegate.pushBackTrackedPathComponent(alloc, entry.filename);
                        try state.pushBack(alloc, entry.oid);
                    },
                    VisitAction.Break => return error.Cancelled,
                }
            } else {
                try delegate.pushPathComponent(alloc, entry.filename);
                if (delegate.visitNontree(alloc, entry) == VisitAction.Break) {
                    return error.Cancelled;
                }
            }
            delegate.popPathComponent();
        }

        if (next_oid := state.popFront()) {
            delegate.popFrontTrackedPathAndSetCurrent(alloc);
            const hk = try findTreeBytes(alloc, finder, next_oid.asOid(), &state.buf);
            tree = TreeRefIter.fromBytes(state.buf.items, hk);
        } else {
            return;
        }
    }
}

/// Reusable buffer freelist state for depth-first tree traversals.
pub struct DepthFirstState {
    pub freelist: std.ArrayList(std.ArrayList(u8)),

    pub static fn init(): DepthFirstState {
        return DepthFirstState {
            freelist: std.ArrayList(std.ArrayList(u8)).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.freelist.items.len) {
            _.freelist.items[i].deinit(alloc);
        }
        _.freelist.deinit(alloc);
    }

    pub fn popBuf(*_): std.ArrayList(u8) {
        if (_.freelist.items.len > 0) {
            let b = _.freelist.pop().?;
            b.clearRetainingCapacity();
            return b;
        }
        return std.ArrayList(u8).empty;
    }

    pub fn pushBuf(*_, alloc: std.mem.Allocator, b: std.ArrayList(u8)) {
        _.freelist.append(alloc, b) catch {
            let owned = b;
            owned.deinit(alloc);
        };
    }
}

enum DepthMachine {
    get_tree: ObjectId,
    iterate: struct {
        tree_buf: std.ArrayList(u8),
        hash_kind: HashKind,
        byte_offset: usize,
    },
}

/// Performs a depth-first traversal of `root`, preserving natural tree entry order
/// while immediately descending into subtrees.
pub fn depthfirst(
    alloc: std.mem.Allocator,
    root: ObjectId,
    state: *DepthFirstState,
    finder: ObjectFinder,
    delegate: DynVisit,
): !void {
    let stack = std.ArrayList(DepthMachine).empty;
    defer {
        for (i of 0..stack.items.len) {
            switch (stack.items[i]) {
                .iterate => |*it| it.tree_buf.deinit(alloc),
                .get_tree => {},
            }
        }
        stack.deinit(alloc);
    }

    stack.append(alloc, DepthMachine { get_tree: root }) catch return error.OutOfMemory;

    while (stack.items.len > 0) {
        const item = stack.pop().?;
        switch (item) {
            .get_tree => |id| {
                let buf = state.popBuf();
                const hk = findTreeBytes(alloc, finder, id.asOid(), &buf) catch |e| {
                    state.pushBuf(alloc, buf);
                    return e;
                };
                stack.append(alloc, DepthMachine {
                    iterate: .{
                        .tree_buf = buf,
                        .hash_kind = hk,
                        .byte_offset = 0,
                    },
                }) catch {
                    state.pushBuf(alloc, buf);
                    return error.OutOfMemory;
                };
            },
            .iterate => |it| {
                let buf = it.tree_buf;
                const hk = it.hash_kind;
                let iter = TreeRefIter.fromBytes(buf.items[it.byte_offset..], hk);
                delegate.popBackTrackedPathAndSetCurrent(alloc);

                let descended = false;
                let cancelled = false;

                while (entry_res := iter.next()) {
                    if (!entry_res.ok) {
                        state.pushBuf(alloc, buf);
                        return error.CorruptObject;
                    }
                    const entry = entry_res.entry;
                    if (entry.mode.isTree()) {
                        try delegate.pushPathComponent(alloc, entry.filename);
                        const action = delegate.visitTree(alloc, entry);
                        delegate.popPathComponent();
                        switch (action) {
                            VisitAction.ContinueDescend => {},
                            VisitAction.ContinueSkip => continue,
                            VisitAction.Break => {
                                cancelled = true;
                                break;
                            },
                        }

                        try delegate.pushBackTrackedPathComponent(alloc, "");
                        try delegate.pushBackTrackedPathComponent(alloc, entry.filename);

                        const next_offset = buf.items.len - iter.data.len;
                        stack.append(alloc, DepthMachine {
                            iterate: .{
                                .tree_buf = buf,
                                .hash_kind = hk,
                                .byte_offset = next_offset,
                            },
                        }) catch {
                            state.pushBuf(alloc, buf);
                            return error.OutOfMemory;
                        };
                        stack.append(alloc, DepthMachine { get_tree: entry.oid }) catch {
                            return error.OutOfMemory;
                        };
                        descended = true;
                        break;
                    } else {
                        try delegate.pushPathComponent(alloc, entry.filename);
                        const action = delegate.visitNontree(alloc, entry);
                        delegate.popPathComponent();
                        if (action == VisitAction.Break) {
                            cancelled = true;
                            break;
                        }
                    }
                }

                if (cancelled) {
                    state.pushBuf(alloc, buf);
                    break;
                }
                if (!descended) {
                    state.pushBuf(alloc, buf);
                }
            },
        }
    }
}
