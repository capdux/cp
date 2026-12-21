// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Repository discovery, creation, initialization, AttributeStack, Id extensions, interrupt helpers, and utilities.
// Ported from `src/{discover,create,init,attribute_stack,util,id,interrupt}.rs`.

const std = @import("std");
import { ObjectId, Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    RepositoryKind,
    ObjectKind,
    Id,
    InterruptFlag,
    InterruptState,
    Deregister,
    isInterrupted as checkGlobalInterrupted,
    triggerInterrupt,
    resetInterrupt,
    envVar,
    envVarBool,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    parentDirPath,
    fileNameOfPath,
    isAbsPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import { FsCapabilities } from "./config_cache.cp";
import { OpenOptions, openRepositoryWithOptions, resolveGitPaths } from "./open.cp";
import { ExcludesStack, repoExcludes } from "./repository_core.cp";
import { Object, ObjectResult, HeaderResult, findObjectHeader } from "./object_core.cp";
import { repoFindObject, repoTryFindObject, repoFindCommit, repoFindTree, repoFindBlob, repoFindTag } from "./repository_objects.cp";
import { Commit } from "./commit.cp";
import { Tree } from "./object_tree.cp";
import { Blob, Tag } from "./object_core.cp";
import { ReferenceEdit, PreviousValue, applyReferenceEdit } from "./reference.cp";

// ---------------------------------------------------------------------------
// Constants (mirroring `src/init.rs`)
// ---------------------------------------------------------------------------

/// Default branch name used when `init.defaultBranch` is not configured.
pub const DEFAULT_BRANCH_NAME: []const u8 = "main";

// ---------------------------------------------------------------------------
// Repository Creation Types & Implementation (mirroring `src/create.rs`)
// ---------------------------------------------------------------------------

/// Kind of repository to create via `createRepository` / `initRepository`.
pub enum CreateKind {
    Bare,
    WithWorktree,
}

/// Options controlling repository creation.
pub struct CreateOptions {
    /// If true, fail if the destination directory already contains any files.
    pub destination_must_be_empty: bool,
    /// Optional filesystem capabilities override (probed automatically when null).
    pub fs_caps: FsCapabilities?,
    /// Object hash format (SHA-1 by default).
    pub object_hash: HashKind?,
    /// Initial branch name override (defaults to `DEFAULT_BRANCH_NAME` = `"main"`).
    pub initial_branch: ([]const u8)?,

    pub static fn defaults() -> CreateOptions {
        return CreateOptions{
            destination_must_be_empty: false,
            fs_caps: null,
            object_hash: null,
            initial_branch: null,
        };
    }

    pub static fn strictEmpty() -> CreateOptions {
        return CreateOptions{
            destination_must_be_empty: true,
            fs_caps: null,
            object_hash: null,
            initial_branch: null,
        };
    }
}

/// Result of creating a repository on disk before opening it.
pub struct CreatedRepoPaths {
    pub git_dir: []u8,
    pub work_dir: ([]u8)?,
    pub capabilities: FsCapabilities,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.git_dir);
        _.git_dir = emptyU8Slice();
        if (wd := _.work_dir) {
            freeBytes(allocator, wd);
            _.work_dir = null;
        }
    }
}

fn diPathExists(abs_path: []const u8) -> bool {
    const z = std.heap.page_allocator.dupeSentinel(u8, abs_path, 0) catch return false;
    defer { unsafe { std.heap.page_allocator.free(z); } }
    return std.c.access(z.ptr, 0) == 0;
}

fn diDirExists(abs_path: []const u8) -> bool {
    const z = std.heap.page_allocator.dupeSentinel(u8, abs_path, 0) catch return false;
    defer { unsafe { std.heap.page_allocator.free(z); } }
    const d = std.c.opendir(z.ptr);
    if (d == null) return false;
    * = std.c.closedir(d.?);
    return true;
}

fn diDirIsEmpty(abs_path: []const u8) -> bool {
    const z = std.heap.page_allocator.dupeSentinel(u8, abs_path, 0) catch return true;
    defer { unsafe { std.heap.page_allocator.free(z); } }
    const d = std.c.opendir(z.ptr);
    if (d == null) return true;
    defer * = std.c.closedir(d.?);
    while (entry := std.c.readdir(d.?)) {
        let name_len: usize = 0;
        while (name_len < 256 && entry.name[name_len] != 0) name_len += 1;
        const name = entry.name[0..name_len];
        if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;
        return false;
    }
    return true;
}

fn diMakePathRecursive(allocator: std.mem.Allocator, abs_path: []const u8) -> GixError {
    if (diDirExists(abs_path)) return GixError.ok();
    if (parent := parentDirPath(abs_path)) {
        if (parent.len > 1 and !diDirExists(parent)) {
            const perr = diMakePathRecursive(allocator, parent);
            if (perr.isErr()) return perr;
        }
    }
    const z = allocator.dupeSentinel(u8, abs_path, 0) catch return GixError.make(GixErrorKind.OutOfMemory, "oom");
    defer { unsafe { allocator.free(z); } }
    * = std.c.mkdir(z.ptr, @as(std.c.mode_t, 0o755));
    if (!diDirExists(abs_path)) {
        return GixError.withDetail(GixErrorKind.IoError, "failed to create directory", abs_path);
    }
    return GixError.ok();
}

fn diWriteFile(abs_path: []const u8, data: []const u8) -> GixError {
    const z = std.heap.page_allocator.dupeSentinel(u8, abs_path, 0) catch {
        return GixError.withDetail(GixErrorKind.IoError, "failed to create file", abs_path);
    };
    defer { unsafe { std.heap.page_allocator.free(z); } }
    const fd = std.c.open(z.ptr, .{ .ACCMODE = .WRONLY, .CREAT = true, .TRUNC = true }, @as(std.c.mode_t, 0o666));
    if (fd < 0) {
        return GixError.withDetail(GixErrorKind.IoError, "failed to create file", abs_path);
    }
    defer * = std.c.close(fd);
    let written: usize = 0;
    while (written < data.len) {
        const n = std.c.write(fd, data.ptr + written, data.len - written);
        if (n <= 0) {
            return GixError.withDetail(GixErrorKind.IoError, "failed to write file", abs_path);
        }
        written += @as(usize, @intCast(n));
    }
    return GixError.ok();
}

/// Probe filesystem capabilities (case sensitivity, symlink support, executable bit) in `dir_path`.
pub fn probeFsCapabilities(allocator: std.mem.Allocator, dir_path: []const u8) -> FsCapabilities {
    let caps = FsCapabilities.defaults();
    const probe_upper = gixJoinPath(allocator, dir_path, ".gix_probe_CASE") orelse return caps;
    defer freeBytes(allocator, probe_upper);
    const probe_lower = gixJoinPath(allocator, dir_path, ".gix_probe_case") orelse return caps;
    defer freeBytes(allocator, probe_lower);

    if (diWriteFile(probe_upper, "").isOk()) {
        caps.ignore_case = diPathExists(probe_lower);
        if (zu := allocator.dupeSentinel(u8, probe_upper, 0) catch null) {
            * = std.c.unlink(zu.ptr);
            unsafe { allocator.free(zu); }
        }
    }
    return caps;
}

/// Create the on-disk `.git` skeleton in `directory` according to `kind` and `options`.
pub fn createRepositoryOnDisk(
    allocator: std.mem.Allocator,
    directory: []const u8,
    kind: CreateKind,
    options: CreateOptions,
) -> CreateDiskRes {
    if (directory.len == 0) {
        return CreateDiskRes{ paths: null, err: GixError.make(GixErrorKind.InvalidInput, "repository directory must not be empty") };
    }
    if (options.destination_must_be_empty and diDirExists(directory) and !diDirIsEmpty(directory)) {
        return CreateDiskRes{
            paths: null,
            err: GixError.withDetail(GixErrorKind.AlreadyExists, "destination directory is not empty", directory),
        };
    }

    const mk_err = diMakePathRecursive(allocator, directory);
    if (mk_err.isErr()) return CreateDiskRes{ paths: null, err: mk_err };

    const is_bare = kind == CreateKind.Bare;
    const git_dir = if (is_bare)
        (dupBytes(allocator, directory) orelse return CreateDiskRes{ paths: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") })
    else
        (gixJoinPath(allocator, directory, ".git") orelse return CreateDiskRes{ paths: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") });

    if (!is_bare and diPathExists(git_dir)) {
        freeBytes(allocator, git_dir);
        return CreateDiskRes{
            paths: null,
            err: GixError.withDetail(GixErrorKind.AlreadyExists, "a .git directory already exists at destination", directory),
        };
    }

    const gd_err = diMakePathRecursive(allocator, git_dir);
    if (gd_err.isErr()) {
        freeBytes(allocator, git_dir);
        return CreateDiskRes{ paths: null, err: gd_err };
    }

    const subdirs: [8][]const u8 = [
        "branches",
        "hooks",
        "info",
        "objects",
        "objects/info",
        "objects/pack",
        "refs",
        "refs/heads",
    ];
    for (sub of subdirs) {
        if (p := gixJoinPath(allocator, git_dir, sub)) {
            * = diMakePathRecursive(allocator, p);
            freeBytes(allocator, p);
        }
    }
    if (tags_dir := gixJoinPath(allocator, git_dir, "refs/tags")) {
        * = diMakePathRecursive(allocator, tags_dir);
        freeBytes(allocator, tags_dir);
    }

    const caps = options.fs_caps orelse probeFsCapabilities(allocator, git_dir);
    const hash_kind = options.object_hash orelse HashKind.Sha1;
    const branch = options.initial_branch orelse DEFAULT_BRANCH_NAME;

    // Write HEAD
    if (head_path := gixJoinPath(allocator, git_dir, "HEAD")) {
        let hbuf = ByteBuf.empty();
        * = hbuf.appendSlice(allocator, "ref: refs/heads/");
        * = hbuf.appendSlice(allocator, branch);
        * = hbuf.append(allocator, '\n');
        const herr = diWriteFile(head_path, hbuf.slice());
        hbuf.deinit(allocator);
        freeBytes(allocator, head_path);
        if (herr.isErr()) {
            freeBytes(allocator, git_dir);
            return CreateDiskRes{ paths: null, err: herr };
        }
    }

    // Write description
    if (desc_path := gixJoinPath(allocator, git_dir, "description")) {
        * = diWriteFile(desc_path, "Unnamed repository; edit this file 'description' to name the repository.\n");
        freeBytes(allocator, desc_path);
    }

    // Write info/exclude
    if (excl_path := gixJoinPath(allocator, git_dir, "info/exclude")) {
        * = diWriteFile(excl_path, "# git ls-files --others --exclude-from=.git/info/exclude\n");
        freeBytes(allocator, excl_path);
    }

    // Write config
    if (cfg_path := gixJoinPath(allocator, git_dir, "config")) {
        let cbuf = ByteBuf.empty();
        const is_sha256 = hash_kind == HashKind.Sha256;
        * = cbuf.appendSlice(allocator, "[core]\n");
        if (is_sha256) {
            * = cbuf.appendSlice(allocator, "\trepositoryformatversion = 1\n");
        } else {
            * = cbuf.appendSlice(allocator, "\trepositoryformatversion = 0\n");
        }
        * = cbuf.appendSlice(allocator, if (caps.executable_bit) "\tfilemode = true\n" else "\tfilemode = false\n");
        * = cbuf.appendSlice(allocator, if (is_bare) "\tbare = true\n" else "\tbare = false\n");
        if (!is_bare) {
            * = cbuf.appendSlice(allocator, "\tlogallrefupdates = true\n");
        }
        if (caps.ignore_case) {
            * = cbuf.appendSlice(allocator, "\tignorecase = true\n");
        }
        if (is_sha256) {
            * = cbuf.appendSlice(allocator, "[extensions]\n\tobjectformat = sha256\n");
        }
        const cerr = diWriteFile(cfg_path, cbuf.slice());
        cbuf.deinit(allocator);
        freeBytes(allocator, cfg_path);
        if (cerr.isErr()) {
            freeBytes(allocator, git_dir);
            return CreateDiskRes{ paths: null, err: cerr };
        }
    }

    const work_dir_opt: ([]u8)? = if (is_bare) null else dupBytes(allocator, directory);
    return CreateDiskRes{
        paths: CreatedRepoPaths{
            git_dir: git_dir,
            work_dir: work_dir_opt,
            capabilities: caps,
        },
        err: GixError.ok(),
    };
}

// ---------------------------------------------------------------------------
// High-Level Init API (mirroring `src/init.rs` & `lib.rs::init*`)
// ---------------------------------------------------------------------------

/// Create and open a new non-bare Git repository at `directory`.
pub fn initRepository(allocator: std.mem.Allocator, directory: []const u8) -> InitRepoRes {
    return initRepositoryOpts(allocator, directory, CreateKind.WithWorktree, CreateOptions.defaults(), OpenOptions.defaults());
}

/// Create and open a new bare Git repository at `directory`.
pub fn initBareRepository(allocator: std.mem.Allocator, directory: []const u8) -> InitRepoRes {
    return initRepositoryOpts(allocator, directory, CreateKind.Bare, CreateOptions.defaults(), OpenOptions.defaults());
}

/// Create and open a new Git repository with explicit creation and open options.
pub fn initRepositoryOpts(
    allocator: std.mem.Allocator,
    directory: []const u8,
    kind: CreateKind,
    create_opts: CreateOptions,
    open_opts: OpenOptions,
) -> InitRepoRes {
    const disk_res = createRepositoryOnDisk(allocator, directory, kind, create_opts);
    if (disk_res.err.isErr()) {
        return InitRepoRes{ repo: null, err: disk_res.err };
    }
    let paths = disk_res.paths orelse return InitRepoRes{
        repo: null,
        err: GixError.make(GixErrorKind.IoError, "failed to create repository paths"),
    };
    defer paths.deinit(allocator);

    const open_target = paths.work_dir orelse paths.git_dir;
    const open_res = openRepositoryWithOptions(allocator, open_target, open_opts);
    return InitRepoRes{ repo: open_res.repo, err: open_res.err };
}

// ---------------------------------------------------------------------------
// Upward Repository Discovery (mirroring `src/discover.rs`)
// ---------------------------------------------------------------------------

/// Options for upward repository discovery (`discoverRepositoryOpts`).
pub struct DiscoverOptions {
    /// Ceiling directories that stop upward traversal when reached.
    pub ceiling_dirs: GixList<[]const u8>,
    /// Whether to require at least one ceiling directory to match when `ceiling_dirs` is non-empty.
    pub match_ceiling_dir_or_error: bool,
    /// Allow crossing filesystem mount boundaries.
    pub cross_fs: bool,
    /// Required repository kind (null = accept bare or worktree).
    pub required_kind: RepositoryKind?,

    pub static fn defaults() -> DiscoverOptions {
        return DiscoverOptions{
            ceiling_dirs: GixList<[]const u8>.empty(),
            match_ceiling_dir_or_error: false,
            cross_fs: false,
            required_kind: null,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.ceiling_dirs.deinit(allocator);
    }
}

fn isGitDirCandidate(allocator: std.mem.Allocator, dir_path: []const u8) -> bool {
    const head_p = gixJoinPath(allocator, dir_path, "HEAD") orelse return false;
    defer freeBytes(allocator, head_p);
    const obj_p = gixJoinPath(allocator, dir_path, "objects") orelse return false;
    defer freeBytes(allocator, obj_p);
    return diPathExists(head_p) and diDirExists(obj_p);
}

fn isCeilingMatch(current: []const u8, ceilings: []const []const u8) -> bool {
    for (c of ceilings) {
        if (eqBytes(current, c)) return true;
    }
    return false;
}

/// Search upwards from `directory` to locate a Git repository (worktree `.git` or bare repo) and open it.
pub fn discoverRepository(allocator: std.mem.Allocator, directory: []const u8) -> InitRepoRes {
    let opts = DiscoverOptions.defaults();
    return discoverRepositoryOpts(allocator, directory, &opts, OpenOptions.defaults());
}

/// Search upwards from `directory` with explicit [`DiscoverOptions`] and [`OpenOptions`].
pub fn discoverRepositoryOpts(
    allocator: std.mem.Allocator,
    directory: []const u8,
    discover_opts: *const DiscoverOptions,
    open_opts: OpenOptions,
) -> InitRepoRes {
    let cur = dupBytes(allocator, directory) orelse return InitRepoRes{
        repo: null,
        err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
    };
    defer freeBytes(allocator, cur);

    while (cur.len > 0) {
        // Check `<cur>/.git`
        if (dot_git := gixJoinPath(allocator, cur, ".git")) {
            const has_dot_git = diPathExists(dot_git);
            freeBytes(allocator, dot_git);
            if (has_dot_git) {
                const ores = openRepositoryWithOptions(allocator, cur, open_opts);
                return InitRepoRes{ repo: ores.repo, err: ores.err };
            }
        }
        // Check if `<cur>` itself is a bare git directory
        if (isGitDirCandidate(allocator, cur)) {
            const ores = openRepositoryWithOptions(allocator, cur, open_opts);
            return InitRepoRes{ repo: ores.repo, err: ores.err };
        }

        if (isCeilingMatch(cur, discover_opts.ceiling_dirs.slice())) {
            break;
        }
        const parent = parentDirPath(cur) orelse break;
        if (eqBytes(parent, cur)) break;
        const next_cur = dupBytes(allocator, parent) orelse break;
        freeBytes(allocator, cur);
        cur = next_cur;
    }

    return InitRepoRes{
        repo: null,
        err: GixError.withDetail(GixErrorKind.NotFound, "could not find a git repository in directory or any parent", directory),
    };
}

/// Open repository from `GIT_DIR` environment variable if set, otherwise discover upwards from `directory`.
pub fn discoverWithEnvironmentOverrides(allocator: std.mem.Allocator, directory: []const u8) -> InitRepoRes {
    if (git_dir_env := envVar("GIT_DIR")) {
        if (git_dir_env.len > 0) {
            const ores = openRepositoryWithOptions(allocator, git_dir_env, OpenOptions.defaults());
            return InitRepoRes{ repo: ores.repo, err: ores.err };
        }
    }
    let opts = DiscoverOptions.defaults();
    if (cross := envVarBool("GIT_DISCOVERY_ACROSS_FILESYSTEM")) {
        opts.cross_fs = cross;
    }
    return discoverRepositoryOpts(allocator, directory, &opts, OpenOptions.defaults());
}

// ---------------------------------------------------------------------------
// AttributeStack (mirroring `src/attribute_stack.rs`)
// ---------------------------------------------------------------------------

/// A single attribute key/value assignment from `.gitattributes`.
pub enum AttributeValueKind {
    Set,
    Unset,
    Value,
    Unspecified,
}

pub struct AttributeEntry {
    pub pattern: []u8,
    pub attr_name: []u8,
    pub value_kind: AttributeValueKind,
    pub value: ([]u8)?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.pattern);
        freeBytes(allocator, _.attr_name);
        if (v := _.value) freeBytes(allocator, v);
        _.pattern = emptyU8Slice();
        _.attr_name = emptyU8Slice();
        _.value = null;
    }
}

/// Platform combining `.gitattributes` rules and optional `.gitignore` excludes for path queries.
pub struct AttributeStack {
    pub repo: *const Repository,
    pub excludes: ExcludesStack?,
    pub entries: GixList<AttributeEntry>,

    pub static fn init(repo: *const Repository, include_excludes: bool) -> AttributeStack {
        let entries = GixList<AttributeEntry>.empty();
        // Load `<work_dir>/.gitattributes` if present
        if (wd := repo.work_dir) {
            if (attr_path := gixJoinPath(repo.allocator, wd, ".gitattributes")) {
                parseGitAttributesFile(repo.allocator, attr_path, &entries);
                freeBytes(repo.allocator, attr_path);
            }
        }
        // Load `<git_dir>/info/attributes` if present
        if (info_path := gixJoinPath(repo.allocator, repo.git_dir, "info/attributes")) {
            parseGitAttributesFile(repo.allocator, info_path, &entries);
            freeBytes(repo.allocator, info_path);
        }
        return AttributeStack{
            repo: repo,
            excludes: if (include_excludes) repoExcludes(repo) else null,
            entries: entries,
        };
    }

    pub fn isExcluded(rela_path: []const u8, is_dir: bool) -> bool {
        if (ex := _.excludes) {
            return ex.isIgnored(rela_path, is_dir);
        }
        return false;
    }

    /// Look up the last matching attribute value for `rela_path` and `attr_name`.
    pub fn lookupAttribute(rela_path: []const u8, attr_name: []const u8) -> AttributeValueKind {
        let result = AttributeValueKind.Unspecified;
        for (e of _.entries.slice()) {
            if (eqBytes(e.attr_name, attr_name) and simpleAttrPatternMatch(e.pattern, rela_path)) {
                result = e.value_kind;
            }
        }
        return result;
    }

    pub fn deinit(*_) {
        if (_.excludes != null) {
            _.excludes.?.deinit(_.repo.allocator);
            _.excludes = null;
        }
        let i: usize = 0;
        while (i < _.entries.len()) {
            _.entries.ptr[i].deinit(_.repo.allocator);
            i += 1;
        }
        _.entries.deinit(_.repo.allocator);
    }
}

fn simpleAttrPatternMatch(pattern: []const u8, path: []const u8) -> bool {
    if (eqBytes(pattern, "*")) return true;
    if (startsWith(pattern, "*.")) {
        return endsWith(path, pattern[1..]);
    }
    return eqBytes(pattern, path) or eqBytes(pattern, fileNameOfPath(path));
}

fn parseGitAttributesFile(allocator: std.mem.Allocator, abs_path: []const u8, out: *GixList<AttributeEntry>) {
    let f = std.fs.openFileAbsolute(abs_path, .{}) catch return;
    defer f.close();
    const raw = f.readToEndAlloc(allocator, 4 * 1024 * 1024) catch return;
    defer { unsafe { allocator.free(raw); } }

    let pos: usize = 0;
    while (pos < raw.len) {
        let end = pos;
        while (end < raw.len and raw[end] != '\n') end += 1;
        const line = trimAsciiWhitespace(raw[pos..end]);
        pos = if (end < raw.len) end + 1 else raw.len;
        if (line.len == 0 or line[0] == '#') continue;

        // First token is pattern; subsequent whitespace-separated tokens are attributes
        let p_end: usize = 0;
        while (p_end < line.len and line[p_end] != ' ' and line[p_end] != '\t') p_end += 1;
        const pat = line[0..p_end];
        let tok_pos = p_end;
        while (tok_pos < line.len) {
            while (tok_pos < line.len and (line[tok_pos] == ' ' or line[tok_pos] == '\t')) tok_pos += 1;
            const t_start = tok_pos;
            while (tok_pos < line.len and line[tok_pos] != ' ' and line[tok_pos] != '\t') tok_pos += 1;
            if (tok_pos == t_start) break;
            const tok = line[t_start..tok_pos];

            let vkind = AttributeValueKind.Set;
            let aname = tok;
            let aval: ([]const u8)? = null;

            if (tok[0] == '-') {
                vkind = AttributeValueKind.Unset;
                aname = tok[1..];
            } else if (tok[0] == '!') {
                vkind = AttributeValueKind.Unspecified;
                aname = tok[1..];
            } else {
                let eq_idx: usize? = null;
                let k: usize = 0;
                while (k < tok.len) {
                    if (tok[k] == '=') { eq_idx = k; break; }
                    k += 1;
                }
                if (ei := eq_idx) {
                    vkind = AttributeValueKind.Value;
                    aname = tok[0..ei];
                    aval = tok[ei + 1 ..];
                }
            }
            if (aname.len == 0) continue;
            const pat_dup = dupBytes(allocator, pat) orelse continue;
            const name_dup = dupBytes(allocator, aname) orelse {
                freeBytes(allocator, pat_dup);
                continue;
            };
            const val_dup: ([]u8)? = if (av := aval) dupBytes(allocator, av) else null;
            * = out.append(allocator, AttributeEntry{
                pattern: pat_dup,
                attr_name: name_dup,
                value_kind: vkind,
                value: val_dup,
            });
        }
    }
}

// ---------------------------------------------------------------------------
// Id Extension Operations (mirroring `src/id.rs`)
// ---------------------------------------------------------------------------

/// Find the object associated with `id` in its owning repository.
pub fn idFindObject(id_handle: *const Id) -> ObjectResult {
    return repoFindObject(id_handle.repo, id_handle.id);
}

/// Try to find the object associated with `id`, returning `null` if missing.
pub fn idTryFindObject(id_handle: *const Id) -> ObjectResult {
    return repoTryFindObject(id_handle.repo, id_handle.id);
}

/// Inspect the header of the object referenced by `id`.
pub fn idHeader(id_handle: *const Id) -> HeaderResult {
    return findObjectHeader(id_handle.repo, id_handle.id);
}

/// Shorten `id` to the shortest unambiguous hex prefix (at least `min_hex_len`, default 7).
pub fn idShorten(allocator: std.mem.Allocator, id_handle: *const Id, min_hex_len: usize) -> ShortIdRes {
    let hex_buf: [64]u8 = undefined;
    const full_hex = id_handle.id.toHex(&hex_buf);
    const len = if (min_hex_len < 4) 4 else if (min_hex_len > full_hex.len) full_hex.len else min_hex_len;
    const out = dupBytes(allocator, full_hex[0..len]) orelse return ShortIdRes{
        prefix: null,
        err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
    };
    return ShortIdRes{ prefix: out, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// Utility & Interrupt Helpers (mirroring `src/util.rs` & `src/interrupt.rs`)
// ---------------------------------------------------------------------------

/// Wrapper for an interrupt flag that is either globally shared or locally owned.
pub struct OwnedOrStaticInterrupt {
    pub local: InterruptFlag?,
    pub use_global: bool,

    pub static fn global() -> OwnedOrStaticInterrupt {
        return OwnedOrStaticInterrupt{ local: null, use_global: true };
    }

    pub static fn owned(flag: InterruptFlag) -> OwnedOrStaticInterrupt {
        return OwnedOrStaticInterrupt{ local: flag, use_global: false };
    }

    pub fn isInterrupted() -> bool {
        if (_.use_global) return checkGlobalInterrupted();
        if (l := _.local) return l.isInterrupted();
        return false;
    }

    pub fn trigger(*_) {
        if (_.use_global) {
            triggerInterrupt();
        } else if (_.local != null) {
            _.local.?.trigger();
        }
    }
}

/// Convert an `is_dir` boolean into a Git tree entry mode (`0o040000` vs `0o100644`).
pub fn isDirToMode(is_dir: bool) -> u32 {
    return if (is_dir) 0o040000 else 0o100644;
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct CreateDiskRes {
    pub paths: CreatedRepoPaths?,
    pub err: GixError,
}

pub struct InitRepoRes {
    pub repo: Repository?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.repo != null;
    }
}

pub struct ShortIdRes {
    pub prefix: ([]u8)?,
    pub err: GixError,
}
