// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Core Repository methods: paths, kind, hash, config snapshots, identity, state, shallow, excludes, attributes, mailmap, fsmonitor, branch/remote config.
// Ported from `src/repository/{mod,location,identity,permissions,state,cache,config/*,mailmap,shallow,fsmonitor,attributes,pathspec,index,worktree}.rs`.

const std = @import("std");
import { exists as fsExists } from "cap:fs";
import { fsIsDirectory } from "./types.cp";
import { fsReadFileSync } from "./types.cp";
import { Kind as HashKind, ObjectId } from "gix-hash";
import { Permission } from "gix-sec";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    ThreadSafeRepository,
    RepositoryKind,
    RepoPermissions,
    InProgress,
    ShallowCommits,
    parseShallowFile,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
    envVar,
    defaultBranchName,
} from "./types.cp";
import {
    FsCapabilities,
    lookupLastEntry,
} from "./config_cache.cp";
import {
    Snapshot,
    SnapshotMut,
} from "./config_snapshot.cp";
import { ActorSignature } from "./object_core.cp";

// ---------------------------------------------------------------------------
// Repository Location, Kind, Hash, Config, Cache
// ---------------------------------------------------------------------------

pub fn repoGitDir(repo: *const Repository) -> []const u8 {
    return repo.git_dir;
}

pub fn repoWorkDir(repo: *const Repository) -> ([]const u8)? {
    if (w := repo.work_dir) return w;
    return null;
}

pub fn repoCommonDir(repo: *const Repository) -> []const u8 {
    return repo.common_dir orelse repo.git_dir;
}

/// Return `<work_dir>` if non-bare, otherwise `<git_dir>`.
pub fn repoPath(repo: *const Repository) -> []const u8 {
    if (w := repo.work_dir) return w;
    return repo.git_dir;
}

pub fn repoKind(repo: *const Repository) -> RepositoryKind {
    return repo.kind;
}

pub fn repoIsBare(repo: *const Repository) -> bool {
    return repo.kind == RepositoryKind.Bare or repo.work_dir == null;
}

pub fn repoObjectHash(repo: *const Repository) -> HashKind {
    return repo.config.object_hash;
}

pub fn repoPermissions(repo: *const Repository) -> RepoPermissions {
    return repo.permissions;
}

pub fn repoFsCapabilities(repo: *const Repository) -> FsCapabilities {
    return FsCapabilities.fromConfigFlags(&repo.config);
}

pub fn repoConfigSnapshot(repo: *const Repository) -> Snapshot {
    return Snapshot.fromRepo(repo);
}

pub fn repoConfigSnapshotMut(repo: *Repository) -> SnapshotMut? {
    return SnapshotMut.fromRepo(repo);
}

pub fn repoObjectsDir(repo: *const Repository) -> ([]u8)? {
    return gixJoinPath(repo.allocator, repoCommonDir(repo), "objects");
}

pub fn repoIndexPath(repo: *const Repository) -> ([]u8)? {
    return gixJoinPath(repo.allocator, repo.git_dir, "index");
}

pub fn repoHooksDir(repo: *const Repository) -> ([]u8)? {
    if (hp := repo.config.hooks_path) {
        return dupBytes(repo.allocator, hp);
    }
    return gixJoinPath(repo.allocator, repoCommonDir(repo), "hooks");
}

pub fn repoObjectCacheSize(repo: *Repository, bytes: usize?) {
    repo.object_cache_size = bytes;
}

pub fn repoObjectCacheSizeIfUnset(repo: *Repository, bytes: usize) {
    if (repo.object_cache_size == null) {
        repo.object_cache_size = bytes;
    }
}

pub fn repoClearObjectCache(repo: *Repository) {
    repo.freelist.clear(repo.allocator);
}

// ---------------------------------------------------------------------------
// Identity Resolution (`author`, `committer`, mirroring `src/repository/identity.rs`)
// ---------------------------------------------------------------------------

pub fn repoAuthor(repo: *const Repository) -> ActorSignature? {
    const snap = Snapshot.fromRepo(repo);
    let name: ([]const u8)? = null;
    let email: ([]const u8)? = null;

    if (repo.permissions.env_identity == Permission.Allow) {
        if (n := envVar("GIT_AUTHOR_NAME")) {
            if (n.len > 0) name = n;
        }
        if (e := envVar("GIT_AUTHOR_EMAIL")) {
            if (e.len > 0) email = e;
        }
    }
    if (name == null) name = snap.string("author.name");
    if (name == null) name = snap.string("user.name");
    if (name == null) name = snap.string("gitoxide.author.nameFallback");
    if (name == null) name = repo.config.user_name;

    if (email == null) email = snap.string("author.email");
    if (email == null) email = snap.string("user.email");
    if (email == null) email = snap.string("gitoxide.author.emailFallback");
    if (email == null) email = repo.config.user_email;

    const final_name = name orelse return null;
    const final_email = email orelse return null;
    return ActorSignature.init(final_name, final_email, 0, 0);
}

pub fn repoCommitter(repo: *const Repository) -> ActorSignature? {
    const snap = Snapshot.fromRepo(repo);
    let name: ([]const u8)? = null;
    let email: ([]const u8)? = null;

    if (repo.permissions.env_identity == Permission.Allow) {
        if (n := envVar("GIT_COMMITTER_NAME")) {
            if (n.len > 0) name = n;
        }
        if (e := envVar("GIT_COMMITTER_EMAIL")) {
            if (e.len > 0) email = e;
        }
    }
    if (name == null) name = snap.string("committer.name");
    if (name == null) name = snap.string("user.name");
    if (name == null) name = snap.string("gitoxide.committer.nameFallback");
    if (name == null) name = repo.config.user_name;

    if (email == null) email = snap.string("committer.email");
    if (email == null) email = snap.string("user.email");
    if (email == null) email = snap.string("gitoxide.committer.emailFallback");
    if (email == null) email = repo.config.user_email;

    const final_name = name orelse return null;
    const final_email = email orelse return null;
    return ActorSignature.init(final_name, final_email, 0, 0);
}

// ---------------------------------------------------------------------------
// In-Progress Operation State Detection (mirroring `src/repository/state.rs`)
// ---------------------------------------------------------------------------

fn gitDirFileExists(repo: *const Repository, rel: []const u8) -> bool {
    const p = gixJoinPath(repo.allocator, repo.git_dir, rel) orelse return false;
    defer { unsafe { repo.allocator.free(p); } }
    return fsExists(p);
}

pub fn repoState(repo: *const Repository) -> InProgress? {
    if (gitDirFileExists(repo, "rebase-merge")) {
        if (gitDirFileExists(repo, "rebase-merge/interactive")) {
            return InProgress.RebaseInteractive;
        }
        return InProgress.Rebase;
    }
    if (gitDirFileExists(repo, "rebase-apply")) {
        if (gitDirFileExists(repo, "rebase-apply/rebasing")) {
            return InProgress.Rebase;
        }
        if (gitDirFileExists(repo, "rebase-apply/applying")) {
            return InProgress.ApplyMailbox;
        }
        return InProgress.ApplyMailboxRebase;
    }
    if (gitDirFileExists(repo, "MERGE_HEAD")) return InProgress.Merge;
    if (gitDirFileExists(repo, "CHERRY_PICK_HEAD")) {
        if (gitDirFileExists(repo, "sequencer/todo")) return InProgress.CherryPickSequence;
        return InProgress.CherryPick;
    }
    if (gitDirFileExists(repo, "REVERT_HEAD")) {
        if (gitDirFileExists(repo, "sequencer/todo")) return InProgress.RevertSequence;
        return InProgress.Revert;
    }
    if (gitDirFileExists(repo, "BISECT_LOG")) return InProgress.Bisect;
    return null;
}

// ---------------------------------------------------------------------------
// Shallow Repository Support (mirroring `src/repository/shallow.rs`)
// ---------------------------------------------------------------------------

pub fn repoShallowFilePath(repo: *const Repository) -> ([]u8)? {
    const snap = Snapshot.fromRepo(repo);
    if (override := snap.string("gitoxide.core.shallowFile")) {
        return dupBytes(repo.allocator, override);
    }
    return gixJoinPath(repo.allocator, repoCommonDir(repo), "shallow");
}

pub fn repoShallowCommits(repo: *const Repository) -> ShallowCommits {
    const path = repoShallowFilePath(repo) orelse return ShallowCommits.empty();
    defer { unsafe { repo.allocator.free(path); } }
    if (!fsExists(path)) return ShallowCommits.empty();
    const bytes = fsReadFileSync(repo.allocator, path) catch return ShallowCommits.empty();
    defer { unsafe { repo.allocator.free(bytes); } }
    return parseShallowFile(repo.allocator, bytes);
}

pub fn repoIsShallow(repo: *const Repository) -> bool {
    let sc = repoShallowCommits(repo);
    const res = sc.isShallow();
    sc.deinit(repo.allocator);
    return res;
}

// ---------------------------------------------------------------------------
// Branch & Remote Configuration Queries (mirroring `src/repository/config/{branch,remote}.rs`)
// ---------------------------------------------------------------------------

pub fn repoBranchRemoteName(repo: *const Repository, branch_short_name: []const u8) -> ([]const u8)? {
    const snap = Snapshot.fromRepo(repo);
    return snap.stringBy("branch", branch_short_name, "remote");
}

pub fn repoBranchPushRemoteName(repo: *const Repository, branch_short_name: []const u8) -> ([]const u8)? {
    const snap = Snapshot.fromRepo(repo);
    if (pr := snap.stringBy("branch", branch_short_name, "pushRemote")) return pr;
    if (pd := snap.string("remote.pushDefault")) return pd;
    return snap.stringBy("branch", branch_short_name, "remote");
}

pub fn repoBranchMergeRefName(repo: *const Repository, branch_short_name: []const u8) -> ([]const u8)? {
    const snap = Snapshot.fromRepo(repo);
    return snap.stringBy("branch", branch_short_name, "merge");
}

pub fn repoBranchRemoteTrackingRefName(
    repo: *const Repository,
    branch_short_name: []const u8,
) -> ([]u8)? {
    const remote = repoBranchRemoteName(repo, branch_short_name) orelse return null;
    const merge_ref = repoBranchMergeRefName(repo, branch_short_name) orelse return null;
    const short_merge = if (startsWith(merge_ref, "refs/heads/")) merge_ref[11..] else merge_ref;

    let buf = ByteBuf.empty();
    if (!buf.appendSlice(repo.allocator, "refs/remotes/")) { buf.deinit(repo.allocator); return null; }
    if (!buf.appendSlice(repo.allocator, remote)) { buf.deinit(repo.allocator); return null; }
    if (!buf.append(repo.allocator, '/')) { buf.deinit(repo.allocator); return null; }
    if (!buf.appendSlice(repo.allocator, short_merge)) { buf.deinit(repo.allocator); return null; }
    const out = dupBytes(repo.allocator, buf.slice());
    buf.deinit(repo.allocator);
    return out;
}

pub fn repoRemoteNames(repo: *const Repository) -> GixList<[]const u8> {
    const snap = Snapshot.fromRepo(repo);
    return snap.subsectionNames(repo.allocator, "remote");
}

pub fn repoDefaultBranchName(repo: *const Repository) -> []const u8 {
    if (repo.config.default_branch.len > 0) return repo.config.default_branch;
    const snap = Snapshot.fromRepo(repo);
    if (b := snap.string("init.defaultBranch")) return b;
    return defaultBranchName();
}

// ---------------------------------------------------------------------------
// Worktree Handle (lightweight Part 1 handle; extended in Part 2)
// ---------------------------------------------------------------------------

pub struct WorktreeHandle {
    pub repo: *const Repository,
    pub base_path: []const u8,

    pub fn base() -> []const u8 {
        return _.base_path;
    }

    pub fn isMain() -> bool {
        return _.repo.kind == RepositoryKind.Common;
    }

    pub fn resolvePath(allocator: std.mem.Allocator, rel_path: []const u8) -> ([]u8)? {
        return gixJoinPath(allocator, _.base_path, rel_path);
    }
}

pub fn repoWorktree(repo: *const Repository) -> WorktreeHandle? {
    const wd = repo.work_dir orelse return null;
    return WorktreeHandle{ repo: repo, base_path: wd };
}

// ---------------------------------------------------------------------------
// Excludes (.gitignore) & Attributes (.gitattributes) Stacks
// ---------------------------------------------------------------------------

pub struct IgnoreRule {
    pub pattern: []u8,
    pub negated: bool,
    pub dir_only: bool,
    pub anchored: bool,
}

pub struct ExcludesStack {
    pub rules: GixList<IgnoreRule>,

    pub static fn empty() -> ExcludesStack {
        return ExcludesStack{ rules: GixList<IgnoreRule>.empty() };
    }

    pub fn addFileBytes(*_, allocator: std.mem.Allocator, bytes: []const u8) {
        let pos: usize = 0;
        while (pos < bytes.len) {
            let end = pos;
            while (end < bytes.len and bytes[end] != '\n') {
                end += 1;
            }
            let line = std.mem.trimEnd(u8, bytes[pos..end], "\r ");
            pos = if (end < bytes.len) end + 1 else bytes.len;
            if (line.len == 0 or line[0] == '#') continue;

            let negated = false;
            if (line[0] == '!') {
                negated = true;
                line = line[1..];
            }
            if (line.len == 0) continue;

            let dir_only = false;
            if (line[line.len - 1] == '/') {
                dir_only = true;
                line = line[0 .. line.len - 1];
            }
            if (line.len == 0) continue;

            let anchored = false;
            if (line[0] == '/') {
                anchored = true;
                line = line[1..];
            } else if (std.mem.indexOfScalar(u8, line, '/') != null) {
                anchored = true;
            }
            if (line.len == 0) continue;

            if (pat := dupBytes(allocator, line)) {
                * = _.rules.append(allocator, IgnoreRule{
                    pattern: pat,
                    negated: negated,
                    dir_only: dir_only,
                    anchored: anchored,
                });
            }
        }
    }

    /// Evaluate whether `rel_path` is ignored by the loaded `.gitignore` rules (last match wins).
    pub fn isIgnored(rel_path: []const u8, is_dir: bool) -> bool {
        let ignored = false;
        const base = std.fs.path.basename(rel_path);
        for (rule of _.rules.slice()) {
            if (rule.dir_only and !is_dir) continue;
            const target = if (rule.anchored) rel_path else base;
            if (simpleGlobMatch(rule.pattern, target)) {
                ignored = !rule.negated;
            }
        }
        return ignored;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (r of _.rules.slice()) {
            freeBytes(allocator, r.pattern);
        }
        _.rules.deinit(allocator);
    }
}

pub fn simpleGlobMatch(pattern: []const u8, text: []const u8) -> bool {
    let pi: usize = 0;
    let ti: usize = 0;
    let star_pi: usize? = null;
    let star_ti: usize = 0;

    while (ti < text.len) {
        if (pi < pattern.len and (pattern[pi] == '?' or pattern[pi] == text[ti])) {
            pi += 1;
            ti += 1;
        } else if (pi < pattern.len and pattern[pi] == '*') {
            star_pi = pi;
            star_ti = ti;
            pi += 1;
        } else if (sp := star_pi) {
            pi = sp + 1;
            star_ti += 1;
            ti = star_ti;
        } else {
            return false;
        }
    }
    while (pi < pattern.len and pattern[pi] == '*') {
        pi += 1;
    }
    return pi == pattern.len;
}

pub fn repoExcludes(repo: *const Repository) -> ExcludesStack {
    const alloc = repo.allocator;
    let stack = ExcludesStack.empty();

    // 1. Global core.excludesFile
    if (ef := repo.config.excludes_file) {
        if (fsExists(ef)) {
            if (bytes := fsReadFileSync(alloc, ef) catch null) {
                stack.addFileBytes(alloc, bytes);
                unsafe { alloc.free(bytes); }
            }
        }
    }
    // 2. <common_dir>/info/exclude
    if (info_ex := gixJoinPath(alloc, repoCommonDir(repo), "info/exclude")) {
        defer { unsafe { alloc.free(info_ex); } }
        if (fsExists(info_ex)) {
            if (bytes := fsReadFileSync(alloc, info_ex) catch null) {
                stack.addFileBytes(alloc, bytes);
                unsafe { alloc.free(bytes); }
            }
        }
    }
    // 3. <work_dir>/.gitignore
    if (wd := repo.work_dir) {
        if (gi := gixJoinPath(alloc, wd, ".gitignore")) {
            defer { unsafe { alloc.free(gi); } }
            if (fsExists(gi)) {
                if (bytes := fsReadFileSync(alloc, gi) catch null) {
                    stack.addFileBytes(alloc, bytes);
                    unsafe { alloc.free(bytes); }
                }
            }
        }
    }
    return stack;
}

pub struct AttributeEntry {
    pub pattern: []u8,
    pub attrs: []u8,
}

pub struct AttributesStack {
    pub entries: GixList<AttributeEntry>,

    pub static fn empty() -> AttributesStack {
        return AttributesStack{ entries: GixList<AttributeEntry>.empty() };
    }

    pub fn addFileBytes(*_, allocator: std.mem.Allocator, bytes: []const u8) {
        let pos: usize = 0;
        while (pos < bytes.len) {
            let end = pos;
            while (end < bytes.len and bytes[end] != '\n') {
                end += 1;
            }
            const line = trimAsciiWhitespace(bytes[pos..end]);
            pos = if (end < bytes.len) end + 1 else bytes.len;
            if (line.len == 0 or line[0] == '#') continue;
            const sp = std.mem.indexOfAny(u8, line, " \t") orelse continue;
            const pat = line[0..sp];
            const attrs = trimAsciiWhitespace(line[sp + 1 ..]);
            if (pat.len == 0 or attrs.len == 0) continue;
            if (pdup := dupBytes(allocator, pat)) {
                if (adup := dupBytes(allocator, attrs)) {
                    * = _.entries.append(allocator, AttributeEntry{ pattern: pdup, attrs: adup });
                } else {
                    unsafe { allocator.free(pdup); }
                }
            }
        }
    }

    /// Look up the last matching attribute value for `attr_name` on `rel_path`.
    /// Returns `"set"`, `"unset"`, `"unspecified"`, or an explicit value string, or `null` if unmatched.
    pub fn lookup(rel_path: []const u8, attr_name: []const u8) -> ([]const u8)? {
        const base = std.fs.path.basename(rel_path);
        let result: ([]const u8)? = null;

        for (entry of _.entries.slice()) {
            const target = if (std.mem.indexOfScalar(u8, entry.pattern, '/') != null) rel_path else base;
            if (!simpleGlobMatch(entry.pattern, target)) continue;

            let pos: usize = 0;
            while (pos < entry.attrs.len) {
                while (pos < entry.attrs.len and (entry.attrs[pos] == ' ' or entry.attrs[pos] == '\t')) pos += 1;
                const tok_start = pos;
                while (pos < entry.attrs.len and entry.attrs[pos] != ' ' and entry.attrs[pos] != '\t') pos += 1;
                const tok = entry.attrs[tok_start..pos];
                if (tok.len == 0) continue;

                if (tok[0] == '-' and eqBytes(tok[1..], attr_name)) {
                    result = "unset";
                } else if (tok[0] == '!' and eqBytes(tok[1..], attr_name)) {
                    result = "unspecified";
                } else if (eq_idx := std.mem.indexOfScalar(u8, tok, '=')) {
                    if (eqBytes(tok[0..eq_idx], attr_name)) {
                        result = tok[eq_idx + 1 ..];
                    }
                } else if (eqBytes(tok, attr_name)) {
                    result = "set";
                }
            }
        }
        return result;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.slice()) {
            freeBytes(allocator, e.pattern);
            freeBytes(allocator, e.attrs);
        }
        _.entries.deinit(allocator);
    }
}

pub fn repoAttributes(repo: *const Repository) -> AttributesStack {
    const alloc = repo.allocator;
    let stack = AttributesStack.empty();

    if (af := repo.config.attributes_file) {
        if (fsExists(af)) {
            if (bytes := fsReadFileSync(alloc, af) catch null) {
                stack.addFileBytes(alloc, bytes);
                unsafe { alloc.free(bytes); }
            }
        }
    }
    if (info_attr := gixJoinPath(alloc, repoCommonDir(repo), "info/attributes")) {
        defer { unsafe { alloc.free(info_attr); } }
        if (fsExists(info_attr)) {
            if (bytes := fsReadFileSync(alloc, info_attr) catch null) {
                stack.addFileBytes(alloc, bytes);
                unsafe { alloc.free(bytes); }
            }
        }
    }
    if (wd := repo.work_dir) {
        if (ga := gixJoinPath(alloc, wd, ".gitattributes")) {
            defer { unsafe { alloc.free(ga); } }
            if (fsExists(ga)) {
                if (bytes := fsReadFileSync(alloc, ga) catch null) {
                    stack.addFileBytes(alloc, bytes);
                    unsafe { alloc.free(bytes); }
                }
            }
        }
    }
    return stack;
}

// ---------------------------------------------------------------------------
// Mailmap & FsMonitor Helpers
// ---------------------------------------------------------------------------

pub struct MailmapEntry {
    pub proper_name: ([]u8)?,
    pub proper_email: ([]u8)?,
    pub commit_name: ([]u8)?,
    pub commit_email: []u8,
}

pub struct Mailmap {
    pub entries: GixList<MailmapEntry>,

    pub static fn empty() -> Mailmap {
        return Mailmap{ entries: GixList<MailmapEntry>.empty() };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        for (e of _.entries.slice()) {
            if (v := e.proper_name) freeBytes(allocator, v);
            if (v := e.proper_email) freeBytes(allocator, v);
            if (v := e.commit_name) freeBytes(allocator, v);
            freeBytes(allocator, e.commit_email);
        }
        _.entries.deinit(allocator);
    }
}

pub fn repoFsmonitorSocket(repo: *const Repository) -> ([]u8)? {
    if (fm := repo.config.fsmonitor) {
        if (fm.len > 0 and !eqIgnoreAsciiCase(fm, "false")) {
            return dupBytes(repo.allocator, fm);
        }
    }
    return null;
}
