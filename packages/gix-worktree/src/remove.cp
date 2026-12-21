// Recursive removal of a linked worktree and its private administrative directory.
// Mirrors crates.io/gix-worktree/src/remove.rs.

const std = @import("std");
import { ManagedVec } from "cap:col";

import { exists, isDirectory, remove as fsRemove, rmdir } from "cap:fs";

/// Options for removing a linked worktree and its administrative directory.
pub struct RemoveOptions {
    /// Maximum worker threads (null or 0 selects automatic default).
    thread_limit: usize?,
    /// Maximum number of retries after the initial deletion attempt per root.
    max_retries: usize,
    /// Delay in milliseconds between retries.
    retry_delay_ms: u64,

    pub static fn defaultOptions(): RemoveOptions {
        return RemoveOptions {
            thread_limit: null,
            max_retries: 2,
            retry_delay_ms: 10,
        };
    }

    pub fn effectiveThreads(): usize {
        if (t := _.thread_limit) {
            if (t > 0) return t;
        }
        return 1;
    }
}

/// Describes a failure while scanning or deleting a specific path.
pub struct DirectoryError {
    path: []u8,
    message: []const u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
    }
}

/// Classification of removal outcomes.
pub enum RemoveStatus: u8 {
    ok,
    relative_path,
    worktree_failed,
    git_dir_failed,
    both_failed,
}

/// Detailed result of `removeWorktree()`.
pub struct RemoveOutcome {
    status: RemoveStatus,
    worktree_error: DirectoryError?,
    git_dir_error: DirectoryError?,
    files_removed: usize,
    dirs_removed: usize,

    pub fn isOk(): bool {
        return _.status == RemoveStatus.ok;
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.worktree_error != null) _.worktree_error.?.deinit(alloc);
        if (_.git_dir_error != null) _.git_dir_error.?.deinit(alloc);
    }
}

/// Return true if `path` is an absolute path (POSIX `/` or Windows drive prefix).
pub fn isAbsolutePath(path: []const u8): bool {
    if (path.len == 0) return false;
    if (path[0] == '/') return true;
    if (path.len >= 3 && std.ascii.isAlphabetic(path[0]) && path[1] == ':' && (path[2] == '/' || path[2] == '\\')) {
        return true;
    }
    return false;
}

/// Stats accumulated during recursive directory deletion.
struct DeleteStats {
    files: usize,
    dirs: usize,
}

/// Recursively remove a directory tree using POSIX directory traversal (`std.fs` / `cap:fs`).
fn removeTreeRecursive(alloc: std.mem.Allocator, root_path: []const u8, stats: *DeleteStats): !void {
    if (!exists(root_path)) return;
    if (!isDirectory(root_path)) {
        fsRemove(root_path);
        stats.files += 1;
        return;
    }

    let zbuf = try unsafe { alloc.allocSentinel(u8, root_path.len, 0) };
    defer { unsafe { alloc.free(zbuf); } }
    @memcpy(zbuf[0..root_path.len], root_path);

    const dir_ptr = std.c.opendir(zbuf.ptr);
    if (dir_ptr == null) return error.OpenDirFailed;
    const d = dir_ptr.?;

    let children = ManagedVec<[]u8>.init(alloc);
    defer {
        for (c of children.items) unsafe { alloc.free(c); }
        children.deinit();
    }

    while (true) {
        const ent = std.c.readdir(d) orelse break;
        const name = unsafe {
            const name_z: [*:0]const u8 = @ptrCast(&ent.name);
            std.mem.span(name_z)
        };
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        const child_path = try std.fmt.allocPrint(alloc, "{s}/{s}", .{ root_path, name });
        try children.push(child_path);
    }
    * = std.c.closedir(d);

    for (child of children.items) {
        if (isDirectory(child)) {
            try removeTreeRecursive(alloc, child, stats);
        } else {
            fsRemove(child);
            stats.files += 1;
        }
    }

    rmdir(root_path);
    stats.dirs += 1;
}

/// Attempt to remove a single root directory with up to `opts.max_retries` retries.
fn removeRootWithRetries(
    alloc: std.mem.Allocator,
    root: []const u8,
    opts: RemoveOptions,
    stats: *DeleteStats,
): DirectoryError? {
    let attempt: usize = 0;
    while (attempt <= opts.max_retries) {
        let failed = false;
        removeTreeRecursive(alloc, root, stats) catch {
            failed = true;
        };
        if (!failed && !exists(root)) return null;
        attempt += 1;
    }
    const p_dup = unsafe { alloc.dupe(u8, root) } catch return null;
    return DirectoryError {
        path: p_dup,
        message: "Could not remove directory tree",
    };
}

/// Remove a linked worktree checkout (`work_dir`) and its private administrative directory (`git_dir`).
///
/// Both paths MUST be absolute; if either is relative, neither is touched and `RemoveStatus.relative_path`
/// is returned. Missing roots are treated as already removed.
pub fn removeWorktree(
    alloc: std.mem.Allocator,
    work_dir: []const u8,
    git_dir: []const u8,
    opts: RemoveOptions,
): !RemoveOutcome {
    if (!isAbsolutePath(work_dir)) {
        return RemoveOutcome {
            status: RemoveStatus.relative_path,
            worktree_error: DirectoryError { path: try unsafe { alloc.dupe(u8, work_dir) }, message: "worktree path must be absolute" },
            git_dir_error: null,
            files_removed: 0,
            dirs_removed: 0,
        };
    }
    if (!isAbsolutePath(git_dir)) {
        return RemoveOutcome {
            status: RemoveStatus.relative_path,
            worktree_error: null,
            git_dir_error: DirectoryError { path: try unsafe { alloc.dupe(u8, git_dir) }, message: "git_dir path must be absolute" },
            files_removed: 0,
            dirs_removed: 0,
        };
    }

    let stats = DeleteStats { files: 0, dirs: 0 };
    const wt_err = removeRootWithRetries(alloc, work_dir, opts, &stats);
    const gd_err = removeRootWithRetries(alloc, git_dir, opts, &stats);

    const status = if (wt_err == null && gd_err == null)
        RemoveStatus.ok
    else if (wt_err != null && gd_err != null)
        RemoveStatus.both_failed
    else if (wt_err != null)
        RemoveStatus.worktree_failed
    else
        RemoveStatus.git_dir_failed;

    return RemoveOutcome {
        status: status,
        worktree_error: wt_err,
        git_dir_error: gd_err,
        files_removed: stats.files,
        dirs_removed: stats.dirs,
    };
}
