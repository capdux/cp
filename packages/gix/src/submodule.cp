// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Submodule configuration, URL resolution, state inspection, repository opening, and status.
// Ported from `src/submodule/{mod,url}.rs` and `src/repository/submodule.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ConfigKV,
    Repository,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    eqBytes,
    eqIgnoreAsciiCase,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
    isAbsPath,
} from "./types.cp";
import {
    parseGitConfigBytes,
    lookupLastEntry,
    ConfigSourceKind,
} from "./config_cache.cp";
import { parseConfigBool } from "./config_tree.cp";
import { IndexFile, repoReadIndex } from "./index_ops.cp";
import { repoHeadId } from "./repository_refs.cp";
import { repoFindCommit } from "./repository_objects.cp";
import { OpenOptions, openRepositoryWithOptions } from "./open.cp";
import { parseGitUrl, UrlScheme } from "./remote_core.cp";
import { repoBranchRemoteName, repoRemoteNames } from "./repository_core.cp";

// ---------------------------------------------------------------------------
// Constants & Config Enums (mirroring `gix_submodule::config`)
// ---------------------------------------------------------------------------

pub const MODULES_FILE: []const u8 = ".gitmodules";

/// Configured `submodule.<name>.update` strategy.
pub enum SubmoduleUpdate {
    Checkout,
    Rebase,
    Merge,
    None,
    Command,

    pub static fn parse(raw: []const u8) -> SubmoduleUpdate? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "checkout")) return SubmoduleUpdate.Checkout;
        if (eqIgnoreAsciiCase(s, "rebase")) return SubmoduleUpdate.Rebase;
        if (eqIgnoreAsciiCase(s, "merge")) return SubmoduleUpdate.Merge;
        if (eqIgnoreAsciiCase(s, "none")) return SubmoduleUpdate.None;
        if (s.len > 0 and s[0] == '!') return SubmoduleUpdate.Command;
        return null;
    }

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .Checkout => "checkout",
            .Rebase => "rebase",
            .Merge => "merge",
            .None => "none",
            .Command => "command",
        };
    }
}

/// Configured `submodule.<name>.branch` value.
pub enum SubmoduleBranchKind {
    /// `.` means track the superproject's current branch name.
    CurrentInSuperproject,
    /// An explicit branch name.
    Name,
}

pub struct SubmoduleBranch {
    pub kind: SubmoduleBranchKind,
    pub name: []const u8,

    pub static fn parse(raw: []const u8) -> SubmoduleBranch? {
        const s = trimAsciiWhitespace(raw);
        if (s.len == 0) return null;
        if (eqBytes(s, ".")) {
            return SubmoduleBranch{ kind: SubmoduleBranchKind.CurrentInSuperproject, name: "." };
        }
        return SubmoduleBranch{ kind: SubmoduleBranchKind.Name, name: s };
    }
}

/// Configured `submodule.<name>.fetchRecurseSubmodules` / `fetch.recurseSubmodules`.
pub enum SubmoduleFetchRecurse {
    No,
    OnDemand,
    Yes,

    pub static fn parse(raw: []const u8) -> SubmoduleFetchRecurse? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "on-demand")) return SubmoduleFetchRecurse.OnDemand;
        if (b := parseConfigBool(s)) {
            return if (b) SubmoduleFetchRecurse.Yes else SubmoduleFetchRecurse.No;
        }
        return null;
    }
}

/// Configured `submodule.<name>.ignore` / `diff.ignoreSubmodules`.
pub enum SubmoduleIgnore {
    None,
    Untracked,
    Dirty,
    All,

    pub static fn parse(raw: []const u8) -> SubmoduleIgnore? {
        const s = trimAsciiWhitespace(raw);
        if (eqIgnoreAsciiCase(s, "none")) return SubmoduleIgnore.None;
        if (eqIgnoreAsciiCase(s, "untracked")) return SubmoduleIgnore.Untracked;
        if (eqIgnoreAsciiCase(s, "dirty")) return SubmoduleIgnore.Dirty;
        if (eqIgnoreAsciiCase(s, "all")) return SubmoduleIgnore.All;
        return null;
    }

    pub fn asStr() -> []const u8 {
        return switch (_) {
            .None => "none",
            .Untracked => "untracked",
            .Dirty => "dirty",
            .All => "all",
        };
    }
}

// ---------------------------------------------------------------------------
// Submodule State & Status Types
// ---------------------------------------------------------------------------

/// Coarse filesystem and configuration state of a submodule.
pub struct SubmoduleState {
    pub repository_exists: bool,
    pub is_old_form: bool,
    pub worktree_checkout: bool,
    pub superproject_configuration: bool,

    pub static fn empty() -> SubmoduleState {
        return SubmoduleState{
            repository_exists: false,
            is_old_form: false,
            worktree_checkout: false,
            superproject_configuration: false,
        };
    }
}

/// Detailed status of a submodule (mirroring `gix::submodule::Status`).
pub struct SubmoduleStatus {
    pub state: SubmoduleState,
    pub index_id: ObjectId?,
    pub checked_out_head_id: ObjectId?,
    pub has_worktree_changes: bool,
    pub checked_worktree: bool,

    pub static fn empty() -> SubmoduleStatus {
        return SubmoduleStatus{
            state: SubmoduleState.empty(),
            index_id: null,
            checked_out_head_id: null,
            has_worktree_changes: false,
            checked_worktree: false,
        };
    }

    /// Return `true` if dirty, `false` if clean, or `null` if missing checkout or repository.
    pub fn isDirty() -> bool? {
        if (!_.state.worktree_checkout or !_.state.repository_exists) {
            return null;
        }
        let head_differs = false;
        if (hi := _.checked_out_head_id) {
            if (ii := _.index_id) {
                head_differs = !hi.eql(ii);
            } else {
                head_differs = true;
            }
        } else if (_.index_id != null) {
            head_differs = true;
        }
        return head_differs or _.has_worktree_changes;
    }
}

// ---------------------------------------------------------------------------
// Validation & Path Helpers
// ---------------------------------------------------------------------------

/// Validate a submodule name for safe use under `.git/modules/<name>`.
pub fn validateSubmoduleName(name: []const u8) -> GixError {
    if (name.len == 0) {
        return GixError.make(GixErrorKind.InvalidInput, "submodule name must not be empty");
    }
    if (eqBytes(name, ".") or eqBytes(name, "..")) {
        return GixError.withDetail(GixErrorKind.InvalidInput, "submodule name must not be '.' or '..'", name);
    }
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c == 0) {
            return GixError.make(GixErrorKind.InvalidInput, "submodule name contains NUL byte");
        }
        if (c == '.' and i + 1 < name.len and name[i + 1] == '.') {
            const left_sep = (i == 0 or name[i - 1] == '/' or name[i - 1] == '\\');
            const right_sep = (i + 2 == name.len or name[i + 2] == '/' or name[i + 2] == '\\');
            if (left_sep and right_sep) {
                return GixError.withDetail(GixErrorKind.InvalidInput, "submodule name must not contain '..' traversal component", name);
            }
        }
        i += 1;
    }
    return GixError.ok();
}

/// Validate a submodule relative path (must be relative, non-empty, and contain no `..` or `.git`).
pub fn validateSubmodulePath(path: []const u8) -> GixError {
    if (path.len == 0) {
        return GixError.make(GixErrorKind.InvalidInput, "submodule path must not be empty");
    }
    if (isAbsPath(path)) {
        return GixError.withDetail(GixErrorKind.InvalidInput, "submodule path must be relative", path);
    }
    let pos: usize = 0;
    while (pos <= path.len) {
        let end = pos;
        while (end < path.len and path[end] != '/' and path[end] != '\\') {
            end += 1;
        }
        const comp = path[pos..end];
        if (eqBytes(comp, "..") or eqBytes(comp, ".") or eqIgnoreAsciiCase(comp, ".git")) {
            return GixError.withDetail(GixErrorKind.InvalidInput, "invalid submodule path component", path);
        }
        if (end >= path.len) break;
        pos = end + 1;
    }
    return GixError.ok();
}

/// Append `name` textually below `<git_dir>/modules/` (preserving Git's textual append semantics).
pub fn submoduleGitDirFromName(allocator: std.mem.Allocator, git_dir: []const u8, name: []const u8) -> SubmodulePathRes {
    const verr = validateSubmoduleName(name);
    if (verr.isErr()) return SubmodulePathRes{ path: null, err: verr };
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(allocator, git_dir)) {
        buf.deinit(allocator);
        return SubmodulePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    }
    if (git_dir.len > 0 and git_dir[git_dir.len - 1] != '/') {
        * = buf.append(allocator, '/');
    }
    * = buf.appendSlice(allocator, "modules/");
    * = buf.appendSlice(allocator, name);
    const out = dupBytes(allocator, buf.slice());
    buf.deinit(allocator);
    if (out == null) return SubmodulePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    return SubmodulePathRes{ path: out, err: GixError.ok() };
}

fn isDirSep(b: u8) -> bool {
    return b == '/' or b == '\\';
}

fn startsWithDotSlash(url: []const u8) -> bool {
    return url.len >= 2 and url[0] == '.' and isDirSep(url[1]);
}

fn startsWithDotDotSlash(url: []const u8) -> bool {
    return url.len >= 3 and url[0] == '.' and url[1] == '.' and isDirSep(url[2]);
}

fn findByte(s: []const u8, needle: u8) -> usize? {
    let i: usize = 0;
    while (i < s.len) {
        if (s[i] == needle) return i;
        i += 1;
    }
    return null;
}

fn rfindByte(s: []const u8, needle: u8) -> usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (s[i] == needle) return i;
    }
    return null;
}

fn rfindDirSep(s: []const u8) -> usize? {
    let i = s.len;
    while (i > 0) {
        i -= 1;
        if (isDirSep(s[i])) return i;
    }
    return null;
}

/// Port of Git's `relative_url()` in `remote.c` (mirroring `src/submodule/url.rs`).
/// Resolves a leading `./` or `../` submodule URL against `remote_url`.
pub fn resolveRelativeSubmoduleUrl(
    allocator: std.mem.Allocator,
    remote_url: []const u8,
    raw_sub_url: []const u8,
) -> SubmodulePathRes {
    if (remote_url.len == 0) {
        return SubmodulePathRes{
            path: null,
            err: GixError.make(GixErrorKind.InvalidInput, "cannot resolve relative submodule URL against empty remote URL"),
        };
    }

    let remote = ByteBuf.empty();
    defer remote.deinit(allocator);
    if (!remote.appendSlice(allocator, remote_url)) {
        return SubmodulePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    }
    if (remote.len() > 0 and isDirSep(remote.slice()[remote.len() - 1])) {
        remote.len_val -= 1;
    }

    const colon_pos = findByte(remote.slice(), ':');
    const slash_pos = findByte(remote.slice(), '/');
    let local = true;
    if (cp := colon_pos) {
        if (sp := slash_pos) {
            local = sp < cp;
        } else {
            local = false;
        }
    }
    const relative = local and !(remote.len() > 0 and isDirSep(remote.slice()[0]));

    if (relative and !startsWithDotSlash(remote.slice()) and !startsWithDotDotSlash(remote.slice())) {
        let prefixed = ByteBuf.empty();
        * = prefixed.appendSlice(allocator, "./");
        * = prefixed.appendSlice(allocator, remote.slice());
        remote.deinit(allocator);
        remote = prefixed;
    }

    let url = raw_sub_url;
    let colonsep = false;
    while (true) {
        if (startsWithDotDotSlash(url)) {
            url = url[3..];
            if (sep := rfindDirSep(remote.slice())) {
                remote.len_val = sep;
            } else if (cp := rfindByte(remote.slice(), ':')) {
                remote.len_val = cp;
                colonsep = true;
            } else if (relative or eqBytes(remote.slice(), ".")) {
                return SubmodulePathRes{
                    path: null,
                    err: GixError.make(GixErrorKind.InvalidInput, "cannot strip one component off submodule remote URL"),
                };
            } else {
                remote.clear();
                * = remote.append(allocator, '.');
            }
        } else if (startsWithDotSlash(url)) {
            url = url[2..];
        } else {
            break;
        }
    }

    * = remote.append(allocator, if (colonsep) ':' else '/');
    * = remote.appendSlice(allocator, url);
    if (endsWith(url, "/") and remote.len() > 0) {
        remote.len_val -= 1;
    }

    let final_slice = remote.slice();
    if (startsWithDotSlash(final_slice)) {
        final_slice = final_slice[2..];
    }

    const out = dupBytes(allocator, final_slice) orelse return SubmodulePathRes{
        path: null,
        err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
    };
    return SubmodulePathRes{ path: out, err: GixError.ok() };
}

fn dirExistsAbs(path: []const u8) -> bool {
    let dir = std.fs.openDirAbsolute(path, .{}) catch return false;
    dir.close();
    return true;
}

fn fileExistsAbs(path: []const u8) -> bool {
    let f = std.fs.openFileAbsolute(path, .{}) catch return false;
    f.close();
    return true;
}

fn parseGitdirPointerFile(allocator: std.mem.Allocator, gitfile_path: []const u8) -> SubmodulePathRes {
    let f = std.fs.openFileAbsolute(gitfile_path, .{}) catch {
        return SubmodulePathRes{ path: null, err: GixError.withDetail(GixErrorKind.Io, "cannot open .git file", gitfile_path) };
    };
    defer f.close();
    let buf: [4096]u8 = undefined;
    const n = f.read(&buf) catch {
        return SubmodulePathRes{ path: null, err: GixError.withDetail(GixErrorKind.Io, "cannot read .git file", gitfile_path) };
    };
    const content = trimAsciiWhitespace(buf[0..n]);
    if (!startsWith(content, "gitdir:")) {
        return SubmodulePathRes{ path: null, err: GixError.withDetail(GixErrorKind.InvalidInput, "invalid gitdir file", gitfile_path) };
    }
    const target_raw = trimAsciiWhitespace(content[7..]);
    if (target_raw.len == 0) {
        return SubmodulePathRes{ path: null, err: GixError.withDetail(GixErrorKind.InvalidInput, "empty gitdir target", gitfile_path) };
    }
    if (isAbsPath(target_raw)) {
        const dup = dupBytes(allocator, target_raw) orelse return SubmodulePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        return SubmodulePathRes{ path: dup, err: GixError.ok() };
    }
    // Resolve relative to parent directory of gitfile_path
    let parent_end: usize = gitfile_path.len;
    while (parent_end > 0 and gitfile_path[parent_end - 1] != '/') parent_end -= 1;
    const base = if (parent_end > 1) gitfile_path[0 .. parent_end - 1] else "/";
    const joined = gixJoinPath(allocator, base, target_raw) orelse return SubmodulePathRes{ path: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    return SubmodulePathRes{ path: joined, err: GixError.ok() };
}

// ---------------------------------------------------------------------------
// ModulesFile (.gitmodules parser & query layer)
// ---------------------------------------------------------------------------

/// Parsed `.gitmodules` configuration combined with superproject overrides.
pub struct ModulesFile {
    pub entries: GixList<ConfigKV>,
    pub names: GixList<[]u8>,
    pub allocator: std.mem.Allocator,

    pub static fn parse(allocator: std.mem.Allocator, bytes: []const u8) -> ModulesFile {
        let entries = GixList<ConfigKV>.empty();
        * = parseGitConfigBytes(allocator, bytes, ConfigSourceKind.Local, &entries);
        let names = collectSubmoduleNames(allocator, entries.slice());
        return ModulesFile{
            entries: entries,
            names: names,
            allocator: allocator,
        };
    }

    pub fn lookupValue(name: []const u8, key: []const u8) -> ([]const u8)? {
        let i = _.entries.len();
        while (i > 0) {
            i -= 1;
            const kv = _.entries.ptr[i];
            if (eqIgnoreAsciiCase(kv.section, "submodule") and eqIgnoreAsciiCase(kv.key, key)) {
                if (sub := kv.subsection) {
                    if (eqBytes(sub, name)) return kv.value;
                }
            }
        }
        return null;
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len()) {
            _.entries.ptr[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
        i = 0;
        while (i < _.names.len()) {
            freeBytes(_.allocator, _.names.ptr[i]);
            i += 1;
        }
        _.names.deinit(_.allocator);
    }
}

fn collectSubmoduleNames(allocator: std.mem.Allocator, entries: []const ConfigKV) -> GixList<[]u8> {
    let names = GixList<[]u8>.empty();
    for (kv of entries) {
        if (!eqIgnoreAsciiCase(kv.section, "submodule")) continue;
        const sub = kv.subsection orelse continue;
        let exists = false;
        for (existing of names.slice()) {
            if (eqBytes(existing, sub)) {
                exists = true;
                break;
            }
        }
        if (!exists) {
            if (dup := dupBytes(allocator, sub)) {
                * = names.append(allocator, dup);
            }
        }
    }
    return names;
}

/// Load `.gitmodules` from `repo`'s worktree (if present).
pub fn loadModulesFile(repo: *const Repository) -> ModulesFile? {
    const workdir = repo.work_dir orelse return null;
    const mod_path = gixJoinPath(repo.allocator, workdir, MODULES_FILE) orelse return null;
    defer freeBytes(repo.allocator, mod_path);

    let f = std.fs.openFileAbsolute(mod_path, .{}) catch return null;
    defer f.close();
    const bytes = f.readToEndAlloc(repo.allocator, 8 * 1024 * 1024) catch return null;
    defer { unsafe { repo.allocator.free(bytes); } }
    return ModulesFile.parse(repo.allocator, bytes);
}

// ---------------------------------------------------------------------------
// Submodule Handle (mirroring `gix::Submodule`)
// ---------------------------------------------------------------------------

/// Handle to a configured submodule within a superproject [`Repository`].
pub struct Submodule {
    pub repo: *const Repository,
    pub modules: *const ModulesFile,
    pub name_buf: []const u8,

    pub static fn init(repo: *const Repository, modules: *const ModulesFile, name_str: []const u8) -> Submodule {
        return Submodule{
            repo: repo,
            modules: modules,
            name_buf: name_str,
        };
    }

    pub fn name() -> []const u8 {
        return _.name_buf;
    }

    pub fn validatedName() -> SubmoduleStrRes {
        const err = validateSubmoduleName(_.name_buf);
        if (err.isErr()) return SubmoduleStrRes{ value: null, err: err };
        return SubmoduleStrRes{ value: _.name_buf, err: GixError.ok() };
    }

    /// Look up `submodule.<name>.<key>` honoring superproject config overrides over `.gitmodules`.
    fn lookupEffective(key: []const u8) -> ([]const u8)? {
        if (ov := lookupLastEntry(&_.repo.config_entries, "submodule", _.name_buf, key)) {
            return ov;
        }
        return _.modules.lookupValue(_.name_buf, key);
    }

    pub fn tryPath() -> SubmoduleStrRes {
        const raw = _.lookupEffective("path") orelse return SubmoduleStrRes{ value: null, err: GixError.ok() };
        const verr = validateSubmodulePath(raw);
        if (verr.isErr()) return SubmoduleStrRes{ value: null, err: verr };
        return SubmoduleStrRes{ value: raw, err: GixError.ok() };
    }

    pub fn path() -> SubmoduleStrRes {
        const res = _.tryPath();
        if (res.err.isErr()) return res;
        if (res.value == null) {
            return SubmoduleStrRes{
                value: null,
                err: GixError.withDetail(GixErrorKind.NotFound, "submodule missing 'path' field", _.name_buf),
            };
        }
        return res;
    }

    pub fn url() -> SubmoduleStrRes {
        const raw = _.lookupEffective("url") orelse return SubmoduleStrRes{
            value: null,
            err: GixError.withDetail(GixErrorKind.NotFound, "submodule missing 'url' field", _.name_buf),
        };
        if (raw.len == 0) {
            return SubmoduleStrRes{
                value: null,
                err: GixError.withDetail(GixErrorKind.InvalidInput, "submodule URL is empty", _.name_buf),
            };
        }
        return SubmoduleStrRes{ value: raw, err: GixError.ok() };
    }

    /// Resolve relative URLs (`./` or `../`) from `.gitmodules` against the superproject's remote URL.
    pub fn resolvedUrl(allocator: std.mem.Allocator) -> SubmodulePathRes {
        const ures = _.url();
        if (ures.err.isErr()) return SubmodulePathRes{ path: null, err: ures.err };
        const configured_url = ures.value orelse return SubmodulePathRes{
            path: null,
            err: GixError.make(GixErrorKind.NotFound, "missing submodule url"),
        };

        const has_override = lookupLastEntry(&_.repo.config_entries, "submodule", _.name_buf, "url") != null;
        if (!has_override and (startsWithDotSlash(configured_url) or startsWithDotDotSlash(configured_url))) {
            let remote_name: []const u8 = "origin";
            let names = repoRemoteNames(_.repo);
            if (names.len() == 1) {
                remote_name = names.ptr[0];
            }
            names.deinit(_.repo.allocator);

            const remote_url = lookupLastEntry(&_.repo.config_entries, "remote", remote_name, "url") orelse
                (_.repo.work_dir orelse _.repo.git_dir);
            return resolveRelativeSubmoduleUrl(allocator, remote_url, configured_url);
        }

        const parsed = parseGitUrl(configured_url);
        if (parsed.scheme == UrlScheme.File and !isAbsPath(configured_url)) {
            const root = _.repo.work_dir orelse _.repo.git_dir;
            const joined = gixJoinPath(allocator, root, configured_url) orelse return SubmodulePathRes{
                path: null,
                err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
            };
            return SubmodulePathRes{ path: joined, err: GixError.ok() };
        }

        const dup = dupBytes(allocator, configured_url) orelse return SubmodulePathRes{
            path: null,
            err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
        };
        return SubmodulePathRes{ path: dup, err: GixError.ok() };
    }

    pub fn update() -> SubmoduleUpdate? {
        const raw = _.lookupEffective("update") orelse return null;
        return SubmoduleUpdate.parse(raw);
    }

    pub fn branch() -> SubmoduleBranch? {
        const raw = _.lookupEffective("branch") orelse return null;
        return SubmoduleBranch.parse(raw);
    }

    pub fn fetchRecurse() -> SubmoduleFetchRecurse? {
        if (raw := _.lookupEffective("fetchrecursesubmodules")) {
            return SubmoduleFetchRecurse.parse(raw);
        }
        if (global_raw := lookupLastEntry(&_.repo.config_entries, "fetch", null, "recursesubmodules")) {
            return SubmoduleFetchRecurse.parse(global_raw);
        }
        return null;
    }

    pub fn ignore() -> SubmoduleIgnore? {
        const raw = _.lookupEffective("ignore") orelse return null;
        return SubmoduleIgnore.parse(raw);
    }

    pub fn shallow() -> bool? {
        const raw = _.lookupEffective("shallow") orelse return null;
        return parseConfigBool(raw);
    }

    /// Return true if the submodule is considered active according to `submodule.<name>.active`,
    /// `submodule.<name>.url` in superproject config, or `submodule.active` pathspecs.
    pub fn isActive() -> bool {
        if (raw := lookupLastEntry(&_.repo.config_entries, "submodule", _.name_buf, "active")) {
            if (b := parseConfigBool(raw)) return b;
        }
        if (lookupLastEntry(&_.repo.config_entries, "submodule", _.name_buf, "url") != null) {
            return true;
        }
        if (active_spec := lookupLastEntry(&_.repo.config_entries, "submodule", null, "active")) {
            if (eqBytes(active_spec, ".")) return true;
        }
        return false;
    }

    /// Return the gitlink commit ObjectId from the superproject's index, if present.
    pub fn indexId() -> SubmoduleOidRes {
        const pres = _.path();
        if (pres.err.isErr()) return SubmoduleOidRes{ id: null, err: pres.err };
        const rel = pres.value orelse return SubmoduleOidRes{ id: null, err: GixError.ok() };

        const idx_res = repoReadIndex(_.repo);
        if (idx_res.err.isErr()) return SubmoduleOidRes{ id: null, err: idx_res.err };
        let idx = idx_res.index orelse return SubmoduleOidRes{ id: null, err: GixError.ok() };
        defer idx.deinit(_.repo.allocator);

        if (entry := idx.entryByPath(rel)) {
            if (entry.mode == 0o160000) {
                return SubmoduleOidRes{ id: entry.id, err: GixError.ok() };
            }
        }
        return SubmoduleOidRes{ id: null, err: GixError.ok() };
    }

    /// Return the gitlink commit ObjectId recorded in `HEAD^{tree}`, if present.
    pub fn headId() -> SubmoduleOidRes {
        const pres = _.path();
        if (pres.err.isErr()) return SubmoduleOidRes{ id: null, err: pres.err };
        const rel = pres.value orelse return SubmoduleOidRes{ id: null, err: GixError.ok() };

        const hid_res = repoHeadId(_.repo);
        if (hid_res.err.isErr()) return SubmoduleOidRes{ id: null, err: hid_res.err };
        const hid = hid_res.id orelse return SubmoduleOidRes{ id: null, err: GixError.ok() };

        const cres = repoFindCommit(_.repo, hid.id);
        if (cres.err.isErr()) return SubmoduleOidRes{ id: null, err: cres.err };
        let commit = cres.commit orelse return SubmoduleOidRes{ id: null, err: GixError.ok() };
        defer commit.deinit();

        const tres = commit.tree();
        if (tres.err.isErr()) return SubmoduleOidRes{ id: null, err: tres.err };
        let tree = tres.tree orelse return SubmoduleOidRes{ id: null, err: GixError.ok() };
        defer tree.deinit();

        const eres = tree.lookupEntryByPath(rel);
        if (eres.err.isErr()) return SubmoduleOidRes{ id: null, err: eres.err };
        if (entry := eres.entry) {
            if (entry.mode.isCommit()) {
                return SubmoduleOidRes{ id: entry.oid, err: GixError.ok() };
            }
        }
        return SubmoduleOidRes{ id: null, err: GixError.ok() };
    }

    /// Return `<superproject.git_dir>/modules/<name>`.
    pub fn gitDir(allocator: std.mem.Allocator) -> SubmodulePathRes {
        return submoduleGitDirFromName(allocator, _.repo.git_dir, _.name_buf);
    }

    /// Return `<superproject.work_dir>/<path>`, or `null` if superproject is bare.
    pub fn workDir(allocator: std.mem.Allocator) -> SubmodulePathRes {
        const workdir = _.repo.work_dir orelse return SubmodulePathRes{ path: null, err: GixError.ok() };
        const pres = _.path();
        if (pres.err.isErr()) return SubmodulePathRes{ path: null, err: pres.err };
        const rel = pres.value orelse return SubmodulePathRes{ path: null, err: GixError.ok() };
        const joined = gixJoinPath(allocator, workdir, rel) orelse return SubmodulePathRes{
            path: null,
            err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
        };
        return SubmodulePathRes{ path: joined, err: GixError.ok() };
    }

    /// Return the submodule's `.git` path, honoring old-form `.git` directories and `.git` pointer files.
    pub fn gitDirTryOldForm(allocator: std.mem.Allocator) -> SubmodulePathRes {
        const wd_res = _.workDir(allocator);
        if (wd_res.err.isErr()) return wd_res;
        if (wd := wd_res.path) {
            defer freeBytes(allocator, wd);
            if (dot_git := gixJoinPath(allocator, wd, ".git")) {
                if (dirExistsAbs(dot_git)) {
                    return SubmodulePathRes{ path: dot_git, err: GixError.ok() };
                }
                if (fileExistsAbs(dot_git)) {
                    const ptr_res = parseGitdirPointerFile(allocator, dot_git);
                    freeBytes(allocator, dot_git);
                    if (ptr_res.err.isOk() and ptr_res.path != null) {
                        return ptr_res;
                    }
                    if (p := ptr_res.path) freeBytes(allocator, p);
                } else {
                    freeBytes(allocator, dot_git);
                }
            }
        }
        return _.gitDir(allocator);
    }

    /// Query coarse state of the submodule (repository existence, old-form, checkout, superproject config).
    pub fn state() -> SubmoduleStateRes {
        const alloc = _.repo.allocator;
        const gdir_res = _.gitDirTryOldForm(alloc);
        if (gdir_res.err.isErr()) return SubmoduleStateRes{ state: SubmoduleState.empty(), err: gdir_res.err };
        let repo_exists = false;
        if (gd := gdir_res.path) {
            repo_exists = dirExistsAbs(gd);
            freeBytes(alloc, gd);
        }

        let is_old = false;
        let has_checkout = false;
        const wd_res = _.workDir(alloc);
        if (wd_res.err.isOk()) {
            if (wd := wd_res.path) {
                if (dot_git := gixJoinPath(alloc, wd, ".git")) {
                    is_old = dirExistsAbs(dot_git);
                    has_checkout = is_old or fileExistsAbs(dot_git);
                    freeBytes(alloc, dot_git);
                }
                freeBytes(alloc, wd);
            }
        }

        let has_super_cfg = false;
        for (kv of _.repo.config_entries.slice()) {
            if (eqIgnoreAsciiCase(kv.section, "submodule")) {
                if (sub := kv.subsection) {
                    if (eqBytes(sub, _.name_buf)) {
                        has_super_cfg = true;
                        break;
                    }
                }
            }
        }

        return SubmoduleStateRes{
            state: SubmoduleState{
                repository_exists: repo_exists,
                is_old_form: is_old,
                worktree_checkout: has_checkout,
                superproject_configuration: has_super_cfg,
            },
            err: GixError.ok(),
        };
    }

    /// Open the submodule as a [`Repository`], or return `null` if uninitialized.
    pub fn open() -> SubmoduleRepoRes {
        const alloc = _.repo.allocator;
        const gdir_res = _.gitDirTryOldForm(alloc);
        if (gdir_res.err.isErr()) return SubmoduleRepoRes{ repo: null, err: gdir_res.err };
        const gd = gdir_res.path orelse return SubmoduleRepoRes{ repo: null, err: GixError.ok() };
        defer freeBytes(alloc, gd);
        if (!dirExistsAbs(gd)) {
            return SubmoduleRepoRes{ repo: null, err: GixError.ok() };
        }
        const open_res = openRepositoryWithOptions(alloc, gd, OpenOptions.defaults());
        if (open_res.err.isNotFound()) {
            return SubmoduleRepoRes{ repo: null, err: GixError.ok() };
        }
        return SubmoduleRepoRes{ repo: open_res.repo, err: open_res.err };
    }

    /// Compute the submodule's status honoring `ignore_mode` and `check_dirty`.
    pub fn status(ignore_mode: SubmoduleIgnore, check_dirty: bool) -> SubmoduleStatusRes {
        const st_res = _.state();
        if (st_res.err.isErr()) return SubmoduleStatusRes{ status: SubmoduleStatus.empty(), err: st_res.err };
        let out = SubmoduleStatus.empty();
        out.state = st_res.state;
        if (ignore_mode == SubmoduleIgnore.All) {
            return SubmoduleStatusRes{ status: out, err: GixError.ok() };
        }

        const idx_res = _.indexId();
        if (idx_res.err.isOk()) {
            out.index_id = idx_res.id;
        }
        if (!out.state.repository_exists) {
            return SubmoduleStatusRes{ status: out, err: GixError.ok() };
        }

        const open_res = _.open();
        if (open_res.err.isErr()) {
            return SubmoduleStatusRes{ status: out, err: open_res.err };
        }
        let sm_repo = open_res.repo orelse {
            out.state.repository_exists = false;
            return SubmoduleStatusRes{ status: out, err: GixError.ok() };
        };
        defer sm_repo.deinit();

        const hid_res = repoHeadId(&sm_repo);
        if (hid_res.err.isOk()) {
            if (h := hid_res.id) {
                out.checked_out_head_id = h.id;
            }
        }
        if (ignore_mode == SubmoduleIgnore.Dirty) {
            return SubmoduleStatusRes{ status: out, err: GixError.ok() };
        }
        if (check_dirty) {
            if (d := out.isDirty()) {
                if (d) return SubmoduleStatusRes{ status: out, err: GixError.ok() };
            }
        }
        out.checked_worktree = out.state.worktree_checkout;
        return SubmoduleStatusRes{ status: out, err: GixError.ok() };
    }
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct SubmodulePathRes {
    pub path: ([]u8)?,
    pub err: GixError,
}

pub struct SubmoduleStrRes {
    pub value: ([]const u8)?,
    pub err: GixError,
}

pub struct SubmoduleOidRes {
    pub id: ObjectId?,
    pub err: GixError,
}

pub struct SubmoduleStateRes {
    pub state: SubmoduleState,
    pub err: GixError,
}

pub struct SubmoduleRepoRes {
    pub repo: Repository?,
    pub err: GixError,
}

pub struct SubmoduleStatusRes {
    pub status: SubmoduleStatus,
    pub err: GixError,
}
