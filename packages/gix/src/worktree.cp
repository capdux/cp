// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Worktree management: Worktree handle, linked worktree Proxy, locking, listing,
// adding, removing, pruning, and tree checkout to working directory.
// Ported from `src/worktree/{mod,proxy,add,remove,checkout}.rs` and `src/repository/worktree.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    ObjectKind,
    Progress,
    InterruptFlag,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    gixJoinPath3,
    parentDirPath,
    fileNameOfPath,
    isAbsPath,
    eqBytes,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import { OpenOptions, openRepositoryWithOptions } from "./open.cp";
import { IndexFile, IndexEntry, repoReadIndex, repoWriteIndex } from "./index_ops.cp";
import { Tree } from "./object_tree.cp";
import { repoFindTree, repoFindBlob } from "./repository_objects.cp";
import { ExcludesStack, repoExcludes } from "./repository_core.cp";
import { Pathspec, repoPathspec } from "./pathspec.cp";
import {
    ReferenceEdit,
    PreviousValue,
    applyReferenceEdit,
} from "./reference.cp";

// ---------------------------------------------------------------------------
// Path & Lock Helpers
// ---------------------------------------------------------------------------

fn wtPathExists(abs_path: []const u8) -> bool {
    let ok = true;
    std.fs.accessAbsolute(abs_path, .{}) catch { ok = false; };
    return ok;
}

fn wtDirExists(abs_path: []const u8) -> bool {
    let d = std.fs.openDirAbsolute(abs_path, .{}) catch return false;
    d.close();
    return true;
}

fn wtFileExists(abs_path: []const u8) -> bool {
    let f = std.fs.openFileAbsolute(abs_path, .{}) catch return false;
    f.close();
    return true;
}

fn wtWriteFile(abs_path: []const u8, data: []const u8) -> GixError {
    if (parent := parentDirPath(abs_path)) {
        std.fs.makeDirAbsolute(parent) catch {};
    }
    let f = std.fs.createFileAbsolute(abs_path, .{ truncate: true }) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to create file", abs_path);
    };
    defer f.close();
    f.writeAll(data) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to write file", abs_path);
    };
    return GixError.ok();
}

fn wtReadFileTrimmed(allocator: std.mem.Allocator, abs_path: []const u8) -> ([]u8)? {
    let f = std.fs.openFileAbsolute(abs_path, .{}) catch return null;
    defer f.close();
    const raw = f.readToEndAlloc(allocator, 64 * 1024) catch return null;
    defer { unsafe { allocator.free(raw); } }
    const trimmed = trimAsciiWhitespace(raw);
    return dupBytes(allocator, trimmed);
}

fn extractLinkedWorktreeId(git_dir: []const u8, has_common_dir: bool) -> ([]const u8)? {
    if (!has_common_dir) return null;
    const candidate = fileNameOfPath(git_dir);
    if (candidate.len == 0) return null;
    const parent = parentDirPath(git_dir) orelse return null;
    const parent_name = fileNameOfPath(parent);
    if (eqBytes(parent_name, "worktrees")) {
        return candidate;
    }
    return null;
}

/// Set or clear the `locked` file inside a linked worktree's private git directory.
pub fn setWorktreeLockFile(allocator: std.mem.Allocator, wt_git_dir: []const u8, reason: ([]const u8)?) -> GixError {
    const lock_path = gixJoinPath(allocator, wt_git_dir, "locked") orelse {
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    };
    defer freeBytes(allocator, lock_path);

    if (r := reason) {
        let buf = ByteBuf.empty();
        defer buf.deinit(allocator);
        if (!buf.appendSlice(allocator, r)) return GixError.make(GixErrorKind.OutOfMemory, "oom");
        if (r.len > 0 and r[r.len - 1] != '\n') {
            * = buf.append(allocator, '\n');
        }
        return wtWriteFile(lock_path, buf.slice());
    } else {
        std.fs.deleteFileAbsolute(lock_path) catch {};
        return GixError.ok();
    }
}

// ---------------------------------------------------------------------------
// Worktree Proxy (mirroring `gix::worktree::Proxy`)
// ---------------------------------------------------------------------------

/// A stand-in for a linked worktree discovered under `<common_dir>/worktrees/<id>`.
pub struct WorktreeProxy {
    pub parent: *const Repository,
    pub git_dir_owned: []u8,

    pub static fn init(parent: *const Repository, git_dir: []const u8) -> WorktreeProxy? {
        const dup = dupBytes(parent.allocator, git_dir) orelse return null;
        return WorktreeProxy{
            parent: parent,
            git_dir_owned: dup,
        };
    }

    pub static fn initIfGitdirExists(parent: *const Repository, git_dir: []const u8) -> WorktreeProxy? {
        const gd_file = gixJoinPath(parent.allocator, git_dir, "gitdir") orelse return null;
        const exists = wtFileExists(gd_file);
        freeBytes(parent.allocator, gd_file);
        if (!exists) return null;
        return WorktreeProxy.init(parent, git_dir);
    }

    pub fn gitDir() -> []const u8 {
        return _.git_dir_owned;
    }

    /// Return the linked worktree's ID (directory basename under `worktrees/`).
    pub fn id() -> []const u8 {
        return fileNameOfPath(_.git_dir_owned);
    }

    /// Read the `.git` file path recorded inside `<wt_git_dir>/gitdir`.
    pub fn dotGitPath(allocator: std.mem.Allocator) -> WorktreePathRes {
        const gd_file = gixJoinPath(allocator, _.git_dir_owned, "gitdir") orelse {
            return WorktreePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        defer freeBytes(allocator, gd_file);

        const target = wtReadFileTrimmed(allocator, gd_file) orelse {
            return WorktreePathRes{
                path: null,
                err: GixError.withDetail(GixErrorKind.NotFound, "missing worktree gitdir file", gd_file),
            };
        };
        if (isAbsPath(target)) {
            return WorktreePathRes{ path: target, err: GixError.ok() };
        }
        const resolved = gixJoinPath(allocator, _.git_dir_owned, target);
        freeBytes(allocator, target);
        if (resolved == null) {
            return WorktreePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        }
        return WorktreePathRes{ path: resolved, err: GixError.ok() };
    }

    /// Return the checkout base directory (parent of the worktree's `.git` file).
    pub fn base(allocator: std.mem.Allocator) -> WorktreePathRes {
        const dg = _.dotGitPath(allocator);
        if (dg.err.isErr()) return dg;
        const full = dg.path orelse return WorktreePathRes{
            path: null,
            err: GixError.make(GixErrorKind.NotFound, "missing dot_git path"),
        };
        defer freeBytes(allocator, full);

        if (eqBytes(fileNameOfPath(full), ".git")) {
            if (p := parentDirPath(full)) {
                const dup = dupBytes(allocator, p) orelse return WorktreePathRes{
                    path: null,
                    err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
                };
                return WorktreePathRes{ path: dup, err: GixError.ok() };
            }
        }
        const dup = dupBytes(allocator, full) orelse return WorktreePathRes{
            path: null,
            err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
        };
        return WorktreePathRes{ path: dup, err: GixError.ok() };
    }

    pub fn isLocked() -> bool {
        const lp = gixJoinPath(_.parent.allocator, _.git_dir_owned, "locked") orelse return false;
        defer freeBytes(_.parent.allocator, lp);
        return wtPathExists(lp);
    }

    pub fn lockReason(allocator: std.mem.Allocator) -> ([]u8)? {
        const lp = gixJoinPath(allocator, _.git_dir_owned, "locked") orelse return null;
        defer freeBytes(allocator, lp);
        return wtReadFileTrimmed(allocator, lp);
    }

    /// Return true if unlocked and the checkout target `.git` entry no longer exists.
    pub fn isPrunable() -> bool {
        if (_.isLocked()) return false;
        const dg = _.dotGitPath(_.parent.allocator);
        if (dg.err.isErr()) return true;
        const p = dg.path orelse return true;
        defer freeBytes(_.parent.allocator, p);
        return !wtPathExists(p);
    }

    pub fn setLock(reason: ([]const u8)?) -> GixError {
        return setWorktreeLockFile(_.parent.allocator, _.git_dir_owned, reason);
    }

    /// Open this linked worktree as a [`Repository`], failing if its checkout directory does not exist.
    pub fn intoRepo() -> WorktreeRepoRes {
        const bres = _.base(_.parent.allocator);
        if (bres.err.isErr()) return WorktreeRepoRes{ repo: null, err: bres.err };
        const base_dir = bres.path orelse return WorktreeRepoRes{
            repo: null,
            err: GixError.make(GixErrorKind.NotFound, "worktree base path missing"),
        };
        defer freeBytes(_.parent.allocator, base_dir);
        if (!wtDirExists(base_dir)) {
            return WorktreeRepoRes{
                repo: null,
                err: GixError.withDetail(GixErrorKind.NotFound, "worktree directory is inaccessible", base_dir),
            };
        }
        const ores = openRepositoryWithOptions(_.parent.allocator, base_dir, OpenOptions.defaults());
        return WorktreeRepoRes{ repo: ores.repo, err: ores.err };
    }

    /// Open this linked worktree even if its checkout directory is currently missing.
    pub fn intoRepoWithPossiblyInaccessibleWorktree() -> WorktreeRepoRes {
        const ores = openRepositoryWithOptions(_.parent.allocator, _.git_dir_owned, OpenOptions.defaults());
        return WorktreeRepoRes{ repo: ores.repo, err: ores.err };
    }

    pub fn deinit(*_) {
        freeBytes(_.parent.allocator, _.git_dir_owned);
        _.git_dir_owned = emptyU8Slice();
    }
}

// ---------------------------------------------------------------------------
// Worktree Handle (mirroring `gix::Worktree`)
// ---------------------------------------------------------------------------

/// High-level handle to a repository's active working tree (main or linked).
pub struct Worktree {
    pub parent: *const Repository,
    pub path: []const u8,

    pub static fn fromRepo(repo: *const Repository) -> Worktree? {
        const wd = repo.work_dir orelse return null;
        return Worktree{ parent: repo, path: wd };
    }

    pub fn base() -> []const u8 {
        return _.path;
    }

    pub fn id() -> ([]const u8)? {
        return extractLinkedWorktreeId(_.parent.git_dir, _.parent.common_dir != null);
    }

    pub fn isMain() -> bool {
        return _.id() == null;
    }

    pub fn isLocked() -> bool {
        if (_.isMain()) return false;
        const lp = gixJoinPath(_.parent.allocator, _.parent.git_dir, "locked") orelse return false;
        defer freeBytes(_.parent.allocator, lp);
        return wtPathExists(lp);
    }

    pub fn lockReason(allocator: std.mem.Allocator) -> ([]u8)? {
        if (_.isMain()) return null;
        const lp = gixJoinPath(allocator, _.parent.git_dir, "locked") orelse return null;
        defer freeBytes(allocator, lp);
        return wtReadFileTrimmed(allocator, lp);
    }

    pub fn dotGitExists() -> bool {
        const dg = gixJoinPath(_.parent.allocator, _.path, ".git") orelse return false;
        defer freeBytes(_.parent.allocator, dg);
        return wtPathExists(dg);
    }

    pub fn setLock(reason: ([]const u8)?) -> GixError {
        if (_.isMain()) {
            return GixError.make(GixErrorKind.InvalidInput, "the main worktree cannot be locked or unlocked");
        }
        return setWorktreeLockFile(_.parent.allocator, _.parent.git_dir, reason);
    }

    pub fn openIndex() -> WorktreeIndexRes {
        const res = repoReadIndex(_.parent);
        return WorktreeIndexRes{ index: res.index, err: res.err };
    }

    pub fn excludes() -> ExcludesStack {
        return repoExcludes(_.parent);
    }

    pub fn pathspec(patterns: []const []const u8) -> WorktreePathspecRes {
        const res = repoPathspec(_.parent, patterns);
        return WorktreePathspecRes{ ps: res.ps, err: res.err };
    }
}

/// List all linked worktree proxies registered under `<common_dir>/worktrees/`.
pub fn repoWorktrees(repo: *const Repository) -> WorktreeListRes {
    let list = GixList<WorktreeProxy>.empty();
    const common = repo.commonDir();
    const wt_root = gixJoinPath(repo.allocator, common, "worktrees") orelse {
        return WorktreeListRes{ proxies: list, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(repo.allocator, wt_root);

    let dir = std.fs.openDirAbsolute(wt_root, .{ iterate: true }) catch {
        return WorktreeListRes{ proxies: list, err: GixError.ok() };
    };
    defer dir.close();

    let it = dir.iterate();
    while (true) {
        const next_opt = it.next() catch break;
        const entry = next_opt orelse break;
        if (entry.kind != .directory) continue;
        const sub_git = gixJoinPath(repo.allocator, wt_root, entry.name) orelse continue;
        if (proxy := WorktreeProxy.initIfGitdirExists(repo, sub_git)) {
            * = list.append(repo.allocator, proxy);
        }
        freeBytes(repo.allocator, sub_git);
    }
    return WorktreeListRes{ proxies: list, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Tree Checkout Engine (mirroring `src/worktree/checkout.rs`)
// ---------------------------------------------------------------------------

/// Options controlling checkout of a tree into a working directory.
pub struct CheckoutOptions {
    pub overwrite_existing: bool,
    pub destination_is_initially_empty: bool,
    pub keep_going: bool,
    pub write_index: bool,

    pub static fn defaults() -> CheckoutOptions {
        return CheckoutOptions{
            overwrite_existing: true,
            destination_is_initially_empty: false,
            keep_going: false,
            write_index: true,
        };
    }
}

/// Summary outcome of checking out a tree to a working directory.
pub struct CheckoutOutcome {
    pub files_written: usize,
    pub bytes_written: u64,
    pub directories_created: usize,
    pub collisions: usize,
    pub errors: usize,

    pub static fn empty() -> CheckoutOutcome {
        return CheckoutOutcome{
            files_written: 0,
            bytes_written: 0,
            directories_created: 0,
            collisions: 0,
            errors: 0,
        };
    }
}

fn ensureParentDirs(allocator: std.mem.Allocator, root: []const u8, rel_path: []const u8) -> usize {
    let created: usize = 0;
    let pos: usize = 0;
    while (pos < rel_path.len) {
        if (rel_path[pos] == '/') {
            const sub = rel_path[0..pos];
            if (abs := gixJoinPath(allocator, root, sub)) {
                let existed = wtDirExists(abs);
                if (!existed) {
                    std.fs.makeDirAbsolute(abs) catch {};
                    created += 1;
                }
                freeBytes(allocator, abs);
            }
        }
        pos += 1;
    }
    return created;
}

fn checkoutTreeRecursive(
    repo: *const Repository,
    tree_id: ObjectId,
    workdir: []const u8,
    prefix: []const u8,
    opts: CheckoutOptions,
    interrupt: (*const InterruptFlag)?,
    index: *IndexFile,
    outcome: *CheckoutOutcome,
) -> GixError {
    if (flag := interrupt) {
        if (flag.isInterrupted()) return GixError.ok();
    }

    const tres = repoFindTree(repo, tree_id);
    if (tres.err.isErr()) return tres.err;
    let tree = tres.tree orelse return GixError.ok();
    defer tree.deinit();

    let entries = tree.entries(repo.allocator);
    defer entries.deinit(repo.allocator);

    for (entry of entries.slice()) {
        if (flag := interrupt) {
            if (flag.isInterrupted()) return GixError.ok();
        }

        let rel: []u8 = emptyU8Slice();
        if (prefix.len == 0) {
            rel = dupBytes(repo.allocator, entry.filename) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        } else {
            let buf = ByteBuf.empty();
            * = buf.appendSlice(repo.allocator, prefix);
            * = buf.append(repo.allocator, '/');
            * = buf.appendSlice(repo.allocator, entry.filename);
            rel = dupBytes(repo.allocator, buf.slice()) orelse {
                buf.deinit(repo.allocator);
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            };
            buf.deinit(repo.allocator);
        }

        if (entry.mode.isTree()) {
            const sub_dir = gixJoinPath(repo.allocator, workdir, rel) orelse {
                freeBytes(repo.allocator, rel);
                return GixError.make(GixErrorKind.OutOfMemory, "oom");
            };
            if (!wtDirExists(sub_dir)) {
                std.fs.makeDirAbsolute(sub_dir) catch {};
                outcome.directories_created += 1;
            }
            freeBytes(repo.allocator, sub_dir);
            const sub_err = checkoutTreeRecursive(repo, entry.oid, workdir, rel, opts, interrupt, index, outcome);
            freeBytes(repo.allocator, rel);
            if (sub_err.isErr()) return sub_err;
            continue;
        }

        if (entry.mode.isCommit()) {
            // Submodule gitlink: create empty directory placeholder and record in index
            const sub_dir = gixJoinPath(repo.allocator, workdir, rel);
            if (sd := sub_dir) {
                std.fs.makeDirAbsolute(sd) catch {};
                freeBytes(repo.allocator, sd);
            }
            * = index.entries.append(repo.allocator, IndexEntry{
                ctime_sec: 0,
                ctime_nsec: 0,
                mtime_sec: 0,
                mtime_nsec: 0,
                dev: 0,
                ino: 0,
                mode: entry.mode.rawMode(),
                uid: 0,
                gid: 0,
                file_size: 0,
                id: entry.oid,
                flags: @truncate(if (rel.len < 0x0FFF) rel.len else 0x0FFF),
                path: rel,
            });
            continue;
        }

        // Regular file or symlink blob
        outcome.directories_created += ensureParentDirs(repo.allocator, workdir, rel);
        const abs_file = gixJoinPath(repo.allocator, workdir, rel) orelse {
            freeBytes(repo.allocator, rel);
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        };
        defer freeBytes(repo.allocator, abs_file);

        if (!opts.overwrite_existing and wtPathExists(abs_file)) {
            outcome.collisions += 1;
            freeBytes(repo.allocator, rel);
            if (!opts.keep_going) {
                return GixError.withDetail(GixErrorKind.AlreadyExists, "checkout collision on existing file", abs_file);
            }
            continue;
        }

        const bres = repoFindBlob(repo, entry.oid);
        if (bres.err.isErr()) {
            outcome.errors += 1;
            freeBytes(repo.allocator, rel);
            if (!opts.keep_going) return bres.err;
            continue;
        }
        let blob = bres.blob orelse {
            outcome.errors += 1;
            freeBytes(repo.allocator, rel);
            continue;
        };
        defer blob.deinit();

        const werr = wtWriteFile(abs_file, blob.data);
        if (werr.isErr()) {
            outcome.errors += 1;
            freeBytes(repo.allocator, rel);
            if (!opts.keep_going) return werr;
            continue;
        }

        outcome.files_written += 1;
        outcome.bytes_written += @as(u64, @intCast(blob.data.len));

        * = index.entries.append(repo.allocator, IndexEntry{
            ctime_sec: 0,
            ctime_nsec: 0,
            mtime_sec: 0,
            mtime_nsec: 0,
            dev: 0,
            ino: 0,
            mode: entry.mode.rawMode(),
            uid: 0,
            gid: 0,
            file_size: @truncate(blob.data.len),
            id: entry.oid,
            flags: @truncate(if (rel.len < 0x0FFF) rel.len else 0x0FFF),
            path: rel,
        });
    }

    return GixError.ok();
}

/// Checkout `tree_id` into `workdir` and optionally persist `.git/index`.
pub fn checkoutTreeToWorktree(
    repo: *const Repository,
    tree_id: ObjectId,
    workdir: []const u8,
    opts: CheckoutOptions,
    interrupt: (*const InterruptFlag)?,
) -> CheckoutTreeRes {
    let outcome = CheckoutOutcome.empty();
    let idx = IndexFile.empty(repo.hash_kind);
    defer idx.deinit(repo.allocator);

    std.fs.makeDirAbsolute(workdir) catch {};

    const cerr = checkoutTreeRecursive(repo, tree_id, workdir, "", opts, interrupt, &idx, &outcome);
    if (cerr.isErr()) {
        return CheckoutTreeRes{ outcome: outcome, err: cerr };
    }
    if (opts.write_index) {
        const werr = repoWriteIndex(repo, &idx);
        if (werr.isErr()) {
            return CheckoutTreeRes{ outcome: outcome, err: werr };
        }
    }
    return CheckoutTreeRes{ outcome: outcome, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Add & Remove Linked Worktrees (mirroring `src/worktree/{add,remove}.rs`)
// ---------------------------------------------------------------------------

/// Target specification when creating a new linked worktree.
pub enum WorktreeAddTargetKind {
    Detached,
    ExistingBranch,
    NewBranch,
    Orphan,
}

pub struct WorktreeAddOptions {
    pub target_kind: WorktreeAddTargetKind,
    pub branch_name: ([]const u8)?,
    pub commit_id: ObjectId?,
    pub checkout: bool,
    pub lock_reason: ([]const u8)?,
    pub force: bool,

    pub static fn detached(commit_id: ObjectId) -> WorktreeAddOptions {
        return WorktreeAddOptions{
            target_kind: WorktreeAddTargetKind.Detached,
            branch_name: null,
            commit_id: commit_id,
            checkout: true,
            lock_reason: null,
            force: false,
        };
    }

    pub static fn newBranch(branch_name: []const u8, commit_id: ObjectId) -> WorktreeAddOptions {
        return WorktreeAddOptions{
            target_kind: WorktreeAddTargetKind.NewBranch,
            branch_name: branch_name,
            commit_id: commit_id,
            checkout: true,
            lock_reason: null,
            force: false,
        };
    }

    pub static fn orphan(branch_name: []const u8) -> WorktreeAddOptions {
        return WorktreeAddOptions{
            target_kind: WorktreeAddTargetKind.Orphan,
            branch_name: branch_name,
            commit_id: null,
            checkout: false,
            lock_reason: null,
            force: false,
        };
    }
}

pub struct WorktreeAddOutcome {
    pub id: []u8,
    pub git_dir: []u8,
    pub work_dir: []u8,
    pub checkout: CheckoutOutcome,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.id);
        freeBytes(allocator, _.git_dir);
        freeBytes(allocator, _.work_dir);
        _.id = emptyU8Slice();
        _.git_dir = emptyU8Slice();
        _.work_dir = emptyU8Slice();
    }
}

fn sanitizeWorktreeId(allocator: std.mem.Allocator, dest_path: []const u8) -> ([]u8)? {
    let base_name = fileNameOfPath(dest_path);
    if (base_name.len == 0) base_name = "worktree";
    return dupBytes(allocator, base_name);
}

/// Add a new linked worktree at `dest_path` attached to `repo`.
pub fn repoAddWorktree(
    repo: *Repository,
    dest_path: []const u8,
    opts: WorktreeAddOptions,
) -> WorktreeAddRes {
    const alloc = repo.allocator;
    if (!opts.force and wtDirExists(dest_path)) {
        return WorktreeAddRes{
            outcome: null,
            err: GixError.withDetail(GixErrorKind.AlreadyExists, "worktree destination already exists", dest_path),
        };
    }

    const wt_id = sanitizeWorktreeId(alloc, dest_path) orelse {
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    const common = repo.commonDir();
    const wt_root = gixJoinPath(alloc, common, "worktrees") orelse {
        freeBytes(alloc, wt_id);
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(alloc, wt_root);
    std.fs.makeDirAbsolute(wt_root) catch {};

    const wt_git_dir = gixJoinPath(alloc, wt_root, wt_id) orelse {
        freeBytes(alloc, wt_id);
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    std.fs.makeDirAbsolute(wt_git_dir) catch {};
    std.fs.makeDirAbsolute(dest_path) catch {};

    // 1. Write `<wt_git_dir>/commondir` pointing to `../..`
    const commondir_file = gixJoinPath(alloc, wt_git_dir, "commondir") orelse {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(alloc, commondir_file);
    const cd_err = wtWriteFile(commondir_file, "../..\n");
    if (cd_err.isErr()) {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: cd_err };
    }

    // 2. Write `<wt_git_dir>/gitdir` pointing to `<dest_path>/.git`
    const dest_dot_git = gixJoinPath(alloc, dest_path, ".git") orelse {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(alloc, dest_dot_git);

    let gd_content = ByteBuf.empty();
    defer gd_content.deinit(alloc);
    * = gd_content.appendSlice(alloc, dest_dot_git);
    * = gd_content.append(alloc, '\n');

    const wt_gitdir_file = gixJoinPath(alloc, wt_git_dir, "gitdir") orelse {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(alloc, wt_gitdir_file);
    const gdf_err = wtWriteFile(wt_gitdir_file, gd_content.slice());
    if (gdf_err.isErr()) {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: gdf_err };
    }

    // 3. Write `<dest_path>/.git` pointing to `gitdir: <wt_git_dir>`
    let ptr_content = ByteBuf.empty();
    defer ptr_content.deinit(alloc);
    * = ptr_content.appendSlice(alloc, "gitdir: ");
    * = ptr_content.appendSlice(alloc, wt_git_dir);
    * = ptr_content.append(alloc, '\n');
    const ptr_err = wtWriteFile(dest_dot_git, ptr_content.slice());
    if (ptr_err.isErr()) {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: ptr_err };
    }

    // 4. Write `<wt_git_dir>/HEAD`
    const head_file = gixJoinPath(alloc, wt_git_dir, "HEAD") orelse {
        freeBytes(alloc, wt_id);
        freeBytes(alloc, wt_git_dir);
        return WorktreeAddRes{ outcome: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    defer freeBytes(alloc, head_file);

    let head_buf = ByteBuf.empty();
    defer head_buf.deinit(alloc);
    if (opts.target_kind == WorktreeAddTargetKind.Detached) {
        if (cid := opts.commit_id) {
            let hex: [64]u8 = undefined;
            const hex_s = cid.toHex(&hex);
            * = head_buf.appendSlice(alloc, hex_s);
            * = head_buf.append(alloc, '\n');
        }
    } else if (bname := opts.branch_name) {
        * = head_buf.appendSlice(alloc, "ref: refs/heads/");
        * = head_buf.appendSlice(alloc, bname);
        * = head_buf.append(alloc, '\n');
        if (opts.target_kind == WorktreeAddTargetKind.NewBranch) {
            if (cid := opts.commit_id) {
                let full_ref = ByteBuf.empty();
                defer full_ref.deinit(alloc);
                * = full_ref.appendSlice(alloc, "refs/heads/");
                * = full_ref.appendSlice(alloc, bname);
                const edit = ReferenceEdit.updateDirect(full_ref.slice(), cid, PreviousValue.Any, "worktree add");
                * = applyReferenceEdit(repo, &edit);
            }
        }
    }
    if (head_buf.len() > 0) {
        * = wtWriteFile(head_file, head_buf.slice());
    }

    // 5. Optional lock file
    if (opts.lock_reason != null) {
        * = setWorktreeLockFile(alloc, wt_git_dir, opts.lock_reason);
    }

    const wd_dup = dupBytes(alloc, dest_path) orelse emptyU8Slice();
    return WorktreeAddRes{
        outcome: WorktreeAddOutcome{
            id: wt_id,
            git_dir: wt_git_dir,
            work_dir: wd_dup,
            checkout: CheckoutOutcome.empty(),
        },
        err: GixError.ok(),
    };
}

/// Options for removing a linked worktree.
pub struct WorktreeRemoveOptions {
    pub force: bool,
    pub remove_locked: bool,

    pub static fn defaults() -> WorktreeRemoveOptions {
        return WorktreeRemoveOptions{
            force: false,
            remove_locked: false,
        };
    }
}

/// Remove a linked worktree's checkout directory and administrative metadata under `<common_dir>/worktrees/<id>`.
pub fn repoRemoveWorktree(
    proxy: *const WorktreeProxy,
    opts: WorktreeRemoveOptions,
) -> GixError {
    if (proxy.isLocked() and !opts.remove_locked) {
        return GixError.withDetail(GixErrorKind.PermissionDenied, "cannot remove locked worktree without remove_locked=true", proxy.id());
    }

    const alloc = proxy.parent.allocator;
    const bres = proxy.base(alloc);
    if (bres.err.isOk()) {
        if (base_dir := bres.path) {
            defer freeBytes(alloc, base_dir);
            if (wtDirExists(base_dir)) {
                std.fs.deleteTreeAbsolute(base_dir) catch {
                    if (!opts.force) {
                        return GixError.withDetail(GixErrorKind.Io, "failed to remove worktree checkout directory", base_dir);
                    }
                };
            }
        }
    }

    std.fs.deleteTreeAbsolute(proxy.git_dir_owned) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to remove worktree admin directory", proxy.git_dir_owned);
    };
    return GixError.ok();
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct WorktreePathRes {
    pub path: ([]u8)?,
    pub err: GixError,
}

pub struct WorktreeRepoRes {
    pub repo: Repository?,
    pub err: GixError,
}

pub struct WorktreeIndexRes {
    pub index: IndexFile?,
    pub err: GixError,
}

pub struct WorktreePathspecRes {
    pub ps: Pathspec,
    pub err: GixError,
}

pub struct WorktreeListRes {
    pub proxies: GixList<WorktreeProxy>,
    pub err: GixError,
}

pub struct CheckoutTreeRes {
    pub outcome: CheckoutOutcome,
    pub err: GixError,
}

pub struct WorktreeAddRes {
    pub outcome: WorktreeAddOutcome?,
    pub err: GixError,
}

// ---------------------------------------------------------------------------
// Extended Worktree Pruning, Repair & Validation
// (mirroring remaining sections of `src/worktree/{add,remove,proxy}.rs`)
// ---------------------------------------------------------------------------

/// Validate a linked worktree ID (non-empty, no slashes, no `.` / `..`, no NUL).
pub fn validateWorktreeId(id: []const u8) -> GixError {
    if (id.len == 0) {
        return GixError.make(GixErrorKind.InvalidInput, "worktree id must not be empty");
    }
    if (eqBytes(id, ".") or eqBytes(id, "..")) {
        return GixError.withDetail(GixErrorKind.InvalidInput, "worktree id cannot be '.' or '..'", id);
    }
    let i: usize = 0;
    while (i < id.len) {
        const c = id[i];
        if (c == '/' or c == '\\' or c == 0) {
            return GixError.withDetail(GixErrorKind.InvalidInput, "worktree id contains invalid path separator", id);
        }
        i += 1;
    }
    return GixError.ok();
}

/// Check whether `branch_full_name` (e.g. `refs/heads/main`) is currently checked out
/// by the main repository or any linked worktree.
pub fn isBranchCheckedOutInWorktrees(repo: *const Repository, branch_full_name: []const u8) -> bool {
    const alloc = repo.allocator;
    // Check main/current repo HEAD
    if (head_path := gixJoinPath(alloc, repo.commonDir(), "HEAD")) {
        if (content := wtReadFileTrimmed(alloc, head_path)) {
            const matched = startsWith(content, "ref:") and eqBytes(trimAsciiWhitespace(content[4..]), branch_full_name);
            freeBytes(alloc, content);
            freeBytes(alloc, head_path);
            if (matched) return true;
        } else {
            freeBytes(alloc, head_path);
        }
    }

    // Check all linked worktrees
    const list_res = repoWorktrees(repo);
    if (list_res.err.isErr()) return false;
    let proxies = list_res.proxies;
    defer {
        let i: usize = 0;
        while (i < proxies.len()) {
            proxies.ptr[i].deinit();
            i += 1;
        }
        proxies.deinit(alloc);
    }

    for (p of proxies.slice()) {
        if (wt_head := gixJoinPath(alloc, p.git_dir_owned, "HEAD")) {
            if (content := wtReadFileTrimmed(alloc, wt_head)) {
                const matched = startsWith(content, "ref:") and eqBytes(trimAsciiWhitespace(content[4..]), branch_full_name);
                freeBytes(alloc, content);
                freeBytes(alloc, wt_head);
                if (matched) return true;
            } else {
                freeBytes(alloc, wt_head);
            }
        }
    }
    return false;
}

/// Options for pruning stale linked worktree administrative directories.
pub struct WorktreePruneOptions {
    /// If true, report candidates without deleting anything.
    pub dry_run: bool,
    /// If true, prune even locked worktrees whose checkout is missing.
    pub prune_locked: bool,

    pub static fn defaults() -> WorktreePruneOptions {
        return WorktreePruneOptions{
            dry_run: false,
            prune_locked: false,
        };
    }
}

/// Outcome of `repoPruneWorktrees()`.
pub struct WorktreePruneOutcome {
    pub pruned_ids: GixList<[]u8>,
    pub skipped_locked: usize,
    pub kept_active: usize,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.pruned_ids.len()) {
            freeBytes(allocator, _.pruned_ids.ptr[i]);
            i += 1;
        }
        _.pruned_ids.deinit(allocator);
    }
}

/// Scan `<common_dir>/worktrees/*` and prune entries whose checkout `.git` file no longer exists.
pub fn repoPruneWorktrees(repo: *const Repository, opts: WorktreePruneOptions) -> WorktreePruneRes {
    const alloc = repo.allocator;
    let out = WorktreePruneOutcome{
        pruned_ids: GixList<[]u8>.empty(),
        skipped_locked: 0,
        kept_active: 0,
    };

    const list_res = repoWorktrees(repo);
    if (list_res.err.isErr()) return WorktreePruneRes{ outcome: out, err: list_res.err };
    let proxies = list_res.proxies;
    defer {
        let i: usize = 0;
        while (i < proxies.len()) {
            proxies.ptr[i].deinit();
            i += 1;
        }
        proxies.deinit(alloc);
    }

    for (p of proxies.slice()) {
        if (p.isLocked() and !opts.prune_locked) {
            out.skipped_locked += 1;
            continue;
        }
        const prunable = if (opts.prune_locked) blk: {
            const dg = p.dotGitPath(alloc);
            if (dg.err.isErr()) break :blk true;
            const path = dg.path orelse break :blk true;
            const missing = !wtPathExists(path);
            freeBytes(alloc, path);
            break :blk missing;
        } else p.isPrunable();

        if (!prunable) {
            out.kept_active += 1;
            continue;
        }

        if (!opts.dry_run) {
            std.fs.deleteTreeAbsolute(p.git_dir_owned) catch continue;
        }
        if (id_dup := dupBytes(alloc, p.id())) {
            * = out.pruned_ids.append(alloc, id_dup);
        }
    }

    return WorktreePruneRes{ outcome: out, err: GixError.ok() };
}

pub struct WorktreePruneRes {
    pub outcome: WorktreePruneOutcome,
    pub err: GixError,
}

/// Repair bidirectional `.git` <-> `<wt_git_dir>/gitdir` pointers for a linked worktree after a move.
pub fn repoRepairWorktree(proxy: *const WorktreeProxy, new_worktree_base: []const u8) -> GixError {
    const alloc = proxy.parent.allocator;
    if (!wtDirExists(new_worktree_base)) {
        return GixError.withDetail(GixErrorKind.NotFound, "worktree base directory does not exist", new_worktree_base);
    }
    const dot_git = gixJoinPath(alloc, new_worktree_base, ".git") orelse {
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    };
    defer freeBytes(alloc, dot_git);

    // Update `<new_worktree_base>/.git`
    let ptr = ByteBuf.empty();
    defer ptr.deinit(alloc);
    * = ptr.appendSlice(alloc, "gitdir: ");
    * = ptr.appendSlice(alloc, proxy.git_dir_owned);
    * = ptr.append(alloc, '\n');
    const e1 = wtWriteFile(dot_git, ptr.slice());
    if (e1.isErr()) return e1;

    // Update `<wt_git_dir>/gitdir`
    const gd_file = gixJoinPath(alloc, proxy.git_dir_owned, "gitdir") orelse {
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    };
    defer freeBytes(alloc, gd_file);
    let gd_buf = ByteBuf.empty();
    defer gd_buf.deinit(alloc);
    * = gd_buf.appendSlice(alloc, dot_git);
    * = gd_buf.append(alloc, '\n');
    return wtWriteFile(gd_file, gd_buf.slice());
}
