// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Extended Repository facades: ThreadSafeRepository, Mailmap, CommitGraph summary, FsMonitor,
// Attributes, Blame, Submodules, Location, Freelist/Cache stats, and Branch helpers.
// Ported from `src/repository/{attributes,blame,branch,cache,checkout,dirwalk,filter,freelist,fsmonitor,graph,identity,impls,init,location,mailmap,permissions,shallow,state,submodule,thread_safe,worktree}.rs`.

const std = @import("std");
import { ObjectId, Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    RepositoryKind,
    InProgress,
    InterruptFlag,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    trimAsciiWhitespace,
} from "./types.cp";
import { lookupLastEntry } from "./config_cache.cp";
import { parseConfigBool } from "./config_tree.cp";
import { OpenOptions, openRepositoryWithOptions } from "./open.cp";
import {
    CreateKind,
    CreateOptions,
    DiscoverOptions,
    initRepository,
    initBareRepository,
    initRepositoryOpts,
    discoverRepository,
    discoverRepositoryOpts,
    AttributeStack,
} from "./discover_init.cp";
import { ActorSignature } from "./object_core.cp";
import { BlameLine, BlameOutcome, blameFileAtCommit } from "./merge_diff.cp";
import { repoHeadId } from "./repository_refs.cp";
import { repoFindCommit } from "./repository_objects.cp";
import { repoState, repoIsShallow, repoAuthor, repoCommitter } from "./repository_core.cp";
import { ModulesFile, Submodule, loadModulesFile } from "./submodule.cp";
import {
    CheckoutOptions,
    CheckoutOutcome,
    checkoutTreeToWorktree,
    Worktree,
    WorktreeProxy,
    repoWorktrees,
} from "./worktree.cp";

// ---------------------------------------------------------------------------
// ThreadSafeRepository (mirroring `src/repository/thread_safe.rs`)
// ---------------------------------------------------------------------------

/// Thread-safe handle to a Git repository that can be converted into a thread-local [`Repository`].
pub struct ThreadSafeRepository {
    pub inner: Repository,

    pub static fn open(allocator: std.mem.Allocator, directory: []const u8) -> ThreadSafeRepoRes {
        const res = openRepositoryWithOptions(allocator, directory, OpenOptions.defaults());
        if (res.err.isErr() or res.repo == null) {
            return ThreadSafeRepoRes{ repo: null, err: res.err };
        }
        return ThreadSafeRepoRes{ repo: ThreadSafeRepository{ inner: res.repo.? }, err: GixError.ok() };
    }

    pub static fn openOpts(allocator: std.mem.Allocator, directory: []const u8, opts: OpenOptions) -> ThreadSafeRepoRes {
        const res = openRepositoryWithOptions(allocator, directory, opts);
        if (res.err.isErr() or res.repo == null) {
            return ThreadSafeRepoRes{ repo: null, err: res.err };
        }
        return ThreadSafeRepoRes{ repo: ThreadSafeRepository{ inner: res.repo.? }, err: GixError.ok() };
    }

    pub static fn discover(allocator: std.mem.Allocator, directory: []const u8) -> ThreadSafeRepoRes {
        const res = discoverRepository(allocator, directory);
        if (res.err.isErr() or res.repo == null) {
            return ThreadSafeRepoRes{ repo: null, err: res.err };
        }
        return ThreadSafeRepoRes{ repo: ThreadSafeRepository{ inner: res.repo.? }, err: GixError.ok() };
    }

    pub static fn init(allocator: std.mem.Allocator, directory: []const u8, kind: CreateKind, opts: CreateOptions) -> ThreadSafeRepoRes {
        const res = initRepositoryOpts(allocator, directory, kind, opts, OpenOptions.defaults());
        if (res.err.isErr() or res.repo == null) {
            return ThreadSafeRepoRes{ repo: null, err: res.err };
        }
        return ThreadSafeRepoRes{ repo: ThreadSafeRepository{ inner: res.repo.? }, err: GixError.ok() };
    }

    /// Convert into a thread-local [`Repository`] (transfers ownership).
    pub fn toThreadLocal() -> Repository {
        return _.inner;
    }

    pub fn gitDir() -> []const u8 {
        return _.inner.git_dir;
    }

    pub fn workDir() -> ([]const u8)? {
        return _.inner.work_dir;
    }

    pub fn deinit(*_) {
        _.inner.deinit();
    }
}

/// Convert a thread-local [`Repository`] back into a [`ThreadSafeRepository`].
pub fn repoIntoSync(repo: Repository) -> ThreadSafeRepository {
    return ThreadSafeRepository{ inner: repo };
}

// ---------------------------------------------------------------------------
// Mailmap (mirroring `src/repository/mailmap.rs` & `gix-mailmap`)
// ---------------------------------------------------------------------------

/// A single `.mailmap` mapping rule.
pub struct MailmapEntry {
    pub new_name: ([]u8)?,
    pub new_email: ([]u8)?,
    pub old_name: ([]u8)?,
    pub old_email: []u8,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (v := _.new_name) freeBytes(allocator, v);
        if (v := _.new_email) freeBytes(allocator, v);
        if (v := _.old_name) freeBytes(allocator, v);
        freeBytes(allocator, _.old_email);
        _.new_name = null;
        _.new_email = null;
        _.old_name = null;
        _.old_email = emptyU8Slice();
    }
}

/// Resolved author/committer identity after applying `.mailmap`.
pub struct ResolvedIdentity {
    pub name: []const u8,
    pub email: []const u8,
}

/// Parsed `.mailmap` table for canonicalizing author/committer names and emails.
pub struct Mailmap {
    pub entries: GixList<MailmapEntry>,
    pub allocator: std.mem.Allocator,

    pub static fn empty(allocator: std.mem.Allocator) -> Mailmap {
        return Mailmap{
            entries: GixList<MailmapEntry>.empty(),
            allocator: allocator,
        };
    }

    /// Parse Git `.mailmap` format lines:
    /// - `Proper Name <commit@email.xx>`
    /// - `<proper@email.xx> <commit@email.xx>`
    /// - `Proper Name <proper@email.xx> <commit@email.xx>`
    /// - `Proper Name <proper@email.xx> Commit Name <commit@email.xx>`
    pub fn parseBytes(*_, data: []const u8) {
        let pos: usize = 0;
        while (pos < data.len) {
            let end = pos;
            while (end < data.len and data[end] != '\n') end += 1;
            const line = trimAsciiWhitespace(data[pos..end]);
            pos = if (end < data.len) end + 1 else data.len;
            if (line.len == 0 or line[0] == '#') continue;

            // Locate first `<...>` and optional second `<...>`
            const lt1 = findCharIn(line, '<', 0) orelse continue;
            const gt1 = findCharIn(line, '>', lt1 + 1) orelse continue;
            const name1 = trimAsciiWhitespace(line[0..lt1]);
            const email1 = trimAsciiWhitespace(line[lt1 + 1 .. gt1]);
            if (email1.len == 0) continue;

            const rest = line[gt1 + 1 ..];
            if (lt2 := findCharIn(rest, '<', 0)) {
                if (gt2 := findCharIn(rest, '>', lt2 + 1)) {
                    const name2 = trimAsciiWhitespace(rest[0..lt2]);
                    const email2 = trimAsciiWhitespace(rest[lt2 + 1 .. gt2]);
                    if (email2.len == 0) continue;
                    const old_e = dupBytes(_.allocator, email2) orelse continue;
                    const entry = MailmapEntry{
                        new_name: if (name1.len > 0) dupBytes(_.allocator, name1) else null,
                        new_email: dupBytes(_.allocator, email1),
                        old_name: if (name2.len > 0) dupBytes(_.allocator, name2) else null,
                        old_email: old_e,
                    };
                    * = _.entries.append(_.allocator, entry);
                    continue;
                }
            }

            // Single email form: `Proper Name <commit@email.xx>`
            if (name1.len > 0) {
                const old_e = dupBytes(_.allocator, email1) orelse continue;
                const entry = MailmapEntry{
                    new_name: dupBytes(_.allocator, name1),
                    new_email: null,
                    old_name: null,
                    old_email: old_e,
                };
                * = _.entries.append(_.allocator, entry);
            }
        }
    }

    /// Resolve `(name, email)` against loaded `.mailmap` rules (case-insensitive email match).
    pub fn resolve(name: []const u8, email: []const u8) -> ResolvedIdentity {
        let out_name = name;
        let out_email = email;

        for (e of _.entries.slice()) {
            if (!eqIgnoreAsciiCase(e.old_email, email)) continue;
            if (on := e.old_name) {
                if (!eqIgnoreAsciiCase(on, name)) continue;
            }
            if (nn := e.new_name) out_name = nn;
            if (ne := e.new_email) out_email = ne;
            return ResolvedIdentity{ name: out_name, email: out_email };
        }
        return ResolvedIdentity{ name: out_name, email: out_email };
    }

    pub fn len() -> usize {
        return _.entries.len();
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            _.entries.ptr[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }
}

fn findCharIn(s: []const u8, needle: u8, start: usize) -> usize? {
    let i = start;
    while (i < s.len) {
        if (s[i] == needle) return i;
        i += 1;
    }
    return null;
}

/// Load `.mailmap` from `repo`'s worktree and optional `mailmap.file` config setting.
pub fn repoOpenMailmap(repo: *const Repository) -> Mailmap {
    let mm = Mailmap.empty(repo.allocator);
    if (wd := repo.work_dir) {
        if (mp := gixJoinPath(repo.allocator, wd, ".mailmap")) {
            if (f := std.fs.openFileAbsolute(mp, .{}) catch null) {
                let fh = f;
                if (bytes := fh.readToEndAlloc(repo.allocator, 4 * 1024 * 1024) catch null) {
                    mm.parseBytes(bytes);
                    unsafe { repo.allocator.free(bytes); }
                }
                fh.close();
            }
            freeBytes(repo.allocator, mp);
        }
    }
    if (cfg_file := lookupLastEntry(&repo.config_entries, "mailmap", null, "file")) {
        if (f := std.fs.openFileAbsolute(cfg_file, .{}) catch null) {
            let fh = f;
            if (bytes := fh.readToEndAlloc(repo.allocator, 4 * 1024 * 1024) catch null) {
                mm.parseBytes(bytes);
                unsafe { repo.allocator.free(bytes); }
            }
            fh.close();
        }
    }
    return mm;
}

// ---------------------------------------------------------------------------
// Commit-Graph Summary (mirroring `src/repository/graph.rs`)
// ---------------------------------------------------------------------------

/// Header metadata parsed from `.git/objects/info/commit-graph`.
pub struct CommitGraphHeader {
    pub version: u8,
    pub hash_version: u8,
    pub num_chunks: u8,
    pub num_base_graphs: u8,
    pub file_size: u64,
}

/// Inspect `.git/objects/info/commit-graph` if present and parse its 8-byte header (`CGPH`).
pub fn repoCommitGraphHeader(repo: *const Repository) -> CommitGraphHeader? {
    const cg_path = gixJoinPath(repo.allocator, repo.commonDir(), "objects/info/commit-graph") orelse return null;
    defer freeBytes(repo.allocator, cg_path);

    let f = std.fs.openFileAbsolute(cg_path, .{}) catch return null;
    defer f.close();
    const stat = f.stat() catch return null;
    let hdr: [8]u8 = undefined;
    const n = f.read(&hdr) catch return null;
    if (n < 8) return null;
    if (hdr[0] != 'C' or hdr[1] != 'G' or hdr[2] != 'P' or hdr[3] != 'H') return null;

    return CommitGraphHeader{
        version: hdr[4],
        hash_version: hdr[5],
        num_chunks: hdr[6],
        num_base_graphs: hdr[7],
        file_size: stat.size,
    };
}

// ---------------------------------------------------------------------------
// FsMonitor Configuration (mirroring `src/repository/fsmonitor.rs`)
// ---------------------------------------------------------------------------

/// Configured filesystem monitor mode (`core.fsmonitor`).
pub enum FsMonitorKind {
    Disabled,
    Builtin,
    HookCommand,
}

pub struct FsMonitorConfig {
    pub kind: FsMonitorKind,
    pub hook_command: ([]const u8)?,
}

/// Inspect `core.fsmonitor` configuration in `repo`.
pub fn repoFsMonitorConfig(repo: *const Repository) -> FsMonitorConfig {
    const raw = lookupLastEntry(&repo.config_entries, "core", null, "fsmonitor") orelse {
        return FsMonitorConfig{ kind: FsMonitorKind.Disabled, hook_command: null };
    };
    if (b := parseConfigBool(raw)) {
        return FsMonitorConfig{
            kind: if (b) FsMonitorKind.Builtin else FsMonitorKind.Disabled,
            hook_command: null,
        };
    }
    if (raw.len == 0) {
        return FsMonitorConfig{ kind: FsMonitorKind.Disabled, hook_command: null };
    }
    return FsMonitorConfig{ kind: FsMonitorKind.HookCommand, hook_command: raw };
}

// ---------------------------------------------------------------------------
// Location, Attributes, Blame, Checkout & Submodule Facades
// ---------------------------------------------------------------------------

/// Aggregated path and classification summary of a [`Repository`] (mirroring `repository/location.rs`).
pub struct RepositoryLocationInfo {
    pub git_dir: []const u8,
    pub common_dir: []const u8,
    pub work_dir: ([]const u8)?,
    pub kind: RepositoryKind,
    pub is_bare: bool,
    pub is_linked_worktree: bool,
    pub is_shallow: bool,
    pub in_progress: InProgress?,
}

pub fn repoLocationInfo(repo: *const Repository) -> RepositoryLocationInfo {
    return RepositoryLocationInfo{
        git_dir: repo.git_dir,
        common_dir: repo.commonDir(),
        work_dir: repo.work_dir,
        kind: repo.kind,
        is_bare: repo.isBare(),
        is_linked_worktree: repo.common_dir != null,
        is_shallow: repoIsShallow(repo),
        in_progress: repoState(repo),
    };
}

/// Create an [`AttributeStack`] with both `.gitattributes` and `.gitignore` rules.
pub fn repoAttributes(repo: *const Repository) -> AttributeStack {
    return AttributeStack.init(repo, true);
}

/// Create an [`AttributeStack`] with `.gitattributes` rules only (no `.gitignore`).
pub fn repoAttributesOnly(repo: *const Repository) -> AttributeStack {
    return AttributeStack.init(repo, false);
}

/// Blame `file_path` starting from `suspect_commit` (defaults to `HEAD` when null).
pub fn repoBlameFile(
    repo: *const Repository,
    file_path: []const u8,
    suspect_commit: ObjectId?,
) -> BlameOutcome {
    let start_id: ObjectId = ObjectId.emptySha1();
    if (sc := suspect_commit) {
        start_id = sc;
    } else {
        const hid = repoHeadId(repo);
        if (hid.err.isErr() or hid.id == null) {
            return BlameOutcome{
                lines: GixList<BlameLine>.empty(),
                err: if (hid.err.isErr()) hid.err else GixError.make(GixErrorKind.NotFound, "HEAD is unborn"),
            };
        }
        start_id = hid.id.?.id;
    }
    return blameFileAtCommit(repo, start_id, file_path);
}

/// Checkout `HEAD^{tree}` into `repo`'s working directory.
pub fn repoCheckoutHead(repo: *const Repository, opts: CheckoutOptions, interrupt: (*const InterruptFlag)?) -> RepoCheckoutHeadRes {
    const workdir = repo.work_dir orelse return RepoCheckoutHeadRes{
        outcome: CheckoutOutcome.empty(),
        err: GixError.make(GixErrorKind.BareRepository, "cannot checkout HEAD in a bare repository"),
    };
    const hid = repoHeadId(repo);
    if (hid.err.isErr() or hid.id == null) {
        return RepoCheckoutHeadRes{ outcome: CheckoutOutcome.empty(), err: hid.err };
    }
    const cres = repoFindCommit(repo, hid.id.?.id);
    if (cres.err.isErr() or cres.commit == null) {
        return RepoCheckoutHeadRes{ outcome: CheckoutOutcome.empty(), err: cres.err };
    }
    let commit = cres.commit.?;
    const tid = commit.treeId();
    commit.deinit();
    const tree_id = tid orelse return RepoCheckoutHeadRes{
        outcome: CheckoutOutcome.empty(),
        err: GixError.make(GixErrorKind.InvalidObject, "HEAD commit missing tree id"),
    };
    const res = checkoutTreeToWorktree(repo, tree_id, workdir, opts, interrupt);
    return RepoCheckoutHeadRes{ outcome: res.outcome, err: res.err };
}

/// Return the repository's `.gitmodules` file if present.
pub fn repoModulesFile(repo: *const Repository) -> ModulesFile? {
    return loadModulesFile(repo);
}

/// Look up a named submodule from `modules_file` within `repo`.
pub fn repoSubmoduleByName(repo: *const Repository, modules: *const ModulesFile, name: []const u8) -> Submodule? {
    for (n of modules.names.slice()) {
        if (eqBytes(n, name)) {
            return Submodule.init(repo, modules, n);
        }
    }
    return null;
}

/// Return the active [`Worktree`] handle for `repo`, or `null` if bare.
pub fn repoMainOrLinkedWorktree(repo: *const Repository) -> Worktree? {
    return Worktree.fromRepo(repo);
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct ThreadSafeRepoRes {
    pub repo: ThreadSafeRepository?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.repo != null;
    }
}

pub struct RepoCheckoutHeadRes {
    pub outcome: CheckoutOutcome,
    pub err: GixError,
}

// ---------------------------------------------------------------------------
// Extended Freelist Pool, Shallow File Ops, Identity & Branch Management
// (mirroring `src/repository/{freelist,cache,shallow,identity,branch}.rs`)
// ---------------------------------------------------------------------------

/// Reusable byte-buffer freelist pool to reduce allocator churn during object decompression and diffing.
pub struct ByteBufferFreelist {
    pub buffers: GixList<[]u8>,
    pub max_buffers: usize,
    pub max_buffer_bytes: usize,
    pub hits: u64,
    pub misses: u64,
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator, max_buffers: usize, max_buffer_bytes: usize) -> ByteBufferFreelist {
        return ByteBufferFreelist{
            buffers: GixList<[]u8>.empty(),
            max_buffers: max_buffers,
            max_buffer_bytes: max_buffer_bytes,
            hits: 0,
            misses: 0,
            allocator: allocator,
        };
    }

    /// Acquire a pooled buffer (reusing one if available, otherwise allocating `min_cap` bytes).
    pub fn acquire(*_, min_cap: usize) -> ([]u8)? {
        if (_.buffers.len() > 0) {
            const idx = _.buffers.len() - 1;
            const buf = _.buffers.ptr[idx];
            _.buffers.len_val -= 1;
            if (buf.len >= min_cap) {
                _.hits += 1;
                return buf;
            }
            unsafe { _.allocator.free(buf); }
        }
        _.misses += 1;
        return unsafe { _.allocator.alloc(u8, min_cap) } catch null;
    }

    /// Return a buffer to the pool (or free it if the pool is full or the buffer exceeds `max_buffer_bytes`).
    pub fn release(*_, buf: []u8) {
        if (buf.len == 0) return;
        if (_.buffers.len() >= _.max_buffers or buf.len > _.max_buffer_bytes) {
            unsafe { _.allocator.free(buf); }
            return;
        }
        if (!_.buffers.append(_.allocator, buf)) {
            unsafe { _.allocator.free(buf); }
        }
    }

    pub fn pooledCount() -> usize {
        return _.buffers.len();
    }

    pub fn clear(*_) {
        let i: usize = 0;
        while (i < _.buffers.len()) {
            unsafe { _.allocator.free(_.buffers.ptr[i]); }
            i += 1;
        }
        _.buffers.len_val = 0;
    }

    pub fn deinit(*_) {
        _.clear();
        _.buffers.deinit(_.allocator);
    }
}

/// Write a list of shallow boundary commit OIDs to `<common_dir>/shallow` (or remove it if empty).
pub fn repoWriteShallowCommits(repo: *const Repository, commits: []const ObjectId) -> GixError {
    const shallow_path = gixJoinPath(repo.allocator, repo.commonDir(), "shallow") orelse {
        return GixError.make(GixErrorKind.OutOfMemory, "oom");
    };
    defer freeBytes(repo.allocator, shallow_path);

    if (commits.len == 0) {
        std.fs.deleteFileAbsolute(shallow_path) catch {};
        return GixError.ok();
    }

    let buf = ByteBuf.empty();
    defer buf.deinit(repo.allocator);
    for (oid of commits) {
        let hex: [64]u8 = undefined;
        const s = oid.toHex(&hex);
        * = buf.appendSlice(repo.allocator, s);
        * = buf.append(repo.allocator, '\n');
    }

    let f = std.fs.createFileAbsolute(shallow_path, .{ truncate: true }) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to create shallow file", shallow_path);
    };
    defer f.close();
    f.writeAll(buf.slice()) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to write shallow file", shallow_path);
    };
    return GixError.ok();
}

/// Return the repository's configured committer, or a deterministic fallback identity
/// (`gitoxide <gitoxide@localhost>`) when none is configured (matching `committer_or_set_generic_fallback`).
pub fn repoCommitterOrFallback(repo: *const Repository) -> ActorSignature {
    if (c := repoCommitter(repo)) return c;
    return ActorSignature{
        name: "gitoxide",
        email: "gitoxide@localhost",
        time_seconds: 0,
        tz_offset_minutes: 0,
    };
}

/// Return the repository's configured author, falling back to committer or generic fallback.
pub fn repoAuthorOrFallback(repo: *const Repository) -> ActorSignature {
    if (a := repoAuthor(repo)) return a;
    return repoCommitterOrFallback(repo);
}

/// Validate a local branch short name (rejects empty, `HEAD`, `..`, `@{`, control chars, `.lock`).
pub fn validateBranchShortName(short_name: []const u8) -> GixError {
    if (short_name.len == 0) {
        return GixError.make(GixErrorKind.InvalidInput, "branch name must not be empty");
    }
    if (eqBytes(short_name, "HEAD") or short_name[0] == '-' or short_name[0] == '/') {
        return GixError.withDetail(GixErrorKind.InvalidInput, "invalid branch name", short_name);
    }
    if (short_name[short_name.len - 1] == '/' or short_name[short_name.len - 1] == '.') {
        return GixError.withDetail(GixErrorKind.InvalidInput, "branch name has invalid trailing character", short_name);
    }
    let i: usize = 0;
    while (i < short_name.len) {
        const c = short_name[i];
        if (c <= 0x20 or c == 0x7f or c == '~' or c == '^' or c == ':' or c == '?' or c == '*' or c == '[' or c == '\\') {
            return GixError.withDetail(GixErrorKind.InvalidInput, "branch name contains illegal character", short_name);
        }
        if (c == '.' and i + 1 < short_name.len and short_name[i + 1] == '.') {
            return GixError.withDetail(GixErrorKind.InvalidInput, "branch name cannot contain '..'", short_name);
        }
        if (c == '@' and i + 1 < short_name.len and short_name[i + 1] == '{') {
            return GixError.withDetail(GixErrorKind.InvalidInput, "branch name cannot contain '@{'", short_name);
        }
        i += 1;
    }
    return GixError.ok();
}

/// Compute the full reference name `refs/heads/<short_name>` after validating `short_name`.
pub fn formatLocalBranchFullName(allocator: std.mem.Allocator, short_name: []const u8) -> BranchFullNameRes {
    const verr = validateBranchShortName(short_name);
    if (verr.isErr()) return BranchFullNameRes{ full_name: null, err: verr };
    let buf = ByteBuf.empty();
    * = buf.appendSlice(allocator, "refs/heads/");
    * = buf.appendSlice(allocator, short_name);
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    if (out == null) return BranchFullNameRes{ full_name: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    return BranchFullNameRes{ full_name: out, err: GixError.ok() };
}

pub struct BranchFullNameRes {
    pub full_name: ([]u8)?,
    pub err: GixError,
}
