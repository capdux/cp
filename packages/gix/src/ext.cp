// Source: crates.io/gix@0.91.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0)
// Extension helpers for ObjectId, Reference, RevSpec, TreeEntryRef, and TreeIter.
// Ported from `src/ext/{mod,object_id,reference,rev_spec,tree}.rs` and `src/prelude.rs`.

const std = @import("std");
import { ObjectId, Prefix } from "gix-hash";
import {
    GixError,
    GixErrorKind,
    GixList,
    Repository,
    Id,
    dupBytes,
    eqBytes,
} from "./types.cp";
import {
    Object,
    ObjectResult,
    findObjectDetached,
} from "./object_core.cp";
import {
    Tree,
    TreeEntry,
    TreeEntryRef,
    TreeIter,
} from "./object_tree.cp";
import {
    Reference,
    RawRefRecord,
} from "./reference.cp";
import {
    Spec,
} from "./revision.cp";

// ---------------------------------------------------------------------------
// ObjectIdExt (mirroring `src/ext/object_id.rs`)
// ---------------------------------------------------------------------------

pub struct ObjectIdExt {
    pub static fn attach(oid: ObjectId, repo: *const Repository) -> Id {
        return Id.fromId(oid, repo);
    }

    pub static fn attachAll(
        allocator: std.mem.Allocator,
        oids: []const ObjectId,
        repo: *const Repository,
    ) -> GixList<Id> {
        let out = GixList<Id>.empty();
        for (o of oids) {
            * = out.append(allocator, Id.fromId(o, repo));
        }
        return out;
    }

    pub static fn shorten(oid: ObjectId, repo: *const Repository) -> Prefix {
        return Id.fromId(oid, repo).shorten();
    }

    pub static fn toHexWithLen(oid: ObjectId, hex_len: usize, buf: []u8) -> []const u8 {
        let full_buf: [64]u8 = undefined;
        const full = oid.toHexInto(&full_buf);
        const take = if (hex_len < full.len) hex_len else full.len;
        const copy_len = if (take < buf.len) take else buf.len;
        @memcpy(buf[0..copy_len], full[0..copy_len]);
        return buf[0..copy_len];
    }

    pub static fn isEmptyTree(oid: ObjectId) -> bool {
        return oid.isEmptyTree();
    }

    pub static fn isEmptyBlob(oid: ObjectId) -> bool {
        return oid.isEmptyBlob();
    }

    pub static fn isNull(oid: ObjectId) -> bool {
        return oid.isNull();
    }
}

// ---------------------------------------------------------------------------
// ReferenceExt (mirroring `src/ext/reference.rs`)
// ---------------------------------------------------------------------------

pub struct ReferenceExt {
    pub static fn attach(rec: RawRefRecord, repo: *const Repository) -> Reference {
        return Reference.fromRecord(rec, repo);
    }
}

// ---------------------------------------------------------------------------
// RevSpecExt (mirroring `src/ext/rev_spec.rs`)
// ---------------------------------------------------------------------------

pub struct RevSpecExt {
    pub static fn attachSingle(oid: ObjectId, repo: *const Repository) -> Spec {
        return Spec.single(oid, null, repo);
    }
}

// ---------------------------------------------------------------------------
// TreeEntryRefExt & TreeIterExt (mirroring `src/ext/tree.rs`)
// ---------------------------------------------------------------------------

pub struct TreeEntryRefExt {
    pub static fn attach(entry: TreeEntryRef, repo: *const Repository) -> TreeEntry? {
        const name_copy = dupBytes(repo.allocator, entry.filename) orelse return null;
        return TreeEntry{
            mode: entry.mode,
            filename: name_copy,
            oid: entry.oid,
            repo: repo,
        };
    }

    pub static fn object(entry: TreeEntryRef, repo: *const Repository) -> ObjectResult {
        const res = findObjectDetached(repo, entry.oid);
        if (res.err.isErr()) return ObjectResult.fail(res.err);
        const det = res.obj orelse return ObjectResult.fail(GixError.make(GixErrorKind.NotFound, "entry object not found"));
        return ObjectResult.ok(Object.fromDetached(det, repo));
    }

    pub static fn idHandle(entry: TreeEntryRef, repo: *const Repository) -> Id {
        return Id.fromId(entry.oid, repo);
    }
}

pub struct TreeIterExt {
    pub static fn findEntry(iter: *TreeIter, filename: []const u8) -> TreeEntryRef? {
        while (e := iter.next()) {
            if (eqBytes(e.filename, filename)) return e;
        }
        return null;
    }

    pub static fn collectEntries(allocator: std.mem.Allocator, iter: *TreeIter) -> GixList<TreeEntryRef> {
        let out = GixList<TreeEntryRef>.empty();
        while (e := iter.next()) {
            * = out.append(allocator, e);
        }
        return out;
    }

    pub static fn lookupEntryByPath(
        tree_data: []u8,
        tree_id: ObjectId,
        repo: *const Repository,
        rel_path: []const u8,
    ) -> ExtEntryRes1 {
        const t = Tree.init(tree_id, tree_data, repo);
        return t.lookupEntryByPath(rel_path);
    }
}

// Named result structs for optional fields
pub struct ExtEntryRes1 {
    pub entry: TreeEntry?,
    pub err: GixError,
}
