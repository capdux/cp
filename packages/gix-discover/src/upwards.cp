// Upwards git repository discovery with ceiling dirs, filesystem boundary, and trust policy.
// Ported 1:1 from `gix-discover/src/upwards/mod.rs`, `types.rs`, and `util.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { stat } from "cap:sys";
import { Trust } from "gix-sec";
import {
    fileName,
    parentDir,
    isAbsolute,
    normalize,
    normalizeAndClean,
    realpath,
    realpathOpts,
    MAX_SYMLINKS,
} from "gix-path";
import { currentDir } from "gix-fs";
import { DOT_GIT_DIR, DiscoverError } from "./parse.cp";
import { joinPath, joinOrAbs } from "./path.cp";
import {
    RepoKind,
    RepoPath,
    TrustFromPathFn,
    defaultTrustFromPath,
    repositoryTrustWith,
} from "./repository.cp";
import { isGitWithCwd, isGitWithMetadata } from "./is.cp";

/// How discovery determines and validates repository trust.
/// Mirrors `gix_discover::upwards::TrustPolicy`.
export union(enum) TrustPolicy {
    required: Trust,
    assume: Trust,

    pub static fn default(): TrustPolicy {
        return TrustPolicy { required: Trust.Reduced };
    }
}

/// Options guiding upwards repository discovery.
/// Mirrors `gix_discover::upwards::Options`.
export struct Options {
    pub trust: TrustPolicy,
    pub ceiling_dirs: []const []const u8,
    pub match_ceiling_dir_or_error: bool,
    pub cross_fs: bool,
    pub dot_git_only: bool,
    pub current_dir: ([]const u8)?,

    pub static fn default(): Options {
        return Options {
            trust: TrustPolicy.default(),
            ceiling_dirs: &[],
            match_ceiling_dir_or_error: true,
            cross_fs: false,
            dot_git_only: false,
            current_dir: null,
        };
    }
}

/// Successful upwards discovery outcome `(path, trust)`.
export struct DiscoverOutcome {
    pub path: RepoPath,
    pub trust: Trust,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.path.deinit(alloc);
    }
}

/// Result of `upwards()` / `upwardsOpts()`.
export union(enum) DiscoverResult {
    ok: DiscoverOutcome,
    err: DiscoverError,
}

/// Parse a `:`-separated `GIT_CEILING_DIRECTORIES` string into owned absolute paths.
/// Mirrors `gix_discover::upwards::types::parse_ceiling_dirs`.
export fn parseCeilingDirs(alloc: std.mem.Allocator, raw: []const u8): std.ArrayList([]u8) {
    let out: std.ArrayList([]u8) = .empty;
    let should_normalize = true;
    let pos: usize = 0;

    while (pos <= raw.len) {
        let end = pos;
        while (end < raw.len && raw[end] != ':') end += 1;
        const entry = raw[pos..end];
        pos = end + 1;

        if (entry.len == 0) {
            should_normalize = false;
            continue;
        }
        if (!isAbsolute(entry)) continue;

        if (should_normalize) {
            let rp_mut = realpath(alloc, entry);
            if (rp_mut.isOk()) {
                defer rp_mut.deinit();
                const dup = unsafe { alloc.dupe(u8, rp_mut.asSlice()) } catch continue;
                out.append(alloc, dup) catch unsafe { alloc.free(dup); }
                continue;
            }
        }
        const dup = unsafe { alloc.dupe(u8, entry) } catch continue;
        out.append(alloc, dup) catch unsafe { alloc.free(dup); }
    }
    return out;
}

/// Count path components in a normalized relative or absolute path.
fn countComponents(p: []const u8): usize {
    let count: usize = 0;
    let i: usize = 0;
    while (i < p.len) {
        while (i < p.len && p[i] == '/') i += 1;
        if (i >= p.len) break;
        count += 1;
        while (i < p.len && p[i] != '/') i += 1;
    }
    return count;
}

/// Strip `prefix` from `path_str` on a component boundary, returning the relative remainder.
fn stripPathPrefix(path_str: []const u8, prefix: []const u8): ([]const u8)? {
    if (std.mem.eql(u8, prefix, "/")) {
        if (path_str.len > 0 && path_str[0] == '/') return path_str[1..];
        return null;
    }
    let clean_prefix = prefix;
    while (clean_prefix.len > 1 && clean_prefix[clean_prefix.len - 1] == '/') {
        clean_prefix = clean_prefix[0..(clean_prefix.len - 1)];
    }
    if (!std.mem.startsWith(u8, path_str, clean_prefix)) return null;
    if (path_str.len == clean_prefix.len) return "";
    if (path_str[clean_prefix.len] == '/') return path_str[(clean_prefix.len + 1)..];
    return null;
}

/// Shorten an absolute `.../.git` path to `../../.git` relative to `cwd` when shorter.
/// Mirrors `gix_discover::upwards::util::shorten_path_with_cwd`.
export fn shortenPathWithCwd(alloc: std.mem.Allocator, cursor: []const u8, cwd: []const u8): ([]u8)? {
    const parent = parentDir(cursor) orelse return unsafe { alloc.dupe(u8, cursor) } catch null;
    if (rel := stripPathPrefix(cwd, parent)) {
        const rel_comps = countComponents(rel);
        if (rel_comps * 2 < cursor.len) {
            let buf = OwnedBytes.init(alloc);
            for (i of 0..rel_comps) {
                * = i;
                buf.appendSlice("../") catch return null;
            }
            buf.appendSlice(DOT_GIT_DIR) catch return null;
            return buf.toOwnedSlice() catch null;
        }
    }
    return unsafe { alloc.dupe(u8, cursor) } catch null;
}

/// Find the minimum number of parent components between `search_dir` and any entry in `ceiling_dirs`.
/// Mirrors `gix_discover::upwards::util::find_ceiling_height`.
export fn findCeilingHeight(
    alloc: std.mem.Allocator,
    search_dir: []const u8,
    ceiling_dirs: []const []const u8,
    cwd: []const u8,
): usize? {
    if (ceiling_dirs.len == 0) return null;

    let search_owned: ([]u8)? = null;
    defer {
        if (s := search_owned) unsafe { alloc.free(s); }
    }
    let eff_search: []const u8 = search_dir;
    if (!isAbsolute(search_dir)) {
        let rp = realpathOpts(alloc, search_dir, cwd, MAX_SYMLINKS);
        if (!rp.isOk()) return null;
        defer rp.deinit();
        const dup = unsafe { alloc.dupe(u8, rp.asSlice()) } catch return null;
        search_owned = dup;
        eff_search = dup;
    }

    let min_height: usize? = null;
    for (cdir of ceiling_dirs) {
        let norm1 = normalize(alloc, cdir, cwd) orelse continue;
        defer norm1.deinit();

        let eff_ceil_owned: ([]u8)? = null;
        defer {
            if (p := eff_ceil_owned) unsafe { alloc.free(p); }
        }
        let eff_ceil: []const u8 = norm1.asSlice();
        if (!isAbsolute(eff_ceil)) {
            const joined = joinPath(alloc, cwd, eff_ceil) orelse continue;
            defer { unsafe { alloc.free(joined); } }
            let norm2 = normalize(alloc, joined, cwd) orelse continue;
            defer norm2.deinit();
            eff_ceil_owned = unsafe { alloc.dupe(u8, norm2.asSlice()) } catch continue;
            eff_ceil = eff_ceil_owned.?;
        }

        if (rel := stripPathPrefix(eff_search, eff_ceil)) {
            const h = countComponents(rel);
            if (h > 0) {
                if (cur := min_height) {
                    if (h < cur) min_height = h;
                } else {
                    min_height = h;
                }
            }
        }
    }
    return min_height;
}

/// Return the Unix device ID (`st_dev`) for `path_str`.
export fn deviceIdOfPath(path_str: []const u8): u64? {
    const eff = if (path_str.len == 0) "." else path_str;
    const st = stat(eff) catch return null;
    return @as(u64, @intCast(st.dev));
}

fn pathContainsParentDir(p: []const u8): bool {
    let i: usize = 0;
    while (i < p.len) {
        while (i < p.len && p[i] == '/') i += 1;
        const start = i;
        while (i < p.len && p[i] != '/') i += 1;
        if (i - start == 2 && p[start] == '.' && p[start + 1] == '.') return true;
    }
    return false;
}

fn resolvedForParentTraversal(alloc: std.mem.Allocator, directory: []const u8, cwd: []const u8): ([]u8)? {
    let resolved_cow = realpathOpts(alloc, directory, cwd, MAX_SYMLINKS);
    if (!resolved_cow.isOk()) return null;
    defer resolved_cow.deinit();
    const resolved = resolved_cow.asSlice();
    const abs = joinOrAbs(alloc, cwd, directory) orelse return null;
    defer { unsafe { alloc.free(abs); } }
    let cleaned = normalizeAndClean(alloc, abs, cwd) orelse return null;
    defer cleaned.deinit();
    if (std.mem.eql(u8, cleaned.asSlice(), resolved)) return null;
    return unsafe { alloc.dupe(u8, resolved) } catch null;
}

/// Probe result from `SearchPath.probeRepository`.
struct ProbeResult {
    pub kind: RepoKind,
    pub appended_dot_git: bool,
}

/// Discover a git repository in `directory` or any of its parent directories using default options.
/// Mirrors `gix_discover::upwards`.
export fn upwards(alloc: std.mem.Allocator, directory: []const u8): DiscoverResult {
    return upwardsOpts(alloc, directory, Options.default());
}

/// Discover a git repository with explicit `Options`.
/// Mirrors `gix_discover::upwards_opts`.
export fn upwardsOpts(alloc: std.mem.Allocator, directory: []const u8, options: Options): DiscoverResult {
    let dummy: u8 = 0;
    return upwardsOptsWithTrust(alloc, directory, options, unsafe { @ptrCast(&dummy) }, defaultTrustFromPath);
}

/// Testable upwards discovery accepting a custom `trust_fn`.
export fn upwardsOptsWithTrust(
    alloc: std.mem.Allocator,
    directory: []const u8,
    options: Options,
    trust_ctx: *anyopaque,
    trust_fn: TrustFromPathFn,
): DiscoverResult {
    let owned_cwd: ([]const u8)? = null;
    defer {
        if (c := owned_cwd) unsafe { alloc.free(c); }
    }
    let cwd: []const u8 = "";
    if (provided := options.current_dir) {
        cwd = provided;
    } else {
        const fetched = currentDir(alloc, false) orelse return DiscoverResult { err: DiscoverError.IoError };
        owned_cwd = fetched;
        cwd = fetched;
    }

    let logical_cow = normalize(alloc, directory, cwd) orelse return DiscoverResult { err: DiscoverError.PathEscapesRoot };
    defer logical_cow.deinit();
    const logical = unsafe { alloc.dupe(u8, logical_cow.asSlice()) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
    defer { unsafe { alloc.free(logical); } }

    const dir_to_access = joinOrAbs(alloc, cwd, directory) orelse return DiscoverResult { err: DiscoverError.OutOfMemory };
    defer { unsafe { alloc.free(dir_to_access); } }

    const start_st = stat(dir_to_access) catch return DiscoverResult { err: DiscoverError.NotFound };
    if ((start_st.mode & std.posix.S.IFMT) != std.posix.S.IFDIR) {
        return DiscoverResult { err: DiscoverError.NotADirectory };
    }
    const initial_device: u64 = @as(u64, @intCast(start_st.dev));

    const resolved_opt = resolvedForParentTraversal(alloc, directory, cwd);
    defer {
        if (r := resolved_opt) unsafe { alloc.free(r); }
    }

    let current = unsafe { alloc.dupe(u8, logical) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
    defer { unsafe { alloc.free(current); } }
    let physical_steps: usize? = null;

    if (pathContainsParentDir(directory)) {
        if (r := resolved_opt) {
            unsafe { alloc.free(current); }
            current = unsafe { alloc.dupe(u8, r) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
            physical_steps = 0;
        }
    }

    let max_height: usize? = null;
    if (options.ceiling_dirs.len > 0) {
        let search_for_ceil: []const u8 = logical;
        if (r := resolved_opt) {
            search_for_ceil = r;
        }
        max_height = findCeilingHeight(alloc, search_for_ceil, options.ceiling_dirs, cwd);
        if (max_height == null && options.match_ceiling_dir_or_error) {
            return DiscoverResult { err: DiscoverError.NoCeilingMatch };
        }
    }

    let height: usize = 0;
    while (true) {
        if (mh := max_height) {
            if (height > mh) return DiscoverResult { err: DiscoverError.NoGitRepositoryWithinCeiling };
        }

        if (!options.cross_fs) {
            const dev = deviceIdOfPath(current) orelse return DiscoverResult { err: DiscoverError.IoError };
            if (dev != initial_device) return DiscoverResult { err: DiscoverError.NoGitRepositoryWithinFs };
        }

        // Probe current directory
        let probe: ProbeResult? = null;
        let started_as_dot_git = false;
        if (b := fileName(current)) {
            started_as_dot_git = std.mem.eql(u8, b, DOT_GIT_DIR);
        }
        if (started_as_dot_git) {
            switch (isGitWithCwd(alloc, current, cwd)) {
                .ok => |k| {
                    probe = ProbeResult { kind: k, appended_dot_git: false };
                },
                .err => {},
            }
        } else {
            const dot_git = joinPath(alloc, current, DOT_GIT_DIR) orelse return DiscoverResult { err: DiscoverError.OutOfMemory };
            switch (isGitWithCwd(alloc, dot_git, cwd)) {
                .ok => |k| {
                    unsafe { alloc.free(current); }
                    current = dot_git;
                    probe = ProbeResult { kind: k, appended_dot_git: true };
                },
                .err => {
                    unsafe { alloc.free(dot_git); }
                    if (!options.dot_git_only) {
                        switch (isGitWithMetadata(alloc, current, false, cwd)) {
                            .ok => |k| {
                                probe = ProbeResult { kind: k, appended_dot_git: false };
                            },
                            .err => {},
                        }
                    }
                },
            }
        }

        if (pr := probe) {
            let kind = pr.kind;
            defer kind.deinit(alloc);

            // Evaluate TrustPolicy
            let final_trust: Trust = Trust.Reduced;
            switch (options.trust) {
                .assume => |t| {
                    final_trust = t;
                },
                .required => |req| {
                    let git_dir_for_trust: []const u8 = current;
                    let work_dir_for_trust: ([]const u8)? = null;
                    switch (kind) {
                        .submodule => |gd| {
                            git_dir_for_trust = gd;
                            work_dir_for_trust = parentDir(current);
                        },
                        .work_tree => |maybe_gd| {
                            if (gd := maybe_gd) git_dir_for_trust = gd;
                            work_dir_for_trust = parentDir(current);
                        },
                        .work_tree_git_dir => |wd| {
                            work_dir_for_trust = wd;
                        },
                        .possibly_bare, .submodule_git_dir => {},
                    }
                    const tres = repositoryTrustWith(
                        alloc,
                        git_dir_for_trust,
                        work_dir_for_trust,
                        cwd,
                        current,
                        null,
                        trust_ctx,
                        trust_fn,
                    );
                    const computed = switch (tres) {
                        .ok => |t| t,
                        .err => |e| return DiscoverResult { err: e },
                    };
                    if (computed.cmp(req) < 0) {
                        return DiscoverResult { err: DiscoverError.NoTrustedGitRepository };
                    }
                    final_trust = computed;
                },
            }

            // Shorten candidate relative to cwd when caller passed a relative path
            let candidate_owned: ([]u8)? = null;
            defer {
                if (co := candidate_owned) unsafe { alloc.free(co); }
            }
            let candidate_path: []const u8 = current;
            if (!isAbsolute(directory) && isAbsolute(current) && pr.appended_dot_git) {
                if (short := shortenPathWithCwd(alloc, current, cwd)) {
                    candidate_owned = short;
                    candidate_path = short;
                }
            }

            const repo_path = RepoPath.fromDotGitDir(alloc, candidate_path, kind, cwd) orelse {
                return DiscoverResult { err: DiscoverError.PathEscapesRoot };
            };
            return DiscoverResult { ok: DiscoverOutcome { path: repo_path, trust: final_trust } };
        }

        if (height == 0 && physical_steps == null) {
            if (r := resolved_opt) {
                unsafe { alloc.free(current); }
                current = unsafe { alloc.dupe(u8, r) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
                physical_steps = 0;
            }
        }

        if (current.len == 0 || std.mem.eql(u8, current, ".")) {
            unsafe { alloc.free(current); }
            current = unsafe { alloc.dupe(u8, cwd) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
        }

        if (par := parentDir(current)) {
            const next_cur = unsafe { alloc.dupe(u8, par) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
            unsafe { alloc.free(current); }
            current = next_cur;
            if (steps := physical_steps) physical_steps = steps + 1;
        } else {
            if (isAbsolute(current)) {
                return DiscoverResult { err: DiscoverError.NoGitRepository };
            }
            let norm = normalize(alloc, current, cwd) orelse return DiscoverResult { err: DiscoverError.PathEscapesRoot };
            defer norm.deinit();
            const next_cur = unsafe { alloc.dupe(u8, norm.asSlice()) } catch return DiscoverResult { err: DiscoverError.OutOfMemory };
            unsafe { alloc.free(current); }
            current = next_cur;
        }
        height += 1;
    }
}
