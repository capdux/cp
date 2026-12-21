// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// HEAD reference representation (`Symbolic`, `Unborn`, `Detached`), peeling to Commit/Tree/Object/Id, and reflog access.
// Ported from `src/head/{mod,peel,log}.rs`.

const std = @import("std");
import { ObjectId } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    ObjectKind,
    Repository,
    Id,
    HeadOwned,
    dupBytes,
    freeBytes,
    emptyU8Slice,
} from "./types.cp";
import {
    Object,
    ObjectResult,
    findObjectDetached,
} from "./object_core.cp";
import { Tree } from "./object_tree.cp";
import {
    Reference,
    ReferenceLog,
    findRefExact,
    readReflogForName,
    reflogExistsForName,
} from "./reference.cp";
import { Commit } from "./commit.cp";

// ---------------------------------------------------------------------------
// HeadKind & Head (mirroring `src/head/mod.rs`)
// ---------------------------------------------------------------------------

pub enum HeadKind {
    /// HEAD points symbolically to an existing reference (e.g. `refs/heads/main`).
    Symbolic,
    /// HEAD points symbolically to a reference that does not exist yet (new/unborn branch).
    Unborn,
    /// HEAD points directly to an object id (detached HEAD state).
    Detached,
}

pub struct Head {
    pub kind: HeadKind,
    pub referent: Reference?,
    pub unborn_name: []u8,
    pub detached_target: ObjectId?,
    pub detached_peeled: ObjectId?,
    pub repo: *const Repository,

    pub fn isUnborn() -> bool {
        return _.kind == HeadKind.Unborn;
    }

    pub fn isDetached() -> bool {
        return _.kind == HeadKind.Detached;
    }

    pub fn isSymbolic() -> bool {
        return _.kind == HeadKind.Symbolic;
    }

    /// Always returns `"HEAD"`.
    pub fn name() -> []const u8 {
        return "HEAD";
    }

    /// Return the full reference name HEAD points to if symbolic or unborn; `null` if detached.
    pub fn referentName() -> ([]const u8)? {
        switch (_.kind) {
            .Symbolic => {
                if (r := _.referent) return r.name();
                return null;
            },
            .Unborn => return _.unborn_name,
            .Detached => return null,
        }
    }

    /// Return the direct or already-peeled `ObjectId` if known without performing I/O.
    pub fn id() -> Id? {
        switch (_.kind) {
            .Symbolic => {
                if (r := _.referent) {
                    if (oid := r.tryId()) return Id.fromId(oid, _.repo);
                }
                return null;
            },
            .Unborn => return null,
            .Detached => {
                if (p := _.detached_peeled) return Id.fromId(p, _.repo);
                if (t := _.detached_target) return Id.fromId(t, _.repo);
                return null;
            },
        }
    }

    /// Try to peel HEAD to its target `ObjectId`, returning `null` (without error) if HEAD is unborn.
    pub fn tryPeelToId() -> HeadIdRes1 {
        switch (_.kind) {
            .Unborn => return .{ id: null, err: GixError.ok() },
            .Detached => {
                if (p := _.detached_peeled) return .{ id: Id.fromId(p, _.repo), err: GixError.ok() };
                const tid = _.detached_target orelse {
                    return .{ id: null, err: GixError.make(GixErrorKind.InvalidReference, "detached HEAD missing oid") };
                };
                const det_res = findObjectDetached(_.repo, tid);
                if (det_res.err.isErr()) {
                    return .{ id: Id.fromId(tid, _.repo), err: GixError.ok() };
                }
                let obj = Object.fromDetached(det_res.obj orelse return .{ id: Id.fromId(tid, _.repo), err: GixError.ok() }, _.repo);
                defer obj.deinit();
                if (obj.kind != ObjectKind.Tag) {
                    return .{ id: Id.fromId(tid, _.repo), err: GixError.ok() };
                }
                const peeled_res = obj.peelTagsToEnd();
                if (peeled_res.err.isErr()) return .{ id: null, err: peeled_res.err };
                let pobj = peeled_res.object orelse return .{ id: Id.fromId(tid, _.repo), err: GixError.ok() };
                const final_oid = pobj.id;
                pobj.deinit();
                return .{ id: Id.fromId(final_oid, _.repo), err: GixError.ok() };
            },
            .Symbolic => {
                const r = _.referent orelse {
                    return .{ id: null, err: GixError.make(GixErrorKind.UnbornHead, "symbolic HEAD missing referent") };
                };
                const res = r.peelToId();
                if (res.err.isErr()) return .{ id: null, err: res.err };
                const oid = res.id orelse return .{ id: null, err: GixError.ok() };
                return .{ id: Id.fromId(oid, _.repo), err: GixError.ok() };
            },
        }
    }

    /// Peel HEAD to its target `ObjectId`, returning `UnbornHead` error if unborn.
    pub fn peelToId() -> HeadIdRes1 {
        if (_.isUnborn()) {
            return .{ id: null, err: GixError.make(GixErrorKind.UnbornHead, "HEAD is unborn (no commits yet)") };
        }
        return _.tryPeelToId();
    }

    pub fn peelToIdInPlace(*_) -> HeadIdRes1 {
        const res = _.peelToId();
        if (res.err.isOk()) {
            if (resolved := res.id) {
                if (_.kind == HeadKind.Detached) {
                    _.detached_peeled = resolved.inner;
                }
            }
        }
        return res;
    }

    pub fn peelToObject() -> ObjectResult {
        const id_res = _.peelToId();
        if (id_res.err.isErr()) return ObjectResult.fail(id_res.err);
        const hid = id_res.id orelse return ObjectResult.fail(GixError.make(GixErrorKind.UnbornHead, "HEAD is unborn"));
        const det_res = findObjectDetached(_.repo, hid.inner);
        if (det_res.err.isErr()) return ObjectResult.fail(det_res.err);
        const det = det_res.obj orelse return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD target object not found"));
        return ObjectResult.ok(Object.fromDetached(det, _.repo));
    }

    pub fn peelToCommit() -> HeadCommitRes2 {
        const obj_res = _.peelToObject();
        if (obj_res.err.isErr()) return .{ commit: null, err: obj_res.err };
        let obj = obj_res.object orelse return .{ commit: null, err: GixError.make(GixErrorKind.NotFound, "object not found") };
        defer obj.deinit();

        const c_res = obj.peelToKind(ObjectKind.Commit);
        if (c_res.err.isErr()) return .{ commit: null, err: c_res.err };
        const c_obj = c_res.object orelse return .{ commit: null, err: GixError.make(GixErrorKind.NotFound, "commit not found") };
        return .{ commit: Commit.init(c_obj.id, c_obj.data, _.repo), err: GixError.ok() };
    }

    pub fn peelToTree() -> HeadTreeRes3 {
        const obj_res = _.peelToObject();
        if (obj_res.err.isErr()) return .{ tree: null, err: obj_res.err };
        let obj = obj_res.object orelse return .{ tree: null, err: GixError.make(GixErrorKind.NotFound, "object not found") };
        defer obj.deinit();

        const t_res = obj.peelToKind(ObjectKind.Tree);
        if (t_res.err.isErr()) return .{ tree: null, err: t_res.err };
        const t_obj = t_res.object orelse return .{ tree: null, err: GixError.make(GixErrorKind.NotFound, "tree not found") };
        return .{ tree: Tree.init(t_obj.id, t_obj.data, _.repo), err: GixError.ok() };
    }

    pub fn tryIntoReferent(*_) -> Reference? {
        if (_.kind != HeadKind.Symbolic) return null;
        const r = _.referent;
        _.referent = null;
        return r;
    }

    pub fn intoOwned(allocator: std.mem.Allocator) -> HeadOwned? {
        switch (_.kind) {
            .Symbolic => {
                const r = _.referent orelse return null;
                return HeadOwned.symbolic(allocator, r.name(), r.target.tryId(), r.peeled);
            },
            .Unborn => {
                return HeadOwned.unborn(allocator, _.unborn_name);
            },
            .Detached => {
                const tid = _.detached_target orelse return null;
                return HeadOwned.detached(tid, _.detached_peeled);
            },
        }
    }

    pub fn logExists() -> bool {
        return reflogExistsForName(_.repo, "HEAD");
    }

    pub fn logIter() -> ReferenceLog {
        return readReflogForName(_.repo, "HEAD");
    }

    pub fn deinit(*_) {
        if (r := _.referent) {
            let r2 = r;
            r2.deinit();
        }
        _.referent = null;
        freeBytes(_.repo.allocator, _.unborn_name);
        _.unborn_name = emptyU8Slice();
    }
}

pub struct HeadResult {
    pub head: Head?,
    pub err: GixError,

    pub static fn ok(h: Head) -> HeadResult {
        return HeadResult{ head: h, err: GixError.ok() };
    }

    pub static fn fail(err: GixError) -> HeadResult {
        return HeadResult{ head: null, err: err };
    }

    pub fn isOk() -> bool {
        return _.err.isOk() and _.head != null;
    }
}

/// Resolve `HEAD` for `repo`, returning `Symbolic`, `Unborn`, or `Detached`.
pub fn readHead(repo: *const Repository) -> HeadResult {
    const alloc = repo.allocator;
    const head_rec = findRefExact(repo, "HEAD") orelse {
        return HeadResult.fail(GixError.make(GixErrorKind.NotFound, "HEAD reference not found"));
    };

    if (!head_rec.target.isSymbolic()) {
        const oid = head_rec.target.tryId() orelse {
            let hr = head_rec;
            hr.deinit(alloc);
            return HeadResult.fail(GixError.make(GixErrorKind.InvalidReference, "invalid detached HEAD"));
        };
        const peeled = head_rec.peeled;
        let hr = head_rec;
        hr.deinit(alloc);
        return HeadResult.ok(Head{
            kind: HeadKind.Detached,
            referent: null,
            unborn_name: emptyU8Slice(),
            detached_target: oid,
            detached_peeled: peeled,
            repo: repo,
        });
    }

    const sym_name = dupBytes(alloc, head_rec.target.symbolic_name) orelse {
        let hr = head_rec;
        hr.deinit(alloc);
        return HeadResult.fail(GixError.make(GixErrorKind.OutOfMemory, "oom"));
    };
    let hr = head_rec;
    hr.deinit(alloc);

    if (target_rec := findRefExact(repo, sym_name)) {
        unsafe { alloc.free(sym_name); }
        return HeadResult.ok(Head{
            kind: HeadKind.Symbolic,
            referent: Reference.fromRecord(target_rec, repo),
            unborn_name: emptyU8Slice(),
            detached_target: null,
            detached_peeled: null,
            repo: repo,
        });
    }

    return HeadResult.ok(Head{
        kind: HeadKind.Unborn,
        referent: null,
        unborn_name: sym_name,
        detached_target: null,
        detached_peeled: null,
        repo: repo,
    });
}

// Named result structs for optional fields
pub struct HeadIdRes1 {
    pub id: Id?,
    pub err: GixError,
}

pub struct HeadCommitRes2 {
    pub commit: Commit?,
    pub err: GixError,
}

pub struct HeadTreeRes3 {
    pub tree: Tree?,
    pub err: GixError,
}
