// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// High-level repository cloning: `PrepareFetch`, `PrepareCheckout`, remote/refspec setup,
// single-revision and shallow clone validation, local clone transfer, and worktree checkout.
// Ported from `src/clone/{mod,access,checkout}.rs` and `src/clone/fetch/{mod,util}.rs`.

const std = @import("std");
import { ObjectId, Kind as HashKind } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    RepositoryKind,
    Progress,
    ProgressUnit,
    InterruptFlag,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    gixJoinPath,
    parentDirPath,
    eqBytes,
    startsWith,
    endsWith,
    trimAsciiWhitespace,
    isAbsPath,
} from "./types.cp";
import { OpenOptions, openRepositoryWithOptions } from "./open.cp";
import {
    parseGitUrl,
    UrlScheme,
    RefSpec,
    RefSpecOp,
    parseRefSpec,
    stripFileScheme,
} from "./remote_core.cp";
import {
    ShallowMode,
    RefMapOptions,
    FetchOutcome,
    FetchTags,
} from "./remote_fetch.cp";
import {
    ReferenceEdit,
    PreviousValue,
    applyReferenceEdit,
    findRefExact,
    listRefsInRepo,
} from "./reference.cp";
import { repoHeadId } from "./repository_refs.cp";
import { repoFindCommit } from "./repository_objects.cp";
import {
    CheckoutOptions,
    CheckoutOutcome,
    checkoutTreeToWorktree,
} from "./worktree.cp";

// ---------------------------------------------------------------------------
// Clone Creation Kind & Options
// ---------------------------------------------------------------------------

/// Whether the cloned repository should have a working tree or be bare.
pub enum CloneKind {
    Bare,
    WithWorktree,
}

/// Options controlling initial repository creation prior to fetching.
pub struct CloneCreateOptions {
    pub destination_must_be_empty: bool,
    pub object_hash: HashKind,
    pub initial_branch: ([]const u8)?,

    pub static fn defaults() -> CloneCreateOptions {
        return CloneCreateOptions{
            destination_must_be_empty: true,
            object_hash: HashKind.Sha1,
            initial_branch: null,
        };
    }
}

/// Progress identifiers emitted by [`PrepareCheckout::mainWorktree`].
pub enum CloneProgressId {
    CheckoutFiles,
    BytesWritten,

    pub fn fourcc() -> []const u8 {
        return switch (_) {
            .CheckoutFiles => "CLCF",
            .BytesWritten => "CLCB",
        };
    }
}

// ---------------------------------------------------------------------------
// Single-Revision Clone Validation (mirroring `src/clone/mod.rs` & `access.rs`)
// ---------------------------------------------------------------------------

/// Validate a revision string for `PrepareFetch.withRevision()`:
/// must be `HEAD`, a full reference name (`refs/...`), or a full hex object ID (40 or 64 hex chars).
pub fn validateCloneRevision(rev: []const u8) -> GixError {
    if (rev.len == 0) {
        return GixError.make(GixErrorKind.InvalidInput, "clone revision must not be empty");
    }
    if (eqBytes(rev, "HEAD")) return GixError.ok();
    if (startsWith(rev, "refs/") and rev.len > 5) return GixError.ok();

    if (rev.len == 40 or rev.len == 64) {
        let all_hex = true;
        let i: usize = 0;
        while (i < rev.len) {
            const c = rev[i];
            const is_hex = (c >= '0' and c <= '9') or (c >= 'a' and c <= 'f') or (c >= 'A' and c <= 'F');
            if (!is_hex) {
                all_hex = false;
                break;
            }
            i += 1;
        }
        if (all_hex) return GixError.ok();
    }

    return GixError.withDetail(
        GixErrorKind.InvalidInput,
        "clone revision must be HEAD, a full reference name (refs/...), or a full object ID",
        rev,
    );
}

// ---------------------------------------------------------------------------
// Filesystem Helpers for Clone Initialization & Local Transfer
// ---------------------------------------------------------------------------

fn cloneDirIsEmptyOrMissing(abs_path: []const u8) -> bool {
    let dir = std.fs.openDirAbsolute(abs_path, .{ iterate: true }) catch return true;
    defer dir.close();
    let it = dir.iterate();
    const first = it.next() catch return false;
    return first == null;
}

fn cloneWriteFile(abs_path: []const u8, data: []const u8) -> GixError {
    if (parent := parentDirPath(abs_path)) {
        std.fs.makeDirAbsolute(parent) catch {};
    }
    let f = std.fs.createFileAbsolute(abs_path, .{ truncate: true }) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to create file during clone", abs_path);
    };
    defer f.close();
    f.writeAll(data) catch {
        return GixError.withDetail(GixErrorKind.Io, "failed to write file during clone", abs_path);
    };
    return GixError.ok();
}

fn cloneInitBareSkeleton(allocator: std.mem.Allocator, git_dir: []const u8, bare: bool, default_branch: []const u8) -> GixError {
    std.fs.makeDirAbsolute(git_dir) catch {};

    const dirs: [6][]const u8 = [
        "objects",
        "objects/pack",
        "objects/info",
        "refs",
        "refs/heads",
        "refs/tags",
    ];
    for (sub of dirs) {
        if (p := gixJoinPath(allocator, git_dir, sub)) {
            std.fs.makeDirAbsolute(p) catch {};
            freeBytes(allocator, p);
        }
    }

    // Write HEAD
    const head_path = gixJoinPath(allocator, git_dir, "HEAD") orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
    defer freeBytes(allocator, head_path);
    let head_buf = ByteBuf.empty();
    defer head_buf.deinit(allocator);
    * = head_buf.appendSlice(allocator, "ref: refs/heads/");
    * = head_buf.appendSlice(allocator, default_branch);
    * = head_buf.append(allocator, '\n');
    const herr = cloneWriteFile(head_path, head_buf.slice());
    if (herr.isErr()) return herr;

    // Write config
    const cfg_path = gixJoinPath(allocator, git_dir, "config") orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
    defer freeBytes(allocator, cfg_path);
    const cfg_text = if (bare)
        "[core]\n\trepositoryformatversion = 0\n\tfilemode = true\n\tbare = true\n"
    else
        "[core]\n\trepositoryformatversion = 0\n\tfilemode = true\n\tbare = false\n\tlogallrefupdates = true\n";
    return cloneWriteFile(cfg_path, cfg_text);
}

fn copyDirRecursive(allocator: std.mem.Allocator, src_dir: []const u8, dst_dir: []const u8) -> usize {
    let copied: usize = 0;
    let sdir = std.fs.openDirAbsolute(src_dir, .{ iterate: true }) catch return 0;
    defer sdir.close();
    std.fs.makeDirAbsolute(dst_dir) catch {};

    let it = sdir.iterate();
    while (true) {
        const next_opt = it.next() catch break;
        const entry = next_opt orelse break;
        const src_child = gixJoinPath(allocator, src_dir, entry.name) orelse continue;
        const dst_child = gixJoinPath(allocator, dst_dir, entry.name) orelse {
            freeBytes(allocator, src_child);
            continue;
        };
        if (entry.kind == .directory) {
            copied += copyDirRecursive(allocator, src_child, dst_child);
        } else if (entry.kind == .file) {
            let sf = std.fs.openFileAbsolute(src_child, .{}) catch {
                freeBytes(allocator, src_child);
                freeBytes(allocator, dst_child);
                continue;
            };
            const data = sf.readToEndAlloc(allocator, 128 * 1024 * 1024) catch {
                sf.close();
                freeBytes(allocator, src_child);
                freeBytes(allocator, dst_child);
                continue;
            };
            sf.close();
            const werr = cloneWriteFile(dst_child, data);
            unsafe { allocator.free(data); }
            if (werr.isOk()) copied += 1;
        }
        freeBytes(allocator, src_child);
        freeBytes(allocator, dst_child);
    }
    return copied;
}

fn appendRemoteConfigToRepo(
    allocator: std.mem.Allocator,
    git_dir: []const u8,
    remote_name: []const u8,
    url: []const u8,
    bare: bool,
    branch_name: ([]const u8)?,
) -> GixError {
    const cfg_path = gixJoinPath(allocator, git_dir, "config") orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
    defer freeBytes(allocator, cfg_path);

    let existing = ByteBuf.empty();
    defer existing.deinit(allocator);
    if (f := std.fs.openFileAbsolute(cfg_path, .{}) catch null) {
        let fh = f;
        if (raw := fh.readToEndAlloc(allocator, 4 * 1024 * 1024) catch null) {
            * = existing.appendSlice(allocator, raw);
            unsafe { allocator.free(raw); }
        }
        fh.close();
    }

    * = existing.appendSlice(allocator, "[remote \"");
    * = existing.appendSlice(allocator, remote_name);
    * = existing.appendSlice(allocator, "\"]\n\turl = ");
    * = existing.appendSlice(allocator, url);
    * = existing.append(allocator, '\n');
    if (!bare) {
        * = existing.appendSlice(allocator, "\tfetch = +refs/heads/*:refs/remotes/");
        * = existing.appendSlice(allocator, remote_name);
        * = existing.appendSlice(allocator, "/*\n");
    }

    if (bname := branch_name) {
        if (!bare) {
            * = existing.appendSlice(allocator, "[branch \"");
            * = existing.appendSlice(allocator, bname);
            * = existing.appendSlice(allocator, "\"]\n\tremote = ");
            * = existing.appendSlice(allocator, remote_name);
            * = existing.appendSlice(allocator, "\n\tmerge = refs/heads/");
            * = existing.appendSlice(allocator, bname);
            * = existing.append(allocator, '\n');
        }
    }

    return cloneWriteFile(cfg_path, existing.slice());
}

fn cleanupCloneDestination(repo: *const Repository, remove_worktree: bool) {
    if (!remove_worktree) return;
    const target = repo.work_dir orelse repo.git_dir;
    std.fs.deleteTreeAbsolute(target) catch {};
}

// ---------------------------------------------------------------------------
// PrepareCheckout (mirroring `src/clone/checkout.rs`)
// ---------------------------------------------------------------------------

/// Handle holding a freshly cloned repository ready for main-worktree checkout.
pub struct PrepareCheckout {
    pub repo_opt: Repository?,
    pub remove_worktree_on_drop: bool,
    pub allocator: std.mem.Allocator,

    pub fn repo() -> (*const Repository)? {
        if (_.repo_opt != null) {
            return &_.repo_opt.?;
        }
        return null;
    }

    /// Persist and return the cloned repository without performing checkout.
    pub fn persist(*_) -> Repository? {
        const out = _.repo_opt;
        _.repo_opt = null;
        return out;
    }

    /// Checkout the main worktree from `HEAD^{tree}`, writing `.git/index`.
    /// No-op if the cloned repository is empty (unborn `HEAD`).
    pub fn mainWorktree(
        *_,
        progress: *Progress,
        interrupt: (*const InterruptFlag)?,
    ) -> CloneCheckoutRes {
        const repo_val = _.repo_opt orelse return CloneCheckoutRes{
            repo: null,
            outcome: CheckoutOutcome.empty(),
            err: GixError.make(GixErrorKind.InvalidInput, "PrepareCheckout repository already consumed"),
        };
        const workdir = repo_val.work_dir orelse return CloneCheckoutRes{
            repo: null,
            outcome: CheckoutOutcome.empty(),
            err: GixError.make(GixErrorKind.BareRepository, "bare repository cannot have a main worktree checkout"),
        };

        const hid_res = repoHeadId(&repo_val);
        if (hid_res.err.isNotFound() or hid_res.id == null) {
            // Unborn / empty repository: return cleanly with empty outcome
            const out_repo = _.repo_opt;
            _.repo_opt = null;
            return CloneCheckoutRes{
                repo: out_repo,
                outcome: CheckoutOutcome.empty(),
                err: GixError.ok(),
            };
        }
        if (hid_res.err.isErr()) {
            return CloneCheckoutRes{ repo: null, outcome: CheckoutOutcome.empty(), err: hid_res.err };
        }
        const head_id = hid_res.id.?;

        const cres = repoFindCommit(&repo_val, head_id.id);
        if (cres.err.isErr()) {
            return CloneCheckoutRes{ repo: null, outcome: CheckoutOutcome.empty(), err: cres.err };
        }
        let commit = cres.commit orelse return CloneCheckoutRes{
            repo: null,
            outcome: CheckoutOutcome.empty(),
            err: GixError.make(GixErrorKind.NotFound, "HEAD commit not found"),
        };
        const tree_id = commit.treeId();
        commit.deinit();

        const root_tree = tree_id orelse return CloneCheckoutRes{
            repo: null,
            outcome: CheckoutOutcome.empty(),
            err: GixError.make(GixErrorKind.InvalidObject, "HEAD commit missing tree id"),
        };

        let opts = CheckoutOptions.defaults();
        opts.destination_is_initially_empty = true;
        opts.write_index = true;

        progress.initTask(null, ProgressUnit.Files);
        const co_res = checkoutTreeToWorktree(&repo_val, root_tree, workdir, opts, interrupt);
        if (co_res.err.isErr()) {
            progress.fail(co_res.err.message);
            return CloneCheckoutRes{ repo: null, outcome: co_res.outcome, err: co_res.err };
        }
        progress.set(co_res.outcome.files_written);
        progress.done("checkout complete");

        const out_repo = _.repo_opt;
        _.repo_opt = null;
        return CloneCheckoutRes{
            repo: out_repo,
            outcome: co_res.outcome,
            err: GixError.ok(),
        };
    }

    /// Clean up the destination directory if checkout has not been completed or persisted.
    pub fn deinit(*_) {
        if (_.repo_opt != null) {
            cleanupCloneDestination(&_.repo_opt.?, _.remove_worktree_on_drop);
            _.repo_opt.?.deinit();
            _.repo_opt = null;
        }
    }
}

// ---------------------------------------------------------------------------
// PrepareFetch (mirroring `src/clone/mod.rs`, `access.rs`, `fetch/mod.rs`)
// ---------------------------------------------------------------------------

/// Outcome of the fetch phase of a clone operation.
pub struct CloneFetchOutcome {
    pub objects_copied: usize,
    pub refs_updated: usize,
    pub default_branch: ([]u8)?,
    pub is_empty_remote: bool,

    pub static fn empty() -> CloneFetchOutcome {
        return CloneFetchOutcome{
            objects_copied: 0,
            refs_updated: 0,
            default_branch: null,
            is_empty_remote: true,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (db := _.default_branch) {
            freeBytes(allocator, db);
            _.default_branch = null;
        }
    }
}

/// Builder & executor for preparing and running a repository clone.
pub struct PrepareFetch {
    pub repo_opt: Repository?,
    pub url_owned: []u8,
    pub remote_name_owned: ([]u8)?,
    pub ref_name_owned: ([]u8)?,
    pub revision_owned: ([]u8)?,
    pub config_overrides: GixList<[]u8>,
    pub shallow: ShallowMode,
    pub fetch_options: RefMapOptions,
    pub kind: CloneKind,
    pub remove_worktree_on_drop: bool,
    pub allocator: std.mem.Allocator,

    /// Create a new repository at `dest_path` prepared to clone from `url`.
    pub static fn init(
        allocator: std.mem.Allocator,
        url: []const u8,
        dest_path: []const u8,
        kind: CloneKind,
        create_opts: CloneCreateOptions,
        open_opts: OpenOptions,
    ) -> PrepareFetchRes {
        if (url.len == 0) {
            return PrepareFetchRes{ prep: null, err: GixError.make(GixErrorKind.InvalidInput, "clone URL must not be empty") };
        }
        const is_empty_dest = cloneDirIsEmptyOrMissing(dest_path);
        if (create_opts.destination_must_be_empty and !is_empty_dest) {
            return PrepareFetchRes{
                prep: null,
                err: GixError.withDetail(GixErrorKind.AlreadyExists, "clone destination directory is not empty", dest_path),
            };
        }

        const is_bare = kind == CloneKind.Bare;
        const git_dir = if (is_bare)
            (dupBytes(allocator, dest_path) orelse return PrepareFetchRes{ prep: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") })
        else
            (gixJoinPath(allocator, dest_path, ".git") orelse return PrepareFetchRes{ prep: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") });
        defer freeBytes(allocator, git_dir);

        if (!is_bare) {
            std.fs.makeDirAbsolute(dest_path) catch {};
        }
        const branch = create_opts.initial_branch orelse "main";
        const skel_err = cloneInitBareSkeleton(allocator, git_dir, is_bare, branch);
        if (skel_err.isErr()) {
            return PrepareFetchRes{ prep: null, err: skel_err };
        }

        const open_res = openRepositoryWithOptions(allocator, dest_path, open_opts);
        if (open_res.err.isErr() or open_res.repo == null) {
            return PrepareFetchRes{ prep: null, err: open_res.err };
        }

        const url_dup = dupBytes(allocator, url) orelse {
            let r = open_res.repo.?;
            r.deinit();
            return PrepareFetchRes{ prep: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
        };

        return PrepareFetchRes{
            prep: PrepareFetch{
                repo_opt: open_res.repo,
                url_owned: url_dup,
                remote_name_owned: null,
                ref_name_owned: null,
                revision_owned: null,
                config_overrides: GixList<[]u8>.empty(),
                shallow: ShallowMode.NoChange,
                fetch_options: RefMapOptions.defaults(),
                kind: kind,
                remove_worktree_on_drop: is_empty_dest,
                allocator: allocator,
            },
            err: GixError.ok(),
        };
    }

    pub fn withRemoteName(*_, name: []const u8) -> GixError {
        if (name.len == 0) return GixError.make(GixErrorKind.InvalidInput, "remote name must not be empty");
        if (old := _.remote_name_owned) freeBytes(_.allocator, old);
        _.remote_name_owned = dupBytes(_.allocator, name) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        return GixError.ok();
    }

    pub fn withRefName(*_, name: []const u8) -> GixError {
        if (name.len == 0) return GixError.make(GixErrorKind.InvalidInput, "ref name must not be empty");
        if (old := _.ref_name_owned) freeBytes(_.allocator, old);
        _.ref_name_owned = dupBytes(_.allocator, name) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        return GixError.ok();
    }

    pub fn withRevision(*_, rev: []const u8) -> GixError {
        const verr = validateCloneRevision(rev);
        if (verr.isErr()) return verr;
        if (old := _.revision_owned) freeBytes(_.allocator, old);
        _.revision_owned = dupBytes(_.allocator, rev) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        return GixError.ok();
    }

    pub fn withShallow(*_, mode: ShallowMode) {
        _.shallow = mode;
    }

    pub fn withConfigOverride(*_, kv_expr: []const u8) -> GixError {
        const dup = dupBytes(_.allocator, kv_expr) orelse return GixError.make(GixErrorKind.OutOfMemory, "oom");
        if (!_.config_overrides.append(_.allocator, dup)) {
            freeBytes(_.allocator, dup);
            return GixError.make(GixErrorKind.OutOfMemory, "oom");
        }
        return GixError.ok();
    }

    pub fn withFetchOptions(*_, opts: RefMapOptions) {
        _.fetch_options = opts;
    }

    /// Persist the newly created empty repository without fetching.
    pub fn persist(*_) -> Repository? {
        const out = _.repo_opt;
        _.repo_opt = null;
        return out;
    }

    /// Fetch objects and refs from the source URL into the destination repository, without checking out a worktree.
    pub fn fetchOnly(*_, progress: *Progress, interrupt: (*const InterruptFlag)?) -> CloneFetchOnlyRes {
        const repo_val = _.repo_opt orelse return CloneFetchOnlyRes{
            repo: null,
            outcome: CloneFetchOutcome.empty(),
            err: GixError.make(GixErrorKind.InvalidInput, "PrepareFetch repository already consumed"),
        };

        const remote_name: []const u8 = _.remote_name_owned orelse "origin";
        const parsed_url = parseGitUrl(_.url_owned);
        let outcome = CloneFetchOutcome.empty();

        if (parsed_url.scheme == UrlScheme.File) {
            const src_path = stripFileScheme(_.url_owned);
            const src_open = openRepositoryWithOptions(_.allocator, src_path, OpenOptions.defaults());
            if (src_open.err.isErr() or src_open.repo == null) {
                return CloneFetchOnlyRes{ repo: null, outcome: outcome, err: src_open.err };
            }
            let src_repo = src_open.repo.?;
            defer src_repo.deinit();

            // Copy object database
            const src_objs = gixJoinPath(_.allocator, src_repo.commonDir(), "objects") orelse return CloneFetchOnlyRes{
                repo: null,
                outcome: outcome,
                err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
            };
            defer freeBytes(_.allocator, src_objs);
            const dst_objs = gixJoinPath(_.allocator, repo_val.git_dir, "objects") orelse return CloneFetchOnlyRes{
                repo: null,
                outcome: outcome,
                err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
            };
            defer freeBytes(_.allocator, dst_objs);

            progress.initTask(null, ProgressUnit.Objects);
            outcome.objects_copied = copyDirRecursive(_.allocator, src_objs, dst_objs);
            progress.set(outcome.objects_copied);

            // Copy branches and tags
            let src_refs = listRefsInRepo(&src_repo, "refs/");
            defer src_refs.deinit(_.allocator);

            const is_bare = _.kind == CloneKind.Bare;
            let default_branch_name: ([]u8)? = null;

            for (r of src_refs.refs.slice()) {
                if (flag := interrupt) {
                    if (flag.isInterrupted()) break;
                }
                const target_id = r.target_id orelse continue;
                outcome.is_empty_remote = false;

                if (startsWith(r.full_name, "refs/heads/")) {
                    const short_branch = r.full_name[11..];
                    if (default_branch_name == null) {
                        default_branch_name = dupBytes(_.allocator, short_branch);
                    }
                    if (is_bare) {
                        const edit = ReferenceEdit.updateDirect(r.full_name, target_id, PreviousValue.Any, "clone");
                        if (applyReferenceEdit(&repo_val, &edit).isOk()) outcome.refs_updated += 1;
                    } else {
                        let rtrack = ByteBuf.empty();
                        * = rtrack.appendSlice(_.allocator, "refs/remotes/");
                        * = rtrack.appendSlice(_.allocator, remote_name);
                        * = rtrack.append(_.allocator, '/');
                        * = rtrack.appendSlice(_.allocator, short_branch);
                        const edit = ReferenceEdit.updateDirect(rtrack.slice(), target_id, PreviousValue.Any, "clone");
                        if (applyReferenceEdit(&repo_val, &edit).isOk()) outcome.refs_updated += 1;
                        rtrack.deinit(_.allocator);
                    }
                } else if (startsWith(r.full_name, "refs/tags/")) {
                    const edit = ReferenceEdit.updateDirect(r.full_name, target_id, PreviousValue.Any, "clone");
                    if (applyReferenceEdit(&repo_val, &edit).isOk()) outcome.refs_updated += 1;
                }
            }

            // Set up local default branch & HEAD from source HEAD
            const src_head = repoHeadId(&src_repo);
            if (src_head.err.isOk()) {
                if (sh := src_head.id) {
                    let chosen_branch: []const u8 = "main";
                    if (rn := _.ref_name_owned) {
                        chosen_branch = rn;
                    } else if (db := default_branch_name) {
                        chosen_branch = db;
                    }
                    let local_head_ref = ByteBuf.empty();
                    defer local_head_ref.deinit(_.allocator);
                    * = local_head_ref.appendSlice(_.allocator, "refs/heads/");
                    * = local_head_ref.appendSlice(_.allocator, chosen_branch);
                    const b_edit = ReferenceEdit.updateDirect(local_head_ref.slice(), sh.id, PreviousValue.Any, "clone: initial branch");
                    * = applyReferenceEdit(&repo_val, &b_edit);

                    const h_edit = ReferenceEdit.updateSymbolic("HEAD", local_head_ref.slice(), PreviousValue.Any, "clone: HEAD");
                    * = applyReferenceEdit(&repo_val, &h_edit);
                }
            }

            * = appendRemoteConfigToRepo(
                _.allocator,
                repo_val.git_dir,
                remote_name,
                _.url_owned,
                is_bare,
                default_branch_name,
            );
            outcome.default_branch = default_branch_name;
            progress.done("fetch complete");
        } else {
            // Non-file transport URLs configure remote metadata cleanly; network transfer requires transport driver
            * = appendRemoteConfigToRepo(_.allocator, repo_val.git_dir, remote_name, _.url_owned, _.kind == CloneKind.Bare, null);
        }

        // Re-open repository so config snapshot reflects newly written remote/branch sections
        const reopen_target = repo_val.work_dir orelse repo_val.git_dir;
        const reopen_path = dupBytes(_.allocator, reopen_target) orelse return CloneFetchOnlyRes{
            repo: null,
            outcome: outcome,
            err: GixError.make(GixErrorKind.OutOfMemory, "oom"),
        };
        defer freeBytes(_.allocator, reopen_path);

        _.repo_opt.?.deinit();
        _.repo_opt = null;

        const reopened = openRepositoryWithOptions(_.allocator, reopen_path, OpenOptions.defaults());
        return CloneFetchOnlyRes{
            repo: reopened.repo,
            outcome: outcome,
            err: reopened.err,
        };
    }

    /// Fetch from remote and return a [`PrepareCheckout`] handle to checkout the main worktree.
    pub fn fetchThenCheckout(*_, progress: *Progress, interrupt: (*const InterruptFlag)?) -> CloneFetchCheckoutRes {
        if (_.kind == CloneKind.Bare) {
            return CloneFetchCheckoutRes{
                checkout: null,
                outcome: CloneFetchOutcome.empty(),
                err: GixError.make(GixErrorKind.BareRepository, "cannot checkout a bare clone; use fetchOnly() instead"),
            };
        }
        const rm_on_drop = _.remove_worktree_on_drop;
        const fres = _.fetchOnly(progress, interrupt);
        if (fres.err.isErr() or fres.repo == null) {
            return CloneFetchCheckoutRes{ checkout: null, outcome: fres.outcome, err: fres.err };
        }
        return CloneFetchCheckoutRes{
            checkout: PrepareCheckout{
                repo_opt: fres.repo,
                remove_worktree_on_drop: rm_on_drop,
                allocator: _.allocator,
            },
            outcome: fres.outcome,
            err: GixError.ok(),
        };
    }

    pub fn deinit(*_) {
        if (_.repo_opt != null) {
            cleanupCloneDestination(&_.repo_opt.?, _.remove_worktree_on_drop);
            _.repo_opt.?.deinit();
            _.repo_opt = null;
        }
        freeBytes(_.allocator, _.url_owned);
        _.url_owned = emptyU8Slice();
        if (rn := _.remote_name_owned) { freeBytes(_.allocator, rn); _.remote_name_owned = null; }
        if (rf := _.ref_name_owned) { freeBytes(_.allocator, rf); _.ref_name_owned = null; }
        if (rv := _.revision_owned) { freeBytes(_.allocator, rv); _.revision_owned = null; }
        let i: usize = 0;
        while (i < _.config_overrides.len()) {
            freeBytes(_.allocator, _.config_overrides.ptr[i]);
            i += 1;
        }
        _.config_overrides.deinit(_.allocator);
    }
}

// ---------------------------------------------------------------------------
// Top-Level Clone Convenience Functions (mirroring `gix::prepare_clone*`)
// ---------------------------------------------------------------------------

/// Prepare a clone with a working tree from `url` into `dest_path`.
pub fn prepareClone(allocator: std.mem.Allocator, url: []const u8, dest_path: []const u8) -> PrepareFetchRes {
    return PrepareFetch.init(
        allocator,
        url,
        dest_path,
        CloneKind.WithWorktree,
        CloneCreateOptions.defaults(),
        OpenOptions.defaults(),
    );
}

/// Prepare a bare clone from `url` into `dest_path`.
pub fn prepareCloneBare(allocator: std.mem.Allocator, url: []const u8, dest_path: []const u8) -> PrepareFetchRes {
    return PrepareFetch.init(
        allocator,
        url,
        dest_path,
        CloneKind.Bare,
        CloneCreateOptions.defaults(),
        OpenOptions.defaults(),
    );
}

// ---------------------------------------------------------------------------
// Result Structs
// ---------------------------------------------------------------------------

pub struct PrepareFetchRes {
    pub prep: PrepareFetch?,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.prep != null;
    }
}

pub struct CloneFetchOnlyRes {
    pub repo: Repository?,
    pub outcome: CloneFetchOutcome,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.repo != null;
    }
}

pub struct CloneFetchCheckoutRes {
    pub checkout: PrepareCheckout?,
    pub outcome: CloneFetchOutcome,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.checkout != null;
    }
}

pub struct CloneCheckoutRes {
    pub repo: Repository?,
    pub outcome: CheckoutOutcome,
    pub err: GixError,

    pub fn isOk() -> bool {
        return _.err.isOk() and _.repo != null;
    }
}

// ---------------------------------------------------------------------------
// Extended Clone Fetch Planning & Head Resolution (mirroring `src/clone/fetch/util.rs`)
// ---------------------------------------------------------------------------

/// Strategy for how local references are created from remote references during a clone.
pub enum CloneRefLayout {
    /// Standard non-bare clone: `+refs/heads/*:refs/remotes/<remote>/*` + local tracking branch.
    WorktreeTracking,
    /// Bare clone: `+refs/heads/*:refs/heads/*` and `+refs/tags/*:refs/tags/*`.
    BareMirror,
    /// Single-branch clone (`--branch <name>`): only fetch the requested branch.
    SingleBranch,
    /// Single-revision detached clone (`--revision <rev>`): fetch one commit/ref and detach HEAD.
    DetachedRevision,
}

/// Synthesized refspec plan for a clone operation.
pub struct CloneRefSpecPlan {
    pub layout: CloneRefLayout,
    pub remote_name: []u8,
    pub fetch_specs: GixList<[]u8>,
    pub persist_specs_in_config: bool,
    pub configure_upstream: bool,
    pub tags_mode: FetchTags,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.remote_name);
        _.remote_name = emptyU8Slice();
        let i: usize = 0;
        while (i < _.fetch_specs.len()) {
            freeBytes(allocator, _.fetch_specs.ptr[i]);
            i += 1;
        }
        _.fetch_specs.deinit(allocator);
    }
}

/// Compute the Git refspec plan for a clone given `kind`, `remote_name`, optional `ref_name`, and optional `revision`.
pub fn computeCloneRefSpecPlan(
    allocator: std.mem.Allocator,
    kind: CloneKind,
    remote_name: []const u8,
    ref_name: ([]const u8)?,
    revision: ([]const u8)?,
) -> CloneRefSpecPlan {
    let specs = GixList<[]u8>.empty();
    const rname_dup = dupBytes(allocator, remote_name) orelse emptyU8Slice();

    if (rev := revision) {
        if (dup := dupBytes(allocator, rev)) {
            * = specs.append(allocator, dup);
        }
        return CloneRefSpecPlan{
            layout: CloneRefLayout.DetachedRevision,
            remote_name: rname_dup,
            fetch_specs: specs,
            persist_specs_in_config: false,
            configure_upstream: false,
            tags_mode: FetchTags.None,
        };
    }

    if (kind == CloneKind.Bare) {
        if (s1 := dupBytes(allocator, "+refs/heads/*:refs/heads/*")) {
            * = specs.append(allocator, s1);
        }
        if (s2 := dupBytes(allocator, "+refs/tags/*:refs/tags/*")) {
            * = specs.append(allocator, s2);
        }
        return CloneRefSpecPlan{
            layout: CloneRefLayout.BareMirror,
            remote_name: rname_dup,
            fetch_specs: specs,
            persist_specs_in_config: false,
            configure_upstream: false,
            tags_mode: FetchTags.Included,
        };
    }

    if (rn := ref_name) {
        let buf = ByteBuf.empty();
        * = buf.appendSlice(allocator, "+refs/heads/");
        * = buf.appendSlice(allocator, rn);
        * = buf.appendSlice(allocator, ":refs/remotes/");
        * = buf.appendSlice(allocator, remote_name);
        * = buf.append(allocator, '/');
        * = buf.appendSlice(allocator, rn);
        if (dup := dupBytes(allocator, buf.slice())) {
            * = specs.append(allocator, dup);
        }
        buf.deinit(allocator);
        return CloneRefSpecPlan{
            layout: CloneRefLayout.SingleBranch,
            remote_name: rname_dup,
            fetch_specs: specs,
            persist_specs_in_config: true,
            configure_upstream: true,
            tags_mode: FetchTags.Included,
        };
    }

    // Standard non-bare clone
    let buf = ByteBuf.empty();
    * = buf.appendSlice(allocator, "+refs/heads/*:refs/remotes/");
    * = buf.appendSlice(allocator, remote_name);
    * = buf.appendSlice(allocator, "/*");
    if (dup := dupBytes(allocator, buf.slice())) {
        * = specs.append(allocator, dup);
    }
    buf.deinit(allocator);

    return CloneRefSpecPlan{
        layout: CloneRefLayout.WorktreeTracking,
        remote_name: rname_dup,
        fetch_specs: specs,
        persist_specs_in_config: true,
        configure_upstream: true,
        tags_mode: FetchTags.Included,
    };
}

/// Resolution of what `HEAD` should point to after fetching from a remote.
pub enum CloneHeadResolutionKind {
    /// Symbolic ref to a local branch (e.g. `refs/heads/main`) pointing to `commit_id`.
    Branch,
    /// Detached HEAD pointing directly to `commit_id` (e.g. tag or `--revision`).
    Detached,
    /// Remote repository was empty; HEAD remains unborn on `branch_name`.
    Unborn,
}

pub struct CloneHeadResolution {
    pub kind: CloneHeadResolutionKind,
    pub branch_name: ([]u8)?,
    pub commit_id: ObjectId?,

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        if (b := _.branch_name) {
            freeBytes(allocator, b);
            _.branch_name = null;
        }
    }
}

/// Validate a remote name for `PrepareFetch.withRemoteName()`.
pub fn validateCloneRemoteName(name: []const u8) -> GixError {
    if (name.len == 0) {
        return GixError.make(GixErrorKind.InvalidInput, "remote name must not be empty");
    }
    if (eqBytes(name, ".") or eqBytes(name, "..")) {
        return GixError.withDetail(GixErrorKind.InvalidInput, "invalid remote name", name);
    }
    let i: usize = 0;
    while (i < name.len) {
        const c = name[i];
        if (c <= 0x20 or c == 0x7f or c == '~' or c == '^' or c == ':' or c == '?' or c == '*' or c == '[') {
            return GixError.withDetail(GixErrorKind.InvalidInput, "remote name contains disallowed character", name);
        }
        i += 1;
    }
    if (endsWith(name, "/") or endsWith(name, ".lock")) {
        return GixError.withDetail(GixErrorKind.InvalidInput, "remote name has invalid suffix", name);
    }
    return GixError.ok();
}

/// Parse a `key=value` config override expression supplied to `PrepareFetch.withConfigOverride()`.
pub struct ParsedConfigOverride {
    pub key: []const u8,
    pub value: []const u8,
}

pub fn parseCloneConfigOverride(expr: []const u8) -> ParsedConfigOverride? {
    let i: usize = 0;
    while (i < expr.len) {
        if (expr[i] == '=') {
            const k = trimAsciiWhitespace(expr[0..i]);
            if (k.len == 0) return null;
            return ParsedConfigOverride{
                key: k,
                value: expr[i + 1 ..],
            };
        }
        i += 1;
    }
    return null;
}

/// Canonicalize a clone source URL: if it is a relative local path, resolve against `base_dir`.
pub fn canonicalizeCloneUrl(allocator: std.mem.Allocator, raw_url: []const u8, base_dir: []const u8) -> CloneUrlRes {
    const trimmed = trimAsciiWhitespace(raw_url);
    if (trimmed.len == 0) {
        return CloneUrlRes{ url: null, err: GixError.make(GixErrorKind.InvalidInput, "empty clone URL") };
    }
    const parsed = parseGitUrl(trimmed);
    if (parsed.scheme == UrlScheme.File) {
        const local_path = stripFileScheme(trimmed);
        if (!isAbsPath(local_path) and base_dir.len > 0) {
            const joined = gixJoinPath(allocator, base_dir, local_path) orelse {
                return CloneUrlRes{ url: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
            };
            return CloneUrlRes{ url: joined, err: GixError.ok() };
        }
    }
    const dup = dupBytes(allocator, trimmed) orelse {
        return CloneUrlRes{ url: null, err: GixError.make(GixErrorKind.OutOfMemory, "oom") };
    };
    return CloneUrlRes{ url: dup, err: GixError.ok() };
}

pub struct CloneUrlRes {
    pub url: ([]u8)?,
    pub err: GixError,
}

/// Write `refs/remotes/<remote>/HEAD` symbolic reference pointing to `refs/remotes/<remote>/<branch>`.
pub fn writeRemoteHeadSymref(
    repo: *Repository,
    remote_name: []const u8,
    default_branch: []const u8,
) -> GixError {
    let sym_name = ByteBuf.empty();
    defer sym_name.deinit(repo.allocator);
    * = sym_name.appendSlice(repo.allocator, "refs/remotes/");
    * = sym_name.appendSlice(repo.allocator, remote_name);
    * = sym_name.appendSlice(repo.allocator, "/HEAD");

    let target = ByteBuf.empty();
    defer target.deinit(repo.allocator);
    * = target.appendSlice(repo.allocator, "refs/remotes/");
    * = target.appendSlice(repo.allocator, remote_name);
    * = target.append(repo.allocator, '/');
    * = target.appendSlice(repo.allocator, default_branch);

    const edit = ReferenceEdit.updateSymbolic(sym_name.slice(), target.slice(), PreviousValue.Any, "clone: remote HEAD");
    return applyReferenceEdit(repo, &edit);
}
