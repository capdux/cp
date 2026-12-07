// Repository path, repository kind, and multi-path trust verification.
// Ported 1:1 from `gix-discover/src/repository.rs`.

const std = @import("std");
import { Trust, TrustResult, OwnershipError } from "gix-sec";
import { fileName, parentDir, normalize } from "gix-path";
import { joinPath } from "gix-fs";
import { DOT_GIT_DIR, DiscoverError } from "./parse.cp";
import { fromPlainFile, withoutDotGitDir, joinOrAbs } from "./path.cp";

/// The kind of discovered git repository.
/// Mirrors `gix_discover::repository::Kind`.
export union RepoKind {
    possibly_bare: void,
    work_tree: ([]u8)?,
    work_tree_git_dir: []u8,
    submodule: []u8,
    submodule_git_dir: void,

    pub fn isBare(): bool {
        switch (_) {
            .possibly_bare => return true,
            else => return false,
        }
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .work_tree => |maybe| {
                if (p := maybe) alloc.free(p);
            },
            .work_tree_git_dir => |p| alloc.free(p),
            .submodule => |p| alloc.free(p),
            .possibly_bare, .submodule_git_dir => {},
        }
    }
}

/// Linked worktree directory pair (`work_dir`, `git_dir`).
export struct LinkedWorkTreePaths {
    pub work_dir: []u8,
    pub git_dir: []u8,
}

/// Result of splitting a `RepoPath` into `(git_dir, work_tree?)`.
export struct SplitRepoDirs {
    pub git_dir: []u8,
    pub work_tree: ([]u8)?,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        alloc.free(_.git_dir);
        if (wt := _.work_tree) alloc.free(wt);
    }
}

fn endsWithParentDir(p: []const u8): bool {
    if (base := fileName(p)) {
        return std.mem.eql(u8, base, "..");
    }
    return false;
}

fn normalizeOnTrailingDotDot(alloc: std.mem.Allocator, dir: []const u8, cwd: []const u8): ([]u8)? {
    if (!endsWithParentDir(dir)) {
        return alloc.dupe(u8, dir) catch null;
    }
    let norm = normalize(alloc, dir, cwd) orelse return null;
    defer norm.deinit();
    return alloc.dupe(u8, norm.slice()) catch null;
}

/// A repository path pointing either to a work tree or the `.git` repository itself.
/// Mirrors `gix_discover::repository::Path`.
export union RepoPath {
    linked_work_tree: LinkedWorkTreePaths,
    work_tree: []u8,
    repository: []u8,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        switch (_.*) {
            .linked_work_tree => |lw| {
                alloc.free(lw.work_dir);
                alloc.free(lw.git_dir);
            },
            .work_tree => |p| alloc.free(p),
            .repository => |p| alloc.free(p),
        }
    }

    /// Borrow the primary path (`work_tree`, `repository`, or `linked_work_tree.git_dir`).
    pub fn asPath(): []const u8 {
        switch (_) {
            .linked_work_tree => |lw| return lw.git_dir,
            .work_tree => |p| return p,
            .repository => |p| return p,
        }
    }

    /// Instantiate a `RepoPath` from `dir` (the `.git` path), `kind`, and `current_dir`.
    /// Mirrors `gix_discover::repository::Path::from_dot_git_dir`.
    pub static fn fromDotGitDir(
        alloc: std.mem.Allocator,
        dir: []const u8,
        repo_kind: RepoKind,
        current_dir: []const u8,
    ): RepoPath? {
        switch (repo_kind) {
            .submodule => |git_dir| {
                let norm_git = normalize(alloc, git_dir, current_dir) orelse return null;
                defer norm_git.deinit();
                const norm_git_dup = alloc.dupe(u8, norm_git.slice()) catch return null;
                const norm_dir = normalizeOnTrailingDotDot(alloc, dir, current_dir) orelse {
                    alloc.free(norm_git_dup);
                    return null;
                };
                defer alloc.free(norm_dir);
                const work_dir = withoutDotGitDir(alloc, norm_dir) orelse {
                    alloc.free(norm_git_dup);
                    return null;
                };
                return RepoPath {
                    linked_work_tree: LinkedWorkTreePaths { work_dir: work_dir, git_dir: norm_git_dup },
                };
            },
            .submodule_git_dir => {
                const dup = alloc.dupe(u8, dir) catch return null;
                return RepoPath { repository: dup };
            },
            .work_tree_git_dir => |work_dir| {
                const gdup = alloc.dupe(u8, dir) catch return null;
                const wdup = alloc.dupe(u8, work_dir) catch {
                    alloc.free(gdup);
                    return null;
                };
                return RepoPath {
                    linked_work_tree: LinkedWorkTreePaths { work_dir: wdup, git_dir: gdup },
                };
            },
            .work_tree => |linked_git_dir| {
                if (gdir := linked_git_dir) {
                    const gdup = alloc.dupe(u8, gdir) catch return null;
                    const norm_dir = normalizeOnTrailingDotDot(alloc, dir, current_dir) orelse {
                        alloc.free(gdup);
                        return null;
                    };
                    defer alloc.free(norm_dir);
                    const work_dir = withoutDotGitDir(alloc, norm_dir) orelse {
                        alloc.free(gdup);
                        return null;
                    };
                    return RepoPath {
                        linked_work_tree: LinkedWorkTreePaths { work_dir: work_dir, git_dir: gdup },
                    };
                }
                const norm_dir = normalizeOnTrailingDotDot(alloc, dir, current_dir) orelse return null;
                defer alloc.free(norm_dir);
                const stripped = withoutDotGitDir(alloc, norm_dir) orelse return null;
                if (stripped.len == 0) {
                    alloc.free(stripped);
                    const dot = alloc.dupe(u8, ".") catch return null;
                    return RepoPath { work_tree: dot };
                }
                return RepoPath { work_tree: stripped };
            },
            .possibly_bare => {
                const dup = alloc.dupe(u8, dir) catch return null;
                return RepoPath { repository: dup };
            },
        }
    }

    /// Return the `RepoKind` corresponding to this `RepoPath`.
    pub fn kind(alloc: std.mem.Allocator): RepoKind? {
        switch (_) {
            .linked_work_tree => |lw| {
                const gdup = alloc.dupe(u8, lw.git_dir) catch return null;
                return RepoKind { work_tree: gdup };
            },
            .work_tree => return RepoKind { work_tree: null },
            .repository => return RepoKind { possibly_bare: {} },
        }
    }

    /// Split this `RepoPath` into `(git_dir, work_tree?)`. Caller owns returned strings.
    pub fn intoRepositoryAndWorkTreeDirectories(alloc: std.mem.Allocator): SplitRepoDirs? {
        switch (_) {
            .linked_work_tree => |lw| {
                const gdup = alloc.dupe(u8, lw.git_dir) catch return null;
                const wdup = alloc.dupe(u8, lw.work_dir) catch {
                    alloc.free(gdup);
                    return null;
                };
                return SplitRepoDirs { git_dir: gdup, work_tree: wdup };
            },
            .work_tree => |wt| {
                const gdir = joinPath(alloc, wt, DOT_GIT_DIR) orelse return null;
                const wdup = alloc.dupe(u8, wt) catch {
                    alloc.free(gdir);
                    return null;
                };
                return SplitRepoDirs { git_dir: gdir, work_tree: wdup };
            },
            .repository => |repo| {
                const gdup = alloc.dupe(u8, repo) catch return null;
                return SplitRepoDirs { git_dir: gdup, work_tree: null };
            },
        }
    }
}

/// Callback signature for deriving `Trust` from a filesystem path.
export type TrustFromPathFn = fn (*anyopaque, []const u8): TrustResult;

/// Default ownership-based trust resolver delegating to `gix-sec::Trust.fromPathOwnership`.
export fn defaultTrustFromPath(_ctx: *anyopaque, path_str: []const u8): TrustResult {
    return Trust.fromPathOwnership(path_str);
}

/// Result of computing repository trust across all relevant paths.
export union RepoTrustResult {
    ok: Trust,
    err: DiscoverError,
}

/// Determine the minimum ownership trust of `candidate`, `git_dir`, its `commondir`, and existing `work_dir`.
/// Mirrors `gix_discover::repository::trust`.
export fn repositoryTrust(
    alloc: std.mem.Allocator,
    git_dir: []const u8,
    work_dir: ([]const u8)?,
    current_dir: []const u8,
    candidate: []const u8,
    candidate_trust: Trust?,
): RepoTrustResult {
    let dummy: u8 = 0;
    return repositoryTrustWith(
        alloc,
        git_dir,
        work_dir,
        current_dir,
        candidate,
        candidate_trust,
        unsafe { @ptrCast(&dummy) },
        defaultTrustFromPath,
    );
}

/// Testable variant of `repositoryTrust` accepting a custom `trust_fn`.
export fn repositoryTrustWith(
    alloc: std.mem.Allocator,
    git_dir_in: []const u8,
    work_dir: ([]const u8)?,
    current_dir: []const u8,
    candidate_in: []const u8,
    candidate_trust: Trust?,
    ctx: *anyopaque,
    trust_fn: TrustFromPathFn,
): RepoTrustResult {
    const git_dir = joinOrAbs(alloc, current_dir, git_dir_in) orelse {
        return RepoTrustResult { err: DiscoverError.OutOfMemory };
    };
    defer alloc.free(git_dir);

    const candidate = joinOrAbs(alloc, current_dir, candidate_in) orelse {
        return RepoTrustResult { err: DiscoverError.OutOfMemory };
    };
    defer alloc.free(candidate);

    const commondir_file = joinPath(alloc, git_dir, "commondir") orelse {
        return RepoTrustResult { err: DiscoverError.OutOfMemory };
    };
    defer alloc.free(commondir_file);

    let common_dir: ([]u8)? = null;
    defer {
        if (cd := common_dir) alloc.free(cd);
    }
    switch (fromPlainFile(alloc, commondir_file)) {
        .found => |rel| {
            defer alloc.free(rel);
            common_dir = joinOrAbs(alloc, git_dir, rel) orelse {
                return RepoTrustResult { err: DiscoverError.OutOfMemory };
            };
        },
        .missing => {},
        .err => return RepoTrustResult { err: DiscoverError.InvalidCommondir },
    }

    let trust: Trust = Trust.Reduced;
    if (ct := candidate_trust) {
        trust = ct;
    } else {
        const res = trust_fn(ctx, candidate);
        if (!res.ok) return RepoTrustResult { err: DiscoverError.TrustCheckFailed };
        trust = res.value;
    }

    // Check git_dir (only if spelling differs from candidate)
    if (!std.mem.eql(u8, git_dir, candidate)) {
        const res = trust_fn(ctx, git_dir);
        if (!res.ok) return RepoTrustResult { err: DiscoverError.TrustCheckFailed };
        trust = trust.min(res.value);
    }

    // Check common_dir if present
    if (cd := common_dir) {
        const res = trust_fn(ctx, cd);
        if (!res.ok) return RepoTrustResult { err: DiscoverError.TrustCheckFailed };
        trust = trust.min(res.value);
    }

    // Check optional work_dir (missing checkout is allowed)
    if (wd_in := work_dir) {
        const wd = joinOrAbs(alloc, current_dir, wd_in) orelse {
            return RepoTrustResult { err: DiscoverError.OutOfMemory };
        };
        defer alloc.free(wd);
        const res = trust_fn(ctx, wd);
        if (res.ok) {
            trust = trust.min(res.value);
        } else if (res.err_kind != OwnershipError.NotFound) {
            return RepoTrustResult { err: DiscoverError.TrustCheckFailed };
        }
    }

    return RepoTrustResult { ok: trust };
}
