// Git Tree objects: EntryKind, EntryMode, TreeEntryRef, TreeRefIter, Tree (crates.io/gix-object@0.67.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjList } from "./list.cp";
import { ObjectKind, ObjectError, ObjectErrorKind, LooseHeaderBuf, encodeLooseHeader, computeObjectId } from "./kind.cp";

/// The kind of a Git tree entry (mirrors `gix_object::tree::EntryKind`).
pub enum EntryKind {
    Tree,
    Blob,
    BlobExecutable,
    Link,
    Commit,

    pub fn toMode(): EntryMode {
        if (_ == EntryKind.Tree) return EntryMode.tree();
        if (_ == EntryKind.Blob) return EntryMode.blob();
        if (_ == EntryKind.BlobExecutable) return EntryMode.blobExecutable();
        if (_ == EntryKind.Link) return EntryMode.link();
        return EntryMode.commit();
    }

    pub fn asOctalBytes(): []const u8 {
        if (_ == EntryKind.Tree) return "40000";
        if (_ == EntryKind.Blob) return "100644";
        if (_ == EntryKind.BlobExecutable) return "100755";
        if (_ == EntryKind.Link) return "120000";
        return "160000";
    }

    pub fn isTree(): bool {
        return _ == EntryKind.Tree;
    }

    pub fn isBlob(): bool {
        return _ == EntryKind.Blob || _ == EntryKind.BlobExecutable;
    }

    pub fn isExecutable(): bool {
        return _ == EntryKind.BlobExecutable;
    }

    pub fn isLink(): bool {
        return _ == EntryKind.Link;
    }

    pub fn isCommit(): bool {
        return _ == EntryKind.Commit;
    }
}

/// 16-bit Git tree entry file mode (mirrors `gix_object::tree::EntryMode`).
pub struct EntryMode {
    pub raw: u16,

    pub const RAW_TREE: u16 = 0x4000;            // 0o040000
    pub const RAW_BLOB: u16 = 0x81A4;            // 0o100644
    pub const RAW_BLOB_EXECUTABLE: u16 = 0x81ED; // 0o100755
    pub const RAW_LINK: u16 = 0xA000;            // 0o120000
    pub const RAW_COMMIT: u16 = 0xE000;          // 0o160000

    pub static fn tree(): EntryMode {
        return EntryMode{ raw: EntryMode.RAW_TREE };
    }

    pub static fn blob(): EntryMode {
        return EntryMode{ raw: EntryMode.RAW_BLOB };
    }

    pub static fn blobExecutable(): EntryMode {
        return EntryMode{ raw: EntryMode.RAW_BLOB_EXECUTABLE };
    }

    pub static fn link(): EntryMode {
        return EntryMode{ raw: EntryMode.RAW_LINK };
    }

    pub static fn commit(): EntryMode {
        return EntryMode{ raw: EntryMode.RAW_COMMIT };
    }

    pub static fn fromRaw(val: u16): EntryMode {
        return EntryMode{ raw: val };
    }

    /// Parse an octal mode byte slice (e.g. `"40000"`, `"040000"`, `"100644"`, `"100755"`, `"120000"`, `"160000"`).
    pub static fn fromBytes(bytes: []const u8): EntryMode? {
        if (bytes.len == 0 || bytes.len > 6) return null;
        let acc: u32 = 0;
        let i: usize = 0;
        while (i < bytes.len) {
            const c = bytes[i];
            if (c < '0' || c > '7') return null;
            acc = (acc << 3) | @as(u32, c - '0');
            i += 1;
        }
        if (acc > 0xffff) return null;
        const m: u16 = @intCast(acc);
        const file_type = m & 0xF000;
        if (file_type == 0x4000) return EntryMode.tree();
        if (file_type == 0xA000) return EntryMode.link();
        if (file_type == 0xE000) return EntryMode.commit();
        if (file_type == 0x8000) {
            if ((m & 0x0040) != 0) return EntryMode.blobExecutable();
            return EntryMode.blob();
        }
        return null;
    }

    pub fn kind(): EntryKind {
        const file_type = _.raw & 0xF000;
        if (file_type == 0x4000) return EntryKind.Tree;
        if (file_type == 0xA000) return EntryKind.Link;
        if (file_type == 0xE000) return EntryKind.Commit;
        if ((_.raw & 0x0040) != 0) return EntryKind.BlobExecutable;
        return EntryKind.Blob;
    }

    pub fn asBytes(): []const u8 {
        return _.kind().asOctalBytes();
    }

    pub fn isTree(): bool {
        return _.kind() == EntryKind.Tree;
    }

    pub fn isBlob(): bool {
        return _.kind().isBlob();
    }

    pub fn isBlobOrSymLink(): bool {
        const k = _.kind();
        return k == EntryKind.Blob || k == EntryKind.BlobExecutable || k == EntryKind.Link;
    }

    pub fn isCommit(): bool {
        return _.kind() == EntryKind.Commit;
    }

    pub fn eql(other: EntryMode): bool {
        return _.raw == other.raw;
    }
}

/// Borrowed entry inside a binary Git tree object (mirrors `gix_object::tree::EntryRef`).
pub struct TreeEntryRef {
    pub mode: EntryMode,
    pub filename: []const u8,
    pub oid: ObjectId,

    pub static fn new(mode: EntryMode, filename: []const u8, oid: ObjectId): TreeEntryRef {
        return TreeEntryRef{ mode: mode, filename: filename, oid: oid };
    }

    pub fn eql(other: TreeEntryRef): bool {
        return _.mode.eql(other.mode) &&
            std.mem.eql(u8, _.filename, other.filename) &&
            _.oid.eql(other.oid);
    }

    pub fn toOwned(allocator: std.mem.Allocator): !TreeEntry {
        const copy = try unsafe { allocator.dupe(u8, _.filename) };
        return TreeEntry{ mode: _.mode, filename: copy, oid: _.oid };
    }
}

/// Owned entry inside a mutable Git `Tree` (mirrors `gix_object::tree::Entry`).
pub struct TreeEntry {
    pub mode: EntryMode,
    pub filename: []const u8,
    pub oid: ObjectId,

    pub static fn new(allocator: std.mem.Allocator, mode: EntryMode, filename: []const u8, oid: ObjectId): !TreeEntry {
        const copy = try unsafe { allocator.dupe(u8, filename) };
        return TreeEntry{ mode: mode, filename: copy, oid: oid };
    }

    pub fn freeOwned(*_, allocator: std.mem.Allocator) {
        if (_.filename.len > 0) unsafe { allocator.free(_.filename); }
        _.filename = "";
    }

    pub fn asRef(): TreeEntryRef {
        return TreeEntryRef{ mode: _.mode, filename: _.filename, oid: _.oid };
    }

    pub fn eql(other: TreeEntry): bool {
        return _.mode.eql(other.mode) &&
            std.mem.eql(u8, _.filename, other.filename) &&
            _.oid.eql(other.oid);
    }
}

/// Git canonical tree-entry name ordering: directories are compared as if suffixed with `'/'`.
pub fn compareTreeEntryNames(a_name: []const u8, a_is_tree: bool, b_name: []const u8, b_is_tree: bool): i8 {
    const min_len = if (a_name.len < b_name.len) a_name.len else b_name.len;
    let i: usize = 0;
    while (i < min_len) {
        if (a_name[i] < b_name[i]) return -1;
        if (a_name[i] > b_name[i]) return 1;
        i += 1;
    }
    if (a_name.len == b_name.len) {
        if (a_is_tree == b_is_tree) return 0;
        return if (a_is_tree) 1 else -1;
    }
    if (a_name.len < b_name.len) {
        const ca: u8 = if (a_is_tree) '/' else 0;
        const cb: u8 = b_name[min_len];
        if (!a_is_tree) return -1;
        if (ca < cb) return -1;
        if (ca > cb) return 1;
        return -1;
    } else {
        const cb: u8 = if (b_is_tree) '/' else 0;
        const ca: u8 = a_name[min_len];
        if (!b_is_tree) return 1;
        if (ca < cb) return -1;
        if (ca > cb) return 1;
        return 1;
    }
}

/// Result of a single step of `TreeRefIter`.
pub struct TreeIterItem {
    pub ok: bool,
    pub entry: TreeEntryRef,
    pub err: ObjectError,

    pub static fn success(entry: TreeEntryRef): TreeIterItem {
        return TreeIterItem{ ok: true, entry: entry, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): TreeIterItem {
        return TreeIterItem{
            ok: false,
            entry: TreeEntryRef.new(EntryMode.blob(), "", ObjectId.nullSha1()),
            err: err,
        };
    }
}

/// Zero-copy streaming iterator over raw binary Git tree bytes (mirrors `gix_object::TreeRefIter`).
pub struct TreeRefIter {
    pub data: []const u8,
    pub hash_kind: HashKind,

    pub static fn fromBytes(data: []const u8, hash_kind: HashKind): TreeRefIter {
        return TreeRefIter{ data: data, hash_kind: hash_kind };
    }

    pub fn isEmpty(): bool {
        return _.data.len == 0;
    }

    /// Decode the next `<mode> <filename>\0<raw-oid>` entry, or return `null` at EOF.
    pub fn next(*_): TreeIterItem? {
        if (_.data.len == 0) return null;
        const sp_opt = std.mem.indexOfScalar(u8, _.data, ' ');
        if (sp_opt == null) {
            _.data = "";
            return TreeIterItem.failure(ObjectError.fail(ObjectErrorKind.InvalidMode, "missing space after tree entry mode"));
        }
        const sp_pos = sp_opt ?? 0;
        const mode_bytes = _.data[0..sp_pos];
        const mode_opt = EntryMode.fromBytes(mode_bytes);
        if (mode_opt == null) {
            _.data = "";
            return TreeIterItem.failure(ObjectError.fail(ObjectErrorKind.InvalidMode, "invalid octal tree entry mode"));
        }
        const mode = mode_opt ?? EntryMode.blob();
        const after_sp = _.data[sp_pos + 1 .. _.data.len];
        const nul_opt = std.mem.indexOfScalar(u8, after_sp, 0);
        if (nul_opt == null) {
            _.data = "";
            return TreeIterItem.failure(ObjectError.fail(ObjectErrorKind.UnexpectedEof, "missing NUL after tree entry filename"));
        }
        const nul_pos = nul_opt ?? 0;
        const filename = after_sp[0..nul_pos];
        const hash_len: usize = _.hash_kind.lenInBytes();
        const oid_start = nul_pos + 1;
        if (oid_start + hash_len > after_sp.len) {
            _.data = "";
            return TreeIterItem.failure(ObjectError.fail(ObjectErrorKind.UnexpectedEof, "truncated OID in tree entry"));
        }
        const raw_oid = after_sp[oid_start .. oid_start + hash_len];
        const oid = ObjectId.tryFromBytes(raw_oid) ?? ObjectId.nullSha1();
        _.data = after_sp[oid_start + hash_len .. after_sp.len];
        return TreeIterItem.success(TreeEntryRef.new(mode, filename, oid));
    }

    /// Locate a direct child entry by exact `filename` without allocating.
    pub fn findEntry(*_, filename: []const u8): TreeEntryRef? {
        while (item := _.next()) {
            if (!item.ok) return null;
            if (std.mem.eql(u8, item.entry.filename, filename)) {
                return item.entry;
            }
        }
        return null;
    }
}

/// Decoded borrowed `TreeRef` holding a list of `TreeEntryRef` items.
pub struct TreeRef {
    pub entries: ObjList<TreeEntryRef>,

    pub static fn empty(): TreeRef {
        return TreeRef{ entries: ObjList<TreeEntryRef>.new() };
    }

    pub fn deinit(*_) {
        _.entries.deinit();
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn findEntry(filename: []const u8): TreeEntryRef? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (std.mem.eql(u8, _.entries.ptr[i].filename, filename)) {
                return _.entries.ptr[i];
            }
            i += 1;
        }
        return null;
    }

    pub fn writeTo(out: *ObjList<u8>) {
        let i: usize = 0;
        while (i < _.entries.len) {
            const e = _.entries.ptr[i];
            out.pushSlice(e.mode.asBytes());
            out.push(' ');
            out.pushSlice(e.filename);
            out.push(0);
            out.pushSlice(e.oid.asBytes());
            i += 1;
        }
    }

    pub fn toOwned(allocator: std.mem.Allocator): !Tree {
        let tree = Tree.empty(allocator);
        errdefer tree.deinit();
        let i: usize = 0;
        while (i < _.entries.len) {
            const owned = try _.entries.ptr[i].toOwned(allocator);
            tree.entries.push(owned);
            i += 1;
        }
        return tree;
    }
}

/// Result of decoding a `TreeRef`.
pub struct DecodeTreeResult {
    pub ok: bool,
    pub tree: TreeRef,
    pub err: ObjectError,

    pub static fn success(t: TreeRef): DecodeTreeResult {
        return DecodeTreeResult{ ok: true, tree: t, err: ObjectError.ok() };
    }

    pub static fn failure(err: ObjectError): DecodeTreeResult {
        return DecodeTreeResult{ ok: false, tree: TreeRef.empty(), err: err };
    }
}

/// Decode raw binary Git tree bytes into a `TreeRef`.
pub fn decodeTreeRef(data: []const u8, hash_kind: HashKind): DecodeTreeResult {
    let it = TreeRefIter.fromBytes(data, hash_kind);
    let tree = TreeRef.empty();
    while (item := it.next()) {
        if (!item.ok) {
            tree.deinit();
            return DecodeTreeResult.failure(item.err);
        }
        tree.entries.push(item.entry);
    }
    return DecodeTreeResult.success(tree);
}

/// Mutable owned Git tree object (mirrors `gix_object::Tree`).
pub struct Tree {
    pub allocator: std.mem.Allocator,
    pub entries: ObjList<TreeEntry>,

    pub static fn empty(allocator: std.mem.Allocator): Tree {
        return Tree{
            allocator: allocator,
            entries: ObjList<TreeEntry>.new(),
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.len) {
            _.entries.ptr[i].freeOwned(_.allocator);
            i += 1;
        }
        _.entries.deinit();
    }

    pub fn kind(): ObjectKind {
        return ObjectKind.Tree;
    }

    pub fn len(): usize {
        return _.entries.len;
    }

    pub fn addEntry(*_, mode: EntryMode, filename: []const u8, oid: ObjectId): !void {
        const entry = try TreeEntry.new(_.allocator, mode, filename, oid);
        _.entries.push(entry);
    }

    /// Sort entries in Git's canonical directory-trailing-slash order.
    pub fn sortEntries(*_) {
        let i: usize = 1;
        while (i < _.entries.len) {
            const cur = _.entries.ptr[i];
            let j: usize = i;
            while (j > 0) {
                const prev = _.entries.ptr[j - 1];
                if (compareTreeEntryNames(cur.filename, cur.mode.isTree(), prev.filename, prev.mode.isTree()) < 0) {
                    _.entries.ptr[j] = prev;
                    j -= 1;
                } else {
                    break;
                }
            }
            _.entries.ptr[j] = cur;
            i += 1;
        }
    }

    pub fn findEntry(filename: []const u8): TreeEntry? {
        let i: usize = 0;
        while (i < _.entries.len) {
            if (std.mem.eql(u8, _.entries.ptr[i].filename, filename)) {
                return _.entries.ptr[i];
            }
            i += 1;
        }
        return null;
    }

    /// Encode this tree in binary Git tree format (`<mode> <filename>\0<raw-oid>`).
    pub fn writeTo(out: *ObjList<u8>) {
        let i: usize = 0;
        while (i < _.entries.len) {
            const e = _.entries.ptr[i];
            out.pushSlice(e.mode.asBytes());
            out.push(' ');
            out.pushSlice(e.filename);
            out.push(0);
            out.pushSlice(e.oid.asBytes());
            i += 1;
        }
    }

    /// Compute the canonical Git `ObjectId` of this tree.
    pub fn objectId(hash_kind: HashKind): ObjectId {
        let buf = ObjList<u8>.new();
        defer buf.deinit();
        _.writeTo(&buf);
        return computeObjectId(hash_kind, ObjectKind.Tree, buf.asSlice());
    }
}
