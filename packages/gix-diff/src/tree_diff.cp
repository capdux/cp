// Recursive Git tree-to-tree diff (`tree/mod.rs`, `tree/function.rs`, `tree/visit.rs`, `tree/recorder.rs`).

const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { EntryMode, TreeEntryRef, TreeRefIter, compareTreeEntryNames } from "gix-object";
import { ObjectFinder, findTreeBytes } from "gix-traverse";

/// Describes how `TreeDiffRecorder` tracks entry paths.
pub enum TreeLocationMode {
    /// Track full slash-separated paths relative to the tree root.
    Path,
    /// Track only the entry filename.
    FileName,
}

/// Kind of change emitted during a raw tree-to-tree diff.
pub enum TreeChangeKind {
    Addition,
    Deletion,
    Modification,
}

/// An observed change between two Git trees (`gix_diff::tree::recorder::Change`).
pub struct TreeChange {
    pub kind: TreeChangeKind,
    pub path: []u8,
    pub entry_mode: EntryMode,
    pub oid: ObjectId,
    pub previous_entry_mode: EntryMode?,
    pub previous_oid: ObjectId?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
    }

    pub fn clone(alloc: std.mem.Allocator): !TreeChange {
        return TreeChange {
            kind: _.kind,
            path: try unsafe { alloc.dupe(u8, _.path) },
            entry_mode: _.entry_mode,
            oid: _.oid,
            previous_entry_mode: _.previous_entry_mode,
            previous_oid: _.previous_oid,
        };
    }
}

/// Records all `TreeChange`s produced by `diffTrees`.
pub struct TreeDiffRecorder {
    pub location_mode: TreeLocationMode?,
    pub records: std.ArrayList(TreeChange),
    pub current_path: std.ArrayList(u8),

    pub static fn init(): TreeDiffRecorder {
        return TreeDiffRecorder {
            location_mode: TreeLocationMode.Path,
            records: std.ArrayList(TreeChange).empty,
            current_path: std.ArrayList(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.records.items.len) {
            _.records.items[i].deinit(alloc);
        }
        _.records.deinit(alloc);
        _.current_path.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.records.items.len) {
            _.records.items[i].deinit(alloc);
        }
        _.records.clearRetainingCapacity();
        _.current_path.clearRetainingCapacity();
    }

    pub fn trackLocation(*_, mode: TreeLocationMode?) {
        _.location_mode = mode;
    }

    fn formatEntryPath(*_, alloc: std.mem.Allocator, prefix: []const u8, filename: []const u8): ![]u8 {
        if (loc := _.location_mode) {
            switch (loc) {
                TreeLocationMode.FileName => return unsafe { alloc.dupe(u8, filename) },
                TreeLocationMode.Path => {
                    if (prefix.len == 0) return unsafe { alloc.dupe(u8, filename) };
                    let out = try unsafe { alloc.alloc(u8, prefix.len + 1 + filename.len) };
                    @memcpy(out[0..prefix.len], prefix);
                    out[prefix.len] = '/';
                    @memcpy(out[prefix.len + 1 ..], filename);
                    return out;
                },
            }
        }
        return unsafe { alloc.dupe(u8, "") };
    }

    pub fn recordAddition(*_, alloc: std.mem.Allocator, prefix: []const u8, entry: TreeEntryRef): !void {
        const fp = try _.formatEntryPath(alloc, prefix, entry.filename);
        errdefer { unsafe { alloc.free(fp); } }
        try _.records.append(alloc, TreeChange {
            kind: TreeChangeKind.Addition,
            path: fp,
            entry_mode: entry.mode,
            oid: entry.oid,
            previous_entry_mode: null,
            previous_oid: null,
        });
    }

    pub fn recordDeletion(*_, alloc: std.mem.Allocator, prefix: []const u8, entry: TreeEntryRef): !void {
        const fp = try _.formatEntryPath(alloc, prefix, entry.filename);
        errdefer { unsafe { alloc.free(fp); } }
        try _.records.append(alloc, TreeChange {
            kind: TreeChangeKind.Deletion,
            path: fp,
            entry_mode: entry.mode,
            oid: entry.oid,
            previous_entry_mode: null,
            previous_oid: null,
        });
    }

    pub fn recordModification(
        *_,
        alloc: std.mem.Allocator,
        prefix: []const u8,
        lhs: TreeEntryRef,
        rhs: TreeEntryRef,
    ): !void {
        const fp = try _.formatEntryPath(alloc, prefix, rhs.filename);
        errdefer { unsafe { alloc.free(fp); } }
        try _.records.append(alloc, TreeChange {
            kind: TreeChangeKind.Modification,
            path: fp,
            entry_mode: rhs.mode,
            oid: rhs.oid,
            previous_entry_mode: lhs.mode,
            previous_oid: lhs.oid,
        });
    }
}

/// Reusable state buffers for `diffTrees` (`gix_diff::tree::State`).
pub struct TreeDiffState {
    pub buf1: std.ArrayList(u8),
    pub buf2: std.ArrayList(u8),

    pub static fn init(): TreeDiffState {
        return TreeDiffState {
            buf1: std.ArrayList(u8).empty,
            buf2: std.ArrayList(u8).empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.buf1.deinit(alloc);
        _.buf2.deinit(alloc);
    }

    pub fn clear(*_) {
        _.buf1.clearRetainingCapacity();
        _.buf2.clearRetainingCapacity();
    }
}

/// Options for `diffTrees`.
pub struct TreeDiffOptions {
    /// If `true`, emit directory (tree) entries themselves in addition to leaf blobs/links.
    pub emit_trees: bool,

    pub static fn defaultValue(): TreeDiffOptions {
        return TreeDiffOptions {
            emit_trees: false,
        };
    }
}

struct TreeWorkItem {
    pub lhs_id: ObjectId?,
    pub rhs_id: ObjectId?,
    pub prefix: []u8,
}

fn joinPathPrefix(alloc: std.mem.Allocator, prefix: []const u8, name: []const u8): ![]u8 {
    if (prefix.len == 0) return unsafe { alloc.dupe(u8, name) };
    let out = try unsafe { alloc.alloc(u8, prefix.len + 1 + name.len) };
    @memcpy(out[0..prefix.len], prefix);
    out[prefix.len] = '/';
    @memcpy(out[prefix.len + 1 ..], name);
    return out;
}

/// Computes the recursive diff between `lhs_tree` and `rhs_tree` (either may be `null` for an empty tree).
/// Identical subtree OIDs are skipped in O(1) without reading them from `finder`.
pub fn diffTrees(
    alloc: std.mem.Allocator,
    lhs_tree: ObjectId?,
    rhs_tree: ObjectId?,
    state: *TreeDiffState,
    finder: ObjectFinder,
    opts: TreeDiffOptions,
    recorder: *TreeDiffRecorder,
): !void {
    state.clear();

    // Fast path: identical root tree OIDs produce zero changes.
    if (l := lhs_tree) {
        if (r := rhs_tree) {
            if (l.eql(r)) return;
        }
    }

    let queue = std.ArrayList(TreeWorkItem).empty;
    defer {
        for (i of 0..queue.items.len) {
            unsafe { alloc.free(queue.items[i].prefix); }
        }
        queue.deinit(alloc);
    }

    const empty_prefix = try unsafe { alloc.dupe(u8, "") };
    try queue.append(alloc, TreeWorkItem {
        lhs_id: lhs_tree,
        rhs_id: rhs_tree,
        prefix: empty_prefix,
    });

    let q_head: usize = 0;
    while (q_head < queue.items.len) {
        const work = queue.items[q_head];
        q_head += 1;

        let lhs_hk = HashKind.Sha1;
        state.buf1.clearRetainingCapacity();
        if (lid := work.lhs_id) {
            if (!lid.isNull()) {
                lhs_hk = try findTreeBytes(alloc, finder, lid.asOid(), &state.buf1);
            }
        }

        let rhs_hk = HashKind.Sha1;
        state.buf2.clearRetainingCapacity();
        if (rid := work.rhs_id) {
            if (!rid.isNull()) {
                rhs_hk = try findTreeBytes(alloc, finder, rid.asOid(), &state.buf2);
            }
        }

        let lhs_iter = TreeRefIter.fromBytes(state.buf1.items, lhs_hk);
        let rhs_iter = TreeRefIter.fromBytes(state.buf2.items, rhs_hk);

        let lhs_cur = nextTreeEntry(&lhs_iter);
        let rhs_cur = nextTreeEntry(&rhs_iter);

        while (lhs_cur != null || rhs_cur != null) {
            if (lhs_cur != null && rhs_cur != null) {
                const l = lhs_cur.?;
                const r = rhs_cur.?;
                const cmp = compareTreeEntryNames(l.filename, l.mode.isTree(), r.filename, r.mode.isTree());

                if (cmp < 0) {
                    // Entry exists only in LHS -> deleted
                    try handleDeletedEntry(alloc, work.prefix, l, opts, recorder, &queue);
                    lhs_cur = nextTreeEntry(&lhs_iter);
                } else if (cmp > 0) {
                    // Entry exists only in RHS -> added
                    try handleAddedEntry(alloc, work.prefix, r, opts, recorder, &queue);
                    rhs_cur = nextTreeEntry(&rhs_iter);
                } else {
                    // Same name in both LHS and RHS
                    if (l.mode.isTree() && r.mode.isTree()) {
                        if (!l.oid.eql(r.oid)) {
                            if (opts.emit_trees) {
                                try recorder.recordModification(alloc, work.prefix, l, r);
                            }
                            const sub_prefix = try joinPathPrefix(alloc, work.prefix, r.filename);
                            try queue.append(alloc, TreeWorkItem {
                                lhs_id: l.oid,
                                rhs_id: r.oid,
                                prefix: sub_prefix,
                            });
                        }
                    } else if (l.mode.isTree() && !r.mode.isTree()) {
                        // Directory replaced by file: delete subtree + add file
                        try handleDeletedEntry(alloc, work.prefix, l, opts, recorder, &queue);
                        try recorder.recordAddition(alloc, work.prefix, r);
                    } else if (!l.mode.isTree() && r.mode.isTree()) {
                        // File replaced by directory: delete file + add subtree
                        try recorder.recordDeletion(alloc, work.prefix, l);
                        try handleAddedEntry(alloc, work.prefix, r, opts, recorder, &queue);
                    } else {
                        // Both are non-trees
                        if (!l.oid.eql(r.oid) || l.mode.raw != r.mode.raw) {
                            try recorder.recordModification(alloc, work.prefix, l, r);
                        }
                    }
                    lhs_cur = nextTreeEntry(&lhs_iter);
                    rhs_cur = nextTreeEntry(&rhs_iter);
                }
            } else if (l := lhs_cur) {
                try handleDeletedEntry(alloc, work.prefix, l, opts, recorder, &queue);
                lhs_cur = nextTreeEntry(&lhs_iter);
            } else if (r := rhs_cur) {
                try handleAddedEntry(alloc, work.prefix, r, opts, recorder, &queue);
                rhs_cur = nextTreeEntry(&rhs_iter);
            }
        }
    }
}

fn nextTreeEntry(iter: *TreeRefIter): TreeEntryRef? {
    if (res := iter.next()) {
        if (!res.ok) return null;
        return res.entry;
    }
    return null;
}

fn handleDeletedEntry(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    entry: TreeEntryRef,
    opts: TreeDiffOptions,
    recorder: *TreeDiffRecorder,
    queue: *std.ArrayList(TreeWorkItem),
): !void {
    if (entry.mode.isTree()) {
        if (opts.emit_trees) {
            try recorder.recordDeletion(alloc, prefix, entry);
        }
        const sub_prefix = try joinPathPrefix(alloc, prefix, entry.filename);
        try queue.append(alloc, TreeWorkItem {
            lhs_id: entry.oid,
            rhs_id: null,
            prefix: sub_prefix,
        });
    } else {
        try recorder.recordDeletion(alloc, prefix, entry);
    }
}

fn handleAddedEntry(
    alloc: std.mem.Allocator,
    prefix: []const u8,
    entry: TreeEntryRef,
    opts: TreeDiffOptions,
    recorder: *TreeDiffRecorder,
    queue: *std.ArrayList(TreeWorkItem),
): !void {
    if (entry.mode.isTree()) {
        if (opts.emit_trees) {
            try recorder.recordAddition(alloc, prefix, entry);
        }
        const sub_prefix = try joinPathPrefix(alloc, prefix, entry.filename);
        try queue.append(alloc, TreeWorkItem {
            lhs_id: null,
            rhs_id: entry.oid,
            prefix: sub_prefix,
        });
    } else {
        try recorder.recordAddition(alloc, prefix, entry);
    }
}
