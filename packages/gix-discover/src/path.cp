// Path helpers for inspecting `.git` files, `commondir` files, and classifying repository paths.
// Ported 1:1 from `gix-discover/src/path.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { fstat, FD } from "cap:sys";
import { fileName, parentDir, isAbsolute } from "gix-path";
import {
    DOT_GIT_DIR,
    MODULES,
    MAX_GITFILE_SIZE,
    DiscoverError,
    PathBufResult,
    trimAsciiEnd,
    parseGitdir,
} from "./parse.cp";

export fn joinPath(alloc: std.mem.Allocator, base: []const u8, child: []const u8): ([]u8)? {
    if (base.len == 0) return unsafe { alloc.dupe(u8, child) } catch null;
    if (child.len == 0) return unsafe { alloc.dupe(u8, base) } catch null;
    const has_sep = base[base.len - 1] == '/' || base[base.len - 1] == '\\';
    const total = base.len + child.len + (if (has_sep) @as(usize, 0) else @as(usize, 1));
    let buf = unsafe { alloc.alloc(u8, total) } catch return null;
    @memcpy(buf[0..base.len], base);
    let pos = base.len;
    if (!has_sep) {
        buf[pos] = '/';
        pos += 1;
    }
    @memcpy(buf[pos..total], child);
    return buf;
}

/// The kind of repository inferred exclusively from its `git_dir` path components.
/// Mirrors `gix_discover::path::RepositoryKind`.
export enum RepositoryKind {
    /// Resides in `.git/modules/`.
    Submodule,
    /// Resides in `.git/worktrees/`.
    LinkedWorktree,
    /// Named `.git`.
    Common,
}

/// Optional path-reading result distinguishing missing file (`missing`) from error (`err`).
export union(enum) OptionalPathResult {
    found: []u8,
    missing: void,
    err: DiscoverError,
}

/// Read a regular file with a 64 KiB safety cap.
export fn readRegularFileWithLimit(alloc: std.mem.Allocator, path_str: []const u8): PathBufResult {
    const zpath = alloc.dupeSentinel(u8, path_str, 0) catch return PathBufResult { err: DiscoverError.OutOfMemory };
    defer { unsafe { alloc.free(zpath); } }
    const fd = std.c.open(zpath.ptr, .{ .ACCMODE = .RDONLY }, @as(std.c.mode_t, 0));
    if (fd < 0) {
        const e = std.posix.errno(fd);
        if (e == .NOENT || e == .NOTDIR) {
            return PathBufResult { err: DiscoverError.NotFound };
        }
        return PathBufResult { err: DiscoverError.IoError };
    }
    defer * = std.c.close(fd);

    const st = fstat(FD { raw: fd }) catch return PathBufResult { err: DiscoverError.IoError };
    if (st.size > MAX_GITFILE_SIZE) {
        return PathBufResult { err: DiscoverError.FileTooLarge };
    }

    let out = OwnedBytes.init(alloc);

    let buf: [4096]u8 = undefined;
    while (true) {
        const n_raw = std.c.read(fd, &buf, buf.len);
        if (n_raw < 0) return PathBufResult { err: DiscoverError.IoError };
        const n: usize = @intCast(n_raw);
        if (n == 0) break;
        if (out.items.len + n > MAX_GITFILE_SIZE) {
            out.deinit();
            return PathBufResult { err: DiscoverError.FileTooLarge };
        }
        out.appendSlice(buf[0..n]) catch {
            out.deinit();
            return PathBufResult { err: DiscoverError.OutOfMemory };
        };
    }

    const owned = out.toOwnedSlice() catch {
        out.deinit();
        return PathBufResult { err: DiscoverError.OutOfMemory };
    };
    return PathBufResult { ok: owned };
}

/// Read a plain path file, returning `.missing` if not found, trimming trailing whitespace.
fn readPlainFileContent(alloc: std.mem.Allocator, path_str: []const u8): OptionalPathResult {
    const bytes = switch (readRegularFileWithLimit(alloc, path_str)) {
        .ok => |b| b,
        .err => |e| {
            if (e == DiscoverError.NotFound) return OptionalPathResult { missing: {} };
            return OptionalPathResult { err: e };
        },
    };
    defer { unsafe { alloc.free(bytes); } }

    const trimmed = trimAsciiEnd(bytes);
    if (trimmed.len == 0) {
        return OptionalPathResult { err: DiscoverError.EmptyPathFile };
    }
    if (!std.unicode.utf8ValidateSlice(trimmed)) {
        return OptionalPathResult { err: DiscoverError.InvalidGitdirFormat };
    }
    const dup = unsafe { alloc.dupe(u8, trimmed) } catch return OptionalPathResult { err: DiscoverError.OutOfMemory };
    return OptionalPathResult { found: dup };
}

/// Guess the kind of repository by looking at its `git_dir` path components.
/// Mirrors `gix_discover::path::repository_kind`.
export fn repositoryKind(git_dir: []const u8): RepositoryKind? {
    if (base := fileName(git_dir)) {
        if (std.mem.eql(u8, base, DOT_GIT_DIR)) {
            return RepositoryKind.Common;
        }
    }

    // Walk components in reverse, skipping the final component, until we hit `.git`.
    let cur: ([]const u8)? = parentDir(git_dir);
    let last_comp: ([]const u8)? = null;
    let found_dot_git = false;

    while (p := cur) {
        if (name := fileName(p)) {
            if (std.mem.eql(u8, name, DOT_GIT_DIR)) {
                found_dot_git = true;
                break;
            }
            last_comp = name;
        }
        cur = parentDir(p);
    }

    if (!found_dot_git) return null;
    const comp = last_comp orelse return null;
    if (std.mem.eql(u8, comp, MODULES)) return RepositoryKind.Submodule;
    if (std.mem.eql(u8, comp, "worktrees")) return RepositoryKind.LinkedWorktree;
    return null;
}

/// Read a plain path from a file that contains it as its only content, trimming trailing whitespace.
/// Mirrors `gix_discover::path::from_plain_file`.
export fn fromPlainFile(alloc: std.mem.Allocator, path_str: []const u8): OptionalPathResult {
    return readPlainFileContent(alloc, path_str);
}

/// Read a plain path from `path_str`, resolving relative paths against `path_str`'s parent directory.
/// Mirrors `gix_discover::path::from_plain_file_relative_to_file`.
export fn fromPlainFileRelativeToFile(alloc: std.mem.Allocator, path_str: []const u8): OptionalPathResult {
    const plain = switch (readPlainFileContent(alloc, path_str)) {
        .found => |p| p,
        .missing => return OptionalPathResult { missing: {} },
        .err => |e| return OptionalPathResult { err: e },
    };

    if (isAbsolute(plain)) {
        return OptionalPathResult { found: plain };
    }
    defer { unsafe { alloc.free(plain); } }

    const parent = parentDir(path_str) orelse return OptionalPathResult { err: DiscoverError.IoError };
    if (parent.len == 0) {
        const dup = unsafe { alloc.dupe(u8, plain) } catch return OptionalPathResult { err: DiscoverError.OutOfMemory };
        return OptionalPathResult { found: dup };
    }
    const joined = joinPath(alloc, parent, plain) orelse return OptionalPathResult { err: DiscoverError.OutOfMemory };
    return OptionalPathResult { found: joined };
}

/// Read a typical `gitdir: <path>` file from disk and resolve relative targets against the file's parent.
/// Mirrors `gix_discover::path::from_gitdir_file`.
export fn fromGitdirFile(alloc: std.mem.Allocator, path_str: []const u8): PathBufResult {
    const buf = switch (readRegularFileWithLimit(alloc, path_str)) {
        .ok => |b| b,
        .err => |e| return PathBufResult { err: e },
    };
    defer { unsafe { alloc.free(buf); } }

    const gitdir = switch (parseGitdir(alloc, buf)) {
        .ok => |g| g,
        .err => |e| return PathBufResult { err: e },
    };
    if (isAbsolute(gitdir)) {
        return PathBufResult { ok: gitdir };
    }

    if (parent := parentDir(path_str)) {
        if (parent.len > 0) {
            defer { unsafe { alloc.free(gitdir); } }
            const joined = joinPath(alloc, parent, gitdir) orelse {
                return PathBufResult { err: DiscoverError.OutOfMemory };
            };
            return PathBufResult { ok: joined };
        }
    }
    return PathBufResult { ok: gitdir };
}

/// Conditionally strip a trailing `.git` component if present.
/// Mirrors `gix_discover::path::without_dot_git_dir`.
export fn withoutDotGitDir(alloc: std.mem.Allocator, path_str: []const u8): ([]u8)? {
    if (base := fileName(path_str)) {
        if (std.mem.eql(u8, base, DOT_GIT_DIR)) {
            if (parent := parentDir(path_str)) {
                return unsafe { alloc.dupe(u8, parent) } catch null;
            }
            return unsafe { alloc.dupe(u8, "") } catch null;
        }
    }
    return unsafe { alloc.dupe(u8, path_str) } catch null;
}

/// Join `base` and `rel`, returning `rel` directly if `rel` is already absolute.
export fn joinOrAbs(alloc: std.mem.Allocator, base: []const u8, rel: []const u8): ([]u8)? {
    if (isAbsolute(rel) || base.len == 0) {
        return unsafe { alloc.dupe(u8, rel) } catch null;
    }
    return joinPath(alloc, base, rel);
}
