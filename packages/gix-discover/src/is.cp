// Repository layout classification (`isBare`, `isSubmoduleGitDir`, `isGit`).
// Ported 1:1 from `gix-discover/src/is.rs`.

const std = @import("std");
import { fileName, normalize, realpathOpts, MAX_SYMLINKS } from "gix-path";
import { joinPath, currentDir } from "gix-fs";
import { DOT_GIT_DIR, DiscoverError, trimAsciiEnd } from "./parse.cp";
import {
    RepositoryKind,
    repositoryKind,
    readRegularFileWithLimit,
    fromPlainFile,
    fromPlainFileRelativeToFile,
    fromGitdirFile,
    withoutDotGitDir,
    joinOrAbs,
} from "./path.cp";
import { RepoKind } from "./repository.cp";

/// Result of `isGit()`.
export union IsGitResult {
    ok: RepoKind,
    err: DiscoverError,
}

/// Check if a path exists on disk via `std.posix.stat`.
pub fn pathExists(path_str: []const u8): bool {
    * = std.posix.stat(path_str) catch return false;
    return true;
}

/// Check if a path exists and is a directory.
pub fn pathIsDir(path_str: []const u8): bool {
    const st = std.posix.stat(path_str) catch return false;
    return (st.mode & std.posix.S.IFMT) == std.posix.S.IFDIR;
}

/// Check if a path exists and is a regular file.
pub fn pathIsFile(path_str: []const u8): bool {
    const st = std.posix.stat(path_str) catch return false;
    return (st.mode & std.posix.S.IFMT) == std.posix.S.IFREG;
}

/// Return true if `git_dir_candidate` appears to be a bare repository.
/// Mirrors `gix_discover::is_bare`.
export fn isBare(alloc: std.mem.Allocator, git_dir_candidate: []const u8): bool {
    if (base := fileName(git_dir_candidate)) {
        if (std.mem.eql(u8, base, DOT_GIT_DIR)) return false;
    }
    const idx = joinPath(alloc, git_dir_candidate, "index") orelse return true;
    defer alloc.free(idx);
    return !pathExists(idx);
}

/// Return true if `git_dir` resides inside a `.git/modules/` directory.
/// Mirrors `gix_discover::is_submodule_git_dir`.
export fn isSubmoduleGitDir(git_dir: []const u8): bool {
    if (rk := repositoryKind(git_dir)) {
        return rk == RepositoryKind.Submodule;
    }
    return false;
}

/// Validate a `.git/HEAD` file: must be `ref: <non-empty>` or a valid 40/64-char hex object ID.
export fn isValidHeadContent(content: []const u8): bool {
    const trimmed = trimAsciiEnd(content);
    if (trimmed.len == 0) return false;
    if (std.mem.startsWith(u8, trimmed, "ref:")) {
        let rest = trimmed[4..];
        while (rest.len > 0 && (rest[0] == ' ' || rest[0] == '\t')) rest = rest[1..];
        return rest.len > 0;
    }
    if (trimmed.len == 40 || trimmed.len == 64) {
        for (ch of trimmed) {
            const is_hex = (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f') || (ch >= 'A' && ch <= 'F');
            if (!is_hex) return false;
        }
        return true;
    }
    return false;
}

fn hasGitExtension(p: []const u8): bool {
    const base = fileName(p) orelse return false;
    return base.len > 4 && std.mem.endsWith(u8, base, ".git");
}

/// Determine whether `git_dir` is a valid git repository, returning its guessed `RepoKind`.
/// Mirrors `gix_discover::is_git`.
export fn isGit(alloc: std.mem.Allocator, git_dir: []const u8): IsGitResult {
    const st = std.posix.stat(git_dir) catch return IsGitResult { err: DiscoverError.NotFound };
    const cwd = currentDir(alloc, false) orelse return IsGitResult { err: DiscoverError.IoError };
    defer alloc.free(cwd);
    const is_file = (st.mode & std.posix.S.IFMT) == std.posix.S.IFREG;
    return isGitWithMetadata(alloc, git_dir, is_file, cwd);
}

/// Determine whether `git_dir` is a valid git repository using an explicit `cwd`.
export fn isGitWithCwd(alloc: std.mem.Allocator, git_dir: []const u8, cwd: []const u8): IsGitResult {
    const st = std.posix.stat(git_dir) catch return IsGitResult { err: DiscoverError.NotFound };
    const is_file = (st.mode & std.posix.S.IFMT) == std.posix.S.IFREG;
    return isGitWithMetadata(alloc, git_dir, is_file, cwd);
}

/// Internal kind classification before final bare/worktree resolution.
enum InternalKind {
    MaybeRepo,
    Submodule,
    LinkedWorkTreeDir,
    WorkTreeGitDir,
}

/// Core repository layout validation given `git_dir`, whether it is a file (gitfile), and `cwd`.
export fn isGitWithMetadata(
    alloc: std.mem.Allocator,
    git_dir: []const u8,
    is_file: bool,
    cwd: []const u8,
): IsGitResult {
    let owned_dot_git: ([]u8)? = null;
    defer {
        if (p := owned_dot_git) alloc.free(p);
    }
    let dot_git: []const u8 = git_dir;
    if (is_file) {
        const private_dir = switch (fromGitdirFile(alloc, git_dir)) {
            .ok => |p| p,
            .err => |e| return IsGitResult { err: e },
        };
        owned_dot_git = private_dir;
        dot_git = private_dir;
    }

    // 1. Validate HEAD
    const head_path = joinPath(alloc, dot_git, "HEAD") orelse return IsGitResult { err: DiscoverError.OutOfMemory };
    defer alloc.free(head_path);
    const head_bytes = switch (readRegularFileWithLimit(alloc, head_path)) {
        .ok => |b| b,
        .err => return IsGitResult { err: DiscoverError.MissingHead },
    };
    defer alloc.free(head_bytes);
    if (!isValidHeadContent(head_bytes)) {
        return IsGitResult { err: DiscoverError.InvalidHead };
    }

    // 2. Resolve common_dir and linked/submodule kind
    let owned_common_dir: ([]u8)? = null;
    defer {
        if (cd := owned_common_dir) alloc.free(cd);
    }
    let common_dir: []const u8 = dot_git;
    let internal_kind = InternalKind.MaybeRepo;
    let work_dir_for_gitdir: ([]u8)? = null;
    errdefer {
        if (wd := work_dir_for_gitdir) alloc.free(wd);
    }

    const commondir_path = joinPath(alloc, dot_git, "commondir") orelse return IsGitResult { err: DiscoverError.OutOfMemory };
    defer alloc.free(commondir_path);

    if (is_file) {
        switch (fromPlainFile(alloc, commondir_path)) {
            .found => |cd_rel| {
                defer alloc.free(cd_rel);
                const joined = joinOrAbs(alloc, dot_git, cd_rel) orelse return IsGitResult { err: DiscoverError.OutOfMemory };
                owned_common_dir = joined;
                common_dir = joined;
                internal_kind = InternalKind.LinkedWorkTreeDir;
            },
            .missing => {
                internal_kind = InternalKind.Submodule;
            },
            .err => return IsGitResult { err: DiscoverError.InvalidCommondir },
        }
    } else {
        switch (fromPlainFile(alloc, commondir_path)) {
            .found => |cd_rel| {
                defer alloc.free(cd_rel);
                const gitdir_file = joinPath(alloc, dot_git, "gitdir") orelse return IsGitResult { err: DiscoverError.OutOfMemory };
                defer alloc.free(gitdir_file);
                switch (fromPlainFileRelativeToFile(alloc, gitdir_file)) {
                    .found => |wt_gitfile| {
                        defer alloc.free(wt_gitfile);
                        const wt = withoutDotGitDir(alloc, wt_gitfile) orelse return IsGitResult { err: DiscoverError.OutOfMemory };
                        const joined = joinOrAbs(alloc, dot_git, cd_rel) orelse {
                            alloc.free(wt);
                            return IsGitResult { err: DiscoverError.OutOfMemory };
                        };
                        owned_common_dir = joined;
                        common_dir = joined;
                        work_dir_for_gitdir = wt;
                        internal_kind = InternalKind.WorkTreeGitDir;
                    },
                    .missing, .err => {},
                }
            },
            .missing, .err => {},
        }
    }

    // 3. Require objects/ and refs/ directories inside common_dir
    const objects_path = joinPath(alloc, common_dir, "objects") orelse return IsGitResult { err: DiscoverError.OutOfMemory };
    defer alloc.free(objects_path);
    if (!pathIsDir(objects_path)) {
        if (wd := work_dir_for_gitdir) alloc.free(wd);
        return IsGitResult { err: DiscoverError.MissingObjectsDir };
    }

    const refs_path = joinPath(alloc, common_dir, "refs") orelse return IsGitResult { err: DiscoverError.OutOfMemory };
    defer alloc.free(refs_path);
    if (!pathIsDir(refs_path)) {
        if (wd := work_dir_for_gitdir) alloc.free(wd);
        return IsGitResult { err: DiscoverError.MissingRefsDir };
    }

    // 4. Produce final RepoKind
    switch (internal_kind) {
        InternalKind.LinkedWorkTreeDir => {
            const dup = alloc.dupe(u8, dot_git) catch return IsGitResult { err: DiscoverError.OutOfMemory };
            return IsGitResult { ok: RepoKind { work_tree: dup } };
        },
        InternalKind.WorkTreeGitDir => {
            return IsGitResult { ok: RepoKind { work_tree_git_dir: work_dir_for_gitdir.? } };
        },
        InternalKind.Submodule => {
            const dup = alloc.dupe(u8, dot_git) catch return IsGitResult { err: DiscoverError.OutOfMemory };
            return IsGitResult { ok: RepoKind { submodule: dup } };
        },
        InternalKind.MaybeRepo => {
            let conformed_owned: ([]u8)? = null;
            defer {
                if (c := conformed_owned) alloc.free(c);
            }
            let conformed: []const u8 = git_dir;
            if (std.mem.eql(u8, git_dir, ".")) {
                if (rp := realpathOpts(alloc, git_dir, cwd, MAX_SYMLINKS)) {
                    let rp_mut = rp;
                    defer rp_mut.deinit();
                    if (dup := alloc.dupe(u8, rp_mut.slice()) catch null) {
                        conformed_owned = dup;
                        conformed = dup;
                    }
                }
            } else {
                if (norm := normalize(alloc, git_dir, cwd)) {
                    let norm_mut = norm;
                    defer norm_mut.deinit();
                    if (dup := alloc.dupe(u8, norm_mut.slice()) catch null) {
                        conformed_owned = dup;
                        conformed = dup;
                    }
                }
            }

            if (isBare(alloc, conformed) || hasGitExtension(conformed)) {
                return IsGitResult { ok: RepoKind { possibly_bare: {} } };
            }
            if (rk := repositoryKind(conformed)) {
                if (rk == RepositoryKind.Submodule) {
                    return IsGitResult { ok: RepoKind { submodule_git_dir: {} } };
                }
            }
            if (base := fileName(conformed)) {
                if (std.mem.eql(u8, base, DOT_GIT_DIR)) {
                    return IsGitResult { ok: RepoKind { work_tree: null } };
                }
            }
            return IsGitResult { ok: RepoKind { possibly_bare: {} } };
        },
    }
}
