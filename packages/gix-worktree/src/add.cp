// Prepare administrative files for a linked Git worktree (with rollback/persist lifecycle).
// Mirrors crates.io/gix-worktree/src/add.rs.

const std = @import("std");
import { ManagedVec, OwnedBytes } from "cap:col";

import { exists, isDirectory, mkdir, readFileSync, writeFileSync, remove as fsRemove, rmdir } from "cap:fs";
import { mkdirAll } from "./lock.cp";

/// Borrowed paths needed to prepare a linked worktree and optionally inherit sparse-checkout patterns.
pub struct AddContext {
    /// Existing shared Git directory, such as `/repo/.git` or `/repo.git`.
    common_dir: []const u8,
    /// Source worktree's private Git directory when sparse checkout is enabled.
    git_dir: ([]const u8)?,

    pub static fn init(common_dir: []const u8): AddContext {
        return AddContext { common_dir: common_dir, git_dir: null };
    }

    pub static fn withSourceGitDir(common_dir: []const u8, git_dir: []const u8): AddContext {
        return AddContext { common_dir: common_dir, git_dir: git_dir };
    }
}

/// Shared repository permissions policy (mirrors `gix_fs::SharedPermissions`).
pub enum SharedPermissions: u8 {
    umask,
    group,
    all,
    world,
}

/// Options for linking a new worktree to its shared Git directory.
pub struct AddOptions {
    shared_repository_permissions: SharedPermissions,
    relative_paths: bool,

    pub static fn defaultOptions(): AddOptions {
        return AddOptions {
            shared_repository_permissions: SharedPermissions.umask,
            relative_paths: false,
        };
    }
}

/// How rollback should clean up the checkout destination directory.
pub enum WorkDirCleanup: u8 {
    none,
    clear_contents,
    remove_directory,
}

/// A linked worktree whose administrative files are prepared, pending checkout completion.
pub struct PreparedWorktree {
    alloc: std.mem.Allocator,
    common_dir_buf: []u8,
    git_dir_buf: []u8,
    work_dir_buf: []u8,
    work_dir_cleanup: WorkDirCleanup,
    rollback_armed: bool,

    pub fn commonDir(): []const u8 {
        return _.common_dir_buf;
    }

    pub fn gitDir(): []const u8 {
        return _.git_dir_buf;
    }

    pub fn workDir(): []const u8 {
        return _.work_dir_buf;
    }

    /// Commit the prepared worktree so `deinit()` will no longer roll it back.
    pub fn persist(*_) {
        _.rollback_armed = false;
    }

    /// Roll back administrative files and any newly created destination directory.
    pub fn rollback(*_) {
        if (!_.rollback_armed) return;
        _.rollback_armed = false;

        // Remove `<work_dir>/.git` linking file.
        if (dot_git := std.fmt.allocPrint(_.alloc, "{s}/.git", .{_.work_dir_buf}) catch null) {
            defer { unsafe { _.alloc.free(dot_git); } }
            if (exists(dot_git)) fsRemove(dot_git);
        }
        if (_.work_dir_cleanup == WorkDirCleanup.remove_directory) {
            if (exists(_.work_dir_buf) && isDirectory(_.work_dir_buf)) {
                rmdir(_.work_dir_buf);
            }
        }

        // Remove known administrative files inside `<git_dir>`.
        const admin_files: [5][]const u8 = ["gitdir", "commondir", "HEAD", "locked", "info/sparse-checkout"];
        for (rel of admin_files) {
            if (p := std.fmt.allocPrint(_.alloc, "{s}/{s}", .{ _.git_dir_buf, rel }) catch null) {
                defer { unsafe { _.alloc.free(p); } }
                if (exists(p)) fsRemove(p);
            }
        }
        if (info_dir := std.fmt.allocPrint(_.alloc, "{s}/info", .{_.git_dir_buf}) catch null) {
            defer { unsafe { _.alloc.free(info_dir); } }
            if (exists(info_dir) && isDirectory(info_dir)) rmdir(info_dir);
        }
        if (exists(_.git_dir_buf) && isDirectory(_.git_dir_buf)) {
            rmdir(_.git_dir_buf);
        }
    }

    pub fn deinit(*_) {
        if (_.rollback_armed) {
            _.rollback();
        }
        unsafe { _.alloc.free(_.common_dir_buf); }
        unsafe { _.alloc.free(_.git_dir_buf); }
        unsafe { _.alloc.free(_.work_dir_buf); }
    }
}

/// Extract the final path component (basename) from a path, stripping trailing slashes.
pub fn basenameOf(path: []const u8): []const u8 {
    let end = path.len;
    while (end > 1 && path[end - 1] == '/') end -= 1;
    const trimmed = path[0..end];
    if (slash := std.mem.lastIndexOfScalar(u8, trimmed, '/')) {
        return trimmed[slash + 1 ..];
    }
    return trimmed;
}

/// Sanitize a worktree name to avoid invalid administrative directory names (`.`, `..`, empty).
pub fn sanitizeWorktreeId(name: []const u8): []const u8 {
    if (name.len == 0 || std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) {
        return "worktree";
    }
    return name;
}

/// Compute a relative POSIX path from directory `from_dir` to `target_path`.
/// Falls back to duplicating `target_path` if either path is not absolute.
pub fn computeRelativePath(alloc: std.mem.Allocator, from_dir: []const u8, target_path: []const u8): ![]u8 {
    if (from_dir.len == 0 || target_path.len == 0 || from_dir[0] != '/' || target_path[0] != '/') {
        return try unsafe { alloc.dupe(u8, target_path) };
    }

    let from_parts = ManagedVec<[]const u8>.init(alloc);
    let to_parts = ManagedVec<[]const u8>.init(alloc);

    let it1 = std.mem.splitScalar(u8, from_dir, '/');
    while (p := it1.next()) {
        if (p.len > 0 && !std.mem.eql(u8, p, ".")) try from_parts.push(p);
    }
    let it2 = std.mem.splitScalar(u8, target_path, '/');
    while (p := it2.next()) {
        if (p.len > 0 && !std.mem.eql(u8, p, ".")) try to_parts.push(p);
    }

    let common: usize = 0;
    while (common < from_parts.items.len && common < to_parts.items.len) {
        if (!std.mem.eql(u8, from_parts.items[common], to_parts.items[common])) break;
        common += 1;
    }

    let out = OwnedBytes.init(alloc);

    let up: usize = common;
    while (up < from_parts.items.len) {
        if (out.items.len > 0) try out.appendByte('/');
        try out.appendSlice("..");
        up += 1;
    }
    let down: usize = common;
    while (down < to_parts.items.len) {
        if (out.items.len > 0) try out.appendByte('/');
        try out.appendSlice(to_parts.items[down]);
        down += 1;
    }
    if (out.items.len == 0) try out.appendByte('.');
    return out.toOwnedSlice();
}

/// Reserve a unique administrative directory `<common_dir>/worktrees/<id>` for a new linked worktree.
pub fn reserveWorktreeGitDir(alloc: std.mem.Allocator, common_dir: []const u8, base_name: []const u8): ![]u8 {
    const worktrees_root = try std.fmt.allocPrint(alloc, "{s}/worktrees", .{common_dir});
    defer { unsafe { alloc.free(worktrees_root); } }
    if (!exists(worktrees_root)) {
        mkdirAll(worktrees_root);
    }

    const safe_base = sanitizeWorktreeId(base_name);
    let suffix: usize = 0;
    while (suffix < 10000) {
        const candidate = if (suffix == 0)
            try std.fmt.allocPrint(alloc, "{s}/{s}", .{ worktrees_root, safe_base })
        else
            try std.fmt.allocPrint(alloc, "{s}/{s}{d}", .{ worktrees_root, safe_base, suffix });

        if (!exists(candidate)) {
            mkdir(candidate);
            return candidate;
        }
        unsafe { alloc.free(candidate); }
        suffix += 1;
    }
    return error.WorktreeIdExhausted;
}

/// Prepare all administrative files for a new linked worktree at `destination`.
///
/// Creates:
/// - `<common_dir>/worktrees/<id>/gitdir` pointing to `<destination>/.git`
/// - `<common_dir>/worktrees/<id>/commondir` containing `../..\n`
/// - `<common_dir>/worktrees/<id>/HEAD` initialized to `head_contents` (or `ref: refs/heads/main\n`)
/// - `<destination>/.git` containing `gitdir: <git_dir>\n`
/// - Copies `info/sparse-checkout` from `ctx.git_dir` if present.
pub fn prepareWorktree(
    alloc: std.mem.Allocator,
    ctx: AddContext,
    destination: []const u8,
    head_contents: ([]const u8)?,
    opts: AddOptions,
): !PreparedWorktree {
    if (!exists(ctx.common_dir) || !isDirectory(ctx.common_dir)) {
        return error.CommonDirNotFound;
    }
    if (destination.len == 0) return error.InvalidDestination;

    let cleanup = WorkDirCleanup.none;
    if (!exists(destination)) {
        mkdirAll(destination);
        cleanup = WorkDirCleanup.remove_directory;
    } else if (!isDirectory(destination)) {
        return error.DestinationNotDirectory;
    } else {
        const dot_git_check = try std.fmt.allocPrint(alloc, "{s}/.git", .{destination});
        defer { unsafe { alloc.free(dot_git_check); } }
        if (exists(dot_git_check)) return error.DestinationAlreadyGitWorktree;
        cleanup = WorkDirCleanup.clear_contents;
    }

    const base_name = basenameOf(destination);
    const git_dir = try reserveWorktreeGitDir(alloc, ctx.common_dir, base_name);
    errdefer { unsafe { alloc.free(git_dir); } }

    const common_dup = try unsafe { alloc.dupe(u8, ctx.common_dir) };
    errdefer { unsafe { alloc.free(common_dup); } }
    const work_dup = try unsafe { alloc.dupe(u8, destination) };
    errdefer { unsafe { alloc.free(work_dup); } }

    let prepared = PreparedWorktree {
        alloc: alloc,
        common_dir_buf: common_dup,
        git_dir_buf: git_dir,
        work_dir_buf: work_dup,
        work_dir_cleanup: cleanup,
        rollback_armed: true,
    };
    errdefer prepared.rollback();

    const work_dot_git = try std.fmt.allocPrint(alloc, "{s}/.git", .{destination});
    defer { unsafe { alloc.free(work_dot_git); } }

    // Write `<git_dir>/gitdir`
    const gitdir_target = if (opts.relative_paths)
        try computeRelativePath(alloc, git_dir, work_dot_git)
    else
        try unsafe { alloc.dupe(u8, work_dot_git) };
    defer { unsafe { alloc.free(gitdir_target); } }
    const gitdir_file = try std.fmt.allocPrint(alloc, "{s}/gitdir", .{git_dir});
    defer { unsafe { alloc.free(gitdir_file); } }
    const gitdir_body = try std.fmt.allocPrint(alloc, "{s}\n", .{gitdir_target});
    defer { unsafe { alloc.free(gitdir_body); } }
    writeFileSync(gitdir_file, gitdir_body);

    // Write `<git_dir>/commondir`
    const commondir_file = try std.fmt.allocPrint(alloc, "{s}/commondir", .{git_dir});
    defer { unsafe { alloc.free(commondir_file); } }
    writeFileSync(commondir_file, "../..\n");

    // Write `<git_dir>/HEAD`
    const head_file = try std.fmt.allocPrint(alloc, "{s}/HEAD", .{git_dir});
    defer { unsafe { alloc.free(head_file); } }
    writeFileSync(head_file, head_contents orelse "ref: refs/heads/main\n");

    // Write `<destination>/.git`
    const link_target = if (opts.relative_paths)
        try computeRelativePath(alloc, destination, git_dir)
    else
        try unsafe { alloc.dupe(u8, git_dir) };
    defer { unsafe { alloc.free(link_target); } }
    const dot_git_body = try std.fmt.allocPrint(alloc, "gitdir: {s}\n", .{link_target});
    defer { unsafe { alloc.free(dot_git_body); } }
    writeFileSync(work_dot_git, dot_git_body);

    // Inherit sparse-checkout patterns if source `git_dir` has `info/sparse-checkout`.
    if (src_gd := ctx.git_dir) {
        const src_sparse = try std.fmt.allocPrint(alloc, "{s}/info/sparse-checkout", .{src_gd});
        defer { unsafe { alloc.free(src_sparse); } }
        if (exists(src_sparse) && !isDirectory(src_sparse)) {
            const dst_info = try std.fmt.allocPrint(alloc, "{s}/info", .{git_dir});
            defer { unsafe { alloc.free(dst_info); } }
            mkdirAll(dst_info);
            const dst_sparse = try std.fmt.allocPrint(alloc, "{s}/sparse-checkout", .{dst_info});
            defer { unsafe { alloc.free(dst_sparse); } }
            const sparse_bytes = readFileSync(src_sparse);
            writeFileSync(dst_sparse, sparse_bytes);
        }
    }

    return prepared;
}
