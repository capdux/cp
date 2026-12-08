// Unified ObjectRef container and generic Git object decoding/encoding (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind, LooseHeaderBuf, encodeLooseHeader, computeObjectId } from "./kind.cp";
import { BlobRef, ObjectData } from "./blob.cp";
import { TreeRef, decodeTreeRef } from "./tree.cp";
import { CommitRef, decodeCommitRef } from "./commit.cp";
import { TagRef, decodeTagRef } from "./tag.cp";

/// Borrowed tagged union over all 4 Git object kinds (mirrors `gix_object::ObjectRef`).
pub struct ObjectRef {
    pub kind: ObjectKind,
    pub blob: BlobRef,
    pub tree: TreeRef,
    pub commit: CommitRef,
    pub tag: TagRef,

    pub static fn fromBlob(b: BlobRef): ObjectRef {
        return ObjectRef{
            kind: ObjectKind.Blob,
            blob: b,
            tree: TreeRef.empty(),
            commit: CommitRef.empty(),
            tag: TagRef.empty(),
        };
    }

    pub static fn fromTree(t: TreeRef): ObjectRef {
        return ObjectRef{
            kind: ObjectKind.Tree,
            blob: BlobRef.fromBytes(""),
            tree: t,
            commit: CommitRef.empty(),
            tag: TagRef.empty(),
        };
    }

    pub static fn fromCommit(c: CommitRef): ObjectRef {
        return ObjectRef{
            kind: ObjectKind.Commit,
            blob: BlobRef.fromBytes(""),
            tree: TreeRef.empty(),
            commit: c,
            tag: TagRef.empty(),
        };
    }

    pub static fn fromTag(t: TagRef): ObjectRef {
        return ObjectRef{
            kind: ObjectKind.Tag,
            blob: BlobRef.fromBytes(""),
            tree: TreeRef.empty(),
            commit: CommitRef.empty(),
            tag: t,
        };
    }

    pub fn deinit(*_) {
        _.tree.deinit();
        _.commit.deinit();
    }

    pub fn asBlob(): BlobRef? {
        if (_.kind == ObjectKind.Blob) return _.blob;
        return null;
    }

    pub fn asTree(): TreeRef? {
        if (_.kind == ObjectKind.Tree) return _.tree;
        return null;
    }

    pub fn asCommit(): CommitRef? {
        if (_.kind == ObjectKind.Commit) return _.commit;
        return null;
    }

    pub fn asTag(): TagRef? {
        if (_.kind == ObjectKind.Tag) return _.tag;
        return null;
    }

    pub fn writeTo(out: *ObjList<u8>): ObjectError {
        if (_.kind == ObjectKind.Blob) {
            _.blob.writeTo(out);
            return ObjectError.ok();
        }
        if (_.kind == ObjectKind.Tree) {
            _.tree.writeTo(out);
            return ObjectError.ok();
        }
        if (_.kind == ObjectKind.Commit) {
            return _.commit.writeTo(out);
        }
        return _.tag.writeTo(out);
    }

    pub fn objectId(hash_kind: HashKind): ObjectId {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = _.writeTo(&buf);
        return computeObjectId(hash_kind, _.kind, buf.asSlice());
    }

    pub fn looseHeader(): LooseHeaderBuf {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        * = _.writeTo(&buf);
        return encodeLooseHeader(_.kind, @intCast(buf.len));
    }
}

/// Result of decoding an `ObjectData` into an `ObjectRef`.
pub struct DecodeObjectResult {
    pub ok: bool,
    pub object: ObjectRef,
    pub err: ObjectError,

    pub static fn success(obj: ObjectRef): DecodeObjectResult {
        return DecodeObjectResult{ ok: true, object: obj, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): DecodeObjectResult {
        return DecodeObjectResult{ ok: false, object: ObjectRef.fromBlob(BlobRef.fromBytes("")), err: err };
    }
}

/// Decode raw `ObjectData` into a typed `ObjectRef`.
pub fn decodeObject(raw: ObjectData): DecodeObjectResult {
    if (raw.kind == ObjectKind.Blob) {
        return DecodeObjectResult.success(ObjectRef.fromBlob(BlobRef.fromBytes(raw.data)));
    }
    if (raw.kind == ObjectKind.Tree) {
        const tr = decodeTreeRef(raw.data, raw.hash_kind);
        if (!tr.ok) return DecodeObjectResult.failure(tr.err);
        return DecodeObjectResult.success(ObjectRef.fromTree(tr.tree));
    }
    if (raw.kind == ObjectKind.Commit) {
        const cr = decodeCommitRef(raw.data);
        if (!cr.ok) return DecodeObjectResult.failure(cr.err);
        return DecodeObjectResult.success(ObjectRef.fromCommit(cr.commit));
    }
    const tgr = decodeTagRef(raw.data);
    if (!tgr.ok) return DecodeObjectResult.failure(tgr.err);
    return DecodeObjectResult.success(ObjectRef.fromTag(tgr.tag));
}
