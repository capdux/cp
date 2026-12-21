// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Repository status platform: HEAD-to-index diff, index-to-worktree comparison, rename tracking,
// untracked file discovery via dirwalk, submodule status, and `isDirty()` fast path.
// Ported from `src/status/{mod,platform,tree_index,index_worktree}.rs` and `src/status/iter/{mod,types}.rs`.

const std = @import("std");
import { ObjectId, Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    Progress,
    InterruptFlag,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    trimAsciiWhitespace,
} from "./types.cp";
import { lookupLastEntry } from "./config_cache.cp";
import { IndexFile, IndexEntry, repoReadIndex, repoWriteIndex } from "./index_ops.cp";
import { ObjectKind } from "./types.cp";
import { hashObjectBytes } from "./object_core.cp";
import { Tree, TreeEntryRef } from "./object_tree.cp";
import { repoHeadId } from "./repository_refs.cp";
import { repoFindCommit, repoFindTree } from "./repository_objects.cp";
import { Pathspec, repoPathspec } from "./pathspec.cp";
import {
    DirWalkOptions,
    DirEntry,
    DirEntryStatus,
    EmissionMode,
    repoDirwalkOptions,
    repoDirwalkIter,
} from "./dirwalk.cp";
import { SubmoduleIgnore } from "./submodule.cp";

// ---------------------------------------------------------------------------
// Configuration Enums & Rewrite Options
// ---------------------------------------------------------------------------

/// How to obtain a submodule's status during repository status queries.
pub enum StatusSubmoduleModeKind {
    AsConfigured,
    Given,
}

pub struct StatusSubmoduleMode {
    pub kind: StatusSubmoduleModeKind,
    pub ignore: SubmoduleIgnore,
    pub check_dirty: bool,

    pub static fn asConfigured(check_dirty: bool) -> StatusSubmoduleMode {
        return StatusSubmoduleMode{
            kind: StatusSubmoduleModeKind.AsConfigured,
            ignore: SubmoduleIgnore.None,
            check_dirty: check_dirty,
        };
    }

    pub static fn given(ignore: SubmoduleIgnore, check_dirty: bool) -> StatusSubmoduleMode {
        return StatusSubmoduleMode{
            kind: StatusSubmoduleModeKind.Given,
            ignore: ignore,
            check_dirty: check_dirty,
        };
    }

    pub static fn disabled() -> StatusSubmoduleMode {
        return StatusSubmoduleMode.given(SubmoduleIgnore.All, false);
    }

    pub static fn defaults() -> StatusSubmoduleMode {
        return StatusSubmoduleMode.asConfigured(false);
    }
}

/// How untracked files should be handled during `status`.
pub enum UntrackedFiles {
    None,
    Collapsed,
    Files,

    pub static fn parseConfig(raw: []const u8) -> UntrackedFiles? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "no") or eqIgnoreAsciiCase(s, "none")) return UntrackedFiles.None;
        if (eqIgnoreAsciiCase(s, "normal")) return UntrackedFiles.Collapsed;
        if (eqIgnoreAsciiCase(s, "all")) return UntrackedFiles.Files;
        return null;
    }
}

/// Sorting mode for emitted status items.
pub enum StatusSorting {
    ByPathCaseSensitive,
    ByPathCaseInsensitive,
}

/// Rename/copy tracking thresholds.
pub struct StatusRewriteConfig {
    /// Percentage similarity threshold (0..=100, default 50).
    pub percentage: u8,
    /// Maximum number of candidates to compare (0 = unlimited).
    pub limit: usize,
    /// Track copies as well as renames.
    pub track_copies: bool,
    /// Track empty files as rename candidates.
    pub track_empty: bool,

    pub static fn defaults() -> StatusRewriteConfig {
        return StatusRewriteConfig{
            percentage: 50,
            limit: 1000,
            track_copies: false,
            track_empty: false,
        };
    }
}

/// Rename tracking mode for HEAD-tree vs index comparisons.
pub enum TrackRenamesKind {
    AsConfigured,
    Given,
    Disabled,
}

pub struct TrackRenames {
    pub kind: TrackRenamesKind,
    pub rewrites: StatusRewriteConfig,

    pub static fn asConfigured() -> TrackRenames {
        return TrackRenames{ kind: TrackRenamesKind.AsConfigured, rewrites: StatusRewriteConfig.defaults() };
    }

    pub static fn given(cfg: StatusRewriteConfig) -> TrackRenames {
        return TrackRenames{ kind: TrackRenamesKind.Given, rewrites: cfg };
    }

    pub static fn disabled() -> TrackRenames {
        return TrackRenames{ kind: TrackRenamesKind.Disabled, rewrites: StatusRewriteConfig.defaults() };
    }
}

/// Options governing the index-to-worktree portion of `status`.
pub struct IndexWorktreeOptions {
    pub dirwalk_options: DirWalkOptions?,
    pub rewrites: StatusRewriteConfig?,
    pub sorting: StatusSorting?,
    pub thread_limit: usize?,
    pub check_stat: bool,
    pub ignore_case: bool,

    pub static fn defaults(dirwalk: DirWalkOptions?) -> IndexWorktreeOptions {
        return IndexWorktreeOptions{
            dirwalk_options: dirwalk,
            rewrites: null,
            sorting: null,
            thread_limit: null,
            check_stat: true,
            ignore_case: false,
        };
    }
}

// ---------------------------------------------------------------------------
// Status Change & Item Types
// ---------------------------------------------------------------------------

/// Nature of a modification between an index entry and its worktree file.
pub enum WorktreeModificationKind {
    /// File contents differ from the index blob.
    ContentModified,
    /// File type changed (e.g. regular file <-> symlink).
    TypeChanged,
    /// Tracked file is missing from the worktree.
    Removed,
    /// Executable bit changed on disk.
    ExecutableBitChanged,
    /// Submodule checkout is dirty or HEAD differs.
    SubmoduleDirty,
    /// Unmerged index entry (merge conflict stage > 0).
    Conflict,
}

/// Kind of index-to-worktree status item.
pub enum IndexWorktreeItemKind {
    Modification,
    DirectoryContents,
    Rewrite,
}

/// A single change between the index and the worktree (including untracked/ignored dirwalk items).
pub struct IndexWorktreeItem {
    pub kind: IndexWorktreeItemKind,
    pub rela_path: []u8,
    pub source_path: ([]u8)?,
    pub mod_kind: WorktreeModificationKind?,
    pub dir_status: DirEntryStatus?,
    pub index_id: ObjectId?,
    pub entry_index: usize?,
    pub similarity: u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.rela_path);
        _.rela_path = emptyU8Slice();
        if (sp := _.source_path) {
            freeBytes(allocator, sp);
            _.source_path = null;
        }
    }
}

/// Kind of change between `HEAD^{tree}` and the index.
pub enum TreeIndexChangeKind {
    Addition,
    Deletion,
    Modification,
    Rewrite,
}

/// A single staged change between `HEAD^{tree}` and the index.
pub struct TreeIndexChange {
    pub kind: TreeIndexChangeKind,
    pub location: []u8,
    pub source_location: ([]u8)?,
    pub prev_id: ObjectId?,
    pub new_id: ObjectId?,
    pub prev_mode: u32,
    pub new_mode: u32,
    pub similarity: u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.location);
        _.location = emptyU8Slice();
        if (sl := _.source_location) {
            freeBytes(allocator, sl);
            _.source_location = null;
        }
    }
}

/// Discriminator for [`StatusItem`].
pub enum StatusItemKind {
    IndexWorktree,
    TreeIndex,
}

/// Unified status item produced by [`StatusIter`].
pub struct StatusItem {
    pub kind: StatusItemKind,
    pub index_worktree: IndexWorktreeItem?,
    pub tree_index: TreeIndexChange?,

    pub static fn fromIndexWorktree(item: IndexWorktreeItem) -> StatusItem {
        return StatusItem{
            kind: StatusItemKind.IndexWorktree,
            index_worktree: item,
            tree_index: null,
        };
    }

    pub static fn fromTreeIndex(change: TreeIndexChange) -> StatusItem {
        return StatusItem{
            kind: StatusItemKind.TreeIndex,
            index_worktree: null,
            tree_index: change,
        };
    }

    /// Return the worktree-relative path of this status item.
    pub fn location() -> []const u8 {
        if (_.kind == StatusItemKind.IndexWorktree) {
            if (iw := _.index_worktree) return iw.rela_path;
        } else {
            if (ti := _.tree_index) return ti.location;
        }
        return "";
    }

    pub fn isIndexWorktree() -> bool {
        return _.kind == StatusItemKind.IndexWorktree;
    }

    pub fn isTreeIndex() -> bool {
        return _.kind == StatusItemKind.TreeIndex;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (_.index_worktree != null) {
            _.index_worktree.?.deinit(allocator);
            _.index_worktree = null;
        }
        if (_.tree_index != null) {
            _.tree_index.?.deinit(allocator);
            _.tree_index = null;
        }
    }
}

// ---------------------------------------------------------------------------
// Outcomes & Pending Index Stat Updates
// ---------------------------------------------------------------------------

/// Summary statistics for the index-to-worktree pass.
pub struct IndexWorktreeStats {
    pub checked_entries: usize,
    pub modified_entries: usize,
    pub untracked_entries: usize,
    pub ignored_entries: usize,
    pub conflict_entries: usize,

    pub static fn empty() -> IndexWorktreeStats {
        return IndexWorktreeStats{
            checked_entries: 0,
            modified_entries: 0,
            untracked_entries: 0,
            ignored_entries: 0,
            conflict_entries: 0,
        };
    }
}

/// Summary statistics for the tree-to-index pass.
pub struct TreeIndexOutcome {
    pub added: usize,
    pub deleted: usize,
    pub modified: usize,
    pub renamed: usize,

    pub static fn empty() -> TreeIndexOutcome {
        return TreeIndexOutcome{
            added: 0,
            deleted: 0,
            modified: 0,
            renamed: 0,
        };
    }

    pub fn totalChanges() -> usize {
        return _.added + _.deleted + _.modified + _.renamed;
    }
}

/// Deferred stat update to refresh the index cache after a status run.
pub struct PendingStatUpdate {
    pub entry_index: usize,
    pub new_size: u32,
    pub new_mtime_sec: u32,
}

/// Outcome of a completed status iteration.
pub struct StatusOutcome {
    pub index_worktree: IndexWorktreeStats,
    pub tree_index: TreeIndexOutcome?,
    pub pending_updates: GixList<PendingStatUpdate>,
    pub has_index: bool,

    pub static fn empty() -> StatusOutcome {
        return StatusOutcome{
            index_worktree: IndexWorktreeStats.empty(),
            tree_index: null,
            pending_updates: GixList<PendingStatUpdate>.empty(),
            has_index: false,
        };
    }

    pub fn hasChanges() -> bool {
        return _.pending_updates.len() > 0;
    }

    /// Apply any pending stat updates back to `repo`'s on-disk index file.
    pub fn writeChanges(*_, repo: *const Repository) -> GixError {
        if (_.pending_updates.len() == 0) return GixError.ok();
        const idx_res = repoReadIndex(repo);
        if (idx_res.err.isErr()) return idx_res.err;
        let idx = idx_res.index orelse return GixError.ok();
        defer idx.deinit(repo.allocator);

        for (upd of _.pending_updates.slice()) {
            if (upd.entry_index < idx.entries.len()) {
                idx.entries.ptr[upd.entry_index].file_size = upd.new_size;
                idx.entries.ptr[upd.entry_index].mtime_sec = upd.new_mtime_sec;
            }
        }
        _.pending_updates.deinit(repo.allocator);
        _.pending_updates = GixList<PendingStatUpdate>.empty();
        return repoWriteIndex(repo, &idx);
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.pending_updates.deinit(allocator);
    }
}

// ---------------------------------------------------------------------------
// Status Iterator
// ---------------------------------------------------------------------------

/// Iterator over [`StatusItem`] entries produced by [`StatusPlatform`].
pub struct StatusIter {
    pub items: GixList<StatusItem>,
    pub cursor: usize,
    pub out: StatusOutcome?,
    pub allocator: std.mem.Allocator,

    pub fn next(*_) -> StatusItem? {
        if (_.cursor >= _.items.len()) return null;
        const idx = _.cursor;
        _.cursor += 1;
        return _.items.ptr[idx];
    }

    pub fn remaining() -> usize {
        if (_.cursor >= _.items.len()) return 0;
        return _.items.len() - _.cursor;
    }

    pub fn len() -> usize {
        return _.items.len();
    }

    pub fn outcomeMut(*_) -> (*StatusOutcome)? {
        if (_.out != null) return &_.out.?;
        return null;
    }

    pub fn intoOutcome(*_) -> StatusOutcome? {
        const res = _.out;
        _.out = null;
        return res;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.len()) {
            _.items.ptr[i].deinit(_.allocator);
            i += 1;
        }
        _.items.deinit(_.allocator);
        if (_.out != null) {
            _.out.?.deinit(_.allocator);
            _.out = null;
        }
    }
}

pub struct StatusIterResult {
    pub iter: StatusIter?,
    pub err: GixError,

    pub static fn ok(it: StatusIter) -> StatusIterResult {
        return StatusIterResult{ iter: it, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> StatusIterResult {
        return StatusIterResult{ iter: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.iter != null;
    }
}

// ---------------------------------------------------------------------------
// Internal Tree Flattening & Comparison Helpers
// ---------------------------------------------------------------------------

struct FlatTreeEntry {
    pub path: []u8,
    pub oid: ObjectId,
    pub mode: u32,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.path);
        _.path = emptyU8Slice();
    }
}

fn joinRelPath(allocator: std.mem.Allocator, prefix: []const u8, name: []const u8) -> ([]u8)? {
    if (prefix.len == 0) return dupBytes(allocator, name);
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(allocator, prefix)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '/')) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, name)) { buf.deinit(allocator); return null; }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

fn flattenTreeRecursive(
    repo: *const Repository,
    tree_id: ObjectId,
    prefix: []const u8,
    out: *GixList<FlatTreeEntry>,
) -> GixError {
    const tres = repoFindTree(repo, tree_id);
    if (tres.err.isErr()) return tres.err;
    let tree = tres.tree orelse return GixError.ok();
    defer tree.deinit();

    let entries = tree.entries(repo.allocator);
    defer entries.deinit(repo.allocator);

    for (entry of entries.slice()) {
        const rel = joinRelPath(repo.allocator, prefix, entry.filename) orelse {
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        };
        if (entry.mode.isTree()) {
            const sub_err = flattenTreeRecursive(repo, entry.oid, rel, out);
            freeBytes(repo.allocator, rel);
            if (sub_err.isErr()) return sub_err;
        } else {
            * = out.append(repo.allocator, FlatTreeEntry{
                path: rel,
                oid: entry.oid,
                mode: entry.mode.rawMode(),
            });
        }
    }
    return GixError.ok();
}

fn findFlatEntry(entries: []const FlatTreeEntry, path: []const u8) -> usize? {
    let i: usize = 0;
    while (i < entries.len) {
        if (eqBytes(entries[i].path, path)) return i;
        i += 1;
    }
    return null;
}

fn computeTreeIndexChanges(
    repo: *const Repository,
    head_tree_id: ObjectId?,
    index: *const IndexFile,
    pathspec: *const Pathspec,
    out_items: *GixList<StatusItem>,
    out_stats: *TreeIndexOutcome,
) -> GixError {
    let flat = GixList<FlatTreeEntry>.empty();
    defer {
        let i: usize = 0;
        while (i < flat.len()) {
            flat.ptr[i].deinit(repo.allocator);
            i += 1;
        }
        flat.deinit(repo.allocator);
    }

    if (tid := head_tree_id) {
        const ferr = flattenTreeRecursive(repo, tid, "", &flat);
        if (ferr.isErr()) return ferr;
    }

    // Track which flat tree entries were seen in the index
    let seen = GixList<bool>.empty();
    defer seen.deinit(repo.allocator);
    let fi: usize = 0;
    while (fi < flat.len()) {
        * = seen.append(repo.allocator, false);
        fi += 1;
    }

    // Compare each stage-0 index entry against HEAD tree
    for (ie of index.entries.slice()) {
        if (ie.stage() != 0) continue;
        if (pathspec.patterns.len() > 0 and !pathspec.matches(ie.path, false)) continue;

        if (found_idx := findFlatEntry(flat.slice(), ie.path)) {
            seen.ptr[found_idx] = true;
            const te = flat.ptr[found_idx];
            if (!te.oid.eql(ie.id) or te.mode != ie.mode) {
                const loc = dupBytes(repo.allocator, ie.path) orelse continue;
                * = out_items.append(repo.allocator, StatusItem.fromTreeIndex(TreeIndexChange{
                    kind: TreeIndexChangeKind.Modification,
                    location: loc,
                    source_location: null,
                    prev_id: te.oid,
                    new_id: ie.id,
                    prev_mode: te.mode,
                    new_mode: ie.mode,
                    similarity: 0,
                }));
                out_stats.modified += 1;
            }
        } else {
            const loc = dupBytes(repo.allocator, ie.path) orelse continue;
            * = out_items.append(repo.allocator, StatusItem.fromTreeIndex(TreeIndexChange{
                kind: TreeIndexChangeKind.Addition,
                location: loc,
                source_location: null,
                prev_id: null,
                new_id: ie.id,
                prev_mode: 0,
                new_mode: ie.mode,
                similarity: 0,
            }));
            out_stats.added += 1;
        }
    }

    // Remaining unseen HEAD tree entries were deleted from the index
    fi = 0;
    while (fi < flat.len()) {
        if (!seen.ptr[fi]) {
            const te = flat.ptr[fi];
            if (pathspec.patterns.len() == 0 or pathspec.matches(te.path, false)) {
                if (loc := dupBytes(repo.allocator, te.path)) {
                    * = out_items.append(repo.allocator, StatusItem.fromTreeIndex(TreeIndexChange{
                        kind: TreeIndexChangeKind.Deletion,
                        location: loc,
                        source_location: null,
                        prev_id: te.oid,
                        new_id: null,
                        prev_mode: te.mode,
                        new_mode: 0,
                        similarity: 0,
                    }));
                    out_stats.deleted += 1;
                }
            }
        }
        fi += 1;
    }

    return GixError.ok();
}

fn checkWorktreeEntryModification(
    repo: *const Repository,
    workdir: []const u8,
    entry: *const IndexEntry,
    check_stat: bool,
) -> WorktreeModificationKind? {
    if (entry.stage.asU2() != 0) {
        return WorktreeModificationKind.Conflict;
    }
    if (entry.mode == 0o160000) {
        // Gitlink / submodule: skip detailed content check here
        return null;
    }

    const abs_path = gixJoinPath(repo.allocator, workdir, entry.path) orelse return null;
    defer freeBytes(repo.allocator, abs_path);

    let file = std.fs.openFileAbsolute(abs_path, .{}) catch {
        return WorktreeModificationKind.Removed;
    };
    defer file.close();

    const stat = file.stat() catch {
        return WorktreeModificationKind.Removed;
    };
    if (stat.kind != .file and entry.mode != 0o120000) {
        return WorktreeModificationKind.TypeChanged;
    }

    // Fast stat check: if size and mtime match index entry, treat as clean
    if (check_stat and entry.file_size != 0) {
        const disk_size: u32 = @truncate(stat.size);
        const mtime_ns = stat.mtime;
        const disk_mtime_sec: u32 = if (mtime_ns >= 0) @truncate(@as(u64, @intCast(@divTrunc(mtime_ns, 1_000_000_000)))) else 0;
        if (disk_size == entry.file_size and disk_mtime_sec == entry.mtime_sec) {
            return null;
        }
    }

    // Content hash comparison
    const content = file.readToEndAlloc(repo.allocator, 64 * 1024 * 1024) catch {
        return WorktreeModificationKind.ContentModified;
    };
    defer { unsafe { repo.allocator.free(content); } }

    const disk_oid = hashObjectBytes(repo.hash_kind, ObjectKind.Blob, content);
    if (!disk_oid.eql(entry.id)) {
        return WorktreeModificationKind.ContentModified;
    }
    return null;
}

fn comparePathOrder(a: []const u8, b: []const u8, case_insensitive: bool) -> i32 {
    const min_len = if (a.len < b.len) a.len else b.len;
    let i: usize = 0;
    while (i < min_len) {
        let ca = a[i];
        let cb = b[i];
        if (case_insensitive) {
            if (ca >= 'A' and ca <= 'Z') ca += 32;
            if (cb >= 'A' and cb <= 'Z') cb += 32;
        }
        if (ca < cb) return -1;
        if (ca > cb) return 1;
        i += 1;
    }
    if (a.len < b.len) return -1;
    if (a.len > b.len) return 1;
    return 0;
}

fn sortStatusItems(items: *GixList<StatusItem>, sorting: StatusSorting) {
    const n = items.len();
    if (n <= 1) return;
    const ci = sorting == StatusSorting.ByPathCaseInsensitive;
    // Insertion sort (stable, zero extra allocation)
    let i: usize = 1;
    while (i < n) {
        const key = items.ptr[i];
        const key_loc = key.location();
        let j = i;
        while (j > 0 and comparePathOrder(items.ptr[j - 1].location(), key_loc, ci) > 0) {
            items.ptr[j] = items.ptr[j - 1];
            j -= 1;
        }
        items.ptr[j] = key;
        i += 1;
    }
}

// ---------------------------------------------------------------------------
// Status Platform Builder (mirroring `src/status/platform.rs`)
// ---------------------------------------------------------------------------

/// Configurable builder for running repository status queries.
pub struct StatusPlatform {
    pub repo: *const Repository,
    pub progress: Progress,
    pub custom_index: IndexFile?,
    pub head_tree: ObjectId?,
    pub has_explicit_head_tree: bool,
    pub submodules: StatusSubmoduleMode,
    pub index_worktree_options: IndexWorktreeOptions,
    pub tree_index_renames: TrackRenames,
    pub interrupt: (*const InterruptFlag)?,

    pub static fn init(repo: *const Repository, progress: Progress) -> StatusPlatform {
        const dw = repoDirwalkOptions(repo);
        let plat = StatusPlatform{
            repo: repo,
            progress: progress,
            custom_index: null,
            head_tree: null,
            has_explicit_head_tree: false,
            submodules: StatusSubmoduleMode.defaults(),
            index_worktree_options: IndexWorktreeOptions.defaults(dw),
            tree_index_renames: TrackRenames.asConfigured(),
            interrupt: null,
        };
        if (raw := lookupLastEntry(&repo.config_entries, "status", null, "showuntrackedfiles")) {
            if (uf := UntrackedFiles.parseConfig(raw)) {
                plat = plat.untrackedFiles(uf);
            }
        } else {
            plat = plat.untrackedFiles(UntrackedFiles.Collapsed);
        }
        return plat;
    }

    pub fn untrackedFiles(mode: UntrackedFiles) -> StatusPlatform {
        let out = _.*;
        if (mode == UntrackedFiles.None) {
            out.index_worktree_options.dirwalk_options = null;
            return out;
        }
        if (dw := out.index_worktree_options.dirwalk_options) {
            const em = if (mode == UntrackedFiles.Collapsed) EmissionMode.CollapseDirectory else EmissionMode.Matching;
            out.index_worktree_options.dirwalk_options = dw.emitUntracked(em);
        }
        return out;
    }

    pub fn shouldInterrupt(flag: *const InterruptFlag) -> StatusPlatform {
        let out = _.*;
        out.interrupt = flag;
        return out;
    }

    pub fn indexWorktreeSubmodules(mode: StatusSubmoduleMode?) -> StatusPlatform {
        let out = _.*;
        out.submodules = mode orelse StatusSubmoduleMode.disabled();
        return out;
    }

    pub fn indexWorktreeRewrites(rewrites: StatusRewriteConfig?) -> StatusPlatform {
        let out = _.*;
        out.index_worktree_options.rewrites = rewrites;
        if (rewrites != null and out.index_worktree_options.sorting == null) {
            out.index_worktree_options.sorting = StatusSorting.ByPathCaseSensitive;
        }
        return out;
    }

    pub fn sorting(mode: StatusSorting?) -> StatusPlatform {
        let out = _.*;
        out.index_worktree_options.sorting = mode;
        return out;
    }

    pub fn headTree(tree_id: ObjectId) -> StatusPlatform {
        let out = _.*;
        out.head_tree = tree_id;
        out.has_explicit_head_tree = true;
        return out;
    }

    pub fn treeIndexTrackRenames(renames: TrackRenames) -> StatusPlatform {
        let out = _.*;
        out.tree_index_renames = renames;
        return out;
    }

    /// Execute both HEAD-tree-vs-index and index-vs-worktree status passes.
    pub fn intoIter(patterns: []const []const u8) -> StatusIterResult {
        return _.executeStatus(patterns, true);
    }

    /// Execute only the index-vs-worktree pass (skipping HEAD-tree-vs-index).
    pub fn intoIndexWorktreeIter(patterns: []const []const u8) -> StatusIterResult {
        return _.executeStatus(patterns, false);
    }

    fn executeStatus(patterns: []const []const u8, include_tree_index: bool) -> StatusIterResult {
        const workdir = _.repo.work_dir orelse return StatusIterResult.fail(
            GixError.make(GixErrorKind.BareRepository, "cannot compute status on a bare repository"),
        );

        const ps_res = repoPathspec(_.repo, patterns);
        if (ps_res.err.isErr()) return StatusIterResult.fail(ps_res.err);
        let ps = ps_res.ps;
        defer ps.deinit(_.repo.allocator);

        // Load index (or fall back to empty index for unborn repos)
        let loaded_index = IndexFile.empty(_.repo.hash_kind);
        let has_disk_index = false;
        const idx_res = repoReadIndex(_.repo);
        if (idx_res.err.isOk()) {
            if (disk_idx := idx_res.index) {
                loaded_index = disk_idx;
                has_disk_index = true;
            }
        }
        defer loaded_index.deinit(_.repo.allocator);

        let items = GixList<StatusItem>.empty();
        let outcome = StatusOutcome.empty();
        outcome.has_index = has_disk_index;

        // 1. Optional HEAD^{tree} -> index pass
        if (include_tree_index) {
            let head_tree_id: ObjectId? = _.head_tree;
            if (!_.has_explicit_head_tree) {
                const hid_res = repoHeadId(_.repo);
                if (hid_res.err.isOk()) {
                    if (hid := hid_res.id) {
                        const cres = repoFindCommit(_.repo, hid.id);
                        if (cres.err.isOk()) {
                            if (c := cres.commit) {
                                let cm = c;
                                head_tree_id = cm.treeId();
                                cm.deinit();
                            }
                        }
                    }
                }
            }
            let ti_stats = TreeIndexOutcome.empty();
            const ti_err = computeTreeIndexChanges(_.repo, head_tree_id, &loaded_index, &ps, &items, &ti_stats);
            if (ti_err.isErr()) {
                let i: usize = 0;
                while (i < items.len()) { items.ptr[i].deinit(_.repo.allocator); i += 1; }
                items.deinit(_.repo.allocator);
                outcome.deinit(_.repo.allocator);
                return StatusIterResult.fail(ti_err);
            }
            outcome.tree_index = ti_stats;
        }

        // 2. Index -> worktree pass
        let idx_i: usize = 0;
        while (idx_i < loaded_index.entries.len()) {
            if (flag := _.interrupt) {
                if (flag.isInterrupted()) break;
            }
            const entry = &loaded_index.entries.ptr[idx_i];
            if (ps.patterns.len() == 0 or ps.matches(entry.path, false)) {
                outcome.index_worktree.checked_entries += 1;
                if (mk := checkWorktreeEntryModification(_.repo, workdir, entry, _.index_worktree_options.check_stat)) {
                    if (dup := dupBytes(_.repo.allocator, entry.path)) {
                        * = items.append(_.repo.allocator, StatusItem.fromIndexWorktree(IndexWorktreeItem{
                            kind: IndexWorktreeItemKind.Modification,
                            rela_path: dup,
                            source_path: null,
                            mod_kind: mk,
                            dir_status: null,
                            index_id: entry.id,
                            entry_index: idx_i,
                            similarity: 0,
                        }));
                        if (mk == WorktreeModificationKind.Conflict) {
                            outcome.index_worktree.conflict_entries += 1;
                        } else {
                            outcome.index_worktree.modified_entries += 1;
                        }
                    }
                }
            }
            idx_i += 1;
        }

        // 3. Optional dirwalk for untracked / ignored files
        if (dw_opts := _.index_worktree_options.dirwalk_options) {
            const dw_res = repoDirwalkIter(_.repo, &loaded_index, patterns, _.interrupt, dw_opts);
            if (dw_res.err.isOk()) {
                if (dw_it := dw_res.iter) {
                    let it = dw_it;
                    while (dw_item := it.next()) {
                        if (dw_item.entry.status == DirEntryStatus.Tracked or dw_item.entry.status == DirEntryStatus.Pruned) {
                            continue;
                        }
                        if (dup := dupBytes(_.repo.allocator, dw_item.entry.rela_path)) {
                            * = items.append(_.repo.allocator, StatusItem.fromIndexWorktree(IndexWorktreeItem{
                                kind: IndexWorktreeItemKind.DirectoryContents,
                                rela_path: dup,
                                source_path: null,
                                mod_kind: null,
                                dir_status: dw_item.entry.status,
                                index_id: null,
                                entry_index: null,
                                similarity: 0,
                            }));
                            if (dw_item.entry.status.isIgnored()) {
                                outcome.index_worktree.ignored_entries += 1;
                            } else {
                                outcome.index_worktree.untracked_entries += 1;
                            }
                        }
                    }
                    it.deinit();
                }
            }
        }

        if (sort_mode := _.index_worktree_options.sorting) {
            sortStatusItems(&items, sort_mode);
        }

        return StatusIterResult.ok(StatusIter{
            items: items,
            cursor: 0,
            out: outcome,
            allocator: _.repo.allocator,
        });
    }
}

// ---------------------------------------------------------------------------
// Public Repository Status Entry Points
// ---------------------------------------------------------------------------

/// Create a [`StatusPlatform`] for `repo` with the given `progress` reporter.
pub fn repoStatus(repo: *const Repository, progress: Progress) -> StatusPlatform {
    return StatusPlatform.init(repo, progress);
}

/// Fast check returning `true` if `repo` has staged changes or modified/deleted tracked files.
/// Untracked files do NOT affect `repoIsDirty()` (matching `gix::Repository::is_dirty()`).
pub fn repoIsDirty(repo: *const Repository) -> RepoDirtyRes {
    let plat = repoStatus(repo, Progress.discard())
        .untrackedFiles(UntrackedFiles.None)
        .indexWorktreeRewrites(null)
        .indexWorktreeSubmodules(StatusSubmoduleMode.asConfigured(true));
    let empty_pats = GixList<[]const u8>.empty();
    const res = plat.intoIter(empty_pats.slice());
    if (res.err.isErr()) return RepoDirtyRes{ dirty: false, err: res.err };
    let it = res.iter orelse return RepoDirtyRes{ dirty: false, err: GixError.ok() };
    defer it.deinit();
    return RepoDirtyRes{ dirty: it.len() > 0, err: GixError.ok() };
}

pub struct RepoDirtyRes {
    pub dirty: bool,
    pub err: GixError,
}

// ---------------------------------------------------------------------------
// Extended Status Rename Detection, Summary & Porcelain Formatting
// (mirroring remaining sections of `src/status/{index_worktree,tree_index}.rs`)
// ---------------------------------------------------------------------------

/// High-level counts aggregated from a [`StatusIter`].
pub struct StatusSummary {
    pub staged_added: usize,
    pub staged_modified: usize,
    pub staged_deleted: usize,
    pub staged_renamed: usize,
    pub worktree_modified: usize,
    pub worktree_deleted: usize,
    pub worktree_type_changed: usize,
    pub untracked: usize,
    pub ignored: usize,
    pub conflicts: usize,

    pub static fn empty() -> StatusSummary {
        return StatusSummary{
            staged_added: 0,
            staged_modified: 0,
            staged_deleted: 0,
            staged_renamed: 0,
            worktree_modified: 0,
            worktree_deleted: 0,
            worktree_type_changed: 0,
            untracked: 0,
            ignored: 0,
            conflicts: 0,
        };
    }

    pub fn isClean() -> bool {
        return _.staged_added == 0 and
            _.staged_modified == 0 and
            _.staged_deleted == 0 and
            _.staged_renamed == 0 and
            _.worktree_modified == 0 and
            _.worktree_deleted == 0 and
            _.worktree_type_changed == 0 and
            _.conflicts == 0;
    }

    pub fn isCompletelyClean() -> bool {
        return _.isClean() and _.untracked == 0;
    }

    pub fn totalStaged() -> usize {
        return _.staged_added + _.staged_modified + _.staged_deleted + _.staged_renamed;
    }

    pub fn totalWorktree() -> usize {
        return _.worktree_modified + _.worktree_deleted + _.worktree_type_changed + _.conflicts;
    }
}

/// Summarize all items currently in `items` without consuming them.
pub fn summarizeStatusItems(items: []const StatusItem) -> StatusSummary {
    let sum = StatusSummary.empty();
    for (item of items) {
        if (item.kind == StatusItemKind.TreeIndex) {
            if (ti := item.tree_index) {
                switch (ti.kind) {
                    .Addition => { sum.staged_added += 1; },
                    .Deletion => { sum.staged_deleted += 1; },
                    .Modification => { sum.staged_modified += 1; },
                    .Rewrite => { sum.staged_renamed += 1; },
                }
            }
        } else {
            if (iw := item.index_worktree) {
                if (iw.kind == IndexWorktreeItemKind.Modification) {
                    if (mk := iw.mod_kind) {
                        switch (mk) {
                            .ContentModified, .ExecutableBitChanged, .SubmoduleDirty => { sum.worktree_modified += 1; },
                            .Removed => { sum.worktree_deleted += 1; },
                            .TypeChanged => { sum.worktree_type_changed += 1; },
                            .Conflict => { sum.conflicts += 1; },
                        }
                    }
                } else if (iw.kind == IndexWorktreeItemKind.DirectoryContents) {
                    if (ds := iw.dir_status) {
                        if (ds.isIgnored()) {
                            sum.ignored += 1;
                        } else if (ds == DirEntryStatus.Untracked) {
                            sum.untracked += 1;
                        }
                    }
                }
            }
        }
    }
    return sum;
}

/// Compute a fast byte-frequency similarity percentage (0..=100) between two blobs
/// (matching Git's histogram-based rename candidate pre-filter).
pub fn computeBlobSimilarityPercent(a: []const u8, b: []const u8) -> u8 {
    if (a.len == 0 and b.len == 0) return 100;
    if (a.len == 0 or b.len == 0) return 0;
    if (a.len == b.len and eqBytes(a, b)) return 100;

    let hist_a: [256]usize = [0; 256];
    let hist_b: [256]usize = [0; 256];
    let i: usize = 0;
    while (i < a.len) {
        hist_a[a[i]] += 1;
        i += 1;
    }
    i = 0;
    while (i < b.len) {
        hist_b[b[i]] += 1;
        i += 1;
    }

    let common: usize = 0;
    let c: usize = 0;
    while (c < 256) {
        common += if (hist_a[c] < hist_b[c]) hist_a[c] else hist_b[c];
        c += 1;
    }
    const max_len = if (a.len > b.len) a.len else b.len;
    const pct = (common * 100) / max_len;
    return if (pct > 100) 100 else @as(u8, @intCast(pct));
}

/// Pair exact-OID staged deletions with staged additions into `TreeIndexChangeKind.Rewrite` entries.
pub fn detectExactTreeIndexRenames(allocator: std.mem.Allocator, items: *GixList<StatusItem>) -> usize {
    let renamed_count: usize = 0;
    let i: usize = 0;
    while (i < items.len()) {
        const it_a = &items.ptr[i];
        if (it_a.kind != StatusItemKind.TreeIndex) { i += 1; continue; }
        const ti_a = it_a.tree_index orelse { i += 1; continue; };
        if (ti_a.kind != TreeIndexChangeKind.Deletion) { i += 1; continue; }
        const del_oid = ti_a.prev_id orelse { i += 1; continue; };

        // Look for an exact-OID Addition
        let j: usize = 0;
        let matched_j: usize? = null;
        while (j < items.len()) {
            const it_b = &items.ptr[j];
            if (it_b.kind == StatusItemKind.TreeIndex) {
                if (ti_b := it_b.tree_index) {
                    if (ti_b.kind == TreeIndexChangeKind.Addition) {
                        if (add_oid := ti_b.new_id) {
                            if (add_oid.eql(del_oid)) {
                                matched_j = j;
                                break;
                            }
                        }
                    }
                }
            }
            j += 1;
        }

        if (mj := matched_j) {
            // Upgrade the Addition entry into a Rewrite carrying the deleted source path
            const src_dup = dupBytes(allocator, ti_a.location);
            items.ptr[mj].tree_index.?.kind = TreeIndexChangeKind.Rewrite;
            items.ptr[mj].tree_index.?.source_location = src_dup;
            items.ptr[mj].tree_index.?.prev_id = del_oid;
            items.ptr[mj].tree_index.?.prev_mode = ti_a.prev_mode;
            items.ptr[mj].tree_index.?.similarity = 100;

            // Remove the consumed Deletion entry by shifting remaining elements
            items.ptr[i].deinit(allocator);
            let k = i;
            while (k + 1 < items.len()) {
                items.ptr[k] = items.ptr[k + 1];
                k += 1;
            }
            items.len_val -= 1;
            renamed_count += 1;
            continue;
        }
        i += 1;
    }
    return renamed_count;
}

/// Format a single [`StatusItem`] in Git porcelain v1 short format (`XY path`).
pub fn formatStatusItemPorcelainV1(allocator: std.mem.Allocator, item: *const StatusItem) -> ([]u8)? {
    let buf = ByteBuf.empty();
    let x: u8 = ' ';
    let y: u8 = ' ';

    if (item.kind == StatusItemKind.TreeIndex) {
        if (ti := item.tree_index) {
            x = switch (ti.kind) {
                .Addition => 'A',
                .Deletion => 'D',
                .Modification => 'M',
                .Rewrite => 'R',
            };
            * = buf.append(allocator, x);
            * = buf.append(allocator, y);
            * = buf.append(allocator, ' ');
            if (ti.kind == TreeIndexChangeKind.Rewrite) {
                if (src := ti.source_location) {
                    * = buf.appendSlice(allocator, src);
                    * = buf.appendSlice(allocator, " -> ");
                }
            }
            * = buf.appendSlice(allocator, ti.location);
        }
    } else if (iw := item.index_worktree) {
        if (iw.kind == IndexWorktreeItemKind.DirectoryContents) {
            if (ds := iw.dir_status) {
                if (ds.isIgnored()) {
                    * = buf.appendSlice(allocator, "!! ");
                } else {
                    * = buf.appendSlice(allocator, "?? ");
                }
            } else {
                * = buf.appendSlice(allocator, "?? ");
            }
            * = buf.appendSlice(allocator, iw.rela_path);
        } else if (mk := iw.mod_kind) {
            if (mk == WorktreeModificationKind.Conflict) {
                x = 'U';
                y = 'U';
            } else if (mk == WorktreeModificationKind.Removed) {
                y = 'D';
            } else if (mk == WorktreeModificationKind.TypeChanged) {
                y = 'T';
            } else {
                y = 'M';
            }
            * = buf.append(allocator, x);
            * = buf.append(allocator, y);
            * = buf.append(allocator, ' ');
            * = buf.appendSlice(allocator, iw.rela_path);
        }
    }

    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

/// Format all items in `items` as a newline-delimited Git porcelain v1 status report.
pub fn formatStatusPorcelainV1(allocator: std.mem.Allocator, items: []const StatusItem) -> ([]u8)? {
    let buf = ByteBuf.empty();
    for (item of items) {
        if (line := formatStatusItemPorcelainV1(allocator, &item)) {
            * = buf.appendSlice(allocator, line);
            * = buf.append(allocator, '\n');
            freeBytes(allocator, line);
        }
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}
