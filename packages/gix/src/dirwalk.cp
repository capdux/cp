// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Directory walk platform, options, entry classification, and iterator.
// Ported from `src/dirwalk/{mod,options,iter}.rs` and `src/repository/dirwalk.rs`.

const std = @import("std");
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    InterruptFlag,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    startsWith,
} from "./types.cp";
import { FsCapabilities } from "./config_cache.cp";
import { IndexFile } from "./index_ops.cp";
import { Pathspec, repoPathspec } from "./pathspec.cp";
import { ExcludesStack, repoExcludes } from "./repository_core.cp";

// ---------------------------------------------------------------------------
// Dirwalk Enums & Entry Types (mirroring `gix_dir::walk` and `gix_dir::entry`)
// ---------------------------------------------------------------------------

/// Controls how untracked or ignored directory entries are emitted.
pub enum EmissionMode {
    /// Emit individual matching entries without collapsing directories.
    Matching,
    /// Collapse directories when all contained entries share the same status.
    CollapseDirectory,
}

/// Controls how deletion-oriented directory walks treat precious vs expendable ignored files.
pub enum ForDeletionMode {
    /// Match only ignored directories/files that are safe to delete.
    IgnoredDirectoriesCanHideNestedRepositories,
    /// Find non-bare repositories inside ignored directories before deleting.
    FindNonBareRepositoriesInIgnoredDirectories,
    /// Find both bare and non-bare repositories inside ignored directories.
    FindRepositoriesInIgnoredDirectories,
}

/// Controls whether entries inside an about-to-be-collapsed directory are also emitted.
pub enum CollapsedEntriesEmissionMode {
    /// Emit all entries inside collapsed directories.
    All,
    /// Emit only entries whose status differs from the collapsed directory's status.
    OnStatusMismatch,
}

/// Filesystem kind of a walked directory entry.
pub enum DirEntryKind {
    File,
    Symlink,
    Directory,
    Repository,
    Untracked,
}

/// Classification status of a walked directory entry.
pub enum DirEntryStatus {
    /// Excluded by pathspec.
    Pruned,
    /// Tracked in the Git index.
    Tracked,
    /// Untracked in the worktree.
    Untracked,
    /// Ignored by `.gitignore` (expendable).
    IgnoredExpendable,
    /// Ignored by `.gitignore` (precious).
    IgnoredPrecious,

    pub fn isIgnored() -> bool {
        return _ == DirEntryStatus.IgnoredExpendable or _ == DirEntryStatus.IgnoredPrecious;
    }
}

/// A single entry discovered during a directory walk.
pub struct DirEntry {
    /// Worktree-relative path using `/` separators (owned).
    pub rela_path: []u8,
    /// Classification status of this entry.
    pub status: DirEntryStatus,
    /// Filesystem kind on disk (if known).
    pub disk_kind: DirEntryKind?,
    /// Kind recorded in the index (if tracked).
    pub index_kind: DirEntryKind?,
    /// Matching pathspec pattern index, if any.
    pub pathspec_match: usize?,

    pub fn clone(allocator: std.mem.Allocator) -> DirEntry? {
        const dup = dupBytes(allocator, _.rela_path) orelse return null;
        return DirEntry{
            rela_path: dup,
            status: _.status,
            disk_kind: _.disk_kind,
            index_kind: _.index_kind,
            pathspec_match: _.pathspec_match,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.rela_path);
        _.rela_path = emptyU8Slice();
    }
}

/// Low-level statistics and summary produced by a directory walk.
pub struct DirWalkStats {
    pub returned_entries: usize,
    pub read_dir_calls: usize,
    pub read_dir_errors: usize,
    pub interrupted: bool,

    pub static fn empty() -> DirWalkStats {
        return DirWalkStats{
            returned_entries: 0,
            read_dir_calls: 0,
            read_dir_errors: 0,
            interrupted: false,
        };
    }
}

// ---------------------------------------------------------------------------
// Options (mirroring `src/dirwalk/options.rs`)
// ---------------------------------------------------------------------------

/// Options for configuring [`repoDirwalk`] and [`repoDirwalkIter`].
/// Note that most emission flags start out disabled except `emit_untracked`.
pub struct DirWalkOptions {
    pub precompose_unicode: bool,
    pub ignore_case: bool,
    pub recurse_repositories: bool,
    pub emit_pruned: bool,
    pub emit_ignored: EmissionMode?,
    pub for_deletion: ForDeletionMode?,
    pub emit_tracked: bool,
    pub emit_untracked: EmissionMode,
    pub emit_empty_directories: bool,
    pub classify_untracked_bare_repositories: bool,
    pub emit_collapsed: CollapsedEntriesEmissionMode?,
    pub symlinks_to_directories_are_ignored_like_directories: bool,
    pub empty_patterns_match_prefix: bool,

    pub static fn fromFsCaps(caps: FsCapabilities) -> DirWalkOptions {
        return DirWalkOptions{
            precompose_unicode: caps.precompose_unicode,
            ignore_case: caps.ignore_case,
            recurse_repositories: false,
            emit_pruned: false,
            emit_ignored: null,
            for_deletion: null,
            emit_tracked: false,
            emit_untracked: EmissionMode.Matching,
            emit_empty_directories: false,
            classify_untracked_bare_repositories: false,
            emit_collapsed: null,
            symlinks_to_directories_are_ignored_like_directories: false,
            empty_patterns_match_prefix: false,
        };
    }

    pub static fn defaults() -> DirWalkOptions {
        return DirWalkOptions.fromFsCaps(FsCapabilities.defaultPosix());
    }

    static fn copyVal(v: DirWalkOptions) -> DirWalkOptions {
        return v;
    }

    pub fn emptyPatternsMatchPrefix(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.empty_patterns_match_prefix = toggle;
        return out;
    }

    pub fn setEmptyPatternsMatchPrefix(*_, toggle: bool) -> *DirWalkOptions {
        _.empty_patterns_match_prefix = toggle;
        return _;
    }

    pub fn recurseRepositories(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.recurse_repositories = toggle;
        return out;
    }

    pub fn setRecurseRepositories(*_, toggle: bool) -> *DirWalkOptions {
        _.recurse_repositories = toggle;
        return _;
    }

    pub fn emitPruned(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.emit_pruned = toggle;
        return out;
    }

    pub fn setEmitPruned(*_, toggle: bool) -> *DirWalkOptions {
        _.emit_pruned = toggle;
        return _;
    }

    pub fn emitIgnored(value: EmissionMode?) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.emit_ignored = value;
        return out;
    }

    pub fn setEmitIgnored(*_, value: EmissionMode?) -> *DirWalkOptions {
        _.emit_ignored = value;
        return _;
    }

    pub fn forDeletion(value: ForDeletionMode?) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.for_deletion = value;
        return out;
    }

    pub fn setForDeletion(*_, value: ForDeletionMode?) -> *DirWalkOptions {
        _.for_deletion = value;
        return _;
    }

    pub fn emitTracked(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.emit_tracked = toggle;
        return out;
    }

    pub fn setEmitTracked(*_, toggle: bool) -> *DirWalkOptions {
        _.emit_tracked = toggle;
        return _;
    }

    pub fn emitUntracked(mode: EmissionMode) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.emit_untracked = mode;
        return out;
    }

    pub fn setEmitUntracked(*_, mode: EmissionMode) -> *DirWalkOptions {
        _.emit_untracked = mode;
        return _;
    }

    pub fn emitEmptyDirectories(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.emit_empty_directories = toggle;
        return out;
    }

    pub fn setEmitEmptyDirectories(*_, toggle: bool) -> *DirWalkOptions {
        _.emit_empty_directories = toggle;
        return _;
    }

    pub fn classifyUntrackedBareRepositories(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.classify_untracked_bare_repositories = toggle;
        return out;
    }

    pub fn setClassifyUntrackedBareRepositories(*_, toggle: bool) -> *DirWalkOptions {
        _.classify_untracked_bare_repositories = toggle;
        return _;
    }

    pub fn emitCollapsed(value: CollapsedEntriesEmissionMode?) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.emit_collapsed = value;
        return out;
    }

    pub fn setEmitCollapsed(*_, value: CollapsedEntriesEmissionMode?) -> *DirWalkOptions {
        _.emit_collapsed = value;
        return _;
    }

    pub fn symlinksToDirectoriesAreIgnoredLikeDirectories(toggle: bool) -> DirWalkOptions {
        let out = DirWalkOptions.copyVal(_);
        out.symlinks_to_directories_are_ignored_like_directories = toggle;
        return out;
    }

    pub fn setSymlinksToDirectoriesAreIgnoredLikeDirectories(*_, toggle: bool) -> *DirWalkOptions {
        _.symlinks_to_directories_are_ignored_like_directories = toggle;
        return _;
    }
}

// ---------------------------------------------------------------------------
// Iterator & Outcome Types (mirroring `src/dirwalk/iter.rs`)
// ---------------------------------------------------------------------------

/// An entry emitted by [`DirWalkIter`].
pub struct DirWalkItem {
    pub entry: DirEntry,
    pub collapsed_directory_status: DirEntryStatus?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.entry.deinit(allocator);
    }
}

/// Outcome of a completed directory walk.
pub struct DirWalkOutcome {
    pub excludes: ExcludesStack,
    pub pathspec: Pathspec,
    pub traversal_root: []u8,
    pub stats: DirWalkStats,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.excludes.deinit(allocator);
        _.pathspec.deinit(allocator);
        freeBytes(allocator, _.traversal_root);
        _.traversal_root = emptyU8Slice();
    }
}

/// Serial iterator over directory walk items.
pub struct DirWalkIter {
    pub items: GixList<DirWalkItem>,
    pub cursor: usize,
    pub out: DirWalkOutcome?,
    pub allocator: std.mem.Allocator,

    pub fn next(*_) -> DirWalkItem? {
        if (_.cursor >= _.items.len()) return null;
        const idx = _.cursor;
        _.cursor += 1;
        return _.items.ptr[idx];
    }

    pub fn remaining() -> usize {
        if (_.cursor >= _.items.len()) return 0;
        return _.items.len() - _.cursor;
    }

    pub fn outcomeMut(*_) -> (*DirWalkOutcome)? {
        if (_.out != null) {
            return &_.out.?;
        }
        return null;
    }

    pub fn intoOutcome(*_) -> DirWalkOutcome? {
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

pub struct DirWalkResult {
    pub iter: DirWalkIter?,
    pub err: GixError,

    pub static fn ok(it: DirWalkIter) -> DirWalkResult {
        return DirWalkResult{ iter: it, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> DirWalkResult {
        return DirWalkResult{ iter: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.iter != null;
    }
}

// ---------------------------------------------------------------------------
// Internal Directory Traversal Helpers
// ---------------------------------------------------------------------------

fn isIndexTracked(index: *const IndexFile, rela_path: []const u8) -> bool {
    return index.entryByPath(rela_path) != null;
}

fn hasTrackedDescendant(index: *const IndexFile, dir_rela_path: []const u8) -> bool {
    for (entry of index.entries.slice()) {
        if (entry.path.len > dir_rela_path.len and
            startsWith(entry.path, dir_rela_path) and
            entry.path[dir_rela_path.len] == '/')
        {
            return true;
        }
    }
    return false;
}

fn pathExists(abs_path: []const u8) -> bool {
    let ok = true;
    std.fs.accessAbsolute(abs_path, .{}) catch { ok = false; };
    return ok;
}

fn isNestedGitRepository(allocator: std.mem.Allocator, abs_dir: []const u8, check_bare: bool) -> bool {
    const dot_git = gixJoinPath(allocator, abs_dir, ".git") orelse return false;
    defer freeBytes(allocator, dot_git);
    if (pathExists(dot_git)) return true;

    if (check_bare) {
        const head_path = gixJoinPath(allocator, abs_dir, "HEAD") orelse return false;
        defer freeBytes(allocator, head_path);
        const objects_path = gixJoinPath(allocator, abs_dir, "objects") orelse return false;
        defer freeBytes(allocator, objects_path);
        if (pathExists(head_path) and pathExists(objects_path)) return true;
    }
    return false;
}

fn mapStdEntryKind(kind: std.fs.Dir.Entry.Kind) -> DirEntryKind {
    return switch (kind) {
        .file => DirEntryKind.File,
        .sym_link => DirEntryKind.Symlink,
        .directory => DirEntryKind.Directory,
        else => DirEntryKind.Untracked,
    };
}

fn buildRelaPath(allocator: std.mem.Allocator, prefix: []const u8, name: []const u8) -> ([]u8)? {
    if (prefix.len == 0) return dupBytes(allocator, name);
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(allocator, prefix)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '/')) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, name)) { buf.deinit(allocator); return null; }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

fn walkDirectoryRecursive(
    allocator: std.mem.Allocator,
    workdir: []const u8,
    rela_prefix: []const u8,
    index: *const IndexFile,
    excludes: *const ExcludesStack,
    pathspec: *const Pathspec,
    options: DirWalkOptions,
    interrupt: (*const InterruptFlag)?,
    items: *GixList<DirWalkItem>,
    stats: *DirWalkStats,
) -> GixError {
    if (flag := interrupt) {
        if (flag.isInterrupted()) {
            stats.interrupted = true;
            return GixError.make(GixErrorKind.Interrupted, "directory walk interrupted");
        }
    }

    const abs_dir = if (rela_prefix.len == 0)
        (dupBytes(allocator, workdir) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom"))
    else
        (gixJoinPath(allocator, workdir, rela_prefix) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom"));
    defer freeBytes(allocator, abs_dir);

    let dir = std.fs.openDirAbsolute(abs_dir, .{ iterate: true }) catch {
        stats.read_dir_errors += 1;
        if (options.for_deletion != null) {
            return GixError.withDetail(GixErrorKind.Io, "failed to open directory during deletion walk", abs_dir);
        }
        return GixError.ok();
    };
    defer dir.close();
    stats.read_dir_calls += 1;

    let entry_count: usize = 0;
    let it = dir.iterate();
    while (true) {
        const next_opt = it.next() catch {
            stats.read_dir_errors += 1;
            if (options.for_deletion != null) {
                return GixError.withDetail(GixErrorKind.Io, "failed to iterate directory", abs_dir);
            }
            break;
        };
        const fs_entry = next_opt orelse break;

        if (eqBytes(fs_entry.name, ".git")) continue;
        entry_count += 1;

        const rela = buildRelaPath(allocator, rela_prefix, fs_entry.name) orelse continue;
        const disk_kind = mapStdEntryKind(fs_entry.kind);
        const is_dir = disk_kind == DirEntryKind.Directory;
        const is_symlink_dir = disk_kind == DirEntryKind.Symlink and
            options.symlinks_to_directories_are_ignored_like_directories;

        // Check pathspec inclusion.
        const ps_matched = if (pathspec.patterns.len() == 0) true else pathspec.matches(rela, is_dir);
        if (!ps_matched) {
            if (options.emit_pruned) {
                * = items.append(allocator, DirWalkItem{
                    entry: DirEntry{
                        rela_path: rela,
                        status: DirEntryStatus.Pruned,
                        disk_kind: disk_kind,
                        index_kind: null,
                        pathspec_match: null,
                    },
                    collapsed_directory_status: null,
                });
                stats.returned_entries += 1;
            } else {
                freeBytes(allocator, rela);
            }
            continue;
        }

        const tracked = isIndexTracked(index, rela);
        const ignored = !tracked and excludes.isIgnored(rela, is_dir or is_symlink_dir);

        if (is_dir) {
            const abs_sub = gixJoinPath(allocator, workdir, rela) orelse {
                freeBytes(allocator, rela);
                continue;
            };
            const is_nested = !options.recurse_repositories and
                isNestedGitRepository(allocator, abs_sub, options.classify_untracked_bare_repositories);
            freeBytes(allocator, abs_sub);

            if (is_nested) {
                const status = if (tracked) DirEntryStatus.Tracked else if (ignored) DirEntryStatus.IgnoredExpendable else DirEntryStatus.Untracked;
                const should_emit = (status == DirEntryStatus.Tracked and options.emit_tracked) or
                    (status == DirEntryStatus.Untracked) or
                    (status.isIgnored() and options.emit_ignored != null);
                if (should_emit) {
                    * = items.append(allocator, DirWalkItem{
                        entry: DirEntry{
                            rela_path: rela,
                            status: status,
                            disk_kind: DirEntryKind.Repository,
                            index_kind: if (tracked) DirEntryKind.Repository else null,
                            pathspec_match: null,
                        },
                        collapsed_directory_status: null,
                    });
                    stats.returned_entries += 1;
                } else {
                    freeBytes(allocator, rela);
                }
                continue;
            }

            const has_tracked = hasTrackedDescendant(index, rela);
            if (ignored and !has_tracked) {
                if (mode := options.emit_ignored) {
                    if (mode == EmissionMode.CollapseDirectory) {
                        * = items.append(allocator, DirWalkItem{
                            entry: DirEntry{
                                rela_path: rela,
                                status: DirEntryStatus.IgnoredExpendable,
                                disk_kind: DirEntryKind.Directory,
                                index_kind: null,
                                pathspec_match: null,
                            },
                            collapsed_directory_status: null,
                        });
                        stats.returned_entries += 1;
                        continue;
                    }
                } else {
                    freeBytes(allocator, rela);
                    continue;
                }
            }

            if (!has_tracked and !ignored and options.emit_untracked == EmissionMode.CollapseDirectory) {
                * = items.append(allocator, DirWalkItem{
                    entry: DirEntry{
                        rela_path: rela,
                        status: DirEntryStatus.Untracked,
                        disk_kind: DirEntryKind.Directory,
                        index_kind: null,
                        pathspec_match: null,
                    },
                    collapsed_directory_status: null,
                });
                stats.returned_entries += 1;
                continue;
            }

            const sub_err = walkDirectoryRecursive(
                allocator,
                workdir,
                rela,
                index,
                excludes,
                pathspec,
                options,
                interrupt,
                items,
                stats,
            );
            freeBytes(allocator, rela);
            if (sub_err.isErr()) return sub_err;
            continue;
        }

        // Leaf file / symlink classification
        if (tracked) {
            if (options.emit_tracked) {
                * = items.append(allocator, DirWalkItem{
                    entry: DirEntry{
                        rela_path: rela,
                        status: DirEntryStatus.Tracked,
                        disk_kind: disk_kind,
                        index_kind: disk_kind,
                        pathspec_match: null,
                    },
                    collapsed_directory_status: null,
                });
                stats.returned_entries += 1;
            } else {
                freeBytes(allocator, rela);
            }
        } else if (ignored) {
            if (options.emit_ignored != null) {
                * = items.append(allocator, DirWalkItem{
                    entry: DirEntry{
                        rela_path: rela,
                        status: DirEntryStatus.IgnoredExpendable,
                        disk_kind: disk_kind,
                        index_kind: null,
                        pathspec_match: null,
                    },
                    collapsed_directory_status: null,
                });
                stats.returned_entries += 1;
            } else {
                freeBytes(allocator, rela);
            }
        } else {
            * = items.append(allocator, DirWalkItem{
                entry: DirEntry{
                    rela_path: rela,
                    status: DirEntryStatus.Untracked,
                    disk_kind: disk_kind,
                    index_kind: null,
                    pathspec_match: null,
                },
                collapsed_directory_status: null,
            });
            stats.returned_entries += 1;
        }
    }

    if (entry_count == 0 and rela_prefix.len > 0 and options.emit_empty_directories) {
        if (dup := dupBytes(allocator, rela_prefix)) {
            * = items.append(allocator, DirWalkItem{
                entry: DirEntry{
                    rela_path: dup,
                    status: DirEntryStatus.Untracked,
                    disk_kind: DirEntryKind.Directory,
                    index_kind: null,
                    pathspec_match: null,
                },
                collapsed_directory_status: null,
            });
            stats.returned_entries += 1;
        }
    }

    return GixError.ok();
}

// ---------------------------------------------------------------------------
// Public Repository Entry Points
// ---------------------------------------------------------------------------

/// Create default [`DirWalkOptions`] derived from `repo`'s filesystem capabilities.
pub fn repoDirwalkOptions(repo: *const Repository) -> DirWalkOptions {
    return DirWalkOptions.fromFsCaps(repo.fs_caps);
}

/// Perform a directory walk over `repo`'s worktree using `index`, `patterns`, and `options`.
pub fn repoDirwalkIter(
    repo: *const Repository,
    index: *const IndexFile,
    patterns: []const []const u8,
    interrupt: (*const InterruptFlag)?,
    options: DirWalkOptions,
) -> DirWalkResult {
    const workdir = repo.work_dir orelse return DirWalkResult.fail(
        GixError.make(GixErrorKind.BareRepository, "cannot perform dirwalk on a bare repository"),
    );

    const ps_res = repoPathspec(repo, patterns);
    if (ps_res.err.isErr()) return DirWalkResult.fail(ps_res.err);
    let ps = ps_res.ps;

    let excludes = repoExcludes(repo);
    let items = GixList<DirWalkItem>.empty();
    let stats = DirWalkStats.empty();

    const walk_err = walkDirectoryRecursive(
        repo.allocator,
        workdir,
        "",
        index,
        &excludes,
        &ps,
        options,
        interrupt,
        &items,
        &stats,
    );
    if (walk_err.isErr()) {
        let i: usize = 0;
        while (i < items.len()) {
            items.ptr[i].deinit(repo.allocator);
            i += 1;
        }
        items.deinit(repo.allocator);
        excludes.deinit(repo.allocator);
        ps.deinit(repo.allocator);
        return DirWalkResult.fail(walk_err);
    }

    const root_dup = dupBytes(repo.allocator, workdir) orelse emptyU8Slice();
    const outcome = DirWalkOutcome{
        excludes: excludes,
        pathspec: ps,
        traversal_root: root_dup,
        stats: stats,
    };
    return DirWalkResult.ok(DirWalkIter{
        items: items,
        cursor: 0,
        out: outcome,
        allocator: repo.allocator,
    });
}
