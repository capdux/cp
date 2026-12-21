// Tree diffing and recursive tree walking over MemoryObjectStore (crates.io/gix-object@0.67.0)
const std = @import("std");
import { ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind } from "./kind.cp";
import { EntryMode, TreeEntryRef, TreeRef, TreeRefIter, compareTreeEntryNames } from "./tree.cp";
import { MemoryObjectStore } from "./find.cp";

/// Type of change between two sorted Git trees.
pub enum TreeChangeKind {
    Added,
    Deleted,
    Modified,
}

/// Single entry difference produced by `diffTreeRefs`.
pub struct TreeChange {
    pub kind: TreeChangeKind,
    pub filename: []const u8,
    pub old_mode: EntryMode?,
    pub new_mode: EntryMode?,
    pub old_oid: ObjectId?,
    pub new_oid: ObjectId?,

    pub static fn added(e: TreeEntryRef): TreeChange {
        return TreeChange{
            kind: TreeChangeKind.Added,
            filename: e.filename,
            old_mode: null,
            new_mode: e.mode,
            old_oid: null,
            new_oid: e.oid,
        };
    }

    pub static fn deleted(e: TreeEntryRef): TreeChange {
        return TreeChange{
            kind: TreeChangeKind.Deleted,
            filename: e.filename,
            old_mode: e.mode,
            new_mode: null,
            old_oid: e.oid,
            new_oid: null,
        };
    }

    pub static fn modified(old_e: TreeEntryRef, new_e: TreeEntryRef): TreeChange {
        return TreeChange{
            kind: TreeChangeKind.Modified,
            filename: new_e.filename,
            old_mode: old_e.mode,
            new_mode: new_e.mode,
            old_oid: old_e.oid,
            new_oid: new_e.oid,
        };
    }
}

/// Compute a linear-time merge diff between two canonically sorted `TreeRef`s.
pub fn diffTreeRefs(old_tree: *const TreeRef, new_tree: *const TreeRef, out: *ObjList<TreeChange>): usize {
    out.clear();
    let i: usize = 0;
    let j: usize = 0;
    while (i < old_tree.entries.len && j < new_tree.entries.len) {
        const a = old_tree.entries.ptr[i];
        const b = new_tree.entries.ptr[j];
        const cmp = compareTreeEntryNames(a.filename, a.mode.isTree(), b.filename, b.mode.isTree());
        if (cmp < 0) {
            out.push(TreeChange.deleted(a));
            i += 1;
        } else if (cmp > 0) {
            out.push(TreeChange.added(b));
            j += 1;
        } else {
            if (!a.mode.eql(b.mode) || !a.oid.eql(b.oid)) {
                out.push(TreeChange.modified(a, b));
            }
            i += 1;
            j += 1;
        }
    }
    while (i < old_tree.entries.len) {
        out.push(TreeChange.deleted(old_tree.entries.ptr[i]));
        i += 1;
    }
    while (j < new_tree.entries.len) {
        out.push(TreeChange.added(new_tree.entries.ptr[j]));
        j += 1;
    }
    return out.len;
}

/// Flattened entry produced by `walkTreeRecursive`.
pub struct WalkedEntry {
    pub path: []const u8,
    pub mode: EntryMode,
    pub oid: ObjectId,

    pub fn freeOwned(*_, allocator: std.mem.Allocator) {
        if (_.path.len > 0) unsafe { allocator.free(_.path); }
        _.path = "";
    }
}

/// Recursively walk a Git tree in `store`, appending all leaf (and optionally tree) entries with full relative paths.
pub fn walkTreeRecursive(
    allocator: std.mem.Allocator,
    store: *const MemoryObjectStore,
    root_tree_oid: ObjectId,
    include_trees: bool,
    out: *ObjList<WalkedEntry>,
): !usize {
    out.clear();
    try walkSubtree(allocator, store, root_tree_oid, "", include_trees, out);
    return out.len;
}

fn walkSubtree(
    allocator: std.mem.Allocator,
    store: *const MemoryObjectStore,
    tree_oid: ObjectId,
    prefix: []const u8,
    include_trees: bool,
    out: *ObjList<WalkedEntry>,
): !void {
    const found = store.find(tree_oid);
    if (!found.ok || found.data.kind != ObjectKind.Tree) return;
    let it = TreeRefIter.fromBytes(found.data.data, store.hash_kind);
    while (item := it.next()) {
        if (!item.ok) return;
        const e = item.entry;
        let path_buf = ObjList<u8>.new();
        defer path_buf.deinit();
        if (prefix.len > 0) {
            path_buf.pushSlice(prefix);
            path_buf.push('/');
        }
        path_buf.pushSlice(e.filename);

        if (e.mode.isTree()) {
            if (include_trees) {
                const owned_path = try unsafe { allocator.dupe(u8, path_buf.asSlice()) };
                out.push(WalkedEntry{ path: owned_path, mode: e.mode, oid: e.oid });
            }
            try walkSubtree(allocator, store, e.oid, path_buf.asSlice(), include_trees, out);
        } else {
            const owned_path = try unsafe { allocator.dupe(u8, path_buf.asSlice()) };
            out.push(WalkedEntry{ path: owned_path, mode: e.mode, oid: e.oid });
        }
    }
}

/// Free all heap-allocated paths inside a `ObjList<WalkedEntry>` list.
pub fn freeWalkedEntries(allocator: std.mem.Allocator, list: *ObjList<WalkedEntry>) {
    let i: usize = 0;
    while (i < list.len) {
        list.ptr[i].freeOwned(allocator);
        i += 1;
    }
    list.clear();
}

/// Count total blob entries reachable from `root_tree_oid` in `store`.
pub fn countTreeBlobs(store: *const MemoryObjectStore, root_tree_oid: ObjectId): usize {
    const found = store.find(root_tree_oid);
    if (!found.ok || found.data.kind != ObjectKind.Tree) return 0;
    let total: usize = 0;
    let it = TreeRefIter.fromBytes(found.data.data, store.hash_kind);
    while (item := it.next()) {
        if (!item.ok) break;
        if (item.entry.mode.isTree()) {
            total += countTreeBlobs(store, item.entry.oid);
        } else if (item.entry.mode.isBlob()) {
            total += 1;
        }
    }
    return total;
}
