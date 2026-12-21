// Index extension iterator, TREE cache, EOIE, IEOT, and sdir sparse extensions (crates.io/gix-index@0.59.0)
const std = @import("std");
import { findByteInBytes } from "cap:bin";
import {
    Kind as HashKind,
    ObjectId,
    Hasher,
    hasher,
    Ordering,
    compareBytes,
    SIZE_OF_SHA1_DIGEST,
} from "gix-hash";
import {
    HEADER_SIZE,
    IndexError,
    IndexErrorKind,
    fromBeU32,
    readBeU32,
    appendBeU32,
    splitAtByteExclusive,
    parseSignedI32,
    parseUnsignedUsize,
    parseOctalU32,
    appendDecimalI32,
    appendDecimalUsize,
    sliceEql,
    emptyMutBytes,
} from "./version.cp";

/// Minimum size of an index extension chunk: 4-byte signature + 4-byte big-endian length.
pub const EXTENSION_MIN_SIZE: usize = 8;

/// 4-byte ASCII extension signature (uppercase = optional, lowercase = mandatory).
pub type Signature = [4]u8;

/// Signature of the `TREE` cache extension.
pub const TREE_SIGNATURE: Signature = [ 'T', 'R', 'E', 'E' ];

/// Signature of the `EOIE` (End of Index Entry) extension.
pub const EOIE_SIGNATURE: Signature = [ 'E', 'O', 'I', 'E' ];

/// Signature of the `IEOT` (Index Entry Offset Table) extension.
pub const IEOT_SIGNATURE: Signature = [ 'I', 'E', 'O', 'T' ];

/// Signature of the `sdir` (Sparse Directory Entries) mandatory marker extension.
pub const SPARSE_SIGNATURE: Signature = [ 's', 'd', 'i', 'r' ];

/// Minimum payload size of `EOIE` (4-byte offset + shortest hash digest = 24 bytes).
pub const EOIE_MIN_SIZE: usize = @as(usize, 4) + SIZE_OF_SHA1_DIGEST;

/// Minimum total byte size of `EOIE` including its 8-byte extension header (32 bytes).
pub const EOIE_MIN_SIZE_WITH_HEADER: usize = EXTENSION_MIN_SIZE + EOIE_MIN_SIZE;

/// Check whether two 4-byte extension signatures are equal.
pub fn signatureEql(a: Signature, b: Signature): bool {
    return a[0] == b[0] && a[1] == b[1] && a[2] == b[2] && a[3] == b[3];
}

/// Return `true` if `sig` is a mandatory extension (first byte is ASCII lowercase `'a'..'z'`).
pub fn signatureIsMandatory(sig: Signature): bool {
    return sig[0] >= 'a' && sig[0] <= 'z';
}

/// Decoded extension header (`signature`, `size`, and remaining slice).
pub struct ExtensionHeader {
    pub signature: Signature,
    pub size: u32,
    pub rest: []const u8,
}

/// Decode an 8-byte extension header from `data`.
pub fn decodeExtensionHeader(data: []const u8): ExtensionHeader? {
    if (data.len < EXTENSION_MIN_SIZE) return null;
    const sig: Signature = [ data[0], data[1], data[2], data[3] ];
    const size = fromBeU32(data[4..8]);
    return ExtensionHeader{
        signature: sig,
        size: size,
        rest: data[8..],
    };
}

/// One yielded `(signature, payload)` chunk from `ExtensionIter`.
pub struct ExtensionIterItem {
    pub signature: Signature,
    pub data: []const u8,
}

/// Zero-copy iterator over index extension chunks.
/// Mirrors `gix_index::extension::Iter`.
pub struct ExtensionIter {
    pub data: []const u8,
    /// Total bytes consumed from the original slice so far.
    pub consumed: usize,

    /// Create a new iterator over a pre-truncated extension block (without trailing checksum).
    pub static fn new(data_truncated: []const u8): ExtensionIter {
        return ExtensionIter{
            data: data_truncated,
            consumed: 0,
        };
    }

    /// Create a new iterator from the start of extensions to the end of the file,
    /// stripping the trailing checksum of `object_hash`.
    pub static fn newWithoutChecksum(data_to_eof: []const u8, object_hash: HashKind): ExtensionIter? {
        const hash_len = object_hash.lenInBytes();
        if (data_to_eof.len < hash_len) return null;
        return ExtensionIter{
            data: data_to_eof[0..data_to_eof.len - hash_len],
            consumed: 0,
        };
    }

    /// Yield the next `(signature, payload)` chunk, or `null` when done or truncated.
    pub fn next(*_): ExtensionIterItem? {
        if (_.data.len < EXTENSION_MIN_SIZE) return null;
        const sig: Signature = [ _.data[0], _.data[1], _.data[2], _.data[3] ];
        const size: usize = @as(usize, fromBeU32(_.data[4..8]));
        const rest = _.data[8..];
        _.data = rest;
        _.consumed += EXTENSION_MIN_SIZE;

        if (rest.len < size) {
            _.data = rest[rest.len..];
            return null;
        }
        const payload = rest[0..size];
        _.data = rest[size..];
        _.consumed += size;
        return ExtensionIterItem{
            signature: sig,
            data: payload,
        };
    }
}

/// Callback type to look up raw Git tree object bytes by `ObjectId`.
pub type TreeLookupFn = fn (*anyopaque, ObjectId): ([]const u8)?;

/// One parsed entry from a raw Git tree object (`"<octal_mode> <name>\0<oid>"`).
pub struct RawTreeEntry {
    pub mode: u32,
    pub filename: []const u8,
    pub oid: ObjectId,
    pub rest: []const u8,
}

/// Parse the next entry from raw Git tree object bytes.
pub fn nextRawTreeEntry(data: []const u8, object_hash: HashKind): RawTreeEntry? {
    if (data.len == 0) return null;
    const sp = splitAtByteExclusive(data, ' ') ?? return null;
    const mode = parseOctalU32(sp.head) ?? return null;
    const nul = splitAtByteExclusive(sp.tail, 0) ?? return null;
    const hash_len = object_hash.lenInBytes();
    if (nul.tail.len < hash_len) return null;
    const entry_oid = ObjectId.tryFromBytes(nul.tail[0..hash_len]) ?? return null;
    return RawTreeEntry{ mode: mode, filename: nul.head, oid: entry_oid, rest: nul.tail[hash_len..] };
}

/// Cached Git tree hierarchy (`TREE` extension) mapping directory subtrees to object IDs.
/// Mirrors `gix_index::extension::Tree`.
pub struct Tree {
    /// Directory name (empty for the root tree). Owned heap slice.
    pub name: []u8,
    /// Associated tree object ID (only valid when `num_entries != null`).
    pub id: ObjectId,
    /// Total number of non-tree index entries in this subtree recursively, or `null` if invalidated.
    pub num_entries: u32?,
    /// Sorted child subtrees.
    pub children: std.ArrayList(Tree),

    /// Construct a new `Tree` node by copying `name_slice`.
    pub static fn new(
        alloc: std.mem.Allocator,
        name_slice: []const u8,
        id: ObjectId,
        num_entries: u32?,
    ): !Tree {
        const owned = try unsafe { alloc.dupe(u8, name_slice) };
        return Tree{
            name: owned,
            id: id,
            num_entries: num_entries,
            children: .empty,
        };
    }

    /// Recursively free all memory owned by this `Tree`.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.children.items.len) {
            _.children.items[i].deinit(alloc);
            i += 1;
        }
        _.children.deinit(alloc);
        if (_.name.len > 0) {
            unsafe { alloc.free(_.name); }
        }
        _.name = emptyMutBytes();
    }

    /// Deep-clone this `Tree` and all its descendants.
    pub fn clone(alloc: std.mem.Allocator): !Tree {
        let out = try Tree.new(alloc, _.name, _.id, _.num_entries);
        errdefer out.deinit(alloc);
        try out.children.ensureTotalCapacity(alloc, _.children.items.len);
        let i: usize = 0;
        while (i < _.children.items.len) {
            const child_clone = try _.children.items[i].clone(alloc);
            out.children.appendAssumeCapacity(child_clone);
            i += 1;
        }
        return out;
    }

    /// Invalidate cached tree entries along `path` (slash-separated repository-relative path).
    /// Mirrors `extension::Tree::invalidate_path`.
    pub fn invalidatePath(*_, alloc: std.mem.Allocator, path: []const u8) {
        _.num_entries = null;
        const slash_opt = findByteInBytes(path, '/', 0);
        const component = if (slash_opt != null) path[0..slash_opt.?] else path;
        const rest_opt: ([]const u8)? = if (slash_opt != null) path[slash_opt.? + 1..] else null;

        // Binary search in sorted children by name.
        let low: usize = 0;
        let high: usize = _.children.items.len;
        while (low < high) {
            const mid = low + (high - low) / 2;
            const ord = compareBytes(_.children.items[mid].name, component);
            if (ord == Ordering.Equal) {
                if (rest_opt != null) {
                    _.children.items[mid].invalidatePath(alloc, rest_opt.?);
                } else {
                    let removed = _.children.orderedRemove(mid);
                    removed.deinit(alloc);
                }
                return;
            } else if (ord == Ordering.Less) {
                low = mid + 1;
            } else {
                high = mid;
            }
        }
    }

    /// Decode a `TREE` extension payload into a `Tree`.
    pub static fn decode(
        alloc: std.mem.Allocator,
        data: []const u8,
        object_hash: HashKind,
        alloc_limit_bytes: usize?,
    ): Tree? {
        const res = decodeTreeRecursive(alloc, data, object_hash, alloc_limit_bytes) ?? return null;
        if (res.rest.len != 0) {
            let t = res.tree;
            t.deinit(alloc);
            return null;
        }
        return res.tree;
    }

    /// Serialize this `Tree` as a complete `TREE` extension (including 8-byte header) to `out`.
    pub fn writeTo(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
        try _.writeToInner(alloc, out, false);
    }

    /// Serialize this `Tree` to `out`, optionally invalidating all nodes (`num_entries = -1`, no hash).
    pub fn writeToInner(alloc: std.mem.Allocator, out: *std.ArrayList(u8), invalidate: bool): !void {
        let payload: std.ArrayList(u8) = .empty;
        defer payload.deinit(alloc);
        try writeTreeNodeRecursive(alloc, &payload, &_, invalidate);
        if (payload.items.len > std.math.maxInt(u32)) {
            return error.TreeExtensionTooLarge;
        }
        try out.appendSlice(alloc, &TREE_SIGNATURE);
        try appendBeU32(alloc, out, @as(u32, @intCast(payload.items.len)));
        try out.appendSlice(alloc, payload.items);
    }

    /// Verify the structural integrity of this `Tree` (empty root name, sorted unique child names,
    /// and subtree entry-count consistency).
    pub fn verify(): IndexError {
        if (_.name.len != 0) {
            return IndexError.fail(
                IndexErrorKind.TreeVerificationFailed,
                "The root tree was non-empty, even though it should be empty",
            );
        }
        const res = verifyTreeRecursive(_, null, null);
        if (res.err.isErr()) return res.err;
        if (_.num_entries != null && res.child_entries > _.num_entries.?) {
            return IndexError.fail(
                IndexErrorKind.TreeVerificationFailed,
                "Reachable child entry count exceeds root tree declared entry count",
            );
        }
        return IndexError.ok();
    }

    /// Verify this `Tree` both structurally and against an object store lookup callback.
    pub fn verifyWithLookup(ctx: *anyopaque, lookup: TreeLookupFn): IndexError {
        if (_.name.len != 0) {
            return IndexError.fail(
                IndexErrorKind.TreeVerificationFailed,
                "The root tree was non-empty, even though it should be empty",
            );
        }
        const res = verifyTreeRecursive(_, ctx, lookup);
        if (res.err.isErr()) return res.err;
        if (_.num_entries != null && res.child_entries > _.num_entries.?) {
            return IndexError.fail(
                IndexErrorKind.TreeVerificationFailed,
                "Reachable child entry count exceeds root tree declared entry count",
            );
        }
        return IndexError.ok();
    }

    /// Reject impossible cached entry counts exceeding `num_index_entries`.
    pub fn verifyEntriesCount(num_index_entries: usize): IndexError {
        if (_.num_entries != null && @as(usize, _.num_entries.?) > num_index_entries) {
            return IndexError.fail(
                IndexErrorKind.TreeVerificationFailed,
                "TREE entry declared more entries than the index contains",
            );
        }
        let i: usize = 0;
        while (i < _.children.items.len) {
            const err = _.children.items[i].verifyEntriesCount(num_index_entries);
            if (err.isErr()) return err;
            i += 1;
        }
        return IndexError.ok();
    }
}

struct DecodedTreeNode {
    tree: Tree,
    rest: []const u8,
}

fn decodeTreeRecursive(
    alloc: std.mem.Allocator,
    data_in: []const u8,
    object_hash: HashKind,
    alloc_limit_bytes: usize?,
): DecodedTreeNode? {
    const hash_len = object_hash.lenInBytes();
    const path_split = splitAtByteExclusive(data_in, 0) ?? return null;
    const count_split = splitAtByteExclusive(path_split.tail, ' ') ?? return null;
    const num_entries_i32 = parseSignedI32(count_split.head) ?? return null;
    const sub_split = splitAtByteExclusive(count_split.tail, '\n') ?? return null;
    const subtree_count = parseUnsignedUsize(sub_split.head) ?? return null;

    if (alloc_limit_bytes != null) {
        const mul = @mulWithOverflow(subtree_count, @sizeOf(Tree));
        if (mul[1] != 0 || mul[0] > alloc_limit_bytes.?) return null;
    }

    let id = ObjectId.nullId(object_hash);
    let data = sub_split.tail;
    let num_entries_opt: u32? = null;
    if (num_entries_i32 >= 0) {
        if (data.len < hash_len) return null;
        id = ObjectId.tryFromBytes(data[0..hash_len]) ?? return null;
        data = data[hash_len..];
        num_entries_opt = @as(u32, @intCast(num_entries_i32));
    }

    let node = Tree.new(alloc, path_split.head, id, num_entries_opt) catch return null;
    if (subtree_count > 0) {
        node.children.ensureTotalCapacity(alloc, subtree_count) catch {
            node.deinit(alloc);
            return null;
        };
    }

    let i: usize = 0;
    while (i < subtree_count) {
        const child_opt = decodeTreeRecursive(alloc, data, object_hash, alloc_limit_bytes);
        if (child_opt == null) {
            node.deinit(alloc);
            return null;
        }
        const child_res = child_opt.?;
        node.children.appendAssumeCapacity(child_res.tree);
        data = child_res.rest;
        i += 1;
    }

    // Sort children by name and reject duplicates (matches upstream `subtrees.sort_by` + `dedup_by`).
    sortTreeChildren(node.children.items);
    let j: usize = 1;
    while (j < node.children.items.len) {
        if (sliceEql(node.children.items[j - 1].name, node.children.items[j].name)) {
            node.deinit(alloc);
            return null;
        }
        j += 1;
    }

    return DecodedTreeNode{ tree: node, rest: data };
}

fn sortTreeChildren(items: []Tree) {
    if (items.len < 2) return;
    let i: usize = 1;
    while (i < items.len) {
        let j = i;
        while (j > 0 && compareBytes(items[j - 1].name, items[j].name) == Ordering.Greater) {
            const tmp = items[j - 1];
            items[j - 1] = items[j];
            items[j] = tmp;
            j -= 1;
        }
        i += 1;
    }
}

fn writeTreeNodeRecursive(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    tree: *const Tree,
    invalidate: bool,
): !void {
    try out.appendSlice(alloc, tree.name);
    try out.append(alloc, 0);
    if (!invalidate && tree.num_entries != null) {
        try appendDecimalUsize(alloc, out, @as(usize, tree.num_entries.?));
    } else {
        try appendDecimalI32(alloc, out, -1);
    }
    try out.append(alloc, ' ');
    try appendDecimalUsize(alloc, out, tree.children.items.len);
    try out.append(alloc, '\n');
    if (!invalidate && tree.num_entries != null) {
        try out.appendSlice(alloc, tree.id.asBytes());
    }
    let i: usize = 0;
    while (i < tree.children.items.len) {
        try writeTreeNodeRecursive(alloc, out, &tree.children.items[i], invalidate);
        i += 1;
    }
}

struct VerifyTreeOutcome {
    child_entries: u32,
    err: IndexError,
}

fn verifyTreeRecursive(parent: *const Tree, ctx: (*anyopaque)?, lookup: TreeLookupFn?): VerifyTreeOutcome {
    let total_entries: u32 = 0;
    let i: usize = 0;
    while (i < parent.children.items.len) {
        const child = parent.children.items[i];
        const add_val: u32 = child.num_entries ?? 0;
        const add_res = @addWithOverflow(total_entries, add_val);
        if (add_res[1] != 0) {
            return VerifyTreeOutcome{
                child_entries: 0,
                err: IndexError.fail(
                    IndexErrorKind.TreeVerificationFailed,
                    "The combined TREE entry count exceeds u32 maximum",
                ),
            };
        }
        total_entries = add_res[0];
        if (i > 0) {
            const prev = parent.children.items[i - 1];
            if (compareBytes(prev.name, child.name) != Ordering.Less) {
                return VerifyTreeOutcome{
                    child_entries: 0,
                    err: IndexError.fail(
                        IndexErrorKind.TreeVerificationFailed,
                        "Parent tree contained out-of-order or duplicate child trees",
                    ),
                };
            }
        }
        i += 1;
    }

    if (ctx != null && lookup != null && parent.num_entries != null) {
        const raw_opt = lookup.?(ctx.?, parent.id);
        if (raw_opt == null) {
            return VerifyTreeOutcome{
                child_entries: 0,
                err: IndexError.fail(IndexErrorKind.TreeVerificationFailed, "Tree node could not be found in store"),
            };
        }
        let cursor = raw_opt.?;
        let tree_sub_count: usize = 0;
        while (cursor.len > 0) {
            const ent_opt = nextRawTreeEntry(cursor, parent.id.kind());
            if (ent_opt == null) {
                return VerifyTreeOutcome{
                    child_entries: 0,
                    err: IndexError.fail(IndexErrorKind.TreeVerificationFailed, "Could not decode entry in tree object"),
                };
            }
            const ent = ent_opt.?;
            cursor = ent.rest;
            if (ent.mode != 0o040000) continue;
            let matched = false;
            let ci: usize = 0;
            while (ci < parent.children.items.len) {
                if (sliceEql(parent.children.items[ci].name, ent.filename)) {
                    matched = true;
                    break;
                }
                ci += 1;
            }
            if (!matched) {
                return VerifyTreeOutcome{
                    child_entries: 0,
                    err: IndexError.fail(IndexErrorKind.TreeVerificationFailed, "Tree object child missing from TREE cache"),
                };
            }
            tree_sub_count += 1;
        }
        if (tree_sub_count != parent.children.items.len) {
            return VerifyTreeOutcome{
                child_entries: 0,
                err: IndexError.fail(IndexErrorKind.TreeVerificationFailed, "TREE cache child count mismatch with tree object"),
            };
        }
    }

    let j: usize = 0;
    while (j < parent.children.items.len) {
        const child = &parent.children.items[j];
        const sub = verifyTreeRecursive(child, ctx, lookup);
        if (sub.err.isErr()) return sub;
        if (child.num_entries != null && sub.child_entries > child.num_entries.?) {
            return VerifyTreeOutcome{
                child_entries: 0,
                err: IndexError.fail(
                    IndexErrorKind.TreeVerificationFailed,
                    "Subtree reachable entries exceed declared num_entries",
                ),
            };
        }
        j += 1;
    }

    return VerifyTreeOutcome{
        child_entries: total_entries,
        err: IndexError.ok(),
    };
}

/// Table-of-contents entry `(signature, payload_size)` used when writing `EOIE`.
pub struct ExtTocEntry {
    pub signature: Signature,
    pub size: u32,
}

/// Decode the `EOIE` (End of Index Entry) extension at the end of a full index buffer `data`.
/// Returns the byte offset from the start of `data` to the first extension, or `null` if absent/invalid.
pub fn decodeEndOfIndexEntry(data: []const u8, object_hash: HashKind): usize? {
    const hash_len = object_hash.lenInBytes();
    const eoie_payload_size: usize = @as(usize, 4) + hash_len;
    const eoie_total_size: usize = EXTENSION_MIN_SIZE + eoie_payload_size;
    if (data.len < eoie_total_size + hash_len) return null;

    const start_of_eoie = data.len - eoie_total_size - hash_len;
    const ext_slice = data[start_of_eoie..data.len - hash_len];
    const hdr = decodeExtensionHeader(ext_slice) ?? return null;
    if (!signatureEql(hdr.signature, EOIE_SIGNATURE) || @as(usize, hdr.size) != eoie_payload_size) {
        return null;
    }
    if (hdr.rest.len != eoie_payload_size) return null;

    const offset: usize = @as(usize, fromBeU32(hdr.rest[0..4]));
    const checksum = ObjectId.tryFromBytes(hdr.rest[4..4 + hash_len]) ?? return null;
    if (offset < HEADER_SIZE || offset > start_of_eoie || checksum.kind() != object_hash) {
        return null;
    }

    let h = hasher(object_hash);
    let iter = ExtensionIter.new(data[offset..start_of_eoie]);
    let last_end_rel: usize = 0;
    let saw_any = false;
    while (item := iter.next()) {
        h.update(&item.signature);
        let len_buf: [4]u8 = @splat(0);
        const sz: u32 = @as(u32, @intCast(item.data.len));
        len_buf[0] = @as(u8, @intCast((sz >> 24) & 0xff));
        len_buf[1] = @as(u8, @intCast((sz >> 16) & 0xff));
        len_buf[2] = @as(u8, @intCast((sz >> 8) & 0xff));
        len_buf[3] = @as(u8, @intCast(sz & 0xff));
        h.update(&len_buf);
        last_end_rel = iter.consumed;
        saw_any = true;
    }
    const digest = h.tryFinalize();
    if (!digest.eql(checksum)) return null;
    if (!saw_any || (offset + last_end_rel) != start_of_eoie) return null;

    return offset;
}

/// Write the `EOIE` extension to `out`, hashing `prior_extensions` with `object_hash`.
pub fn writeEndOfIndexEntry(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    object_hash: HashKind,
    offset_to_extensions: u32,
    prior_extensions: []const ExtTocEntry,
): !void {
    try out.appendSlice(alloc, &EOIE_SIGNATURE);
    const ext_size: u32 = 4 + @as(u32, @intCast(object_hash.lenInBytes()));
    try appendBeU32(alloc, out, ext_size);
    try appendBeU32(alloc, out, offset_to_extensions);

    let h = hasher(object_hash);
    let i: usize = 0;
    while (i < prior_extensions.len) {
        const entry = prior_extensions[i];
        h.update(&entry.signature);
        let len_buf: [4]u8 = @splat(0);
        len_buf[0] = @as(u8, @intCast((entry.size >> 24) & 0xff));
        len_buf[1] = @as(u8, @intCast((entry.size >> 16) & 0xff));
        len_buf[2] = @as(u8, @intCast((entry.size >> 8) & 0xff));
        len_buf[3] = @as(u8, @intCast(entry.size & 0xff));
        h.update(&len_buf);
        i += 1;
    }
    const digest = h.tryFinalize();
    try out.appendSlice(alloc, digest.asSlice());
}

/// One chunk offset in the `IEOT` (Index Entry Offset Table) extension.
pub struct IndexEntryOffset {
    /// Byte offset from the start of the index file.
    pub from_beginning_of_file: u32,
    /// Number of entries in this chunk.
    pub num_entries: u32,
}

/// Decode an `IEOT` extension payload (version 1) into a list of `IndexEntryOffset` records.
pub fn decodeIndexEntryOffsetTable(alloc: std.mem.Allocator, data_in: []const u8): std.ArrayList(IndexEntryOffset)? {
    const ver_res = readBeU32(data_in) ?? return null;
    if (ver_res.value != 1) return null;
    let data = ver_res.rest;
    const entry_size: usize = 8;
    if (data.len == 0 || (data.len % entry_size) != 0) return null;
    const count = data.len / entry_size;

    let out: std.ArrayList(IndexEntryOffset) = .empty;
    out.ensureTotalCapacity(alloc, count) catch return null;
    let i: usize = 0;
    while (i < count) {
        const off_opt = readBeU32(data);
        if (off_opt == null) {
            out.deinit(alloc);
            return null;
        }
        const off_res = off_opt.?;
        const cnt_opt = readBeU32(off_res.rest);
        if (cnt_opt == null) {
            out.deinit(alloc);
            return null;
        }
        const cnt_res = cnt_opt.?;
        out.appendAssumeCapacity(IndexEntryOffset{
            from_beginning_of_file: off_res.value,
            num_entries: cnt_res.value,
        });
        data = cnt_res.rest;
        i += 1;
    }
    return out;
}

/// Find and decode an `IEOT` extension inside an extensions block (with trailing checksum).
pub fn findIndexEntryOffsetTable(
    alloc: std.mem.Allocator,
    extensions_data: []const u8,
    object_hash: HashKind,
): std.ArrayList(IndexEntryOffset)? {
    let iter = ExtensionIter.newWithoutChecksum(extensions_data, object_hash) ?? return null;
    while (item := iter.next()) {
        if (signatureEql(item.signature, IEOT_SIGNATURE)) {
            return decodeIndexEntryOffsetTable(alloc, item.data);
        }
    }
    return null;
}

/// Encode an `IEOT` extension (with 8-byte header) into `out`.
pub fn writeIndexEntryOffsetTable(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(u8),
    offsets: []const IndexEntryOffset,
): !void {
    const payload_len: u32 = 4 + @as(u32, @intCast(offsets.len * 8));
    try out.appendSlice(alloc, &IEOT_SIGNATURE);
    try appendBeU32(alloc, out, payload_len);
    try appendBeU32(alloc, out, 1);
    let i: usize = 0;
    while (i < offsets.len) {
        try appendBeU32(alloc, out, offsets[i].from_beginning_of_file);
        try appendBeU32(alloc, out, offsets[i].num_entries);
        i += 1;
    }
}

/// Serialize the `sdir` (sparse index marker) extension to `out`.
pub fn writeSparseExtension(alloc: std.mem.Allocator, out: *std.ArrayList(u8)): !void {
    try out.appendSlice(alloc, &SPARSE_SIGNATURE);
    try appendBeU32(alloc, out, 0);
}
