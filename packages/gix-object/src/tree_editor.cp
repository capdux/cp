// Hierarchical in-memory Git TreeEditor (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind, computeObjectId } from "./kind.cp";
import { EntryKind, EntryMode, TreeEntry, Tree, compareTreeEntryNames } from "./tree.cp";

/// A flat path-to-entry record managed by `TreeEditor`.
pub struct EditorEntry {
    pub path: []const u8,
    pub mode: EntryMode,
    pub oid: ObjectId,
    pub active: bool,
}

/// Callback invoked by `TreeEditor.write` for each synthesized tree object (`(oid, raw_tree_bytes)`).
pub type TreeWriteCallback = fn(ctx: *anyopaque, oid: ObjectId, raw_tree: []const u8);

/// Validate a slash-separated relative Git tree path (disallows empty, leading/trailing `/`, `.`, `..`, NUL).
pub fn validateTreePath(path: []const u8): ObjectError {
    if (path.len == 0) {
        return ObjectError.fail(ObjectErrorKind.InvalidPath, "empty tree path");
    }
    if (path[0] == '/' || path[path.len - 1] == '/') {
        return ObjectError.fail(ObjectErrorKind.InvalidPath, "leading or trailing slash in tree path");
    }
    let start: usize = 0;
    let i: usize = 0;
    while (i <= path.len) {
        if (i == path.len || path[i] == '/') {
            const comp = path[start..i];
            if (comp.len == 0) {
                return ObjectError.fail(ObjectErrorKind.InvalidPath, "empty path component");
            }
            if (std.mem.eql(u8, comp, ".") || std.mem.eql(u8, comp, "..")) {
                return ObjectError.fail(ObjectErrorKind.InvalidPath, "dot component not allowed in tree path");
            }
            start = i + 1;
        } else if (path[i] == 0) {
            return ObjectError.fail(ObjectErrorKind.InvalidPath, "NUL byte not allowed in tree path");
        }
        i += 1;
    }
    return ObjectError.ok();
}

/// Result of `TreeEditor.writeRootTree`.
pub struct TreeWriteResult {
    pub ok: bool,
    pub oid: ObjectId,
    pub trees_written: usize,
    pub err: ObjectError,

    pub static fn success(oid: ObjectId, count: usize): TreeWriteResult {
        return TreeWriteResult{ ok: true, oid: oid, trees_written: count, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): TreeWriteResult {
        return TreeWriteResult{ ok: false, oid: ObjectId.nullSha1(), trees_written: 0, err: err };
    }
}

/// Hierarchical in-memory tree editor supporting `upsert`, `remove`, `get`, and recursive
/// canonical Git tree serialization (mirrors `gix_object::tree::Editor`).
pub struct TreeEditor {
    pub allocator: std.mem.Allocator,
    pub hash_kind: HashKind,
    pub entries: ObjList<EditorEntry>,

    pub static fn new(allocator: std.mem.Allocator, hash_kind: HashKind): TreeEditor {
        return TreeEditor{
            allocator: allocator,
            hash_kind: hash_kind,
            entries: ObjList<EditorEntry>.new(),
        };
    }

    /// Initialize an editor populated from an existing top-level `Tree`.
    pub static fn fromTree(allocator: std.mem.Allocator, hash_kind: HashKind, tree: *const Tree): !TreeEditor {
        let ed = TreeEditor.new(allocator, hash_kind);
        errdefer ed.deinit();
        let i: usize = 0;
        while (i < tree.entries.len) {
            const e = tree.entries.ptr[i];
            const err = try ed.upsert(e.filename, e.mode.kind(), e.oid);
            if (err.isErr()) break;
            i += 1;
        }
        return ed;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].path.len > 0) {
                unsafe { _.allocator.free(_.entries.ptr[i].path); }
            }
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn activeCount(): usize {
        let count: usize = 0;
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].active) count += 1;
            i += 1;
        }
        return count;
    }

    /// Insert or replace an entry at `path` (automatically removing conflicting ancestor/descendant entries).
    pub fn upsert(*_, path: []const u8, kind: EntryKind, oid: ObjectId): !ObjectError {
        const verr = validateTreePath(path);
        if (verr.isErr()) return verr;

        // Remove any exact match or conflicting prefix/child path
        let i: usize = 0;
        while (i < _.entries.len) {
            if (!_.entries.ptr[i].active) {
                i += 1;
                continue;
            }
            const existing = _.entries.ptr[i].path;
            if (std.mem.eql(u8, existing, path)) {
                _.entries.ptr[i].mode = kind.toMode();
                _.entries.ptr[i].oid = oid;
                return ObjectError.ok();
            }
            // If existing is a child under `path/` or an ancestor file of `path`, deactivate it
            if (isPathPrefix(path, existing) || isPathPrefix(existing, path)) {
                _.entries.ptr[i].active = false;
            }
            i += 1;
        }

        const path_copy = try unsafe { _.allocator.dupe(u8, path) };
        _.entries.push(EditorEntry{
            path: path_copy,
            mode: kind.toMode(),
            oid: oid,
            active: true,
        });
        return ObjectError.ok();
    }

    /// Remove an entry (and any descendants if it is a directory prefix) at `path`.
    pub fn remove(*_, path: []const u8): bool {
        let removed = false;
        let i: usize = 0;
        while (i < _.entries.len) {
            if (!_.entries.ptr[i].active) {
                i += 1;
                continue;
            }
            const existing = _.entries.ptr[i].path;
            if (std.mem.eql(u8, existing, path) || isPathPrefix(path, existing)) {
                _.entries.ptr[i].active = false;
                removed = true;
            }
            i += 1;
        }
        return removed;
    }

    /// Look up an active entry by exact `path`.
    pub fn get(path: []const u8): EditorEntry? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (_.entries.ptr[i].active && std.mem.eql(u8, _.entries.ptr[i].path, path)) {
                return _.entries.ptr[i];
            }
            i += 1;
        }
        return null;
    }

    /// Recursively build and hash the root tree (and all intermediate subtrees), invoking `on_tree` for each.
    pub fn writeRootTree(*_, on_tree: TreeWriteCallback?, ctx: (*anyopaque)?): !TreeWriteResult {
        let count: usize = 0;
        const oid = try _.buildSubtree("", on_tree, ctx, &count);
        return TreeWriteResult.success(oid, count);
    }

    fn buildSubtree(
        *_,
        dir_prefix: []const u8,
        on_tree: TreeWriteCallback?,
        ctx: (*anyopaque)?,
        count: *usize,
    ): !ObjectId {
        let tree = Tree.empty(_.allocator);
        defer tree.deinit();

        // Collect unique direct subdirectory names under `dir_prefix`
        let subdirs = ObjList<[]const u8>.new();
        defer subdirs.deinit();

        let i: usize = 0;
        while (i < _.entries.len) {
            if (!_.entries.ptr[i].active) {
                i += 1;
                continue;
            }
            const full = _.entries.ptr[i].path;
            let rel: []const u8 = "";
            if (dir_prefix.len == 0) {
                rel = full;
            } else if (isPathPrefix(dir_prefix, full)) {
                rel = full[dir_prefix.len + 1 .. full.len];
            } else {
                i += 1;
                continue;
            }

            if (slash := std.mem.indexOfScalar(u8, rel, '/')) {
                const sub_name = rel[0..slash];
                if (!containsSlice(subdirs.asSlice(), sub_name)) {
                    subdirs.push(sub_name);
                }
            } else {
                try tree.addEntry(_.entries.ptr[i].mode, rel, _.entries.ptr[i].oid);
            }
            i += 1;
        }

        // Recursively build each subdirectory tree
        let s_idx: usize = 0;
        while (s_idx < subdirs.len) {
            const sub_name = subdirs.ptr[s_idx];
            let next_prefix = ObjList<u8>.new();
            defer next_prefix.deinit();
            if (dir_prefix.len > 0) {
                next_prefix.pushSlice(dir_prefix);
                next_prefix.push('/');
            }
            next_prefix.pushSlice(sub_name);
            const sub_oid = try _.buildSubtree(next_prefix.asSlice(), on_tree, ctx, count);
            try tree.addEntry(EntryMode.tree(), sub_name, sub_oid);
            s_idx += 1;
        }

        tree.sortEntries();
        let raw = ObjList<u8>.new();
        defer raw.deinit();
        tree.writeTo(&raw);
        const oid = computeObjectId(_.hash_kind, ObjectKind.Tree, raw.asSlice());
        count.* += 1;
        if (cb := on_tree) {
            if (c := ctx) {
                cb(c, oid, raw.asSlice());
            }
        }
        return oid;
    }
}

fn isPathPrefix(prefix: []const u8, full: []const u8): bool {
    if (full.len <= prefix.len) return false;
    if (!std.mem.startsWith(u8, full, prefix)) return false;
    return full[prefix.len] == '/';
}

fn containsSlice(list: []const []const u8, needle: []const u8): bool {
    let i: usize = 0;
    while (i < list.len) {
        if (std.mem.eql(u8, list[i], needle)) return true;
        i += 1;
    }
    return false;
}
