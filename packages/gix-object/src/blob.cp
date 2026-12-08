// BlobRef, Blob, and raw Data container (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, LooseHeaderBuf, encodeLooseHeader, computeObjectId } from "./kind.cp";

/// Borrowed view of a Git blob object (mirrors `gix_object::BlobRef`).
pub struct BlobRef {
    pub data: []const u8,

    pub static fn fromBytes(data: []const u8): BlobRef {
        return BlobRef{ data: data };
    }

    pub fn kind(): ObjectKind {
        return ObjectKind.Blob;
    }

    pub fn size(): u64 {
        return @intCast(_.data.len);
    }

    pub fn looseHeader(): LooseHeaderBuf {
        return encodeLooseHeader(ObjectKind.Blob, _.size());
    }

    pub fn writeTo(out: *ObjList<u8>) {
        out.pushSlice(_.data);
    }

    pub fn objectId(hash_kind: HashKind): ObjectId {
        return computeObjectId(hash_kind, ObjectKind.Blob, _.data);
    }

    pub fn toOwned(): Blob {
        let owned = ObjList<u8>.new();
        owned.pushSlice(_.data);
        return Blob{ data: owned };
    }

    pub fn eql(other: BlobRef): bool {
        return std.mem.eql(u8, _.data, other.data);
    }
}

/// Owned Git blob object (mirrors `gix_object::Blob`).
pub struct Blob {
    pub data: ObjList<u8>,

    pub static fn new(): Blob {
        return Blob{ data: ObjList<u8>.new() };
    }

    pub static fn fromSlice(bytes: []const u8): Blob {
        let buf = ObjList<u8>.new();
        buf.pushSlice(bytes);
        return Blob{ data: buf };
    }

    pub fn deinit(*_) {
        _.data.deinit();
    }

    pub fn kind(): ObjectKind {
        return ObjectKind.Blob;
    }

    pub fn size(): u64 {
        return @intCast(_.data.len);
    }

    pub fn looseHeader(): LooseHeaderBuf {
        return encodeLooseHeader(ObjectKind.Blob, _.size());
    }

    pub fn asRef(): BlobRef {
        return BlobRef{ data: _.data.asSlice() };
    }

    pub fn writeTo(out: *ObjList<u8>) {
        out.pushSlice(_.data.asSlice());
    }

    pub fn objectId(hash_kind: HashKind): ObjectId {
        return computeObjectId(hash_kind, ObjectKind.Blob, _.data.asSlice());
    }

    pub fn eql(other: Blob): bool {
        return std.mem.eql(u8, _.data.asSlice(), other.data.asSlice());
    }
}

/// Raw unparsed Git object data paired with its `ObjectKind` and `HashKind` (mirrors `gix_object::Data`).
pub struct ObjectData {
    pub kind: ObjectKind,
    pub hash_kind: HashKind,
    pub data: []const u8,

    pub static fn new(kind: ObjectKind, hash_kind: HashKind, data: []const u8): ObjectData {
        return ObjectData{
            kind: kind,
            hash_kind: hash_kind,
            data: data,
        };
    }

    pub fn size(): u64 {
        return @intCast(_.data.len);
    }

    pub fn looseHeader(): LooseHeaderBuf {
        return encodeLooseHeader(_.kind, _.size());
    }

    pub fn objectId(): ObjectId {
        return computeObjectId(_.hash_kind, _.kind, _.data);
    }

    pub fn tryIntoBlob(): BlobRef? {
        if (_.kind != ObjectKind.Blob) return null;
        return BlobRef.fromBytes(_.data);
    }
}
