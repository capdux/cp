// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Opening, discovering, creating, and initializing Git repositories with permissions and options.
// Ported from `src/open/{mod,options,permissions,repository}.rs`, `src/discover.rs`, `src/create.rs`, and `src/init.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsIsDirectory } from "./types.cp";
import { fsMkdir, fsReadFileSync, fsWriteFileSync } from "./types.cp";
import { Kind as HashKind } from "gix-hash";
import { Trust, Permission } from "gix-sec";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    ThreadSafeRepository,
    RepositoryKind,
    RepoPermissions,
    dupBytes,
    freeBytes,
    gixJoinPath,
    parentDirPath,
    isAbsPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
    envVar,
    defaultBranchName,
} from "./types.cp";
import {
    ConfigSourceKind,
    CacheInitOptions,
    loadConfigFileIfExists,
    applyOverrides,
    applyEnvConfigCount,
    incubateConfigFlags,
    lookupLastEntry,
    isSafeDirectory,
} from "./config_cache.cp";

// ---------------------------------------------------------------------------
// Permissions & Isolated Presets (mirroring src/open/permissions.rs)
// ---------------------------------------------------------------------------

pub struct ConfigPermissions {
    pub system: bool,
    pub git: bool,
    pub user: bool,
    pub env: bool,
    pub includes: bool,
    pub git_binary: bool,

    pub static fn all() -> ConfigPermissions {
        return ConfigPermissions{
            system: true,
            git: true,
            user: true,
            env: true,
            includes: true,
            git_binary: true,
        };
    }

    pub static fn isolated() -> ConfigPermissions {
        return ConfigPermissions{
            system: false,
            git: false,
            user: false,
            env: false,
            includes: false,
            git_binary: false,
        };
    }

    pub static fn secure() -> ConfigPermissions {
        return ConfigPermissions{
            system: true,
            git: true,
            user: false,
            env: false,
            includes: false,
            git_binary: true,
        };
    }
}

pub struct EnvironmentPermissions {
    pub git_dir: Permission,
    pub xdg_config_home: Permission,
    pub home: Permission,
    pub http_transport: Permission,
    pub identity: Permission,
    pub objects: Permission,
    pub ssh_prefix: Permission,

    pub static fn all() -> EnvironmentPermissions {
        return EnvironmentPermissions{
            git_dir: Permission.Allow,
            xdg_config_home: Permission.Allow,
            home: Permission.Allow,
            http_transport: Permission.Allow,
            identity: Permission.Allow,
            objects: Permission.Allow,
            ssh_prefix: Permission.Allow,
        };
    }

    pub static fn isolated() -> EnvironmentPermissions {
        return EnvironmentPermissions{
            git_dir: Permission.Deny,
            xdg_config_home: Permission.Deny,
            home: Permission.Deny,
            http_transport: Permission.Deny,
            identity: Permission.Deny,
            objects: Permission.Deny,
            ssh_prefix: Permission.Deny,
        };
    }
}

pub struct Permissions {
    pub env: EnvironmentPermissions,
    pub config: ConfigPermissions,
    pub git_dir_trust: Trust,

    pub static fn all() -> Permissions {
        return Permissions{
            env: EnvironmentPermissions.all(),
            config: ConfigPermissions.all(),
            git_dir_trust: Trust.Full,
        };
    }

    pub static fn isolated() -> Permissions {
        return Permissions{
            env: EnvironmentPermissions.isolated(),
            config: ConfigPermissions.isolated(),
            git_dir_trust: Trust.Full,
        };
    }

    pub static fn secure() -> Permissions {
        return Permissions{
            env: EnvironmentPermissions.isolated(),
            config: ConfigPermissions.secure(),
            git_dir_trust: Trust.Reduced,
        };
    }

    pub fn toRepoPermissions() -> RepoPermissions {
        return RepoPermissions{
            git_dir: _.git_dir_trust,
            env_git_dir: _.env.git_dir,
            env_identity: _.env.identity,
            env_xdg_config_home: _.env.xdg_config_home,
            env_home: _.env.home,
            env_http_transport: _.env.http_transport,
            env_ssh: _.env.ssh_prefix,
            config_system: _.config.system,
            config_git: _.config.git,
            config_user: _.config.user,
            config_env: _.config.env,
            config_includes: _.config.includes,
        };
    }
}

pub struct Isolated {
    pub static fn permissions() -> Permissions {
        return Permissions.isolated();
    }

    pub static fn openOptions() -> OpenOptions {
        return OpenOptions.isolated();
    }
}

// ---------------------------------------------------------------------------
// OpenOptions (mirroring src/open/options.rs)
// ---------------------------------------------------------------------------

pub struct OpenOptions {
    pub permissions: Permissions,
    pub strict_config: bool,
    pub lossy_config: bool,
    pub open_path_as_is: bool,
    pub check_safe_directory: bool,
    pub cli_overrides: []const []const u8,
    pub api_overrides: []const []const u8,
    pub object_store_slots: usize,
    pub git_dir_trust_override: Trust?,

    pub static fn default() -> OpenOptions {
        let empty: [0][]const u8 = [];
        return OpenOptions{
            permissions: Permissions.all(),
            strict_config: false,
            lossy_config: true,
            open_path_as_is: false,
            check_safe_directory: false,
            cli_overrides: empty[0..0],
            api_overrides: empty[0..0],
            object_store_slots: 32,
            git_dir_trust_override: null,
        };
    }

    pub static fn isolated() -> OpenOptions {
        let opts = OpenOptions.default();
        opts.permissions = Permissions.isolated();
        return opts;
    }

    pub static fn defaults() -> OpenOptions {
        return OpenOptions.default();
    }

    pub fn withStrictConfig(strict: bool) -> OpenOptions {
        let out = _.*;
        out.strict_config = strict;
        out.lossy_config = !strict;
        return out;
    }

    pub fn withOpenPathAsIs(as_is: bool) -> OpenOptions {
        let out = _.*;
        out.open_path_as_is = as_is;
        return out;
    }

    pub fn withCliOverrides(overrides: []const []const u8) -> OpenOptions {
        let out = _.*;
        out.cli_overrides = overrides;
        return out;
    }

    pub fn withConfigOverrides(overrides: []const []const u8) -> OpenOptions {
        let out = _.*;
        out.api_overrides = overrides;
        return out;
    }

    pub fn withPermissions(perms: Permissions) -> OpenOptions {
        let out = _.*;
        out.permissions = perms;
        return out;
    }

    pub fn withTrust(trust: Trust) -> OpenOptions {
        let out = _.*;
        out.git_dir_trust_override = trust;
        return out;
    }
}

// ---------------------------------------------------------------------------
// CreateOptions & DiscoverOptions (mirroring src/create.rs, src/discover.rs)
// ---------------------------------------------------------------------------

pub enum CreateKind {
    Bare,
    WithWorktree,
}

pub struct CreateOptions {
    pub kind: CreateKind,
    pub object_hash: HashKind,
    pub default_branch: ([]const u8)?,
    pub destination_must_be_empty: bool,
    pub open_options: OpenOptions,

    pub static fn bare() -> CreateOptions {
        return CreateOptions{
            kind: CreateKind.Bare,
            object_hash: HashKind.Sha1,
            default_branch: null,
            destination_must_be_empty: false,
            open_options: OpenOptions.default(),
        };
    }

    pub static fn withWorktree() -> CreateOptions {
        return CreateOptions{
            kind: CreateKind.WithWorktree,
            object_hash: HashKind.Sha1,
            default_branch: null,
            destination_must_be_empty: false,
            open_options: OpenOptions.default(),
        };
    }

    pub static fn defaults() -> CreateOptions {
        return CreateOptions.withWorktree();
    }

    pub fn withObjectHash(hash: HashKind) -> CreateOptions {
        let out = _.*;
        out.object_hash = hash;
        return out;
    }

    pub fn withDefaultBranch(branch: []const u8) -> CreateOptions {
        let out = _.*;
        out.default_branch = branch;
        return out;
    }
}

pub struct DiscoverOptions {
    pub ceiling_dirs: []const []const u8,
    pub match_ceiling_dir_or_error: bool,
    pub cross_fs: bool,
    pub dot_git_only: bool,
    pub required_trust: Trust?,
    pub open_options: OpenOptions,

    pub static fn default() -> DiscoverOptions {
        let empty: [0][]const u8 = [];
        return DiscoverOptions{
            ceiling_dirs: empty[0..0],
            match_ceiling_dir_or_error: false,
            cross_fs: false,
            dot_git_only: false,
            required_trust: null,
            open_options: OpenOptions.default(),
        };
    }

    pub fn withCeilingDirs(dirs: []const []const u8) -> DiscoverOptions {
        let out = _.*;
        out.ceiling_dirs = dirs;
        return out;
    }

    pub fn withDotGitOnly(only: bool) -> DiscoverOptions {
        let out = _.*;
        out.dot_git_only = only;
        return out;
    }
}

// ---------------------------------------------------------------------------
// Result Types
// ---------------------------------------------------------------------------

pub struct RepoResult {
    pub repo: Repository?,
    pub err: GixError,

    pub static fn ok(repo: Repository) -> RepoResult {
        return RepoResult{ repo: repo, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> RepoResult {
        return RepoResult{ repo: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.repo != null;
    }
}

pub struct ThreadSafeRepoResult {
    pub repo: ThreadSafeRepository?,
    pub err: GixError,

    pub static fn ok(repo: ThreadSafeRepository) -> ThreadSafeRepoResult {
        return ThreadSafeRepoResult{ repo: repo, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> ThreadSafeRepoResult {
        return ThreadSafeRepoResult{ repo: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.repo != null;
    }
}

// ---------------------------------------------------------------------------
// Internal Repository Layout Detection & Validation
// ---------------------------------------------------------------------------

pub struct ResolvedGitPaths {
    pub git_dir: []u8,
    pub work_dir: ([]u8)?,
    pub common_dir: ([]u8)?,
    pub kind: RepositoryKind,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.git_dir);
        if (w := _.work_dir) freeBytes(allocator, w);
        if (c := _.common_dir) freeBytes(allocator, c);
    }
}

/// Check if a directory looks like a valid Git directory (`HEAD` + `objects` or `refs`).
pub fn isGitDir(allocator: std.mem.Allocator, path: []const u8) -> bool {
    if (!fsIsDirectory(path)) return false;
    const head_path = gixJoinPath(allocator, path, "HEAD") orelse return false;
    defer { unsafe { allocator.free(head_path); } }
    if (!fsExists(head_path)) return false;

    const objs_path = gixJoinPath(allocator, path, "objects") orelse return false;
    defer { unsafe { allocator.free(objs_path); } }
    const refs_path = gixJoinPath(allocator, path, "refs") orelse return false;
    defer { unsafe { allocator.free(refs_path); } }
    return fsIsDirectory(objs_path) or fsIsDirectory(refs_path);
}

/// Parse a `.git` file containing `gitdir: <target>`.
pub fn parseDotGitFile(allocator: std.mem.Allocator, dot_git_file: []const u8) -> ([]u8)? {
    const content = fsReadFileSync(allocator, dot_git_file) catch return null;
    defer { unsafe { allocator.free(content); } }
    const trimmed = trimAsciiWhitespace(content);
    if (!startsWith(trimmed, "gitdir:")) return null;
    const raw_target = trimAsciiWhitespace(trimmed[7..]);
    if (raw_target.len == 0) return null;
    if (isAbsPath(raw_target)) {
        return dupBytes(allocator, raw_target);
    }
    const base_dir = parentDirPath(dot_git_file) orelse ".";
    return gixJoinPath(allocator, base_dir, raw_target);
}

/// Resolve `commondir` file inside a linked worktree git directory, if present.
pub fn resolveCommonDir(allocator: std.mem.Allocator, git_dir: []const u8) -> ([]u8)? {
    const cd_file = gixJoinPath(allocator, git_dir, "commondir") orelse return null;
    defer { unsafe { allocator.free(cd_file); } }
    if (!fsExists(cd_file)) return null;
    const content = fsReadFileSync(allocator, cd_file) catch return null;
    defer { unsafe { allocator.free(content); } }
    const rel = trimAsciiWhitespace(content);
    if (rel.len == 0) return null;
    if (isAbsPath(rel)) return dupBytes(allocator, rel);
    return gixJoinPath(allocator, git_dir, rel);
}

/// Resolve a user-supplied path into `(git_dir, work_dir, common_dir, kind)`.
pub fn resolveGitPaths(allocator: std.mem.Allocator, path: []const u8, open_as_is: bool) -> OpenPathsRes1 {
    if (!fsExists(path)) {
        return .{
            paths: null,
            err: GixError.withDetail(GixErrorKind.NotFound, "repository path does not exist", path),
        };
    }

    // Case 1: Path is a `.git` file (linked worktree or submodule)
    if (!fsIsDirectory(path)) {
        const target = parseDotGitFile(allocator, path) orelse {
            return .{
                paths: null,
                err: GixError.withDetail(GixErrorKind.NotARepository, "not a valid .git file", path),
            };
        };
        const wd = parentDirPath(path);
        let wd_dup: ([]u8)? = null;
        if (w := wd) wd_dup = dupBytes(allocator, w);
        const cd = resolveCommonDir(allocator, target);
        const kind = if (cd != null) RepositoryKind.LinkedWorkTree else RepositoryKind.Submodule;
        return .{
            paths: ResolvedGitPaths{
                git_dir: target,
                work_dir: wd_dup,
                common_dir: cd,
                kind: kind,
            },
            err: GixError.ok(),
        };
    }

    // Case 2: Path contains a `.git` child (standard worktree)
    if (!open_as_is) {
        const dot_git = gixJoinPath(allocator, path, ".git") orelse {
            return .{ paths: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        if (fsIsDirectory(dot_git) and isGitDir(allocator, dot_git)) {
            const wd_dup = dupBytes(allocator, path) orelse {
                unsafe { allocator.free(dot_git); }
                return .{ paths: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
            };
            const cd = resolveCommonDir(allocator, dot_git);
            return .{
                paths: ResolvedGitPaths{
                    git_dir: dot_git,
                    work_dir: wd_dup,
                    common_dir: cd,
                    kind: RepositoryKind.Common,
                },
                err: GixError.ok(),
            };
        } else if (fsExists(dot_git) and !fsIsDirectory(dot_git)) {
            const target = parseDotGitFile(allocator, dot_git);
            unsafe { allocator.free(dot_git); }
            if (gd := target) {
                const wd_dup = dupBytes(allocator, path) orelse {
                    unsafe { allocator.free(gd); }
                    return .{ paths: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
                };
                const cd = resolveCommonDir(allocator, gd);
                const kind = if (cd != null) RepositoryKind.LinkedWorkTree else RepositoryKind.Submodule;
                return .{
                    paths: ResolvedGitPaths{
                        git_dir: gd,
                        work_dir: wd_dup,
                        common_dir: cd,
                        kind: kind,
                    },
                    err: GixError.ok(),
                };
            }
        } else {
            unsafe { allocator.free(dot_git); }
        }
    }

    // Case 3: Path itself is a git directory (bare or `.git` directly)
    if (isGitDir(allocator, path)) {
        const gd = dupBytes(allocator, path) orelse {
            return .{ paths: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        const cd = resolveCommonDir(allocator, gd);
        let wd_dup: ([]u8)? = null;
        let kind = RepositoryKind.Bare;
        if (eqBytes(std.fs.path.basename(path), ".git")) {
            if (parent := parentDirPath(path)) {
                wd_dup = dupBytes(allocator, parent);
                kind = RepositoryKind.Common;
            }
        }
        return .{
            paths: ResolvedGitPaths{
                git_dir: gd,
                work_dir: wd_dup,
                common_dir: cd,
                kind: kind,
            },
            err: GixError.ok(),
        };
    }

    return .{
        paths: null,
        err: GixError.withDetail(GixErrorKind.NotARepository, "directory is not a git repository", path),
    };
}

/// Verify `core.repositoryFormatVersion` and `extensions.*` are supported.
pub fn validateRepoFormat(repo: *const Repository) -> GixError {
    if (repo.config.repository_format_version > 1) {
        return GixError.make(
            GixErrorKind.UnsupportedFormat,
            "unsupported core.repositoryFormatVersion (only 0 and 1 are supported)",
        );
    }
    if (repo.config.repository_format_version == 1) {
        for (kv of repo.config_entries.slice()) {
            if (!eqIgnoreAsciiCase(kv.section, "extensions")) continue;
            if (kv.subsection != null) continue;
            if (eqIgnoreAsciiCase(kv.key, "objectFormat") or
                eqIgnoreAsciiCase(kv.key, "worktreeConfig") or
                eqIgnoreAsciiCase(kv.key, "relativeWorktrees") or
                eqIgnoreAsciiCase(kv.key, "partialClone") or
                eqIgnoreAsciiCase(kv.key, "refStorage") or
                eqIgnoreAsciiCase(kv.key, "preciousObjects") or
                eqIgnoreAsciiCase(kv.key, "noop"))
            {
                continue;
            }
            return GixError.withDetail(GixErrorKind.UnsupportedExtension, "unsupported repository extension", kv.key);
        }
    }
    return GixError.ok();
}

// ---------------------------------------------------------------------------
// Open API (`open`, `openOpts`, `openThreadSafe`, `openThreadSafeOpts`)
// ---------------------------------------------------------------------------

pub fn openOpts(allocator: std.mem.Allocator, path: []const u8, opts: OpenOptions) -> RepoResult {
    const resolved = resolveGitPaths(allocator, path, opts.open_path_as_is);
    if (resolved.err.isErr()) return RepoResult.fail(resolved.err);
    let paths = resolved.paths orelse {
        return RepoResult.fail(GixError.make(GixErrorKind.NotARepository, "failed to resolve git paths"));
    };
    defer paths.deinit(allocator);

    let wd_slice: ([]const u8)? = null;
    if (w := paths.work_dir) wd_slice = w;
    let cd_slice: ([]const u8)? = null;
    if (c := paths.common_dir) cd_slice = c;

    let repo = Repository.createOwned(allocator, paths.git_dir, wd_slice, cd_slice, paths.kind) orelse {
        return RepoResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom creating repository"));
    };
    repo.permissions = opts.permissions.toRepoPermissions();

    const cache_opts = CacheInitOptions.fromPermissions(repo.permissions);

    // 1. System config
    if (cache_opts.load_system) {
        * = loadConfigFileIfExists(allocator, "/etc/gitconfig", ConfigSourceKind.System, &repo.config_entries);
    }

    // 2. Global user config (~/.gitconfig and $XDG_CONFIG_HOME/git/config)
    if (cache_opts.load_global) {
        if (xdg := envVar("XDG_CONFIG_HOME")) {
            if (p := gixJoinPath(allocator, xdg, "git/config")) {
                defer { unsafe { allocator.free(p); } }
                * = loadConfigFileIfExists(allocator, p, ConfigSourceKind.UserGlobal, &repo.config_entries);
            }
        }
        if (home := envVar("HOME")) {
            if (p := gixJoinPath(allocator, home, ".gitconfig")) {
                defer { unsafe { allocator.free(p); } }
                * = loadConfigFileIfExists(allocator, p, ConfigSourceKind.UserGlobal, &repo.config_entries);
            }
        }
    }

    // 3. Repository local config (<common_dir>/config)
    const common: []const u8 = repo.common_dir orelse repo.git_dir;
    if (local_cfg := gixJoinPath(allocator, common, "config")) {
        defer { unsafe { allocator.free(local_cfg); } }
        const lerr = loadConfigFileIfExists(allocator, local_cfg, ConfigSourceKind.Local, &repo.config_entries);
        if (lerr.isErr() and opts.strict_config) {
            repo.deinit();
            return RepoResult.fail(lerr);
        }
    }

    // 4. Worktree config (<git_dir>/config.worktree) if enabled
    if (wt_cfg := gixJoinPath(allocator, repo.git_dir, "config.worktree")) {
        defer { unsafe { allocator.free(wt_cfg); } }
        if (fsExists(wt_cfg)) {
            * = loadConfigFileIfExists(allocator, wt_cfg, ConfigSourceKind.Worktree, &repo.config_entries);
        }
    }

    // 5. Env overrides (GIT_CONFIG_COUNT)
    if (cache_opts.load_env) {
        * = applyEnvConfigCount(allocator, &repo.config_entries);
    }

    // 6. CLI & API overrides
    if (opts.cli_overrides.len > 0) {
        const cerr = applyOverrides(allocator, &repo.config_entries, opts.cli_overrides, ConfigSourceKind.Cli);
        if (cerr.isErr()) {
            repo.deinit();
            return RepoResult.fail(cerr);
        }
    }
    if (opts.api_overrides.len > 0) {
        const aerr = applyOverrides(allocator, &repo.config_entries, opts.api_overrides, ConfigSourceKind.Api);
        if (aerr.isErr()) {
            repo.deinit();
            return RepoResult.fail(aerr);
        }
    }

    // 7. Incubate cached config flags
    const ierr = incubateConfigFlags(allocator, repo.config_entries.slice(), &repo.config);
    if (ierr.isErr()) {
        repo.deinit();
        return RepoResult.fail(ierr);
    }

    // Respect core.bare from config if work_dir is absent
    if (repo.config.is_bare and repo.work_dir == null) {
        repo.kind = RepositoryKind.Bare;
    }

    // 8. Validate format & extensions
    const verr = validateRepoFormat(&repo);
    if (verr.isErr()) {
        repo.deinit();
        return RepoResult.fail(verr);
    }

    // 9. Optional safe.directory trust check
    if (opts.check_safe_directory) {
        const check_dir: []const u8 = repo.work_dir orelse repo.git_dir;
        if (!isSafeDirectory(repo.config_entries.slice(), check_dir)) {
            repo.deinit();
            return RepoResult.fail(GixError.withDetail(GixErrorKind.UntrustedRepository, "repository not in safe.directory", check_dir));
        }
    }

    return RepoResult.ok(repo);
}

pub fn open(allocator: std.mem.Allocator, path: []const u8) -> RepoResult {
    return openOpts(allocator, path, OpenOptions.default());
}

pub fn openRepositoryWithOptions(allocator: std.mem.Allocator, path: []const u8, opts: OpenOptions) -> RepoResult {
    return openOpts(allocator, path, opts);
}

pub fn openThreadSafeOpts(allocator: std.mem.Allocator, path: []const u8, opts: OpenOptions) -> ThreadSafeRepoResult {
    const res = openOpts(allocator, path, opts);
    if (res.err.isErr()) return ThreadSafeRepoResult.fail(res.err);
    let repo = res.repo orelse return ThreadSafeRepoResult.fail(GixError.make(GixErrorKind.InternalError, "missing repo"));
    return ThreadSafeRepoResult.ok(repo.intoSync());
}

pub fn openThreadSafe(allocator: std.mem.Allocator, path: []const u8) -> ThreadSafeRepoResult {
    return openThreadSafeOpts(allocator, path, OpenOptions.default());
}

// ---------------------------------------------------------------------------
// Discover API (`discover`, `discoverOpts`, `discoverWithEnvironmentOverrides`)
// ---------------------------------------------------------------------------

pub fn isAtCeiling(current_dir: []const u8, ceilings: []const []const u8) -> bool {
    for (c of ceilings) {
        if (eqBytes(current_dir, c)) return true;
    }
    return false;
}

/// Walk upwards from `start_dir` until a Git repository is found or a ceiling/root is reached.
pub fn discoverPath(
    allocator: std.mem.Allocator,
    start_dir: []const u8,
    opts: DiscoverOptions,
) -> OpenPathRes2 {
    let cur = dupBytes(allocator, start_dir) orelse {
        return .{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };

    let depth: usize = 0;
    while (depth < 256) : (depth += 1) {
        // Check `.git` inside `cur`
        if (dot_git := gixJoinPath(allocator, cur, ".git")) {
            const exists_dot_git = fsExists(dot_git);
            unsafe { allocator.free(dot_git); }
            if (exists_dot_git) {
                return .{ path: cur, err: GixError.ok() };
            }
        }
        // Check if `cur` itself is a bare git directory
        if (!opts.dot_git_only and isGitDir(allocator, cur)) {
            return .{ path: cur, err: GixError.ok() };
        }
        // Stop at ceiling directory
        if (isAtCeiling(cur, opts.ceiling_dirs)) {
            unsafe { allocator.free(cur); }
            return .{
                path: null,
                err: GixError.withDetail(GixErrorKind.NotARepository, "reached ceiling directory without finding git repository", start_dir),
            };
        }
        // Move to parent directory
        const parent = parentDirPath(cur) orelse {
            unsafe { allocator.free(cur); }
            return .{
                path: null,
                err: GixError.withDetail(GixErrorKind.NotARepository, "no git repository found in directory or any parent", start_dir),
            };
        };
        if (eqBytes(parent, cur)) {
            unsafe { allocator.free(cur); }
            return .{
                path: null,
                err: GixError.withDetail(GixErrorKind.NotARepository, "no git repository found up to filesystem root", start_dir),
            };
        }
        const next_cur = dupBytes(allocator, parent) orelse {
            unsafe { allocator.free(cur); }
            return .{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };
        unsafe { allocator.free(cur); }
        cur = next_cur;
    }

    unsafe { allocator.free(cur); }
    return .{
        path: null,
        err: GixError.make(GixErrorKind.NotARepository, "max directory traversal depth exceeded"),
    };
}

pub fn discoverOpts(allocator: std.mem.Allocator, start_dir: []const u8, opts: DiscoverOptions) -> RepoResult {
    const found = discoverPath(allocator, start_dir, opts);
    if (found.err.isErr()) return RepoResult.fail(found.err);
    const repo_path = found.path orelse return RepoResult.fail(GixError.make(GixErrorKind.NotARepository, "not found"));
    defer { unsafe { allocator.free(repo_path); } }
    return openOpts(allocator, repo_path, opts.open_options);
}

pub fn discover(allocator: std.mem.Allocator, start_dir: []const u8) -> RepoResult {
    return discoverOpts(allocator, start_dir, DiscoverOptions.default());
}

pub fn discoverWithEnvironmentOverridesOpts(
    allocator: std.mem.Allocator,
    start_dir: []const u8,
    opts: DiscoverOptions,
) -> RepoResult {
    if (opts.open_options.permissions.env.git_dir == Permission.Allow) {
        if (gd := envVar("GIT_DIR")) {
            if (gd.len > 0) {
                return openOpts(allocator, gd, opts.open_options.withOpenPathAsIs(true));
            }
        }
    }
    return discoverOpts(allocator, start_dir, opts);
}

pub fn discoverWithEnvironmentOverrides(allocator: std.mem.Allocator, start_dir: []const u8) -> RepoResult {
    return discoverWithEnvironmentOverridesOpts(allocator, start_dir, DiscoverOptions.default());
}

// ---------------------------------------------------------------------------
// Init & Create API (`init`, `initBare`, `create`, `createWithOpts`)
// ---------------------------------------------------------------------------

fn ensureDir(path: []const u8) -> GixError {
    if (fsIsDirectory(path)) return GixError.ok();
    fsMkdir(path) catch {
        if (fsIsDirectory(path)) return GixError.ok();
        return GixError.withDetail(GixErrorKind.IoError, "failed to create directory", path);
    };
    return GixError.ok();
}

pub fn createWithOpts(allocator: std.mem.Allocator, directory: []const u8, opts: CreateOptions) -> RepoResult {
    const dir_err = ensureDir(directory);
    if (dir_err.isErr()) return RepoResult.fail(dir_err);

    const is_bare = opts.kind == CreateKind.Bare;
    const git_dir = if (is_bare)
        (dupBytes(allocator, directory) orelse return RepoResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom")))
    else
        (gixJoinPath(allocator, directory, ".git") orelse return RepoResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom")));
    defer { unsafe { allocator.free(git_dir); } }
    if (!is_bare) {
        const gd_err = ensureDir(git_dir);
        if (gd_err.isErr()) return RepoResult.fail(gd_err);
    }

    // Create standard git directory tree
    const subdirs: [5][]const u8 = [
        "objects",
        "objects/info",
        "objects/pack",
        "refs",
        "refs/heads",
    ];
    for (sub of subdirs) {
        const sub_path = gixJoinPath(allocator, git_dir, sub) orelse {
            return RepoResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom"));
        };
        defer { unsafe { allocator.free(sub_path); } }
        const serr = ensureDir(sub_path);
        if (serr.isErr()) return RepoResult.fail(serr);
    }
    if (tags_dir := gixJoinPath(allocator, git_dir, "refs/tags")) {
        defer { unsafe { allocator.free(tags_dir); } }
        * = ensureDir(tags_dir);
    }

    // Write HEAD
    const branch = opts.default_branch orelse defaultBranchName();
    let head_buf = ByteBuf.empty();
    defer head_buf.deinit(allocator);
    * = head_buf.appendSlice(allocator, "ref: refs/heads/");
    * = head_buf.appendSlice(allocator, branch);
    * = head_buf.append(allocator, '\n');

    if (head_path := gixJoinPath(allocator, git_dir, "HEAD")) {
        defer { unsafe { allocator.free(head_path); } }
        fsWriteFileSync(head_path, head_buf.slice()) catch {
            return RepoResult.fail(GixError.withDetail(GixErrorKind.IoError, "failed to write HEAD", head_path));
        };
    }

    // Write description
    if (desc_path := gixJoinPath(allocator, git_dir, "description")) {
        defer { unsafe { allocator.free(desc_path); } }
        fsWriteFileSync(desc_path, "Unnamed repository; edit this file 'description' to name the repository.\n") catch {};
    }

    // Write config
    let cfg_buf = ByteBuf.empty();
    defer cfg_buf.deinit(allocator);
    const fmt_ver: []const u8 = if (opts.object_hash == HashKind.Sha256) "1" else "0";
    * = cfg_buf.appendSlice(allocator, "[core]\n\trepositoryformatversion = ");
    * = cfg_buf.appendSlice(allocator, fmt_ver);
    * = cfg_buf.appendSlice(allocator, "\n\tfilemode = true\n\tbare = ");
    * = cfg_buf.appendSlice(allocator, if (is_bare) "true" else "false");
    * = cfg_buf.appendSlice(allocator, "\n");
    if (!is_bare) {
        * = cfg_buf.appendSlice(allocator, "\tlogallrefupdates = true\n");
    }
    if (opts.object_hash == HashKind.Sha256) {
        * = cfg_buf.appendSlice(allocator, "[extensions]\n\tobjectformat = sha256\n");
    }
    if (cfg_path := gixJoinPath(allocator, git_dir, "config")) {
        defer { unsafe { allocator.free(cfg_path); } }
        fsWriteFileSync(cfg_path, cfg_buf.slice()) catch {
            return RepoResult.fail(GixError.withDetail(GixErrorKind.IoError, "failed to write config", cfg_path));
        };
    }

    return openOpts(allocator, directory, opts.open_options);
}

pub fn init(allocator: std.mem.Allocator, directory: []const u8) -> RepoResult {
    return createWithOpts(allocator, directory, CreateOptions.withWorktree());
}

pub fn initBare(allocator: std.mem.Allocator, directory: []const u8) -> RepoResult {
    return createWithOpts(allocator, directory, CreateOptions.bare());
}

pub fn create(allocator: std.mem.Allocator, directory: []const u8, kind: CreateKind) -> RepoResult {
    const opts = if (kind == CreateKind.Bare) CreateOptions.bare() else CreateOptions.withWorktree();
    return createWithOpts(allocator, directory, opts);
}

// Named result structs for optional fields
pub struct OpenPathsRes1 {
    pub paths: ResolvedGitPaths?,
    pub err: GixError,
}

pub struct OpenPathRes2 {
    pub path: ([]u8)?,
    pub err: GixError,
}
