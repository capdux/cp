// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Repository reference, HEAD, branch, revision parsing, rev-walk, and merge-base methods.
// Ported from `src/repository/{reference,branch,revision}.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    Repository,
    Id,
    dupBytes,
    freeBytes,
    startsWith,
} from "./types.cp";
import { Tree } from "./object_tree.cp";
import {
    Reference,
    ReferenceEdit,
    PreviousValue,
    ReferencesPlatform,
    ReferenceList,
    findRefExact,
    findRefPartial,
    applyReferenceEdit,
    applyReferenceEdits,
} from "./reference.cp";
import {
    Head,
    HeadResult,
    readHead,
} from "./head.cp";
import {
    Commit,
    Ancestors,
} from "./commit.cp";
import {
    Spec,
    RevParseResult,
    SingleRevResult,
    MergeBaseResult,
    AheadBehind,
    revParse,
    revParseSingle,
    mergeBase,
    mergeBaseOctopus,
    isAncestor,
    aheadBehindCounts,
} from "./revision.cp";
import {
    CommitResult,
    TreeResult,
} from "./repository_objects.cp";

// ---------------------------------------------------------------------------
// Reference Lookup & Editing
// ---------------------------------------------------------------------------

pub struct ReferenceResult {
    pub reference: Reference?,
    pub err: GixError,

    pub static fn ok(r: Reference) -> ReferenceResult {
        return ReferenceResult{ reference: r, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> ReferenceResult {
        return ReferenceResult{ reference: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.reference != null;
    }
}

pub fn repoReferences(repo: *const Repository) -> ReferencesPlatform {
    return ReferencesPlatform.fromRepo(repo);
}

pub fn repoFindReference(repo: *const Repository, partial_name: []const u8) -> ReferenceResult {
    const rec = findRefPartial(repo, partial_name) orelse {
        return ReferenceResult.fail(GixError.withDetail(GixErrorKind.NotFound, "reference not found", partial_name));
    };
    return ReferenceResult.ok(Reference.fromRecord(rec, repo));
}

pub fn repoTryFindReference(repo: *const Repository, partial_name: []const u8) -> ReferenceResult {
    const rec = findRefPartial(repo, partial_name) orelse {
        return ReferenceResult{ reference: null, err: GixError.ok() };
    };
    return ReferenceResult.ok(Reference.fromRecord(rec, repo));
}

pub fn repoEditReference(repo: *Repository, edit: ReferenceEdit) -> GixError {
    return applyReferenceEdit(repo, edit);
}

pub fn repoEditReferences(repo: *Repository, edits: []const ReferenceEdit) -> GixError {
    return applyReferenceEdits(repo, edits);
}

/// Create or update a direct reference pointing to `target_id`.
pub fn repoReference(
    repo: *Repository,
    full_name: []const u8,
    target_id: ObjectId,
    expected: PreviousValue,
    log_message: []const u8,
) -> ReferenceResult {
    const edit = ReferenceEdit.updateObject(full_name, target_id, expected, log_message);
    const err = applyReferenceEdit(repo, edit);
    if (err.isErr()) return ReferenceResult.fail(err);
    return repoFindReference(repo, full_name);
}

/// Create or update a lightweight tag reference `refs/tags/<name>`.
pub fn repoTagReference(
    repo: *Repository,
    tag_name: []const u8,
    target_id: ObjectId,
    expected: PreviousValue,
) -> ReferenceResult {
    let full = ByteBuf.empty();
    defer full.deinit(repo.allocator);
    if (!startsWith(tag_name, "refs/tags/")) {
        * = full.appendSlice(repo.allocator, "refs/tags/");
    }
    * = full.appendSlice(repo.allocator, tag_name);
    return repoReference(repo, full.slice(), target_id, expected, "tag");
}

// ---------------------------------------------------------------------------
// HEAD Operations (`head`, `headId`, `headCommit`, `headTree`, `setHead`)
// ---------------------------------------------------------------------------

pub fn repoHead(repo: *const Repository) -> HeadResult {
    return readHead(repo);
}

pub fn repoHeadId(repo: *const Repository) -> RepositoryRefsIdRes1 {
    const hres = readHead(repo);
    if (hres.err.isErr()) return .{ id: null, err: hres.err };
    let h = hres.head orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "HEAD not found") };
    defer h.deinit();
    const r = h.peelToId();
    return .{ id: r.id, err: r.err };
}

pub fn repoHeadCommit(repo: *const Repository) -> CommitResult {
    const hres = readHead(repo);
    if (hres.err.isErr()) return CommitResult.fail(hres.err);
    let h = hres.head orelse return CommitResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD not found"));
    defer h.deinit();
    const cres = h.peelToCommit();
    if (cres.err.isErr()) return CommitResult.fail(cres.err);
    const c = cres.commit orelse return CommitResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD commit not found"));
    return CommitResult.ok(c);
}

pub fn repoHeadTree(repo: *const Repository) -> TreeResult {
    const hres = readHead(repo);
    if (hres.err.isErr()) return TreeResult.fail(hres.err);
    let h = hres.head orelse return TreeResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD not found"));
    defer h.deinit();
    const tres = h.peelToTree();
    if (tres.err.isErr()) return TreeResult.fail(tres.err);
    const t = tres.tree orelse return TreeResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD tree not found"));
    return TreeResult.ok(t);
}

pub fn repoHeadTreeId(repo: *const Repository) -> RepositoryRefsIdRes1 {
    const cres = repoHeadCommit(repo);
    if (cres.err.isErr()) return .{ id: null, err: cres.err };
    let c = cres.commit orelse return .{ id: null, err: GixError.make(GixErrorKind.NotFound, "HEAD commit not found") };
    defer c.deinit();
    const tid = c.treeId() orelse return .{ id: null, err: GixError.make(GixErrorKind.InvalidObject, "HEAD commit missing tree") };
    return .{ id: Id.fromId(tid, repo), err: GixError.ok() };
}

pub fn repoHeadName(repo: *const Repository) -> ([]u8)? {
    const hres = readHead(repo);
    if (hres.err.isErr()) return null;
    let h = hres.head orelse return null;
    defer h.deinit();
    const rname = h.referentName() orelse return null;
    return dupBytes(repo.allocator, rname);
}

pub fn repoHeadRef(repo: *const Repository) -> ReferenceResult {
    const hres = readHead(repo);
    if (hres.err.isErr()) return ReferenceResult.fail(hres.err);
    let h = hres.head orelse return ReferenceResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD not found"));
    const ref_opt = h.tryIntoReferent();
    h.deinit();
    const r = ref_opt orelse return ReferenceResult{ reference: null, err: GixError.ok() };
    return ReferenceResult.ok(r);
}

/// Point `HEAD` symbolically to `full_ref_name` (e.g. `"refs/heads/main"`).
pub fn repoSetHead(repo: *Repository, full_ref_name: []const u8) -> GixError {
    const edit = ReferenceEdit.updateSymbolic("HEAD", full_ref_name, PreviousValue.any(), "checkout");
    return applyReferenceEdit(repo, edit);
}

/// Detach `HEAD` directly to `target_id`.
pub fn repoSetHeadDetached(repo: *Repository, target_id: ObjectId) -> GixError {
    const edit = ReferenceEdit.updateObject("HEAD", target_id, PreviousValue.any(), "checkout: detached HEAD");
    return applyReferenceEdit(repo, edit);
}

// ---------------------------------------------------------------------------
// Branch Management Helpers
// ---------------------------------------------------------------------------

pub fn repoCreateBranch(repo: *Repository, branch_name: []const u8, target_id: ObjectId, force: bool) -> ReferenceResult {
    let full = ByteBuf.empty();
    defer full.deinit(repo.allocator);
    if (!startsWith(branch_name, "refs/heads/")) {
        * = full.appendSlice(repo.allocator, "refs/heads/");
    }
    * = full.appendSlice(repo.allocator, branch_name);
    const prev = if (force) PreviousValue.any() else PreviousValue.mustNotExist();
    return repoReference(repo, full.slice(), target_id, prev, "branch: Created");
}

pub fn repoDeleteBranch(repo: *Repository, branch_name: []const u8) -> GixError {
    let full = ByteBuf.empty();
    defer full.deinit(repo.allocator);
    if (!startsWith(branch_name, "refs/heads/")) {
        * = full.appendSlice(repo.allocator, "refs/heads/");
    }
    * = full.appendSlice(repo.allocator, branch_name);
    const edit = ReferenceEdit.deleteRef(full.slice(), PreviousValue.mustExist());
    return applyReferenceEdit(repo, edit);
}

pub fn repoRenameBranch(repo: *Repository, old_name: []const u8, new_name: []const u8, force: bool) -> ReferenceResult {
    let old_full = ByteBuf.empty();
    defer old_full.deinit(repo.allocator);
    if (!startsWith(old_name, "refs/heads/")) {
        * = old_full.appendSlice(repo.allocator, "refs/heads/");
    }
    * = old_full.appendSlice(repo.allocator, old_name);

    const old_rec = findRefExact(repo, old_full.slice()) orelse {
        return ReferenceResult.fail(GixError.withDetail(GixErrorKind.NotFound, "branch not found", old_name));
    };
    const oid = old_rec.target.tryId() orelse {
        let r2 = old_rec;
        r2.deinit(repo.allocator);
        return ReferenceResult.fail(GixError.make(GixErrorKind.InvalidReference, "branch has no oid"));
    };
    let r2 = old_rec;
    r2.deinit(repo.allocator);

    const created = repoCreateBranch(repo, new_name, oid, force);
    if (created.err.isErr()) return created;
    const derr = repoDeleteBranch(repo, old_name);
    if (derr.isErr()) {
        if (r := created.reference) {
            let r3 = r;
            r3.deinit();
        }
        return ReferenceResult.fail(derr);
    }
    return created;
}

// ---------------------------------------------------------------------------
// Revision Parsing, RevWalk, Merge-Base Wrappers
// ---------------------------------------------------------------------------

pub fn repoRevParse(repo: *const Repository, spec_str: []const u8) -> RevParseResult {
    return revParse(repo, spec_str);
}

pub fn repoRevParseSingle(repo: *const Repository, expr: []const u8) -> SingleRevResult {
    return revParseSingle(repo, expr);
}

pub fn repoRevWalk(repo: *const Repository, tips: []const ObjectId) -> Ancestors {
    return Ancestors.fromTips(repo, tips);
}

pub fn repoMergeBase(repo: *const Repository, one: ObjectId, two: ObjectId) -> MergeBaseResult {
    return mergeBase(repo, one, two);
}

pub fn repoMergeBaseOctopus(repo: *const Repository, commits: []const ObjectId) -> MergeBaseResult {
    return mergeBaseOctopus(repo, commits);
}

pub fn repoIsAncestor(repo: *const Repository, ancestor: ObjectId, descendant: ObjectId) -> bool {
    return isAncestor(repo, ancestor, descendant);
}

pub fn repoAheadBehind(repo: *const Repository, local: ObjectId, upstream: ObjectId) -> AheadBehind {
    return aheadBehindCounts(repo, local, upstream);
}

// Named result structs for optional fields
pub struct RepositoryRefsIdRes1 {
    pub id: Id?,
    pub err: GixError,
}
