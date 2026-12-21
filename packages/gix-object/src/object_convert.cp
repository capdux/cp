// Owned Object container and ObjectRef <-> Object conversions (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind, LooseHeaderBuf, encodeLooseHeader, computeObjectId } from "./kind.cp";
import { BlobRef, Blob, ObjectData } from "./blob.cp";
import { TreeRef, Tree } from "./tree.cp";
import { CommitRef, Commit } from "./commit.cp";
import { TagRef, Tag } from "./tag.cp";
import { ObjectRef, decodeObject } from "./object.cp";

/// Owned mutable Git object container supporting all 4 Git object kinds
/// (mirrors `gix_object::Object` and `object/convert.rs`).
pub struct OwnedObject {
    pub allocator: std.mem.Allocator,
    pub kind: ObjectKind,
    pub blob: Blob?,
    pub tree: Tree?,
    pub commit: Commit?,
    pub tag: Tag?,

    pub static fn fromBlob(allocator: std.mem.Allocator, b: Blob): OwnedObject {
        return OwnedObject{
            allocator: allocator,
            kind: ObjectKind.Blob,
            blob: b,
            tree: null,
            commit: null,
            tag: null,
        };
    }

    pub static fn fromTree(allocator: std.mem.Allocator, t: Tree): OwnedObject {
        return OwnedObject{
            allocator: allocator,
            kind: ObjectKind.Tree,
            blob: null,
            tree: t,
            commit: null,
            tag: null,
        };
    }

    pub static fn fromCommit(allocator: std.mem.Allocator, c: Commit): OwnedObject {
        return OwnedObject{
            allocator: allocator,
            kind: ObjectKind.Commit,
            blob: null,
            tree: null,
            commit: c,
            tag: null,
        };
    }

    pub static fn fromTag(allocator: std.mem.Allocator, t: Tag): OwnedObject {
        return OwnedObject{
            allocator: allocator,
            kind: ObjectKind.Tag,
            blob: null,
            tree: null,
            commit: null,
            tag: t,
        };
    }

    /// Convert a borrowed `ObjectRef` into a fully owned `OwnedObject`.
    pub static fn fromRef(allocator: std.mem.Allocator, ref_obj: *const ObjectRef): !OwnedObject {
        if (ref_obj.kind == ObjectKind.Blob) {
            return OwnedObject.fromBlob(allocator, ref_obj.blob.toOwned());
        }
        if (ref_obj.kind == ObjectKind.Tree) {
            const owned_tree = try ref_obj.tree.toOwned(allocator);
            return OwnedObject.fromTree(allocator, owned_tree);
        }
        if (ref_obj.kind == ObjectKind.Commit) {
            let owned_commit = try Commit.create(
                allocator,
                ref_obj.commit.tree_oid,
                ref_obj.commit.author,
                ref_obj.commit.committer,
                ref_obj.commit.message_raw,
            );
            errdefer owned_commit.deinit();
            let i: usize = 0;
            while (i < ref_obj.commit.parents.len) {
                owned_commit.addParent(ref_obj.commit.parents.ptr[i]);
                i += 1;
            }
            if (enc := ref_obj.commit.encoding) {
                owned_commit.encoding = try unsafe { allocator.dupe(u8, enc) };
            }
            let h: usize = 0;
            while (h < ref_obj.commit.extra_headers.len) {
                const eh = ref_obj.commit.extra_headers.ptr[h];
                try owned_commit.addExtraHeader(eh.name, eh.value);
                h += 1;
            }
            return OwnedObject.fromCommit(allocator, owned_commit);
        }
        const owned_tag = try Tag.create(
            allocator,
            ref_obj.tag.target,
            ref_obj.tag.target_kind,
            ref_obj.tag.name,
            ref_obj.tag.tagger,
            ref_obj.tag.message_text,
            ref_obj.tag.pgp_signature,
        );
        return OwnedObject.fromTag(allocator, owned_tag);
    }

    pub fn deinit(*_) {
        if (b := _.blob) {
            let mut_b = b;
            mut_b.deinit();
            _.blob = null;
        }
        if (t := _.tree) {
            let mut_t = t;
            mut_t.deinit();
            _.tree = null;
        }
        if (c := _.commit) {
            let mut_c = c;
            mut_c.deinit();
            _.commit = null;
        }
        if (tg := _.tag) {
            let mut_tg = tg;
            mut_tg.deinit();
            _.tag = null;
        }
    }

    pub fn isBlob(): bool {
        return _.kind == ObjectKind.Blob;
    }

    pub fn isTree(): bool {
        return _.kind == ObjectKind.Tree;
    }

    pub fn isCommit(): bool {
        return _.kind == ObjectKind.Commit;
    }

    pub fn isTag(): bool {
        return _.kind == ObjectKind.Tag;
    }

    pub fn tryAsBlob(): Blob? {
        if (_.kind == ObjectKind.Blob) return _.blob;
        return null;
    }

    pub fn tryAsTree(): Tree? {
        if (_.kind == ObjectKind.Tree) return _.tree;
        return null;
    }

    pub fn tryAsCommit(): Commit? {
        if (_.kind == ObjectKind.Commit) return _.commit;
        return null;
    }

    pub fn tryAsTag(): Tag? {
        if (_.kind == ObjectKind.Tag) return _.tag;
        return null;
    }

    /// Encode this owned object into its canonical Git wire payload bytes.
    pub fn writeTo(out: *ObjList<u8>): ObjectError {
        if (_.kind == ObjectKind.Blob) {
            if (b := _.blob) {
                b.writeTo(out);
                return ObjectError.ok();
            }
        } else if (_.kind == ObjectKind.Tree) {
            if (t := _.tree) {
                t.writeTo(out);
                return ObjectError.ok();
            }
        } else if (_.kind == ObjectKind.Commit) {
            if (c := _.commit) {
                return c.writeTo(out);
            }
        } else if (_.kind == ObjectKind.Tag) {
            if (tg := _.tag) {
                return tg.writeTo(out);
            }
        }
        return ObjectError.fail(ObjectErrorKind.KindMismatch, "missing payload for object kind");
    }

    /// Compute the Git `ObjectId` for this owned object.
    pub fn objectId(hash_kind: HashKind): ObjectId {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = _.writeTo(&buf);
        return computeObjectId(hash_kind, _.kind, buf.asSlice());
    }

    /// Format the Git loose header (`"<kind> <size>\0"`) for this object.
    pub fn looseHeader(): LooseHeaderBuf {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = _.writeTo(&buf);
        return encodeLooseHeader(_.kind, @intCast(buf.len));
    }

    /// Encode the full loose object (header + payload) into `out`.
    pub fn writeLooseTo(out: *ObjList<u8>): ObjectError {
        let payload = ObjList<u8>.new();
        defer payload.deinit();
        const err = _.writeTo(&payload);
        if (err.isErr()) return err;
        const hdr = encodeLooseHeader(_.kind, @intCast(payload.len));
        out.pushSlice(hdr.asSlice());
        out.pushSlice(payload.asSlice());
        return ObjectError.ok();
    }
}

/// Decode raw `ObjectData` directly into an owned `OwnedObject`.
pub fn decodeOwnedObject(allocator: std.mem.Allocator, raw: ObjectData): !OwnedObject? {
    let decoded = decodeObject(raw);
    if (!decoded.ok) return null;
    defer decoded.object.deinit();
    return try OwnedObject.fromRef(allocator, &decoded.object);
}
