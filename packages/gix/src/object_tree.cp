// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Tree objects, streaming TreeIter, hierarchical TreeEditor, TreeTraverse, and recursive TreeDiff.
// Ported from `src/object/tree/{mod,entry,editor,traverse}.rs` and `src/object/tree/diff/{mod,change,for_each}.rs`.

const std = @import("std");
import {
    Kind as HashKind,
    ObjectId,
    Ordering,
} from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    Repository,
    Id,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
} from "./types.cp";
import {
    Object,
    ObjectResult,
    findObjectDetached,
    writeObjectToRepo,
} from "./object_core.cp";

// ---------------------------------------------------------------------------
// Tree Entry Mode
// ---------------------------------------------------------------------------

pub enum TreeEntryMode {
    Tree,
    Blob,
    BlobExecutable,
    Link,
    Commit,

    pub fn rawBits() -> u16 {
        return switch (_) {
            .Tree => 0o040000,
            .Blob => 0o100644,
            .BlobExecutable => 0o100755,
            .Link => 0o120000,
            .Commit => 0o160000,
        };
    }

    pub fn asOctalBytes() -> []const u8 {
        return switch (_) {
            .Tree => "40000",
            .Blob => "100644",
            .BlobExecutable => "100755",
            .Link => "120000",
            .Commit => "160000",
        };
    }

    pub static fn fromOctalBytes(raw: []const u8) -> TreeEntryMode? {
        if (eqBytes(raw, "40000") or eqBytes(raw, "040000")) return TreeEntryMode.Tree;
        if (eqBytes(raw, "100644") or eqBytes(raw, "100664")) return TreeEntryMode.Blob;
        if (eqBytes(raw, "100755")) return TreeEntryMode.BlobExecutable;
        if (eqBytes(raw, "120000")) return TreeEntryMode.Link;
        if (eqBytes(raw, "160000")) return TreeEntryMode.Commit;
        return null;
    }

    pub fn isTree() -> bool {
        return _ == TreeEntryMode.Tree;
    }

    pub fn isBlob() -> bool {
        return _ == TreeEntryMode.Blob or _ == TreeEntryMode.BlobExecutable;
    }

    pub fn isExecutable() -> bool {
        return _ == TreeEntryMode.BlobExecutable;
    }

    pub fn isLink() -> bool {
        return _ == TreeEntryMode.Link;
    }

    pub fn isCommit() -> bool {
        return _ == TreeEntryMode.Commit;
    }

    pub fn objectKind() -> ObjectKind {
        return switch (_) {
            .Tree => ObjectKind.Tree,
            .Blob, .BlobExecutable, .Link => ObjectKind.Blob,
            .Commit => ObjectKind.Commit,
        };
    }
}

// ---------------------------------------------------------------------------
// Tree Entry & Streaming Binary Tree Iterator
// ---------------------------------------------------------------------------

pub struct TreeEntryRef {
    pub mode: TreeEntryMode,
    pub filename: []const u8,
    pub oid: ObjectId,

    pub fn isTree() -> bool {
        return _.mode.isTree();
    }

    pub fn isBlob() -> bool {
        return _.mode.isBlob();
    }

    pub fn isLink() -> bool {
        return _.mode.isLink();
    }

    pub fn isCommit() -> bool {
        return _.mode.isCommit();
    }
}

pub struct TreeEntry {
    pub mode: TreeEntryMode,
    pub filename: []u8,
    pub oid: ObjectId,
    pub repo: *const Repository,

    pub fn idHandle() -> Id {
        return Id.fromId(_.oid, _.repo);
    }

    pub fn object() -> ObjectResult {
        const res = findObjectDetached(_.repo, _.oid);
        if (res.err.isErr()) return ObjectResult.fail(res.err);
        const det = res.obj orelse return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "tree entry object not found"));
        return ObjectResult.ok(Object.fromDetached(det, _.repo));
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.filename);
        _.filename = emptyU8Slice();
    }
}

pub struct TreeIter {
    pub data: []const u8,
    pub pos: usize,
    pub hash_kind: HashKind,

    pub static fn init(data: []const u8, hash_kind: HashKind) -> TreeIter {
        return TreeIter{ data: data, pos: 0, hash_kind: hash_kind };
    }

    pub fn next(*_) -> TreeEntryRef? {
        if (_.pos >= _.data.len) return null;
        const hash_len: usize = if (_.hash_kind == HashKind.Sha256) 32 else 20;

        const sp = std.mem.indexOfScalarPos(u8, _.data, _.pos, ' ') orelse return null;
        const mode = TreeEntryMode.fromOctalBytes(_.data[_.pos..sp]) orelse return null;

        const nul = std.mem.indexOfScalarPos(u8, _.data, sp + 1, 0) orelse return null;
        const filename = _.data[sp + 1 .. nul];
        const oid_start = nul + 1;
        if (oid_start + hash_len > _.data.len) return null;

        const oid = ObjectId.tryFromBytes(_.data[oid_start .. oid_start + hash_len]) orelse return null;
        _.pos = oid_start + hash_len;
        return TreeEntryRef{
            mode: mode,
            filename: filename,
            oid: oid,
        };
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Git canonical tree entry comparison: directories compare as if suffixed with `'/'`.
pub fn compareTreeEntryNames(a_name: []const u8, a_is_tree: bool, b_name: []const u8, b_is_tree: bool) -> Ordering {
    const min_len = if (a_name.len < b_name.len) a_name.len else b_name.len;
    let i: usize = 0;
    while (i < min_len) : (i += 1) {
        if (a_name[i] < b_name[i]) return Ordering.Less;
        if (a_name[i] > b_name[i]) return Ordering.Greater;
    }
    if (a_name.len == b_name.len) return Ordering.Equal;
    const a_next: u8 = if (i < a_name.len) a_name[i] else if (a_is_tree) '/' else 0;
    const b_next: u8 = if (i < b_name.len) b_name[i] else if (b_is_tree) '/' else 0;
    if (a_next < b_next) return Ordering.Less;
    if (a_next > b_next) return Ordering.Greater;
    return Ordering.Equal;
}

/// Encode a slice of `TreeEntryRef` into canonical Git binary tree format (sorted).
pub fn encodeTreeBytes(allocator: std.mem.Allocator, entries: []const TreeEntryRef) -> ([]u8)? {
    let sorted = unsafe { allocator.alloc(TreeEntryRef, entries.len) } catch return null;
    defer { unsafe { allocator.free(sorted); } }
    if (entries.len > 0) {
        @memcpy(sorted, entries);
    }
    // Insertion sort (stable, minimal overhead, exact Git tree order)
    let i: usize = 1;
    while (i < sorted.len) : (i += 1) {
        const key = sorted[i];
        let j: usize = i;
        while (j > 0) {
            const prev = sorted[j - 1];
            if (compareTreeEntryNames(prev.filename, prev.isTree(), key.filename, key.isTree()) == Ordering.Greater) {
                sorted[j] = prev;
                j -= 1;
            } else {
                break;
            }
        }
        sorted[j] = key;
    }

    let buf = ByteBuf.empty();
    for (entry of sorted) {
        if (!buf.appendSlice(allocator, entry.mode.asOctalBytes())) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, ' ')) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, entry.filename)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, 0)) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, entry.oid.asBytes())) { buf.deinit(allocator); return null; }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// Tree Object Wrapper (mirroring `src/object/tree/mod.rs`)
// ---------------------------------------------------------------------------

pub struct Tree {
    pub id: ObjectId,
    pub data: []u8,
    pub repo: *const Repository,

    pub static fn init(id: ObjectId, data: []u8, repo: *const Repository) -> Tree {
        return Tree{ id: id, data: data, repo: repo };
    }

    pub fn iter() -> TreeIter {
        return TreeIter.init(_.data, _.repo.config.object_hash);
    }

    pub fn isEmpty() -> bool {
        return _.data.len == 0;
    }

    pub fn entryCount() -> usize {
        let it = _.iter();
        let count: usize = 0;
        while (it.next() != null) {
            count += 1;
        }
        return count;
    }

    pub fn findEntry(filename: []const u8) -> TreeEntryRef? {
        let it = _.iter();
        while (entry := it.next()) {
            if (eqBytes(entry.filename, filename)) return entry;
        }
        return null;
    }

    /// Resolve a slash-separated path like `"src/main.cp"` starting from this tree.
    pub fn lookupEntryByPath(rel_path: []const u8) -> ObjectTreeEntryRes1 {
        const trimmed = std.mem.trim(u8, rel_path, "/");
        if (trimmed.len == 0) {
            return .{ entry: null, err: GixError.make(GixErrorKind.InvalidInput, "empty tree lookup path") };
        }

        let cur_data = dupBytes(_.repo.allocator, _.data) orelse {
            return .{ entry: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        defer freeBytes(_.repo.allocator, cur_data);

        let pos: usize = 0;
        while (pos < trimmed.len) {
            const slash = std.mem.indexOfScalarPos(u8, trimmed, pos, '/');
            const part = if (s := slash) trimmed[pos..s] else trimmed[pos..];
            const is_last = slash == null;

            let it = TreeIter.init(cur_data, _.repo.config.object_hash);
            let matched: TreeEntryRef? = null;
            while (e := it.next()) {
                if (eqBytes(e.filename, part)) {
                    matched = e;
                    break;
                }
            }
            const found = matched orelse {
                return .{ entry: null, err: GixError.ok() };
            };

            if (is_last) {
                const name_copy = dupBytes(_.repo.allocator, found.filename) orelse {
                    return .{ entry: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
                };
                return .{
                    entry: TreeEntry{
                        mode: found.mode,
                        filename: name_copy,
                        oid: found.oid,
                        repo: _.repo,
                    },
                    err: GixError.ok(),
                };
            }

            if (!found.isTree()) {
                return .{ entry: null, err: GixError.ok() };
            }

            const next_res = findObjectDetached(_.repo, found.oid);
            if (next_res.err.isErr()) return .{ entry: null, err: next_res.err };
            const next_obj = next_res.obj orelse return .{ entry: null, err: GixError.make(GixErrorKind.NotFound, "subtree not found") };
            if (next_obj.kind != ObjectKind.Tree) {
                freeBytes(_.repo.allocator, next_obj.data);
                return .{ entry: null, err: GixError.make(GixErrorKind.ObjectKindMismatch, "expected tree object") };
            }
            freeBytes(_.repo.allocator, cur_data);
            cur_data = next_obj.data;
            if (s := slash) {
                pos = s + 1;
            } else {
                break;
            }
        }
        return .{ entry: null, err: GixError.ok() };
    }

    pub fn idHandle() -> Id {
        return Id.fromId(_.id, _.repo);
    }

    pub fn deinit(*_) {
        freeBytes(_.repo.allocator, _.data);
        _.data = emptyU8Slice();
    }
}

// ---------------------------------------------------------------------------
// Tree Traversal & Recorder (mirroring `src/object/tree/traverse.rs`)
// ---------------------------------------------------------------------------

pub enum TreeTraverseOrder {
    DepthFirst,
    BreadthFirst,
}

pub struct RecordedTreeEntry {
    pub path: []u8,
    pub mode: TreeEntryMode,
    pub oid: ObjectId,
}

pub struct TreeRecorder {
    pub records: GixList<RecordedTreeEntry>,
    pub include_trees: bool,

    pub static fn init(include_trees: bool) -> TreeRecorder {
        return TreeRecorder{
            records: GixList<RecordedTreeEntry>.empty(),
            include_trees: include_trees,
        };
    }

    pub fn len() -> usize {
        return _.records.len();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (r of _.records.slice()) {
            freeBytes(allocator, r.path);
        }
        _.records.deinit(allocator);
    }
}

fn traverseTreeRecursive(
    repo: *const Repository,
    tree_data: []const u8,
    prefix: []const u8,
    recorder: *TreeRecorder,
    depth: usize,
) -> GixError {
    if (depth > 256) return GixError.make(GixErrorKind.CycleDetected, "max tree traversal depth exceeded");
    const alloc = repo.allocator;
    let it = TreeIter.init(tree_data, repo.config.object_hash);
    while (entry := it.next()) {
        const full_path = if (prefix.len == 0)
            (dupBytes(alloc, entry.filename) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom"))
        else
            (gixJoinPath(alloc, prefix, entry.filename) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom"));

        if (entry.isTree()) {
            if (recorder.include_trees) {
                const path_copy = dupBytes(alloc, full_path) orelse {
                    unsafe { alloc.free(full_path); }
                    return GixError.make(GixErrorKind.OutOfMemory, "oom");
                };
                * = recorder.records.append(alloc, RecordedTreeEntry{
                    path: path_copy,
                    mode: entry.mode,
                    oid: entry.oid,
                });
            }
            const sub_res = findObjectDetached(repo, entry.oid);
            if (sub_res.err.isErr()) {
                unsafe { alloc.free(full_path); }
                return sub_res.err;
            }
            if (sub_obj := sub_res.obj) {
                const rec_err = traverseTreeRecursive(repo, sub_obj.data, full_path, recorder, depth + 1);
                freeBytes(alloc, sub_obj.data);
                if (rec_err.isErr()) {
                    unsafe { alloc.free(full_path); }
                    return rec_err;
                }
            }
            unsafe { alloc.free(full_path); }
        } else {
            if (!recorder.records.append(alloc, RecordedTreeEntry{
                path: full_path,
                mode: entry.mode,
                oid: entry.oid,
            })) {
                unsafe { alloc.free(full_path); }
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            }
        }
    }
    return GixError.ok();
}

pub fn traverseTree(tree: *const Tree, include_trees: bool) -> struct { recorder: TreeRecorder, err: GixError } {
    let rec = TreeRecorder.init(include_trees);
    const err = traverseTreeRecursive(tree.repo, tree.data, "", &rec, 0);
    return .{ recorder: rec, err: err };
}

// ---------------------------------------------------------------------------
// Hierarchical TreeEditor (mirroring `src/object/tree/editor.rs`)
// ---------------------------------------------------------------------------

pub struct FlatEditEntry {
    pub path: []u8,
    pub mode: TreeEntryMode,
    pub oid: ObjectId,
}

pub struct TreeEditor {
    pub repo: *Repository,
    pub entries: GixList<FlatEditEntry>,

    pub static fn empty(repo: *Repository) -> TreeEditor {
        return TreeEditor{
            repo: repo,
            entries: GixList<FlatEditEntry>.empty(),
        };
    }

    pub static fn fromTree(repo: *Repository, tree: *const Tree) -> struct { editor: TreeEditor, err: GixError } {
        let ed = TreeEditor.empty(repo);
        const trav = traverseTree(tree, false);
        if (trav.err.isErr()) {
            let rec = trav.recorder;
            rec.deinit(repo.allocator);
            return .{ editor: ed, err: trav.err };
        }
        let rec = trav.recorder;
        for (r of rec.records.slice()) {
            const pcopy = dupBytes(repo.allocator, r.path) orelse {
                rec.deinit(repo.allocator);
                return .{ editor: ed, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
            };
            * = ed.entries.append(repo.allocator, FlatEditEntry{
                path: pcopy,
                mode: r.mode,
                oid: r.oid,
            });
        }
        rec.deinit(repo.allocator);
        return .{ editor: ed, err: GixError.ok() };
    }

    pub fn upsert(*_, rel_path: []const u8, mode: TreeEntryMode, oid: ObjectId) -> GixError {
        const trimmed = std.mem.trim(u8, rel_path, "/");
        if (trimmed.len == 0) return GixError.make(GixErrorKind.InvalidInput, "empty path in TreeEditor.upsert");

        // Replace existing entry if present
        let i: usize = 0;
        while (i < _.entries.len_val) : (i += 1) {
            if (eqBytes(_.entries.ptr[i].path, trimmed)) {
                _.entries.ptr[i].mode = mode;
                _.entries.ptr[i].oid = oid;
                return GixError.ok();
            }
        }
        const pcopy = dupBytes(_.repo.allocator, trimmed) orelse {
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        };
        if (!_.entries.append(_.repo.allocator, FlatEditEntry{ path: pcopy, mode: mode, oid: oid })) {
            unsafe { _.repo.allocator.free(pcopy); }
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        }
        return GixError.ok();
    }

    pub fn remove(*_, rel_path: []const u8) -> bool {
        const trimmed = std.mem.trim(u8, rel_path, "/");
        let removed = false;
        let i: usize = 0;
        while (i < _.entries.len_val) {
            const p = _.entries.ptr[i].path;
            const exact = eqBytes(p, trimmed);
            const under_dir = p.len > trimmed.len and std.mem.startsWith(u8, p, trimmed) and p[trimmed.len] == '/';
            if (exact or under_dir) {
                freeBytes(_.repo.allocator, p);
                let j = i;
                while (j + 1 < _.entries.len_val) : (j += 1) {
                    _.entries.ptr[j] = _.entries.ptr[j + 1];
                }
                _.entries.len_val -= 1;
                removed = true;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    pub fn get(rel_path: []const u8) -> FlatEditEntry? {
        const trimmed = std.mem.trim(u8, rel_path, "/");
        for (e of _.entries.slice()) {
            if (eqBytes(e.path, trimmed)) return e;
        }
        return null;
    }

    /// Recursively build and write tree objects into the repository ODB, returning the root tree OID.
    pub fn write(*_) -> ObjectTreeIdRes2 {
        return writeSubtreeRecursive(_.repo, _.entries.slice(), "");
    }

    pub fn deinit(*_) {
        for (e of _.entries.slice()) {
            freeBytes(_.repo.allocator, e.path);
        }
        _.entries.deinit(_.repo.allocator);
    }
}

fn writeSubtreeRecursive(
    repo: *Repository,
    all_entries: []const FlatEditEntry,
    dir_prefix: []const u8,
) -> ObjectTreeIdRes2 {
    const alloc = repo.allocator;
    let direct = GixList<TreeEntryRef>.empty();
    defer direct.deinit(alloc);

    let subdirs = GixList<[]const u8>.empty();
    defer subdirs.deinit(alloc);

    for (e of all_entries) {
        let rest = e.path;
        if (dir_prefix.len > 0) {
            if (e.path.len <= dir_prefix.len + 1) continue;
            if (!std.mem.startsWith(u8, e.path, dir_prefix) or e.path[dir_prefix.len] != '/') continue;
            rest = e.path[dir_prefix.len + 1 ..];
        }
        if (slash := std.mem.indexOfScalar(u8, rest, '/')) {
            const sub_name = rest[0..slash];
            let seen = false;
            for (sd of subdirs.slice()) {
                if (eqBytes(sd, sub_name)) {
                    seen = true;
                    break;
                }
            }
            if (!seen) {
                * = subdirs.append(alloc, sub_name);
            }
        } else {
            * = direct.append(alloc, TreeEntryRef{
                mode: e.mode,
                filename: rest,
                oid: e.oid,
            });
        }
    }

    for (sd of subdirs.slice()) {
        const next_prefix = if (dir_prefix.len == 0)
            (dupBytes(alloc, sd) orelse return .{ id: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") })
        else
            (gixJoinPath(alloc, dir_prefix, sd) orelse return .{ id: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") });
        defer { unsafe { alloc.free(next_prefix); } }

        const sub_res = writeSubtreeRecursive(repo, all_entries, next_prefix);
        if (sub_res.err.isErr()) return sub_res;
        const sub_oid = sub_res.id orelse return .{ id: null, err: GixError.make(GixErrorKind.InternalError, "missing subtree id") };
        * = direct.append(alloc, TreeEntryRef{
            mode: TreeEntryMode.Tree,
            filename: sd,
            oid: sub_oid,
        });
    }

    const encoded = encodeTreeBytes(alloc, direct.slice()) orelse {
        return .{ id: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom encoding tree") };
    };
    defer { unsafe { alloc.free(encoded); } }
    return writeObjectToRepo(repo, ObjectKind.Tree, encoded);
}

// ---------------------------------------------------------------------------
// Tree Diff (mirroring `src/object/tree/diff/{mod,change,for_each}.rs`)
// ---------------------------------------------------------------------------

pub enum TreeDiffChangeKind {
    Addition,
    Deletion,
    Modification,
    Rewrite,
}

pub struct TreeDiffChange {
    pub kind: TreeDiffChangeKind,
    pub location: []u8,
    pub source_location: ([]u8)?,
    pub old_mode: TreeEntryMode?,
    pub new_mode: TreeEntryMode?,
    pub old_id: ObjectId?,
    pub new_id: ObjectId?,
    pub is_copy: bool,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.location);
        if (src := _.source_location) freeBytes(allocator, src);
    }
}

pub struct TreeDiffOptions {
    pub track_rewrites: bool,
    pub track_copies: bool,

    pub static fn default() -> TreeDiffOptions {
        return TreeDiffOptions{
            track_rewrites: true,
            track_copies: false,
        };
    }
}

pub struct TreeDiffResult {
    pub changes: GixList<TreeDiffChange>,
    pub err: GixError,

    pub fn len() -> usize {
        return _.changes.len();
    }

    pub fn isEmpty() -> bool {
        return _.changes.isEmpty();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (ch of _.changes.sliceMut()) {
            ch.deinit(allocator);
        }
        _.changes.deinit(allocator);
    }
}

/// Diff two trees (`lhs` -> `rhs`), producing additions, deletions, modifications, and optional exact-OID rewrites.
pub fn diffTrees(
    lhs: *const Tree,
    rhs: *const Tree,
    opts: TreeDiffOptions,
) -> TreeDiffResult {
    const alloc = lhs.repo.allocator;
    let out = GixList<TreeDiffChange>.empty();

    if (lhs.id.eql(rhs.id)) {
        return TreeDiffResult{ changes: out, err: GixError.ok() };
    }

    const lhs_trav = traverseTree(lhs, false);
    if (lhs_trav.err.isErr()) {
        let lr = lhs_trav.recorder;
        lr.deinit(alloc);
        return TreeDiffResult{ changes: out, err: lhs_trav.err };
    }
    let lhs_rec = lhs_trav.recorder;
    defer lhs_rec.deinit(alloc);

    const rhs_trav = traverseTree(rhs, false);
    if (rhs_trav.err.isErr()) {
        let rr = rhs_trav.recorder;
        rr.deinit(alloc);
        return TreeDiffResult{ changes: out, err: rhs_trav.err };
    }
    let rhs_rec = rhs_trav.recorder;
    defer rhs_rec.deinit(alloc);

    // Track deletions & modifications
    for (le of lhs_rec.records.slice()) {
        let found_rhs: RecordedTreeEntry? = null;
        for (re of rhs_rec.records.slice()) {
            if (eqBytes(le.path, re.path)) {
                found_rhs = re;
                break;
            }
        }
        if (re := found_rhs) {
            if (!le.oid.eql(re.oid) or le.mode != re.mode) {
                const loc = dupBytes(alloc, re.path) orelse continue;
                * = out.append(alloc, TreeDiffChange{
                    kind: TreeDiffChangeKind.Modification,
                    location: loc,
                    source_location: null,
                    old_mode: le.mode,
                    new_mode: re.mode,
                    old_id: le.oid,
                    new_id: re.oid,
                    is_copy: false,
                });
            }
        } else {
            const loc = dupBytes(alloc, le.path) orelse continue;
            * = out.append(alloc, TreeDiffChange{
                kind: TreeDiffChangeKind.Deletion,
                location: loc,
                source_location: null,
                old_mode: le.mode,
                new_mode: null,
                old_id: le.oid,
                new_id: null,
                is_copy: false,
            });
        }
    }

    // Track additions (or exact-OID renames if `opts.track_rewrites`)
    for (re of rhs_rec.records.slice()) {
        let existed = false;
        for (le of lhs_rec.records.slice()) {
            if (eqBytes(le.path, re.path)) {
                existed = true;
                break;
            }
        }
        if (existed) continue;

        let matched_del_idx: usize? = null;
        if (opts.track_rewrites) {
            let idx: usize = 0;
            while (idx < out.len_val) : (idx += 1) {
                const cand = out.ptr[idx];
                if (cand.kind == TreeDiffChangeKind.Deletion) {
                    if (oid := cand.old_id) {
                        if (oid.eql(re.oid)) {
                            matched_del_idx = idx;
                            break;
                        }
                    }
                }
            }
        }

        if (del_idx := matched_del_idx) {
            const old_loc = out.ptr[del_idx].location;
            const new_loc = dupBytes(alloc, re.path) orelse continue;
            out.ptr[del_idx].kind = TreeDiffChangeKind.Rewrite;
            out.ptr[del_idx].source_location = old_loc;
            out.ptr[del_idx].location = new_loc;
            out.ptr[del_idx].new_mode = re.mode;
            out.ptr[del_idx].new_id = re.oid;
            out.ptr[del_idx].is_copy = false;
        } else {
            const loc = dupBytes(alloc, re.path) orelse continue;
            * = out.append(alloc, TreeDiffChange{
                kind: TreeDiffChangeKind.Addition,
                location: loc,
                source_location: null,
                old_mode: null,
                new_mode: re.mode,
                old_id: null,
                new_id: re.oid,
                is_copy: false,
            });
        }
    }

    return TreeDiffResult{ changes: out, err: GixError.ok() };
}

// Named result structs for optional fields
pub struct ObjectTreeEntryRes1 {
    pub entry: TreeEntry?,
    pub err: GixError,
}

pub struct ObjectTreeIdRes2 {
    pub id: ObjectId?,
    pub err: GixError,
}
