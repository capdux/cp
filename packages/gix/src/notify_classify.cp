// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Path-only metadata, dependency, worktree, and coverage invalidation classifier (zero I/O).
// Ported from `src/notify/classify.rs` and `src/notify/worktrees.rs`.

const std = @import("std");
import {
    GixList,
    ByteBuf,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    fileNameOfPath,
} from "./types.cp";

// ---------------------------------------------------------------------------
// Shared Notify Classification Types
// ---------------------------------------------------------------------------

/// External repository dependency watched alongside `.git`.
pub enum DependencyKind {
    Configuration,
    Ignore,
    Attributes,
}

/// A watched external file or directory dependency.
pub struct WatchedDependency {
    pub path: []u8,
    pub kind: DependencyKind,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.path);
        _.path = emptyU8Slice();
    }
}

/// Normalized path layout of a repository monitored for filesystem changes.
pub struct NotifyLayout {
    pub git_dir: []u8,
    pub common_dir: []u8,
    pub index: []u8,
    pub worktree: ([]u8)?,
    pub dependencies: GixList<WatchedDependency>,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.git_dir);
        freeBytes(allocator, _.common_dir);
        freeBytes(allocator, _.index);
        if (wt := _.worktree) freeBytes(allocator, wt);
        let i: usize = 0;
        while (i < _.dependencies.len()) {
            _.dependencies.ptr[i].deinit(allocator);
            i += 1;
        }
        _.dependencies.deinit(allocator);
        _.git_dir = emptyU8Slice();
        _.common_dir = emptyU8Slice();
        _.index = emptyU8Slice();
        _.worktree = null;
    }
}

/// Granularity of worktree invalidation.
pub enum WorktreeScope {
    /// Only specific worktree paths changed.
    Paths,
    /// Full worktree rescan is needed (e.g. config/ignore/layout changed or overflow occurred).
    All,
}

/// Bit-flag style summary of repository subsystems invalidated by filesystem events.
pub struct NotifyChanges {
    pub configuration: bool,
    pub ignores: bool,
    pub attributes: bool,
    pub layout: bool,
    pub references: bool,
    pub operations: bool,
    pub index: bool,
    pub objects: bool,
    pub worktree_scope: WorktreeScope?,

    pub static fn empty() -> NotifyChanges {
        return NotifyChanges{
            configuration: false,
            ignores: false,
            attributes: false,
            layout: false,
            references: false,
            operations: false,
            index: false,
            objects: false,
            worktree_scope: null,
        };
    }

    pub static fn metadataAll() -> NotifyChanges {
        return NotifyChanges{
            configuration: true,
            ignores: true,
            attributes: true,
            layout: true,
            references: true,
            operations: true,
            index: true,
            objects: true,
            worktree_scope: WorktreeScope.All,
        };
    }

    pub fn isEmpty() -> bool {
        return !_.configuration and
            !_.ignores and
            !_.attributes and
            !_.layout and
            !_.references and
            !_.operations and
            !_.index and
            !_.objects and
            _.worktree_scope == null;
    }

    pub fn merge(*_, other: NotifyChanges) {
        _.configuration = _.configuration or other.configuration;
        _.ignores = _.ignores or other.ignores;
        _.attributes = _.attributes or other.attributes;
        _.layout = _.layout or other.layout;
        _.references = _.references or other.references;
        _.operations = _.operations or other.operations;
        _.index = _.index or other.index;
        _.objects = _.objects or other.objects;
        if (os := other.worktree_scope) {
            if (cur := _.worktree_scope) {
                if (cur == WorktreeScope.All or os == WorktreeScope.All) {
                    _.worktree_scope = WorktreeScope.All;
                }
            } else {
                _.worktree_scope = os;
            }
        }
    }
}

/// Ownership of metadata invalidations relative to the selected checkout.
pub enum MetadataScope {
    /// Selected checkout, including coarse common-metadata and foreign-worktree hints.
    SelectedOnly,
    /// Selected checkout and shared metadata in an all-worktree monitor.
    Primary,
    /// Additional checkout, excluding separately identifiable shared refs.
    Other,
}

/// Classification outcome pairing invalidated subsystems with a watch-inventory refresh hint.
pub struct ClassifyResult {
    pub changes: NotifyChanges,
    pub refresh_inventory: bool,
}

// ---------------------------------------------------------------------------
// Path Comparison & Prefix Helpers (case-sensitive / case-insensitive)
// ---------------------------------------------------------------------------

fn trimTrailingSlashes(p: []const u8) -> []const u8 {
    let end = p.len;
    while (end > 1 and p[end - 1] == '/') end -= 1;
    return p[0..end];
}

pub fn notifySamePath(a: []const u8, b: []const u8, ignore_case: bool) -> bool {
    const ta = trimTrailingSlashes(a);
    const tb = trimTrailingSlashes(b);
    return if (ignore_case) eqIgnoreAsciiCase(ta, tb) else eqBytes(ta, tb);
}

/// If `path` is equal to or strictly beneath `base`, return the relative suffix (empty slice if equal).
pub fn notifyStripPrefix(path: []const u8, base: []const u8, ignore_case: bool) -> ([]const u8)? {
    const tp = trimTrailingSlashes(path);
    const tb = trimTrailingSlashes(base);
    if (tp.len < tb.len) return null;
    const head = tp[0..tb.len];
    const matches = if (ignore_case) eqIgnoreAsciiCase(head, tb) else eqBytes(head, tb);
    if (!matches) return null;
    if (tp.len == tb.len) return tp[tp.len..];
    if (tp[tb.len] == '/') return tp[tb.len + 1 ..];
    if (tb.len == 1 and tb[0] == '/') return tp[1..];
    return null;
}

pub fn notifyIsBeneath(path: []const u8, base: []const u8, ignore_case: bool) -> bool {
    return notifyStripPrefix(path, base, ignore_case) != null;
}

fn pathComponentCount(rel: []const u8) -> usize {
    if (rel.len == 0) return 0;
    let count: usize = 0;
    let pos: usize = 0;
    while (pos < rel.len) {
        while (pos < rel.len and rel[pos] == '/') pos += 1;
        if (pos >= rel.len) break;
        count += 1;
        while (pos < rel.len and rel[pos] != '/') pos += 1;
    }
    return count;
}

fn nthComponent(rel: []const u8, target_idx: usize) -> ([]const u8)? {
    let idx: usize = 0;
    let pos: usize = 0;
    while (pos < rel.len) {
        while (pos < rel.len and rel[pos] == '/') pos += 1;
        if (pos >= rel.len) break;
        const start = pos;
        while (pos < rel.len and rel[pos] != '/') pos += 1;
        if (idx == target_idx) return rel[start..pos];
        idx += 1;
    }
    return null;
}

fn sameChildPath(path: []const u8, dir: []const u8, child: []const u8, ignore_case: bool) -> bool {
    const rel = notifyStripPrefix(path, dir, ignore_case) orelse return false;
    return if (ignore_case) eqIgnoreAsciiCase(rel, child) else eqBytes(rel, child);
}

fn beneathChildPath(path: []const u8, dir: []const u8, child: []const u8, ignore_case: bool) -> bool {
    const rel = notifyStripPrefix(path, dir, ignore_case) orelse return false;
    return notifyIsBeneath(rel, child, ignore_case);
}

// ---------------------------------------------------------------------------
// Worktree Private Metadata Classifier (mirroring `src/notify/worktrees.rs`)
// ---------------------------------------------------------------------------

/// Return `true` if `path` under `common_dir` belongs to main-worktree private state
/// (such as `HEAD`, `index`, `MERGE_HEAD`, `rebase-merge/`, `sequencer/`, `BISECT_*`).
pub fn isPrivateWorktreeMetadata(path: []const u8, common_dir: []const u8, ignore_case: bool) -> bool {
    const rel = notifyStripPrefix(path, common_dir, ignore_case) orelse return false;
    if (rel.len == 0) return false;
    const first = nthComponent(rel, 0) orelse return false;

    const private_dirs: [3][]const u8 = [
        "rebase-apply",
        "rebase-merge",
        "sequencer",
    ];
    for (d of private_dirs) {
        if (if (ignore_case) eqIgnoreAsciiCase(first, d) else eqBytes(first, d)) return true;
    }

    if (pathComponentCount(rel) == 1) {
        const private_files: [15][]const u8 = [
            "HEAD",
            "ORIG_HEAD",
            "FETCH_HEAD",
            "MERGE_HEAD",
            "REBASE_HEAD",
            "CHERRY_PICK_HEAD",
            "REVERT_HEAD",
            "AUTO_MERGE",
            "MERGE_MSG",
            "MERGE_MODE",
            "SQUASH_MSG",
            "BISECT_LOG",
            "BISECT_START",
            "index",
            "index.lock",
        ];
        for (f of private_files) {
            if (if (ignore_case) eqIgnoreAsciiCase(first, f) else eqBytes(first, f)) return true;
        }
        if (startsWith(first, "BISECT_")) return true;
    }
    return false;
}

// ---------------------------------------------------------------------------
// Dependency & Metadata Classifiers (mirroring `src/notify/classify.rs`)
// ---------------------------------------------------------------------------

/// Classify invalidations caused by changes to external dependencies or core git dir files.
pub fn classifyDependencies(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> ClassifyResult {
    let changes = NotifyChanges.empty();

    for (dep of layout.dependencies.slice()) {
        if (notifyIsBeneath(dep.path, path, ignore_case) or notifySamePath(dep.path, path, ignore_case)) {
            switch (dep.kind) {
                .Configuration => { changes.configuration = true; },
                .Ignore => { changes.ignores = true; },
                .Attributes => { changes.attributes = true; },
            }
        }
    }

    const dirs: [2][]const u8 = [layout.git_dir, layout.common_dir];
    for (dir of dirs) {
        if (notifyIsBeneath(dir, path, ignore_case)) {
            changes.layout = true;
        }
        if (sameChildPath(path, dir, "config", ignore_case) or
            sameChildPath(path, dir, "config.worktree", ignore_case) or
            sameChildPath(path, dir, "HEAD", ignore_case))
        {
            changes.configuration = true;
        }
        if (beneathChildPath(path, dir, "reftable", ignore_case)) {
            changes.configuration = true;
        }
        if (sameChildPath(path, dir, "commondir", ignore_case) or
            sameChildPath(path, dir, "gitdir", ignore_case))
        {
            changes.layout = true;
        }
    }

    if (wt := layout.worktree) {
        if (notifySamePath(path, wt, ignore_case) or sameChildPath(path, wt, ".git", ignore_case)) {
            changes.layout = true;
        }
    }

    const refresh = changes.configuration or changes.ignores or changes.layout;
    if (refresh) {
        changes.worktree_scope = WorktreeScope.All;
    }
    return ClassifyResult{ changes: changes, refresh_inventory: refresh };
}


fn isOperationFileName(name: []const u8, ignore_case: bool) -> bool {
    const op_files: [11][]const u8 = [
        "MERGE_HEAD",
        "REBASE_HEAD",
        "CHERRY_PICK_HEAD",
        "REVERT_HEAD",
        "AUTO_MERGE",
        "MERGE_MSG",
        "MERGE_MODE",
        "SQUASH_MSG",
        "BISECT_LOG",
        "BISECT_START",
        "BISECT_NAMES",
    ];
    for (f of op_files) {
        if (if (ignore_case) eqIgnoreAsciiCase(name, f) else eqBytes(name, f)) return true;
    }
    return startsWith(name, "BISECT_");
}

fn isReferenceFileName(name: []const u8, ignore_case: bool) -> bool {
    const ref_files: [4][]const u8 = [
        "HEAD",
        "ORIG_HEAD",
        "FETCH_HEAD",
        "packed-refs",
    ];
    for (f of ref_files) {
        if (if (ignore_case) eqIgnoreAsciiCase(name, f) else eqBytes(name, f)) return true;
    }
    return false;
}

/// Classify a filesystem path event under `.git` / `common_dir` with explicit worktree scope.
pub fn classifyMetadataScoped(
    path: []const u8,
    layout: *const NotifyLayout,
    ignore_case: bool,
    scope: MetadataScope,
) -> ClassifyResult {
    let changes = NotifyChanges.empty();
    let refresh = false;

    for (dep of layout.dependencies.slice()) {
        if (notifyIsBeneath(dep.path, path, ignore_case) or notifySamePath(dep.path, path, ignore_case)) {
            switch (dep.kind) {
                .Configuration => { changes.configuration = true; },
                .Ignore => { changes.ignores = true; },
                .Attributes => { changes.attributes = true; },
            }
            refresh = true;
        }
    }

    // Index files are classified separately as index invalidations
    if (notifySamePath(path, layout.index, ignore_case) or
        sameChildPath(path, layout.git_dir, "index.lock", ignore_case) or
        sameChildPath(path, layout.common_dir, "index", ignore_case) or
        sameChildPath(path, layout.common_dir, "index.lock", ignore_case))
    {
        if (notifySamePath(path, layout.index, ignore_case)) {
            changes.index = true;
        }
        return ClassifyResult{ changes: changes, refresh_inventory: refresh };
    }

    // Linked worktrees directory under `<common_dir>/worktrees/`
    if (rel_common := notifyStripPrefix(path, layout.common_dir, ignore_case)) {
        if (rel_wt := notifyStripPrefix(rel_common, "worktrees", ignore_case)) {
            const is_own_wt = notifyIsBeneath(path, layout.git_dir, ignore_case) and
                !notifySamePath(layout.git_dir, layout.common_dir, ignore_case);
            if (!is_own_wt) {
                if (scope == MetadataScope.Other) {
                    return ClassifyResult{ changes: changes, refresh_inventory: refresh };
                }
                const comp_count = pathComponentCount(rel_wt);
                if (comp_count <= 1) {
                    changes.layout = true;
                    changes.references = true;
                    refresh = true;
                } else if (comp_count == 2) {
                    if (c1 := nthComponent(rel_wt, 1)) {
                        if (eqBytes(c1, "HEAD") or eqBytes(c1, "gitdir")) {
                            changes.references = true;
                            changes.layout = true;
                        } else if (eqBytes(c1, "reftable")) {
                            changes.references = true;
                            changes.layout = true;
                            refresh = true;
                        }
                    }
                } else if (c1 := nthComponent(rel_wt, 1)) {
                    if (eqBytes(c1, "reftable")) {
                        changes.references = true;
                        changes.layout = true;
                    }
                }
                return ClassifyResult{ changes: changes, refresh_inventory: refresh };
            }
        }
    }

    // Inspect both `git_dir` and `common_dir`
    const dirs: [2][]const u8 = [layout.git_dir, layout.common_dir];
    let di: usize = 0;
    while (di < 2) {
        const dir = dirs[di];
        const is_git_dir = di == 0;
        const is_common_dir = di == 1;
        di += 1;

        if (beneathChildPath(path, dir, "reftable", ignore_case)) {
            if (is_git_dir or scope == MetadataScope.SelectedOnly) {
                changes.references = true;
                changes.operations = true;
                changes.configuration = true;
                refresh = true;
            } else if (scope == MetadataScope.Primary) {
                changes.references = true;
                if (sameChildPath(path, dir, "reftable", ignore_case)) {
                    refresh = true;
                }
            }
            continue;
        }

        if (scope != MetadataScope.SelectedOnly and is_common_dir) {
            const is_priv = isPrivateWorktreeMetadata(path, dir, ignore_case);
            const dirs_differ = !notifySamePath(layout.git_dir, layout.common_dir, ignore_case);
            if ((dirs_differ and is_priv) or (scope == MetadataScope.Other and !is_priv)) {
                continue;
            }
        }

        const rel = notifyStripPrefix(path, dir, ignore_case) orelse continue;
        const count = pathComponentCount(rel);
        if (count == 0) {
            changes.merge(NotifyChanges.metadataAll());
            refresh = true;
        } else if (notifyIsBeneath(rel, "refs", ignore_case)) {
            changes.references = true;
            if (count == 1) refresh = true;
        } else if (notifyIsBeneath(rel, "objects", ignore_case)) {
            changes.objects = true;
            if (count == 1) refresh = true;
        } else if (notifyIsBeneath(rel, "rebase-apply", ignore_case) or
            notifyIsBeneath(rel, "rebase-merge", ignore_case) or
            notifyIsBeneath(rel, "sequencer", ignore_case))
        {
            changes.operations = true;
            if (count == 1) refresh = true;
        } else if (notifyIsBeneath(rel, "info", ignore_case)) {
            if (count == 1) {
                changes.ignores = true;
                changes.attributes = true;
                refresh = true;
            } else if (c1 := nthComponent(rel, 1)) {
                if (if (ignore_case) eqIgnoreAsciiCase(c1, "exclude") else eqBytes(c1, "exclude")) {
                    changes.ignores = true;
                    changes.worktree_scope = WorktreeScope.All;
                } else if (if (ignore_case) eqIgnoreAsciiCase(c1, "attributes") else eqBytes(c1, "attributes")) {
                    changes.attributes = true;
                } else if (if (ignore_case) eqIgnoreAsciiCase(c1, "refs") else eqBytes(c1, "refs")) {
                    changes.references = true;
                }
            }
        } else if (count == 1) {
            if (if (ignore_case) eqIgnoreAsciiCase(rel, "config") or eqIgnoreAsciiCase(rel, "config.worktree")
                else eqBytes(rel, "config") or eqBytes(rel, "config.worktree"))
            {
                changes.configuration = true;
                refresh = true;
            } else if (if (ignore_case) eqIgnoreAsciiCase(rel, "commondir") or eqIgnoreAsciiCase(rel, "gitdir")
                else eqBytes(rel, "commondir") or eqBytes(rel, "gitdir"))
            {
                changes.layout = true;
                refresh = true;
            } else if (if (ignore_case) eqIgnoreAsciiCase(rel, "shallow") else eqBytes(rel, "shallow")) {
                changes.objects = true;
                changes.references = true;
            } else if (isReferenceFileName(rel, ignore_case)) {
                changes.references = true;
                if (if (ignore_case) eqIgnoreAsciiCase(rel, "HEAD") else eqBytes(rel, "HEAD")) {
                    changes.configuration = true;
                    refresh = true;
                }
            } else if (isOperationFileName(rel, ignore_case)) {
                changes.operations = true;
            }
        }
    }

    return ClassifyResult{ changes: changes, refresh_inventory: refresh };
}


/// Classify a metadata path event for the selected checkout (`MetadataScope.SelectedOnly`).
pub fn classifyMetadata(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> ClassifyResult {
    return classifyMetadataScoped(path, layout, ignore_case, MetadataScope.SelectedOnly);
}

/// Classify a worktree path event (detecting `.gitignore`, `.gitattributes`, `.gitmodules`, or regular worktree file changes).
pub fn classifyWorktreePath(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> ClassifyResult {
    let changes = NotifyChanges.empty();
    let refresh = false;

    const wt = layout.worktree orelse return ClassifyResult{ changes: changes, refresh_inventory: false };
    const rel = notifyStripPrefix(path, wt, ignore_case) orelse return ClassifyResult{ changes: changes, refresh_inventory: false };
    if (rel.len == 0) {
        changes.layout = true;
        changes.worktree_scope = WorktreeScope.All;
        return ClassifyResult{ changes: changes, refresh_inventory: true };
    }

    const base = fileNameOfPath(rel);
    if (if (ignore_case) eqIgnoreAsciiCase(base, ".gitignore") else eqBytes(base, ".gitignore")) {
        changes.ignores = true;
        changes.worktree_scope = WorktreeScope.All;
        refresh = true;
    } else if (if (ignore_case) eqIgnoreAsciiCase(base, ".gitattributes") else eqBytes(base, ".gitattributes")) {
        changes.attributes = true;
        changes.worktree_scope = WorktreeScope.All;
    } else if (if (ignore_case) eqIgnoreAsciiCase(base, ".gitmodules") else eqBytes(base, ".gitmodules")) {
        changes.configuration = true;
        changes.worktree_scope = WorktreeScope.Paths;
        refresh = true;
    } else if (if (ignore_case) eqIgnoreAsciiCase(base, ".git") else eqBytes(base, ".git")) {
        changes.layout = true;
        changes.worktree_scope = WorktreeScope.All;
        refresh = true;
    } else {
        changes.worktree_scope = WorktreeScope.Paths;
    }

    return ClassifyResult{ changes: changes, refresh_inventory: refresh };
}

// ---------------------------------------------------------------------------
// Extended Lockfile, Submodule, Worktree Overlay & Coverage Classification
// (mirroring remaining sections of `src/notify/classify.rs` & `worktrees.rs`)
// ---------------------------------------------------------------------------

/// Classification of a Git lockfile path under `.git/` or `<common_dir>/`.
pub enum LockfileKind {
    None,
    IndexLock,
    ConfigLock,
    PackedRefsLock,
    ShallowLock,
    RefLock,
    HeadLock,
    OtherLock,
}

/// Identify what kind of Git lockfile `path` represents, if any.
pub fn classifyLockfile(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> LockfileKind {
    const base = fileNameOfPath(path);
    const is_lock = if (ignore_case)
        (base.len > 5 and eqIgnoreAsciiCase(base[base.len - 5 ..], ".lock"))
    else
        endsWith(base, ".lock");
    if (!is_lock) return LockfileKind.None;

    if (sameChildPath(path, layout.git_dir, "index.lock", ignore_case) or
        sameChildPath(path, layout.common_dir, "index.lock", ignore_case))
    {
        return LockfileKind.IndexLock;
    }
    if (sameChildPath(path, layout.git_dir, "config.lock", ignore_case) or
        sameChildPath(path, layout.common_dir, "config.lock", ignore_case) or
        sameChildPath(path, layout.git_dir, "config.worktree.lock", ignore_case))
    {
        return LockfileKind.ConfigLock;
    }
    if (sameChildPath(path, layout.common_dir, "packed-refs.lock", ignore_case) or
        sameChildPath(path, layout.git_dir, "packed-refs.lock", ignore_case))
    {
        return LockfileKind.PackedRefsLock;
    }
    if (sameChildPath(path, layout.common_dir, "shallow.lock", ignore_case) or
        sameChildPath(path, layout.git_dir, "shallow.lock", ignore_case))
    {
        return LockfileKind.ShallowLock;
    }
    if (sameChildPath(path, layout.git_dir, "HEAD.lock", ignore_case) or
        sameChildPath(path, layout.common_dir, "HEAD.lock", ignore_case))
    {
        return LockfileKind.HeadLock;
    }
    if (beneathChildPath(path, layout.common_dir, "refs", ignore_case) or
        beneathChildPath(path, layout.git_dir, "refs", ignore_case))
    {
        return LockfileKind.RefLock;
    }
    return LockfileKind.OtherLock;
}

/// Classify whether a path inside `<common_dir>/refs/` is worktree-private
/// (`refs/bisect/*`, `refs/rewritten/*`, `refs/worktree/*`) vs shared across all worktrees.
pub fn isWorktreePrivateRefPath(path: []const u8, git_or_common_dir: []const u8, ignore_case: bool) -> bool {
    const rel = notifyStripPrefix(path, git_or_common_dir, ignore_case) orelse return false;
    const refs_rel = notifyStripPrefix(rel, "refs", ignore_case) orelse return false;
    const first = nthComponent(refs_rel, 0) orelse return false;
    const priv_ns: [3][]const u8 = ["bisect", "rewritten", "worktree"];
    for (ns of priv_ns) {
        if (if (ignore_case) eqIgnoreAsciiCase(first, ns) else eqBytes(first, ns)) return true;
    }
    return false;
}

/// Classify events inside `<git_dir>/modules/<name>/...` (submodule repositories).
pub fn classifySubmoduleMetadata(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> ClassifyResult {
    let changes = NotifyChanges.empty();
    let refresh = false;

    const dirs: [2][]const u8 = [layout.git_dir, layout.common_dir];
    for (dir of dirs) {
        const rel = notifyStripPrefix(path, dir, ignore_case) orelse continue;
        const mod_rel = notifyStripPrefix(rel, "modules", ignore_case) orelse continue;
        const comps = pathComponentCount(mod_rel);
        if (comps == 0) {
            changes.layout = true;
            changes.worktree_scope = WorktreeScope.All;
            refresh = true;
        } else {
            // A submodule's HEAD/refs/index/config changed; mark worktree dirty so submodule status refreshes
            changes.worktree_scope = WorktreeScope.All;
            if (comps <= 2) {
                changes.layout = true;
                refresh = true;
            }
        }
    }
    return ClassifyResult{ changes: changes, refresh_inventory: refresh };
}

/// Classify events inside `<git_dir>/logs/...` (reflogs).
pub fn classifyReflogPath(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> ClassifyResult {
    let changes = NotifyChanges.empty();
    const dirs: [2][]const u8 = [layout.git_dir, layout.common_dir];
    for (dir of dirs) {
        if (beneathChildPath(path, dir, "logs", ignore_case)) {
            changes.references = true;
            break;
        }
    }
    return ClassifyResult{ changes: changes, refresh_inventory: false };
}

/// Classify events inside `<common_dir>/hooks/` or `<git_dir>/hooks/`.
pub fn classifyHooksPath(path: []const u8, layout: *const NotifyLayout, ignore_case: bool) -> ClassifyResult {
    let changes = NotifyChanges.empty();
    const dirs: [2][]const u8 = [layout.git_dir, layout.common_dir];
    for (dir of dirs) {
        if (beneathChildPath(path, dir, "hooks", ignore_case)) {
            changes.configuration = true;
            break;
        }
    }
    return ClassifyResult{ changes: changes, refresh_inventory: false };
}

/// Worktree-specific event routing outcome for multi-worktree monitors.
pub enum WorktreeEventTarget {
    /// Event does not belong to this repository at all.
    Unrelated,
    /// Event affects shared repository metadata visible to all worktrees.
    SharedMetadata,
    /// Event affects the primary (selected) worktree or its private metadata.
    PrimaryWorktree,
    /// Event affects a specific linked worktree under `<common_dir>/worktrees/<id>`.
    LinkedWorktree,
}

/// Routed classification result indicating both affected subsystems and target worktree.
pub struct RoutedClassification {
    pub target: WorktreeEventTarget,
    pub linked_worktree_id: ([]const u8)?,
    pub result: ClassifyResult,
}

/// Route and classify an arbitrary filesystem `path` across metadata, dependencies, submodules, and worktree.
pub fn routeAndClassifyPath(
    path: []const u8,
    layout: *const NotifyLayout,
    ignore_case: bool,
    scope: MetadataScope,
) -> RoutedClassification {
    // 1. Check linked worktree admin directory `<common_dir>/worktrees/<id>/...`
    if (rel_common := notifyStripPrefix(path, layout.common_dir, ignore_case)) {
        if (rel_wt := notifyStripPrefix(rel_common, "worktrees", ignore_case)) {
            const wt_id = nthComponent(rel_wt, 0);
            const meta = classifyMetadataScoped(path, layout, ignore_case, scope);
            const is_own = notifyIsBeneath(path, layout.git_dir, ignore_case) and
                !notifySamePath(layout.git_dir, layout.common_dir, ignore_case);
            if (is_own) {
                return RoutedClassification{
                    target: WorktreeEventTarget.PrimaryWorktree,
                    linked_worktree_id: wt_id,
                    result: meta,
                };
            }
            return RoutedClassification{
                target: WorktreeEventTarget.LinkedWorktree,
                linked_worktree_id: wt_id,
                result: meta,
            };
        }
    }

    // 2. Check dependencies + metadata
    let combined = classifyDependencies(path, layout, ignore_case);
    const meta = classifyMetadataScoped(path, layout, ignore_case, scope);
    combined.changes.merge(meta.changes);
    combined.refresh_inventory = combined.refresh_inventory or meta.refresh_inventory;

    const sm = classifySubmoduleMetadata(path, layout, ignore_case);
    combined.changes.merge(sm.changes);
    combined.refresh_inventory = combined.refresh_inventory or sm.refresh_inventory;

    const rl = classifyReflogPath(path, layout, ignore_case);
    combined.changes.merge(rl.changes);

    if (notifyIsBeneath(path, layout.git_dir, ignore_case) or notifyIsBeneath(path, layout.common_dir, ignore_case)) {
        const is_priv = isPrivateWorktreeMetadata(path, layout.common_dir, ignore_case) or
            isWorktreePrivateRefPath(path, layout.common_dir, ignore_case);
        const tgt = if (is_priv or !notifySamePath(layout.git_dir, layout.common_dir, ignore_case))
            WorktreeEventTarget.PrimaryWorktree
        else
            WorktreeEventTarget.SharedMetadata;
        return RoutedClassification{
            target: tgt,
            linked_worktree_id: null,
            result: combined,
        };
    }

    // 3. Check worktree checkout files
    if (wt := layout.worktree) {
        if (notifyIsBeneath(path, wt, ignore_case)) {
            const wt_res = classifyWorktreePath(path, layout, ignore_case);
            combined.changes.merge(wt_res.changes);
            combined.refresh_inventory = combined.refresh_inventory or wt_res.refresh_inventory;
            return RoutedClassification{
                target: WorktreeEventTarget.PrimaryWorktree,
                linked_worktree_id: null,
                result: combined,
            };
        }
    }

    if (!combined.changes.isEmpty()) {
        return RoutedClassification{
            target: WorktreeEventTarget.SharedMetadata,
            linked_worktree_id: null,
            result: combined,
        };
    }

    return RoutedClassification{
        target: WorktreeEventTarget.Unrelated,
        linked_worktree_id: null,
        result: combined,
    };
}

/// Count how many distinct subsystem flags are set in `changes`.
pub fn countAffectedSubsystems(changes: *const NotifyChanges) -> usize {
    let n: usize = 0;
    if (changes.configuration) n += 1;
    if (changes.ignores) n += 1;
    if (changes.attributes) n += 1;
    if (changes.layout) n += 1;
    if (changes.references) n += 1;
    if (changes.operations) n += 1;
    if (changes.index) n += 1;
    if (changes.objects) n += 1;
    if (changes.worktree_scope != null) n += 1;
    return n;
}

/// Return true if `changes` requires reloading repository configuration or layout metadata.
pub fn requiresRepositoryReload(changes: *const NotifyChanges) -> bool {
    return changes.configuration or changes.layout;
}

/// Return true if `changes` invalidates cached `git status` results.
pub fn invalidatesStatus(changes: *const NotifyChanges) -> bool {
    return changes.index or
        changes.ignores or
        changes.attributes or
        changes.references or
        changes.operations or
        changes.worktree_scope != null;
}

/// Format a compact comma-separated diagnostic summary of invalidated subsystems in `changes`.
pub fn formatChangesSummary(allocator: std.mem.Allocator, changes: *const NotifyChanges) -> ([]u8)? {
    let buf = ByteBuf.empty();
    let first = true;
    const labels: [8][]const u8 = [
        "config",
        "ignores",
        "attributes",
        "layout",
        "refs",
        "operations",
        "index",
        "objects",
    ];
    const flags: [8]bool = [
        changes.configuration,
        changes.ignores,
        changes.attributes,
        changes.layout,
        changes.references,
        changes.operations,
        changes.index,
        changes.objects,
    ];
    let i: usize = 0;
    while (i < 8) {
        if (flags[i]) {
            if (!first) * = buf.appendSlice(allocator, ",");
            * = buf.appendSlice(allocator, labels[i]);
            first = false;
        }
        i += 1;
    }
    if (ws := changes.worktree_scope) {
        if (!first) * = buf.appendSlice(allocator, ",");
        * = buf.appendSlice(allocator, if (ws == WorktreeScope.All) "worktree(all)" else "worktree(paths)");
        first = false;
    }
    if (first) {
        * = buf.appendSlice(allocator, "none");
    }
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    return out;
}

/// Coverage matcher verifying whether a normalized path falls within a [`NotifyLayout`]'s watched roots.
pub struct CoverageMatcher {
    pub layout: *const NotifyLayout,
    pub watch_worktree: bool,
    pub ignore_case: bool,

    pub static fn init(layout: *const NotifyLayout, watch_worktree: bool, ignore_case: bool) -> CoverageMatcher {
        return CoverageMatcher{
            layout: layout,
            watch_worktree: watch_worktree,
            ignore_case: ignore_case,
        };
    }

    pub fn isCovered(path: []const u8) -> bool {
        if (notifyIsBeneath(path, _.layout.git_dir, _.ignore_case)) return true;
        if (notifyIsBeneath(path, _.layout.common_dir, _.ignore_case)) return true;
        if (_.watch_worktree) {
            if (wt := _.layout.worktree) {
                if (notifyIsBeneath(path, wt, _.ignore_case)) return true;
            }
        }
        for (dep of _.layout.dependencies.slice()) {
            if (notifySamePath(path, dep.path, _.ignore_case) or notifyIsBeneath(path, dep.path, _.ignore_case)) {
                return true;
            }
        }
        return false;
    }

    pub fn isTemporaryNoise(path: []const u8) -> bool {
        const lk = classifyLockfile(path, _.layout, _.ignore_case);
        return lk == LockfileKind.IndexLock or lk == LockfileKind.OtherLock;
    }
}
