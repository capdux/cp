// Object database lookup traits, header inspection, path lookup, and MemoryObjectStore (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind, computeObjectId } from "./kind.cp";
import { BlobRef, ObjectData } from "./blob.cp";
import { EntryMode, TreeEntryRef, TreeRef, TreeRefIter, decodeTreeRef } from "./tree.cp";
import { CommitRef, decodeCommitRef } from "./commit.cp";
import { TagRef, decodeTagRef } from "./tag.cp";

/// Metadata header of a stored Git object (mirrors `gix_object::Header`).
pub struct ObjectHeader {
    pub kind: ObjectKind,
    pub size: u64,

    pub static fn new(kind: ObjectKind, size: u64): ObjectHeader {
        return ObjectHeader{ kind: kind, size: size };
    }

    pub fn eql(other: ObjectHeader): bool {
        return _.kind == other.kind && _.size == other.size;
    }
}

/// Stored record inside `MemoryObjectStore`.
pub struct StoredObject {
    pub oid: ObjectId,
    pub kind: ObjectKind,
    pub data: []const u8,
}

/// Result of looking up an object by `ObjectId`.
pub struct FindObjectResult {
    pub ok: bool,
    pub data: ObjectData,
    pub err: ObjectError,

    pub static fn success(data: ObjectData): FindObjectResult {
        return FindObjectResult{ ok: true, data: data, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): FindObjectResult {
        return FindObjectResult{
            ok: false,
            data: ObjectData.new(ObjectKind.Blob, HashKind.Sha1, ""),
            err: err,
        };
    }
}

/// Result of resolving a slash-separated path through nested trees.
pub struct LookupPathResult {
    pub found: bool,
    pub entry: TreeEntryRef,
    pub err: ObjectError,

    pub static fn hit(entry: TreeEntryRef): LookupPathResult {
        return LookupPathResult{ found: true, entry: entry, err: ObjectError.ok() };
    }

    pub static fn miss(err: ObjectError): LookupPathResult {
        return LookupPathResult{
            found: false,
            entry: TreeEntryRef.new(EntryMode.blob(), "", ObjectId.nullSha1()),
            err: err,
        };
    }
}

/// Result of peeling an annotated tag chain to its final non-tag target.
pub struct PeelResult {
    pub ok: bool,
    pub oid: ObjectId,
    pub kind: ObjectKind,
    pub hops: usize,
    pub err: ObjectError,

    pub static fn success(oid: ObjectId, kind: ObjectKind, hops: usize): PeelResult {
        return PeelResult{ ok: true, oid: oid, kind: kind, hops: hops, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): PeelResult {
        return PeelResult{ ok: false, oid: ObjectId.nullSha1(), kind: ObjectKind.Blob, hops: 0, err: err };
    }
}

/// In-memory Git object database implementing `Find`, `FindHeader`, `FindExt`,
/// tree path lookup, and tag peeling (mirrors `gix_object::Find` / `FindHeader` / `FindExt`).
pub struct MemoryObjectStore {
    pub allocator: std.mem.Allocator,
    pub hash_kind: HashKind,
    pub objects: ObjList<StoredObject>,

    pub static fn new(allocator: std.mem.Allocator, hash_kind: HashKind): MemoryObjectStore {
        return MemoryObjectStore{
            allocator: allocator,
            hash_kind: hash_kind,
            objects: ObjList<StoredObject>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.objects.len) {
            if (_.objects.ptr[i].data.len > 0) {
                unsafe { _.allocator.free(_.objects.ptr[i].data); }
            }
            i += 1;
        }
        _.objects.deinit();
    }

    pub fn len(): usize {
        return _.objects.len;
    }

    /// Store raw bytes of `kind`, returning its computed `ObjectId`.
    pub fn put(*_, kind: ObjectKind, payload: []const u8): !ObjectId {
        const oid = computeObjectId(_.hash_kind, kind, payload);
        if (_.contains(oid)) return oid;
        const copy = try unsafe { _.allocator.dupe(u8, payload) };
        _.objects.push(StoredObject{ oid: oid, kind: kind, data: copy });
        return oid;
    }

    pub fn putBlob(*_, bytes: []const u8): !ObjectId {
        return _.put(ObjectKind.Blob, bytes);
    }

    pub fn putTree(*_, raw_tree: []const u8): !ObjectId {
        return _.put(ObjectKind.Tree, raw_tree);
    }

    pub fn putCommit(*_, raw_commit: []const u8): !ObjectId {
        return _.put(ObjectKind.Commit, raw_commit);
    }

    pub fn putTag(*_, raw_tag: []const u8): !ObjectId {
        return _.put(ObjectKind.Tag, raw_tag);
    }

    pub fn contains(oid: ObjectId): bool {
        let i: usize = 0;
        while (i < _.objects.len) {
            if (_.objects.ptr[i].oid.eql(oid)) return true;
            i += 1;
        }
        return false;
    }

    /// Look up only the `ObjectHeader` (kind + size) for `oid`.
    pub fn findHeader(oid: ObjectId): ObjectHeader? {
        let i: usize = 0;
        while (i < _.objects.len) {
            if (_.objects.ptr[i].oid.eql(oid)) {
                return ObjectHeader.new(_.objects.ptr[i].kind, @intCast(_.objects.ptr[i].data.len));
            }
            i += 1;
        }
        return null;
    }

    /// Look up raw `ObjectData` for `oid`.
    pub fn find(oid: ObjectId): FindObjectResult {
        let i: usize = 0;
        while (i < _.objects.len) {
            if (_.objects.ptr[i].oid.eql(oid)) {
                const obj = _.objects.ptr[i];
                return FindObjectResult.success(ObjectData.new(obj.kind, _.hash_kind, obj.data));
            }
            i += 1;
        }
        return FindObjectResult.failure(ObjectError.fail(ObjectErrorKind.NotFound, "object not found in store"));
    }

    pub fn findBlob(oid: ObjectId): BlobRef? {
        const res = _.find(oid);
        if (!res.ok || res.data.kind != ObjectKind.Blob) return null;
        return BlobRef.fromBytes(res.data.data);
    }

    pub fn findTree(oid: ObjectId): TreeRef? {
        const res = _.find(oid);
        if (!res.ok || res.data.kind != ObjectKind.Tree) return null;
        const decoded = decodeTreeRef(res.data.data, _.hash_kind);
        if (!decoded.ok) return null;
        return decoded.tree;
    }

    pub fn findCommit(oid: ObjectId): CommitRef? {
        const res = _.find(oid);
        if (!res.ok || res.data.kind != ObjectKind.Commit) return null;
        const decoded = decodeCommitRef(res.data.data);
        if (!decoded.ok) return null;
        return decoded.commit;
    }

    pub fn findTag(oid: ObjectId): TagRef? {
        const res = _.find(oid);
        if (!res.ok || res.data.kind != ObjectKind.Tag) return null;
        const decoded = decodeTagRef(res.data.data);
        if (!decoded.ok) return null;
        return decoded.tag;
    }

    /// Resolve a slash-separated relative path (e.g. `"src/lib/main.cp"`) starting from `root_tree_oid`.
    pub fn lookupEntryByPath(root_tree_oid: ObjectId, path: []const u8): LookupPathResult {
        if (path.len == 0) {
            return LookupPathResult.miss(ObjectError.fail(ObjectErrorKind.InvalidPath, "empty lookup path"));
        }
        let cur_tree_oid = root_tree_oid;
        let start: usize = 0;
        let i: usize = 0;
        while (i <= path.len) {
            if (i == path.len || path[i] == '/') {
                const comp = path[start..i];
                const is_last = (i == path.len);
                const found = _.find(cur_tree_oid);
                if (!found.ok) return LookupPathResult.miss(found.err);
                if (found.data.kind != ObjectKind.Tree) {
                    return LookupPathResult.miss(ObjectError.fail(ObjectErrorKind.KindMismatch, "expected tree while traversing path"));
                }
                let it = TreeRefIter.fromBytes(found.data.data, _.hash_kind);
                const entry = it.findEntry(comp) ??
                    return LookupPathResult.miss(ObjectError.fail(ObjectErrorKind.NotFound, "path component not found in tree"));
                if (is_last) {
                    return LookupPathResult.hit(entry);
                }
                if (!entry.mode.isTree()) {
                    return LookupPathResult.miss(ObjectError.fail(ObjectErrorKind.KindMismatch, "intermediate path component is not a tree"));
                }
                cur_tree_oid = entry.oid;
                start = i + 1;
            }
            i += 1;
        }
        return LookupPathResult.miss(ObjectError.fail(ObjectErrorKind.NotFound, "path not resolved"));
    }

    /// Peel a chain of annotated tags (up to 64 hops) until reaching a non-tag target object.
    pub fn peelTagToTarget(start_oid: ObjectId): PeelResult {
        let cur = start_oid;
        let hops: usize = 0;
        while (hops < 64) {
            const res = _.find(cur);
            if (!res.ok) return PeelResult.failure(res.err);
            if (res.data.kind != ObjectKind.Tag) {
                return PeelResult.success(cur, res.data.kind, hops);
            }
            const decoded = decodeTagRef(res.data.data);
            if (!decoded.ok) return PeelResult.failure(decoded.err);
            cur = decoded.tag.target;
            hops += 1;
        }
        return PeelResult.failure(ObjectError.fail(ObjectErrorKind.InvalidHeader, "tag peel depth limit exceeded"));
    }
}
