// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Line-level unified blob diff, 3-way tree merger, and file blame engine.
// Ported from `src/merge.rs`, `src/diff.rs`, `src/repository/{merge,diff,blame}.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
} from "./types.cp";
import {
    findObjectDetached,
    writeObjectToRepo,
} from "./object_core.cp";
import {
    Tree,
    TreeEntryMode,
    TreeEditor,
    RecordedTreeEntry,
    traverseTree,
} from "./object_tree.cp";
import { Commit } from "./commit.cp";
import {
    MergeResolutionKind,
    repoMergeBlobs,
    repoFindCommit,
} from "./repository_objects.cp";

// ---------------------------------------------------------------------------
// Line-Level Unified Diff (mirroring `src/diff.rs` & `src/repository/diff.rs`)
// ---------------------------------------------------------------------------

pub enum DiffLineKind {
    Context,
    Addition,
    Deletion,
}

pub struct DiffLine {
    pub kind: DiffLineKind,
    pub old_lineno: usize?,
    pub new_lineno: usize?,
    pub text: []const u8,
}

pub struct DiffStats {
    pub insertions: usize,
    pub deletions: usize,
    pub unchanged: usize,
}

pub struct BlobDiffOutcome {
    pub lines: GixList<DiffLine>,
    pub stats: DiffStats,

    pub static fn empty() -> BlobDiffOutcome {
        return BlobDiffOutcome{
            lines: GixList<DiffLine>.empty(),
            stats: DiffStats{ insertions: 0, deletions: 0, unchanged: 0 },
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.lines.deinit(allocator);
    }
}

pub fn splitIntoLines(allocator: std.mem.Allocator, data: []const u8) -> GixList<[]const u8> {
    let out = GixList<[]const u8>.empty();
    let pos: usize = 0;
    while (pos < data.len) {
        let end = pos;
        while (end < data.len and data[end] != '\n') {
            end += 1;
        }
        * = out.append(allocator, data[pos..end]);
        pos = if (end < data.len) end + 1 else data.len;
    }
    return out;
}

/// Compute a line-by-line diff between `old_bytes` and `new_bytes` using LCS dynamic programming
/// (with prefix/suffix trimming for speed).
pub fn diffBlobLines(
    allocator: std.mem.Allocator,
    old_bytes: []const u8,
    new_bytes: []const u8,
) -> BlobDiffOutcome {
    let out = BlobDiffOutcome.empty();
    let old_lines = splitIntoLines(allocator, old_bytes);
    defer old_lines.deinit(allocator);
    let new_lines = splitIntoLines(allocator, new_bytes);
    defer new_lines.deinit(allocator);

    const n = old_lines.len();
    const m = new_lines.len();

    // Trim common prefix
    let prefix: usize = 0;
    while (prefix < n and prefix < m and eqBytes(old_lines.ptr[prefix], new_lines.ptr[prefix])) : (prefix += 1) {
        * = out.lines.append(allocator, DiffLine{
            kind: DiffLineKind.Context,
            old_lineno: prefix + 1,
            new_lineno: prefix + 1,
            text: old_lines.ptr[prefix],
        });
        out.stats.unchanged += 1;
    }

    // Trim common suffix
    let suffix: usize = 0;
    while (suffix < (n - prefix) and suffix < (m - prefix) and
        eqBytes(old_lines.ptr[n - 1 - suffix], new_lines.ptr[m - 1 - suffix])) : (suffix += 1)
    {}

    const mid_n = n - prefix - suffix;
    const mid_m = m - prefix - suffix;

    // For bounded middle slices, compute exact LCS table; otherwise emit delete+add block
    if (mid_n > 0 and mid_m > 0 and mid_n * mid_m <= 250000) {
        const cols = mid_m + 1;
        let dp = unsafe { allocator.alloc(u32, (mid_n + 1) * cols) } catch {
            // Fallback on OOM
            let i: usize = 0;
            while (i < mid_n) : (i += 1) {
                * = out.lines.append(allocator, DiffLine{
                    kind: DiffLineKind.Deletion,
                    old_lineno: prefix + i + 1,
                    new_lineno: null,
                    text: old_lines.ptr[prefix + i],
                });
                out.stats.deletions += 1;
            }
            let j: usize = 0;
            while (j < mid_m) : (j += 1) {
                * = out.lines.append(allocator, DiffLine{
                    kind: DiffLineKind.Addition,
                    old_lineno: null,
                    new_lineno: prefix + j + 1,
                    text: new_lines.ptr[prefix + j],
                });
                out.stats.insertions += 1;
            }
            return out;
        };
        defer { unsafe { allocator.free(dp); } }
        @memset(dp, 0);

        let i: usize = mid_n;
        while (i > 0) {
            i -= 1;
            let j: usize = mid_m;
            while (j > 0) {
                j -= 1;
                if (eqBytes(old_lines.ptr[prefix + i], new_lines.ptr[prefix + j])) {
                    dp[i * cols + j] = dp[(i + 1) * cols + (j + 1)] + 1;
                } else {
                    const down = dp[(i + 1) * cols + j];
                    const right = dp[i * cols + (j + 1)];
                    dp[i * cols + j] = if (down >= right) down else right;
                }
            }
        }

        // Backtrack LCS
        let bi: usize = 0;
        let bj: usize = 0;
        while (bi < mid_n or bj < mid_m) {
            if (bi < mid_n and bj < mid_m and eqBytes(old_lines.ptr[prefix + bi], new_lines.ptr[prefix + bj])) {
                * = out.lines.append(allocator, DiffLine{
                    kind: DiffLineKind.Context,
                    old_lineno: prefix + bi + 1,
                    new_lineno: prefix + bj + 1,
                    text: old_lines.ptr[prefix + bi],
                });
                out.stats.unchanged += 1;
                bi += 1;
                bj += 1;
            } else if (bi < mid_n and (bj == mid_m or dp[(bi + 1) * cols + bj] >= dp[bi * cols + (bj + 1)])) {
                * = out.lines.append(allocator, DiffLine{
                    kind: DiffLineKind.Deletion,
                    old_lineno: prefix + bi + 1,
                    new_lineno: null,
                    text: old_lines.ptr[prefix + bi],
                });
                out.stats.deletions += 1;
                bi += 1;
            } else {
                * = out.lines.append(allocator, DiffLine{
                    kind: DiffLineKind.Addition,
                    old_lineno: null,
                    new_lineno: prefix + bj + 1,
                    text: new_lines.ptr[prefix + bj],
                });
                out.stats.insertions += 1;
                bj += 1;
            }
        }
    } else {
        let i: usize = 0;
        while (i < mid_n) : (i += 1) {
            * = out.lines.append(allocator, DiffLine{
                kind: DiffLineKind.Deletion,
                old_lineno: prefix + i + 1,
                new_lineno: null,
                text: old_lines.ptr[prefix + i],
            });
            out.stats.deletions += 1;
        }
        let j: usize = 0;
        while (j < mid_m) : (j += 1) {
            * = out.lines.append(allocator, DiffLine{
                kind: DiffLineKind.Addition,
                old_lineno: null,
                new_lineno: prefix + j + 1,
                text: new_lines.ptr[prefix + j],
            });
            out.stats.insertions += 1;
        }
    }

    // Append common suffix
    let s: usize = 0;
    while (s < suffix) : (s += 1) {
        const oi = n - suffix + s;
        const ni = m - suffix + s;
        * = out.lines.append(allocator, DiffLine{
            kind: DiffLineKind.Context,
            old_lineno: oi + 1,
            new_lineno: ni + 1,
            text: old_lines.ptr[oi],
        });
        out.stats.unchanged += 1;
    }

    return out;
}

/// Format a `BlobDiffOutcome` as a unified diff string (`--- a/<path>`, `+++ b/<path>`).
pub fn formatUnifiedDiff(
    allocator: std.mem.Allocator,
    old_label: []const u8,
    new_label: []const u8,
    diff: *const BlobDiffOutcome,
) -> ([]u8)? {
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(allocator, "--- ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, old_label)) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, "\n+++ ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, new_label)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }

    for (line of diff.lines.slice()) {
        const prefix_ch: u8 = switch (line.kind) {
            .Context => ' ',
            .Addition => '+',
            .Deletion => '-',
        };
        if (!buf.append(allocator, prefix_ch)) { buf.deinit(allocator); return null; }
        if (!buf.appendSlice(allocator, line.text)) { buf.deinit(allocator); return null; }
        if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

// ---------------------------------------------------------------------------
// 3-Way Tree Merge (mirroring `src/merge.rs` & `src/repository/merge.rs`)
// ---------------------------------------------------------------------------

pub enum TreeMergeConflictKind {
    BothModified,
    BothAdded,
    ModifyDelete,
    DeleteModify,
    ModeConflict,
}

pub struct TreeMergeConflict {
    pub path: []u8,
    pub kind: TreeMergeConflictKind,
    pub base_id: ObjectId?,
    pub ours_id: ObjectId?,
    pub theirs_id: ObjectId?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.path);
    }
}

pub struct MergeTreeOutcome {
    pub tree_id: ObjectId?,
    pub conflicts: GixList<TreeMergeConflict>,
    pub err: GixError,

    pub fn hasConflicts() -> bool {
        return !_.conflicts.isEmpty();
    }

    pub fn isClean() -> bool {
        return _.err.isOk() and _.conflicts.isEmpty() and _.tree_id != null;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (c of _.conflicts.sliceMut()) {
            c.deinit(allocator);
        }
        _.conflicts.deinit(allocator);
    }
}

fn findRecordedEntry(records: []const RecordedTreeEntry, path: []const u8) -> RecordedTreeEntry? {
    for (r of records) {
        if (eqBytes(r.path, path)) return r;
    }
    return null;
}

/// Perform a 3-way merge of `base`, `ours`, and `theirs` trees, writing the resulting merged tree into `repo`.
pub fn mergeTrees(
    repo: *Repository,
    base_tree: *const Tree,
    ours_tree: *const Tree,
    theirs_tree: *const Tree,
) -> MergeTreeOutcome {
    const alloc = repo.allocator;
    let conflicts = GixList<TreeMergeConflict>.empty();

    const base_t = traverseTree(base_tree, false);
    if (base_t.err.isErr()) {
        let br = base_t.recorder;
        br.deinit(alloc);
        return MergeTreeOutcome{ tree_id: null, conflicts: conflicts, err: base_t.err };
    }
    let base_rec = base_t.recorder;
    defer base_rec.deinit(alloc);

    const ours_t = traverseTree(ours_tree, false);
    if (ours_t.err.isErr()) {
        let or2 = ours_t.recorder;
        or2.deinit(alloc);
        return MergeTreeOutcome{ tree_id: null, conflicts: conflicts, err: ours_t.err };
    }
    let ours_rec = ours_t.recorder;
    defer ours_rec.deinit(alloc);

    const theirs_t = traverseTree(theirs_tree, false);
    if (theirs_t.err.isErr()) {
        let tr = theirs_t.recorder;
        tr.deinit(alloc);
        return MergeTreeOutcome{ tree_id: null, conflicts: conflicts, err: theirs_t.err };
    }
    let theirs_rec = theirs_t.recorder;
    defer theirs_rec.deinit(alloc);

    // Collect union of all paths
    let all_paths = GixList<[]const u8>.empty();
    defer all_paths.deinit(alloc);

    for (r of base_rec.records.slice()) {
        * = all_paths.append(alloc, r.path);
    }
    for (r of ours_rec.records.slice()) {
        let seen = false;
        for (p of all_paths.slice()) {
            if (eqBytes(p, r.path)) { seen = true; break; }
        }
        if (!seen) * = all_paths.append(alloc, r.path);
    }
    for (r of theirs_rec.records.slice()) {
        let seen = false;
        for (p of all_paths.slice()) {
            if (eqBytes(p, r.path)) { seen = true; break; }
        }
        if (!seen) * = all_paths.append(alloc, r.path);
    }

    let editor = TreeEditor.empty(repo);
    defer editor.deinit();

    for (path of all_paths.slice()) {
        const b = findRecordedEntry(base_rec.records.slice(), path);
        const o = findRecordedEntry(ours_rec.records.slice(), path);
        const t = findRecordedEntry(theirs_rec.records.slice(), path);

        // Case 1: Ours == Theirs (both deleted or both identical)
        if (o == null and t == null) continue;
        if (oe := o) {
            if (te := t) {
                if (oe.oid.eql(te.oid) and oe.mode == te.mode) {
                    * = editor.upsert(path, oe.mode, oe.oid);
                    continue;
                }
            }
        }

        // Case 2: Only Theirs changed (Ours == Base)
        if (be := b) {
            if (oe := o) {
                if (be.oid.eql(oe.oid) and be.mode == oe.mode) {
                    if (te := t) {
                        * = editor.upsert(path, te.mode, te.oid);
                    }
                    // else: Theirs deleted -> keep deleted
                    continue;
                }
            }
        } else if (o == null) {
            if (te := t) {
                * = editor.upsert(path, te.mode, te.oid);
            }
            continue;
        }

        // Case 3: Only Ours changed (Theirs == Base)
        if (be := b) {
            if (te := t) {
                if (be.oid.eql(te.oid) and be.mode == te.mode) {
                    if (oe := o) {
                        * = editor.upsert(path, oe.mode, oe.oid);
                    }
                    continue;
                }
            }
        } else if (t == null) {
            if (oe := o) {
                * = editor.upsert(path, oe.mode, oe.oid);
            }
            continue;
        }

        // Case 4: Both sides diverged -> attempt 3-way blob merge or record conflict
        if (oe := o) {
            if (te := t) {
                let base_bytes: []const u8 = "";
                let owned_base: ([]u8)? = null;
                defer if (ob := owned_base) freeBytes(alloc, ob);
                if (be := b) {
                    const bres = findObjectDetached(repo, be.oid);
                    if (bres.isOk()) {
                        if (bobj := bres.obj) {
                            owned_base = bobj.data;
                            base_bytes = bobj.data;
                        }
                    }
                }
                const ores = findObjectDetached(repo, oe.oid);
                const tres = findObjectDetached(repo, te.oid);
                if (ores.isOk() and tres.isOk()) {
                    const oobj = ores.obj orelse unreachable;
                    const tobj = tres.obj orelse unreachable;
                    defer freeBytes(alloc, oobj.data);
                    defer freeBytes(alloc, tobj.data);

                    if (mres := repoMergeBlobs(alloc, base_bytes, oobj.data, tobj.data, "ours", "theirs")) {
                        let m = mres;
                        defer m.deinit(alloc);
                        const written = writeObjectToRepo(repo, ObjectKind.Blob, m.content);
                        if (wid := written.id) {
                            * = editor.upsert(path, oe.mode, wid);
                        }
                        if (!m.isClean()) {
                            if (pdup := dupBytes(alloc, path)) {
                                * = conflicts.append(alloc, TreeMergeConflict{
                                    path: pdup,
                                    kind: if (b == null) TreeMergeConflictKind.BothAdded else TreeMergeConflictKind.BothModified,
                                    base_id: if (be := b) be.oid else null,
                                    ours_id: oe.oid,
                                    theirs_id: te.oid,
                                });
                            }
                        }
                        continue;
                    }
                }
            }
        }

        // Modify/Delete or Delete/Modify conflict
        if (oe := o) {
            * = editor.upsert(path, oe.mode, oe.oid);
            if (pdup := dupBytes(alloc, path)) {
                * = conflicts.append(alloc, TreeMergeConflict{
                    path: pdup,
                    kind: TreeMergeConflictKind.ModifyDelete,
                    base_id: if (be := b) be.oid else null,
                    ours_id: oe.oid,
                    theirs_id: null,
                });
            }
        } else if (te := t) {
            * = editor.upsert(path, te.mode, te.oid);
            if (pdup := dupBytes(alloc, path)) {
                * = conflicts.append(alloc, TreeMergeConflict{
                    path: pdup,
                    kind: TreeMergeConflictKind.DeleteModify,
                    base_id: if (be := b) be.oid else null,
                    ours_id: null,
                    theirs_id: te.oid,
                });
            }
        }
    }

    const wres = editor.write();
    if (wres.err.isErr()) {
        return MergeTreeOutcome{ tree_id: null, conflicts: conflicts, err: wres.err };
    }
    return MergeTreeOutcome{ tree_id: wres.id, conflicts: conflicts, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// File Blame Engine (mirroring `src/repository/blame.rs`)
// ---------------------------------------------------------------------------

pub struct BlameLine {
    pub lineno: usize,
    pub commit_id: ObjectId,
    pub content: []u8,
}

pub struct BlameOutcome {
    pub lines: GixList<BlameLine>,
    pub err: GixError,

    pub fn len() -> usize {
        return _.lines.len();
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (l of _.lines.slice()) {
            freeBytes(allocator, l.content);
        }
        _.lines.deinit(allocator);
    }
}

/// Attribute every line of `rel_path` at `suspect_commit_id` to the earliest first-parent commit that introduced it.
pub fn blameFileAtCommit(
    repo: *const Repository,
    suspect_commit_id: ObjectId,
    rel_path: []const u8,
) -> BlameOutcome {
    const alloc = repo.allocator;
    let out = GixList<BlameLine>.empty();

    // Load target blob at suspect commit
    const cres = repoFindCommit(repo, suspect_commit_id);
    if (cres.err.isErr()) return BlameOutcome{ lines: out, err: cres.err };
    let head_commit = cres.commit orelse return BlameOutcome{ lines: out, err: GixError.make(GixErrorKind.NotFound, "commit not found") };
    defer head_commit.deinit();

    const tres = head_commit.tree();
    if (tres.err.isErr()) return BlameOutcome{ lines: out, err: tres.err };
    let head_tree = tres.tree orelse return BlameOutcome{ lines: out, err: GixError.make(GixErrorKind.NotFound, "tree not found") };
    defer head_tree.deinit();

    const entry_res = head_tree.lookupEntryByPath(rel_path);
    if (entry_res.err.isErr()) return BlameOutcome{ lines: out, err: entry_res.err };
    let entry = entry_res.entry orelse {
        return BlameOutcome{ lines: out, err: GixError.withDetail(GixErrorKind.NotFound, "file not found in commit tree", rel_path) };
    };
    const blob_oid = entry.oid;
    entry.deinit();

    const bres = findObjectDetached(repo, blob_oid);
    if (bres.err.isErr()) return BlameOutcome{ lines: out, err: bres.err };
    const bobj = bres.obj orelse return BlameOutcome{ lines: out, err: GixError.make(GixErrorKind.NotFound, "blob not found") };
    defer freeBytes(alloc, bobj.data);

    let file_lines = splitIntoLines(alloc, bobj.data);
    defer file_lines.deinit(alloc);

    let idx: usize = 0;
    while (idx < file_lines.len_val) : (idx += 1) {
        const lcopy = dupBytes(alloc, file_lines.ptr[idx]) orelse continue;
        * = out.append(alloc, BlameLine{
            lineno: idx + 1,
            commit_id: suspect_commit_id,
            content: lcopy,
        });
    }

    // Walk first-parent chain to push attribution earlier whenever an identical line existed in parent
    let cur_parent = head_commit.firstParentId();
    let depth: usize = 0;
    while (cur_parent != null and depth < 512) : (depth += 1) {
        const pid = cur_parent orelse break;
        const pcres = repoFindCommit(repo, pid);
        if (pcres.err.isErr()) break;
        let pc = pcres.commit orelse break;
        const next_parent = pc.firstParentId();

        const ptres = pc.tree();
        pc.deinit();
        if (ptres.err.isErr()) {
            cur_parent = next_parent;
            continue;
        }
        let ptree = ptres.tree orelse {
            cur_parent = next_parent;
            continue;
        };
        const pentry_res = ptree.lookupEntryByPath(rel_path);
        ptree.deinit();
        if (pentry_res.err.isErr() or pentry_res.entry == null) {
            // File did not exist in parent -> stop attributing earlier
            break;
        }
        let pentry = pentry_res.entry orelse unreachable;
        const pblob_oid = pentry.oid;
        pentry.deinit();

        const pbres = findObjectDetached(repo, pblob_oid);
        if (pbres.isOk()) {
            if (pbobj := pbres.obj) {
                let plines = splitIntoLines(alloc, pbobj.data);
                let li: usize = 0;
                while (li < out.len_val) : (li += 1) {
                    for (pl of plines.slice()) {
                        if (eqBytes(out.ptr[li].content, pl)) {
                            out.ptr[li].commit_id = pid;
                            break;
                        }
                    }
                }
                plines.deinit(alloc);
                freeBytes(alloc, pbobj.data);
            }
        }
        cur_parent = next_parent;
    }

    return BlameOutcome{ lines: out, err: GixError.ok() };
}
