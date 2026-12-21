// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Repository object operations: find/tryFind/write objects, blobs, trees, commits, tags, emptyTree, editTree, diff, merge, and notes.
// Ported from `src/repository/{object,note,diff,merge}.rs` and `src/{note,diff,merge}.rs`.

const std = @import("std");
import {
    Kind as HashKind,
    ObjectId,
    EMPTY_BLOB_SHA1,
    EMPTY_TREE_SHA1,
    EMPTY_BLOB_SHA256,
    EMPTY_TREE_SHA256,
} from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    ByteBuf,
    ObjectKind,
    ObjectHeader,
    Repository,
    Id,
    dupBytes,
    freeBytes,
    emptyU8Slice,
    eqBytes,
} from "./types.cp";
import {
    ActorSignature,
    Object,
    ObjectResult,
    HeaderResult,
    Blob,
    Tag,
    encodeTagBytes,
    findObjectDetached,
    findObjectHeader,
    hasObjectInRepo,
    writeObjectToRepo,
} from "./object_core.cp";
import {
    Tree,
    TreeEntryRef,
    TreeEntryMode,
    TreeEditor,
    TreeDiffOptions,
    TreeDiffResult,
    encodeTreeBytes,
    diffTrees,
} from "./object_tree.cp";
import {
    Commit,
    encodeCommitBytes,
} from "./commit.cp";
import {
    ReferenceEdit,
    PreviousValue,
    findRefExact,
    applyReferenceEdit,
} from "./reference.cp";
import { Snapshot } from "./config_snapshot.cp";
import {
    repoAuthor,
    repoCommitter,
} from "./repository_core.cp";

// ---------------------------------------------------------------------------
// Object Lookup & Inspection
// ---------------------------------------------------------------------------

pub fn repoFindObject(repo: *const Repository, id: ObjectId) -> ObjectResult {
    const res = findObjectDetached(repo, id);
    if (res.err.isErr()) return ObjectResult.fail(res.err);
    const det = res.obj orelse return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "object not found"));
    return ObjectResult.ok(Object.fromDetached(det, repo));
}

pub fn repoTryFindObject(repo: *const Repository, id: ObjectId) -> ObjectResult {
    const res = findObjectDetached(repo, id);
    if (res.err.isNotFound()) return ObjectResult{ object: null, err: GixError.ok() };
    if (res.err.isErr()) return ObjectResult.fail(res.err);
    const det = res.obj orelse return ObjectResult{ object: null, err: GixError.ok() };
    return ObjectResult.ok(Object.fromDetached(det, repo));
}

pub fn repoFindHeader(repo: *const Repository, id: ObjectId) -> HeaderResult {
    return findObjectHeader(repo, id);
}

pub fn repoTryFindHeader(repo: *const Repository, id: ObjectId) -> HeaderResult {
    const res = findObjectHeader(repo, id);
    if (res.err.isNotFound()) return HeaderResult{ header: null, err: GixError.ok() };
    return res;
}

pub fn repoHasObject(repo: *const Repository, id: ObjectId) -> bool {
    return hasObjectInRepo(repo, id);
}

// ---------------------------------------------------------------------------
// Typed Object Finders (`findCommit`, `findTree`, `findBlob`, `findTag`)
// ---------------------------------------------------------------------------

pub struct CommitResult {
    pub commit: Commit?,
    pub err: GixError,

    pub static fn ok(c: Commit) -> CommitResult {
        return CommitResult{ commit: c, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> CommitResult {
        return CommitResult{ commit: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.commit != null;
    }
}

pub struct TreeResult {
    pub tree: Tree?,
    pub err: GixError,

    pub static fn ok(t: Tree) -> TreeResult {
        return TreeResult{ tree: t, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> TreeResult {
        return TreeResult{ tree: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.tree != null;
    }
}

pub struct BlobResult {
    pub blob: Blob?,
    pub err: GixError,

    pub static fn ok(b: Blob) -> BlobResult {
        return BlobResult{ blob: b, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> BlobResult {
        return BlobResult{ blob: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.blob != null;
    }
}

pub struct TagResult {
    pub tag: Tag?,
    pub err: GixError,

    pub static fn ok(t: Tag) -> TagResult {
        return TagResult{ tag: t, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> TagResult {
        return TagResult{ tag: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.tag != null;
    }
}

pub fn repoFindCommit(repo: *const Repository, id: ObjectId) -> CommitResult {
    const res = repoFindObject(repo, id);
    if (res.err.isErr()) return CommitResult.fail(res.err);
    let obj = res.object orelse return CommitResult.fail(GixError.make(GixErrorKind.NotFound, "commit not found"));
    if (obj.kind != ObjectKind.Commit) {
        obj.deinit();
        return CommitResult.fail(GixError.make(GixErrorKind.ObjectKindMismatch, "expected commit object"));
    }
    return CommitResult.ok(Commit.init(obj.id, obj.data, repo));
}

pub fn repoTryFindCommit(repo: *const Repository, id: ObjectId) -> CommitResult {
    const res = repoFindCommit(repo, id);
    if (res.err.isNotFound()) return CommitResult{ commit: null, err: GixError.ok() };
    return res;
}

pub fn repoFindTree(repo: *const Repository, id: ObjectId) -> TreeResult {
    const res = repoFindObject(repo, id);
    if (res.err.isErr()) return TreeResult.fail(res.err);
    let obj = res.object orelse return TreeResult.fail(GixError.make(GixErrorKind.NotFound, "tree not found"));
    if (obj.kind != ObjectKind.Tree) {
        obj.deinit();
        return TreeResult.fail(GixError.make(GixErrorKind.ObjectKindMismatch, "expected tree object"));
    }
    return TreeResult.ok(Tree.init(obj.id, obj.data, repo));
}

pub fn repoTryFindTree(repo: *const Repository, id: ObjectId) -> TreeResult {
    const res = repoFindTree(repo, id);
    if (res.err.isNotFound()) return TreeResult{ tree: null, err: GixError.ok() };
    return res;
}

pub fn repoFindBlob(repo: *const Repository, id: ObjectId) -> BlobResult {
    const res = repoFindObject(repo, id);
    if (res.err.isErr()) return BlobResult.fail(res.err);
    let obj = res.object orelse return BlobResult.fail(GixError.make(GixErrorKind.NotFound, "blob not found"));
    if (obj.kind != ObjectKind.Blob) {
        obj.deinit();
        return BlobResult.fail(GixError.make(GixErrorKind.ObjectKindMismatch, "expected blob object"));
    }
    return BlobResult.ok(Blob.init(obj.id, obj.data, repo));
}

pub fn repoTryFindBlob(repo: *const Repository, id: ObjectId) -> BlobResult {
    const res = repoFindBlob(repo, id);
    if (res.err.isNotFound()) return BlobResult{ blob: null, err: GixError.ok() };
    return res;
}

pub fn repoFindTag(repo: *const Repository, id: ObjectId) -> TagResult {
    const res = repoFindObject(repo, id);
    if (res.err.isErr()) return TagResult.fail(res.err);
    let obj = res.object orelse return TagResult.fail(GixError.make(GixErrorKind.NotFound, "tag not found"));
    if (obj.kind != ObjectKind.Tag) {
        obj.deinit();
        return TagResult.fail(GixError.make(GixErrorKind.ObjectKindMismatch, "expected tag object"));
    }
    return TagResult.ok(Tag.init(obj.id, obj.data, repo));
}

pub fn repoTryFindTag(repo: *const Repository, id: ObjectId) -> TagResult {
    const res = repoFindTag(repo, id);
    if (res.err.isNotFound()) return TagResult{ tag: null, err: GixError.ok() };
    return res;
}

// ---------------------------------------------------------------------------
// Empty Tree / Empty Blob Helpers
// ---------------------------------------------------------------------------

pub fn repoEmptyTreeId(repo: *const Repository) -> ObjectId {
    if (repo.config.object_hash == HashKind.Sha256) {
        return ObjectId.tryFromBytes(&EMPTY_TREE_SHA256) orelse ObjectId.nullSha256();
    }
    return ObjectId.tryFromBytes(&EMPTY_TREE_SHA1) orelse ObjectId.nullSha1();
}

pub fn repoEmptyBlobId(repo: *const Repository) -> ObjectId {
    if (repo.config.object_hash == HashKind.Sha256) {
        return ObjectId.tryFromBytes(&EMPTY_BLOB_SHA256) orelse ObjectId.nullSha256();
    }
    return ObjectId.tryFromBytes(&EMPTY_BLOB_SHA1) orelse ObjectId.nullSha1();
}

pub fn repoEmptyTree(repo: *const Repository) -> Tree {
    return Tree.init(repoEmptyTreeId(repo), emptyU8Slice(), repo);
}

// ---------------------------------------------------------------------------
// Object Writing (`writeObject`, `writeBlob`, `writeTree`, `writeCommit`, `writeTag`)
// ---------------------------------------------------------------------------

pub struct WriteIdResult {
    pub id: Id?,
    pub err: GixError,

    pub static fn ok(id: Id) -> WriteIdResult {
        return WriteIdResult{ id: id, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> WriteIdResult {
        return WriteIdResult{ id: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.id != null;
    }
}

pub fn repoWriteObject(repo: *Repository, kind: ObjectKind, payload: []const u8) -> WriteIdResult {
    const res = writeObjectToRepo(repo, kind, payload);
    if (res.err.isErr()) return WriteIdResult.fail(res.err);
    const oid = res.id orelse return WriteIdResult.fail(GixError.make(GixErrorKind.InternalError, "missing written oid"));
    return WriteIdResult.ok(Id.fromId(oid, repo));
}

pub fn repoWriteBlob(repo: *Repository, data: []const u8) -> WriteIdResult {
    return repoWriteObject(repo, ObjectKind.Blob, data);
}

pub fn repoWriteTree(repo: *Repository, entries: []const TreeEntryRef) -> WriteIdResult {
    const encoded = encodeTreeBytes(repo.allocator, entries) orelse {
        return WriteIdResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom encoding tree"));
    };
    defer { unsafe { repo.allocator.free(encoded); } }
    return repoWriteObject(repo, ObjectKind.Tree, encoded);
}

pub fn repoWriteCommit(
    repo: *Repository,
    tree_id: ObjectId,
    parents: []const ObjectId,
    author: ActorSignature,
    committer: ActorSignature,
    message: []const u8,
) -> WriteIdResult {
    const encoded = encodeCommitBytes(repo.allocator, tree_id, parents, author, committer, message, null) orelse {
        return WriteIdResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom encoding commit"));
    };
    defer { unsafe { repo.allocator.free(encoded); } }
    return repoWriteObject(repo, ObjectKind.Commit, encoded);
}

pub fn repoWriteTag(
    repo: *Repository,
    target_id: ObjectId,
    target_kind: ObjectKind,
    tag_name: []const u8,
    tagger: ActorSignature?,
    message: []const u8,
) -> WriteIdResult {
    const encoded = encodeTagBytes(repo.allocator, target_id, target_kind, tag_name, tagger, message) orelse {
        return WriteIdResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom encoding tag"));
    };
    defer { unsafe { repo.allocator.free(encoded); } }
    return repoWriteObject(repo, ObjectKind.Tag, encoded);
}

/// Write a commit object and optionally update a reference (e.g. `"HEAD"` or `"refs/heads/main"`).
pub fn repoCommitTreeWithParents(
    repo: *Repository,
    update_ref: ([]const u8)?,
    tree_id: ObjectId,
    parents: []const ObjectId,
    message: []const u8,
    author_opt: ActorSignature?,
    committer_opt: ActorSignature?,
) -> WriteIdResult {
    const author = author_opt orelse (repoAuthor(repo) orelse ActorSignature.init("Gitoxide User", "user@example.com", 0, 0));
    const committer = committer_opt orelse (repoCommitter(repo) orelse author);

    const wres = repoWriteCommit(repo, tree_id, parents, author, committer, message);
    if (wres.err.isErr()) return wres;
    const cid = wres.id orelse return wres;

    if (ref_name := update_ref) {
        // If updating HEAD and HEAD is symbolic, update the target branch ref instead
        let target_ref = ref_name;
        let owned_sym: ([]u8)? = null;
        defer if (s := owned_sym) freeBytes(repo.allocator, s);

        if (std.mem.eql(u8, ref_name, "HEAD")) {
            if (head_rec := findRefExact(repo, "HEAD")) {
                if (head_rec.target.isSymbolic()) {
                    owned_sym = dupBytes(repo.allocator, head_rec.target.symbolic_name);
                    if (s := owned_sym) target_ref = s;
                }
                let hr = head_rec;
                hr.deinit(repo.allocator);
            }
        }
        const edit = ReferenceEdit.updateObject(target_ref, cid.inner, PreviousValue.any(), message);
        const uerr = applyReferenceEdit(repo, edit);
        if (uerr.isErr()) return WriteIdResult.fail(uerr);
    }

    return wres;
}

/// Create an annotated tag object and point `refs/tags/<tag_name>` to it.
pub fn repoTag(
    repo: *Repository,
    tag_name: []const u8,
    target_id: ObjectId,
    target_kind: ObjectKind,
    message: []const u8,
    tagger_opt: ActorSignature?,
) -> WriteIdResult {
    const tagger = tagger_opt orelse repoCommitter(repo);
    const wres = repoWriteTag(repo, target_id, target_kind, tag_name, tagger, message);
    if (wres.err.isErr()) return wres;
    const tid = wres.id orelse return wres;

    let ref_buf = ByteBuf.empty();
    defer ref_buf.deinit(repo.allocator);
    * = ref_buf.appendSlice(repo.allocator, "refs/tags/");
    * = ref_buf.appendSlice(repo.allocator, tag_name);

    const edit = ReferenceEdit.updateObject(ref_buf.slice(), tid.inner, PreviousValue.any(), message);
    const uerr = applyReferenceEdit(repo, edit);
    if (uerr.isErr()) return WriteIdResult.fail(uerr);
    return wres;
}

pub fn repoEditTree(repo: *Repository, base_tree: *const Tree) -> struct { editor: TreeEditor, err: GixError } {
    return TreeEditor.fromTree(repo, base_tree);
}

pub fn repoDiffTreeToTree(
    lhs: *const Tree,
    rhs: *const Tree,
    opts: TreeDiffOptions,
) -> TreeDiffResult {
    return diffTrees(lhs, rhs, opts);
}

// ---------------------------------------------------------------------------
// Three-Way Blob Merge (mirroring `src/repository/merge.rs` & `src/merge.rs`)
// ---------------------------------------------------------------------------

pub enum MergeResolutionKind {
    Clean,
    Conflict,
}

pub struct MergeBlobResult {
    pub resolution: MergeResolutionKind,
    pub content: []u8,
    pub conflict_count: usize,

    pub fn isClean() -> bool {
        return _.resolution == MergeResolutionKind.Clean;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        freeBytes(allocator, _.content);
        _.content = emptyU8Slice();
    }
}

/// Perform a clean/conflict 3-way merge of `base`, `ours`, and `theirs` blob bytes.
pub fn repoMergeBlobs(
    allocator: std.mem.Allocator,
    base: []const u8,
    ours: []const u8,
    theirs: []const u8,
    ours_label: []const u8,
    theirs_label: []const u8,
) -> MergeBlobResult? {
    // Fast paths: identical sides or single-sided change
    if (eqBytes(ours, theirs)) {
        const copy = dupBytes(allocator, ours) orelse return null;
        return MergeBlobResult{ resolution: MergeResolutionKind.Clean, content: copy, conflict_count: 0 };
    }
    if (eqBytes(base, ours)) {
        const copy = dupBytes(allocator, theirs) orelse return null;
        return MergeBlobResult{ resolution: MergeResolutionKind.Clean, content: copy, conflict_count: 0 };
    }
    if (eqBytes(base, theirs)) {
        const copy = dupBytes(allocator, ours) orelse return null;
        return MergeBlobResult{ resolution: MergeResolutionKind.Clean, content: copy, conflict_count: 0 };
    }

    // Emit standard Git conflict markers
    let buf = ByteBuf.empty();
    if (!buf.appendSlice(allocator, "<<<<<<< ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, ours_label)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, ours)) { buf.deinit(allocator); return null; }
    if (ours.len > 0 and ours[ours.len - 1] != '\n') {
        if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    }
    if (!buf.appendSlice(allocator, "=======\n")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, theirs)) { buf.deinit(allocator); return null; }
    if (theirs.len > 0 and theirs[theirs.len - 1] != '\n') {
        if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }
    }
    if (!buf.appendSlice(allocator, ">>>>>>> ")) { buf.deinit(allocator); return null; }
    if (!buf.appendSlice(allocator, theirs_label)) { buf.deinit(allocator); return null; }
    if (!buf.append(allocator, '\n')) { buf.deinit(allocator); return null; }

    const out = dupBytes(allocator, buf.slice()) orelse { buf.deinit(allocator); return null; };
    buf.deinit(allocator);
    return MergeBlobResult{
        resolution: MergeResolutionKind.Conflict,
        content: out,
        conflict_count: 1,
    };
}

// ---------------------------------------------------------------------------
// Git Notes Helpers (mirroring `src/note.rs` & `src/repository/note.rs`)
// ---------------------------------------------------------------------------

pub fn repoDefaultNotesRef(repo: *const Repository) -> []const u8 {
    const snap = Snapshot.fromRepo(repo);
    return snap.string("notes.notesRef") orelse "refs/notes/commits";
}

/// Read the note blob attached to `target_id` under `notes_ref` (e.g. `"refs/notes/commits"`).
pub fn repoReadNote(repo: *const Repository, notes_ref: []const u8, target_id: ObjectId) -> BlobResult {
    const rec = findRefExact(repo, notes_ref) orelse {
        return BlobResult.fail(GixError.make(GixErrorKind.NotFound, "notes ref not found"));
    };
    const notes_commit_id = rec.target.tryId() orelse {
        let r2 = rec;
        r2.deinit(repo.allocator);
        return BlobResult.fail(GixError.make(GixErrorKind.InvalidReference, "notes ref has no oid"));
    };
    let r2 = rec;
    r2.deinit(repo.allocator);

    const cres = repoFindCommit(repo, notes_commit_id);
    if (cres.err.isErr()) return BlobResult.fail(cres.err);
    let c = cres.commit orelse return BlobResult.fail(GixError.make(GixErrorKind.NotFound, "notes commit not found"));
    const tres = c.tree();
    c.deinit();
    if (tres.err.isErr()) return BlobResult.fail(tres.err);
    let tree = tres.tree orelse return BlobResult.fail(GixError.make(GixErrorKind.NotFound, "notes tree not found"));
    defer tree.deinit();

    let hex_buf: [64]u8 = undefined;
    const hex = target_id.toHexInto(&hex_buf);

    // Try flat `<hex>` first, then sharded `<hex[0..2]>/<hex[2..]>`
    const flat = tree.lookupEntryByPath(hex);
    if (flat.err.isOk()) {
        if (e := flat.entry) {
            const oid = e.oid;
            let e2 = e;
            e2.deinit();
            return repoFindBlob(repo, oid);
        }
    }

    let sharded_buf: [80]u8 = undefined;
    const sharded = std.fmt.bufPrint(&sharded_buf, "{s}/{s}", .{ hex[0..2], hex[2..] }) catch {
        return BlobResult.fail(GixError.make(GixErrorKind.NotFound, "note not found"));
    };
    const sh = tree.lookupEntryByPath(sharded);
    if (sh.err.isOk()) {
        if (e := sh.entry) {
            const oid = e.oid;
            let e2 = e;
            e2.deinit();
            return repoFindBlob(repo, oid);
        }
    }
    return BlobResult.fail(GixError.make(GixErrorKind.NotFound, "note not found for object"));
}
