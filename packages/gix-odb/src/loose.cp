// Loose Git object database: sharded xx/yyyy... storage, zlib compression, header codec, iteration, prefix lookup, and verification (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { exists as fsExists, isDirectory as fsIsDirectory, readFileSync as fsReadFileSync, writeFileSync as fsWriteFileSync, rename as fsRename, remove as fsRemove } from "cap:fs";
import { compressZlib, decompressZlib } from "cap:deflate";
import {
    HashKind,
    ObjectId,
    Prefix,
    Ordering,
    ObjectKind,
    LooseHeaderBuf,
    DecodedLooseHeader,
    encodeLooseHeader,
    decodeLooseHeader,
    computeObjectId,
    LOOSE_HEADER_MAX_SIZE,
    OdbList,
    OdbError,
    OdbErrorKind,
    CompressionLevel,
    SharedPermissions,
    LooseOptions,
    Header,
    Data,
    FindResult,
    HeaderResult,
    WriteResult,
    LooseIntegrityStats,
    dupBytes,
    freeBytes,
    freeStringList,
    mkdirRecursive,
    listDirEntries,
} from "./types.cp";

/// Default upper bound for decompressed loose object payload when `alloc_limit_bytes` is unset (64 MiB).
pub const DEFAULT_LOOSE_DECOMPRESS_LIMIT: usize = 64 * 1024 * 1024;

/// Format the sharded path `<root>/<hex[0..2]>/<hex[2..]>` for `id`
/// (mirrors `gix_odb::loose::hash_path`).
pub fn hashPath(id: ObjectId, root: []const u8): []u8 {
    let hex_buf: [64]u8 = @splat(0);
    const hex = id.hexToBuf(hex_buf[0..64]);
    let out = OdbList<u8>.withCapacity(root.len + 2 + hex.len + 2);
    out.pushSlice(root);
    if (root.len > 0 && root[root.len - 1] != '/') {
        out.push('/');
    }
    out.pushSlice(hex[0..2]);
    out.push('/');
    out.pushSlice(hex[2..hex.len]);
    const res = dupBytes(out.asSlice());
    out.deinit();
    return res;
}

/// Format the 2-hex-char fanout directory `<root>/<hex[0..2]>` for a prefix or OID.
pub fn fanoutDirPath(root: []const u8, fanout_hex: []const u8): []u8 {
    let out = OdbList<u8>.withCapacity(root.len + 4);
    out.pushSlice(root);
    if (root.len > 0 && root[root.len - 1] != '/') {
        out.push('/');
    }
    if (fanout_hex.len >= 2) {
        out.pushSlice(fanout_hex[0..2]);
    } else {
        out.pushSlice(fanout_hex);
    }
    const res = dupBytes(out.asSlice());
    out.deinit();
    return res;
}

/// Returns true if `name` is a 2-character lowercase hexadecimal fanout directory name.
pub fn isFanoutDirName(name: []const u8): bool {
    if (name.len != 2) return false;
    return isLowerHex(name[0]) && isLowerHex(name[1]);
}

/// Returns true if `ch` is a lowercase hexadecimal ASCII digit (`0-9`, `a-f`).
fn isLowerHex(ch: u8): bool {
    return (ch >= '0' && ch <= '9') || (ch >= 'a' && ch <= 'f');
}

/// Encode a Git loose object header (`"<kind> <size>\0"`).
pub fn encodeLooseObjectHeader(kind: ObjectKind, size: u64): LooseHeaderBuf {
    return encodeLooseHeader(kind, size);
}

/// Decode a Git loose object header from raw decompressed bytes.
pub fn decodeLooseObjectHeader(raw: []const u8): DecodedLooseHeader {
    return decodeLooseHeader(raw);
}

/// Compress a raw Git loose object (header + body) into RFC 1950 zlib bytes via `cap:deflate`.
pub fn compressLooseBytes(raw: []const u8, level: CompressionLevel): ([]u8)? {
    * = level;
    const compressed = compressZlib(std.heap.page_allocator, raw) catch return null;
    return compressed;
}

/// Decompress RFC 1950 zlib bytes into raw Git loose object bytes (header + body) via `cap:deflate`.
pub fn decompressLooseBytes(compressed: []const u8, max_bytes: usize): ([]u8)? {
    const decompressed = decompressZlib(std.heap.page_allocator, compressed) catch return null;
    if (decompressed.len > max_bytes) {
        freeBytes(decompressed);
        return null;
    }
    return decompressed;
}

/// Outcome of a prefix lookup inside a loose object store.
pub enum LoosePrefixStatus {
    NotFound,
    Unique,
    Ambiguous,
    Error,
}

/// Structured result of `LooseStore::lookupPrefix`.
pub struct LoosePrefixOutcome {
    pub status: LoosePrefixStatus,
    pub id: ObjectId,
    pub err: OdbError,

    pub static fn notFound(): LoosePrefixOutcome {
        return LoosePrefixOutcome{
            status: LoosePrefixStatus.NotFound,
            id: ObjectId.nullSha1(),
            err: OdbError.ok(),
        };
    }

    pub static fn unique(id: ObjectId): LoosePrefixOutcome {
        return LoosePrefixOutcome{
            status: LoosePrefixStatus.Unique,
            id: id,
            err: OdbError.ok(),
        };
    }

    pub static fn ambiguous(): LoosePrefixOutcome {
        return LoosePrefixOutcome{
            status: LoosePrefixStatus.Ambiguous,
            id: ObjectId.nullSha1(),
            err: OdbError.ok(),
        };
    }

    pub static fn failure(err: OdbError): LoosePrefixOutcome {
        return LoosePrefixOutcome{
            status: LoosePrefixStatus.Error,
            id: ObjectId.nullSha1(),
            err: err,
        };
    }
}

/// Iterator over all loose `ObjectId`s in a `LooseStore`
/// (mirrors `gix_odb::loose::Iter`).
pub struct LooseIter {
    pub ids: OdbList<ObjectId>,
    pub pos: usize,

    pub static fn empty(): LooseIter {
        return LooseIter{
            ids: OdbList<ObjectId>.new(),
            pos: 0,
        };
    }

    pub fn deinit(*_) {
        _.ids.deinit();
        _.pos = 0;
    }

    pub fn next(*_): ObjectId? {
        if (_.pos >= _.ids.len) {
            return null;
        }
        const item = _.ids.ptr[_.pos];
        _.pos += 1;
        return item;
    }

    pub fn count(): usize {
        return _.ids.len;
    }

    pub fn remaining(): usize {
        if (_.pos >= _.ids.len) return 0;
        return _.ids.len - _.pos;
    }

    pub fn reset(*_) {
        _.pos = 0;
    }
}

/// Result of `LooseStore::verifyIntegrity()`.
pub struct LooseVerifyResult {
    pub ok: bool,
    pub stats: LooseIntegrityStats,
    pub err: OdbError,

    pub static fn success(path: []const u8, num_objects: usize): LooseVerifyResult {
        return LooseVerifyResult{
            ok: true,
            stats: LooseIntegrityStats.new(path, num_objects),
            err: OdbError.ok(),
        };
    }

    pub static fn failure(err: OdbError): LooseVerifyResult {
        return LooseVerifyResult{
            ok: false,
            stats: LooseIntegrityStats.new("", 0),
            err: err,
        };
    }
}

/// Append `oid` to `candidates` only if it is not already present.
fn pushUniqueCandidate(candidates: *OdbList<ObjectId>, oid: ObjectId) {
    let i: usize = 0;
    while (i < candidates.len) {
        if (candidates.ptr[i].eql(oid)) {
            return;
        }
        i += 1;
    }
    candidates.push(oid);
}

/// A database for reading and writing Git loose objects on disk, one zlib-compressed file per object
/// (mirrors `gix_odb::loose::Store`).
pub struct LooseStore {
    /// Root `objects` directory containing 256 two-hex-char fanout subdirectories.
    pub path: []u8,
    /// Hash algorithm used for iteration and writing new objects.
    pub object_hash: HashKind,
    /// Optional maximum decompressed object size permitted in memory.
    pub alloc_limit_bytes: usize?,
    /// Zlib compression level used when writing loose objects.
    pub compression: CompressionLevel,
    /// Shared repository permission mode for newly created directories and object files.
    pub shared_repository_permissions: SharedPermissions,
    /// Monotonic counter for unique temporary file naming during atomic writes.
    pub tmp_seq: u64,

    /// Initialize a loose object store at `objects_directory` with default options.
    pub static fn at(objects_directory: []const u8, object_hash: HashKind): LooseStore {
        return LooseStore.atOpts(objects_directory, object_hash, LooseOptions.defaultOptions());
    }

    /// Initialize a loose object store at `objects_directory` with explicit options.
    pub static fn atOpts(objects_directory: []const u8, object_hash: HashKind, options: LooseOptions): LooseStore {
        return LooseStore{
            path: dupBytes(objects_directory),
            object_hash: object_hash,
            alloc_limit_bytes: options.alloc_limit_bytes,
            compression: options.compression,
            shared_repository_permissions: options.shared_repository_permissions,
            tmp_seq: 0,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.path);
        _.path = dupBytes("");
    }

    pub fn clone(): LooseStore {
        return LooseStore{
            path: dupBytes(_.path),
            object_hash: _.object_hash,
            alloc_limit_bytes: _.alloc_limit_bytes,
            compression: _.compression,
            shared_repository_permissions: _.shared_repository_permissions,
            tmp_seq: _.tmp_seq,
        };
    }

    /// Return the path to the root `objects` directory.
    pub fn getPath(): []const u8 {
        return _.path;
    }

    /// Return the configured hash kind.
    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    /// Compute the sharded file path for `id` (caller owns returned slice via `freeBytes`).
    pub fn objectPath(id: ObjectId): []u8 {
        return hashPath(id, _.path);
    }

    /// Return true if a loose object file with `id` exists on disk.
    pub fn contains(id: ObjectId): bool {
        const obj_path = hashPath(id, _.path);
        const present = fsExists(obj_path) && !fsIsDirectory(obj_path);
        freeBytes(obj_path);
        return present;
    }

    /// Validate `size` against configured `alloc_limit_bytes`.
    pub fn ensureInAllocLimit(size: u64): OdbError {
        if (limit := _.alloc_limit_bytes) {
            if (size > @as(u64, limit)) {
                return OdbError.allocationLimit(size, limit);
            }
        }
        return OdbError.ok();
    }

    /// Read raw compressed bytes of a loose object file; returns `null` if file does not exist.
    fn readLooseFileBytes(obj_path: []const u8, err_out: *OdbError): ([]u8)? {
        if (!fsExists(obj_path) || fsIsDirectory(obj_path)) {
            return null;
        }
        const raw = fsReadFileSync(obj_path);
        if (raw.len == 0) {
            err_out.* = OdbError.fail(OdbErrorKind.CorruptObject, "Empty loose object file");
            return null;
        }
        return dupBytes(raw);
    }

    /// Read only the header (`kind` and decompressed `size`) of loose object `id`.
    pub fn tryHeader(id: ObjectId): HeaderResult {
        const obj_path = hashPath(id, _.path);
        let io_err = OdbError.ok();
        const compressed_opt = _.readLooseFileBytes(obj_path, &io_err);
        freeBytes(obj_path);

        if (io_err.isErr()) {
            return HeaderResult.failure(io_err);
        }
        if (compressed := compressed_opt) {
            let max_inflate: usize = DEFAULT_LOOSE_DECOMPRESS_LIMIT;
            if (lim := _.alloc_limit_bytes) {
                max_inflate = lim + LOOSE_HEADER_MAX_SIZE;
            }
            const inflated_opt = decompressLooseBytes(compressed, max_inflate);
            freeBytes(compressed);
            if (inflated := inflated_opt) {
                const decoded_hdr = decodeLooseObjectHeader(inflated);
                freeBytes(inflated);
                if (!decoded_hdr.ok) {
                    return HeaderResult.failure(
                        OdbError.fail(OdbErrorKind.CorruptHeader, "Could not decode loose object header"),
                    );
                }
                return HeaderResult.hit(Header.fromLoose(decoded_hdr.kind, decoded_hdr.size));
            }
            return HeaderResult.failure(
                OdbError.fail(OdbErrorKind.CorruptZlib, "Could not inflate loose object header"),
            );
        }
        return HeaderResult.miss();
    }

    /// Like `tryHeader`, but returns a `NotFound` error when the object is missing.
    pub fn header(id: ObjectId): HeaderResult {
        const res = _.tryHeader(id);
        if (!res.ok) return res;
        if (!res.found) {
            return HeaderResult.failure(
                OdbError.fail(OdbErrorKind.NotFound, "Loose object not found"),
            );
        }
        return res;
    }

    /// Find loose object `id` and write its decompressed payload into `out_buf`.
    /// Returns `FindResult.miss()` if the object does not exist.
    pub fn tryFind(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        const obj_path = hashPath(id, _.path);
        let io_err = OdbError.ok();
        const compressed_opt = _.readLooseFileBytes(obj_path, &io_err);
        freeBytes(obj_path);

        if (io_err.isErr()) {
            return FindResult.failure(io_err);
        }
        if (compressed := compressed_opt) {
            let max_inflate: usize = DEFAULT_LOOSE_DECOMPRESS_LIMIT;
            if (lim := _.alloc_limit_bytes) {
                max_inflate = lim + LOOSE_HEADER_MAX_SIZE;
            }
            const inflated_opt = decompressLooseBytes(compressed, max_inflate);
            freeBytes(compressed);
            if (inflated := inflated_opt) {
                const decoded_hdr = decodeLooseObjectHeader(inflated);
                if (!decoded_hdr.ok) {
                    freeBytes(inflated);
                    return FindResult.failure(
                        OdbError.fail(OdbErrorKind.CorruptHeader, "Could not decode loose object header"),
                    );
                }
                const lim_err = _.ensureInAllocLimit(decoded_hdr.size);
                if (lim_err.isErr()) {
                    freeBytes(inflated);
                    return FindResult.failure(lim_err);
                }
                if (inflated.len < decoded_hdr.header_len) {
                    freeBytes(inflated);
                    return FindResult.failure(
                        OdbError.sizeMismatch(@as(u64, inflated.len), @as(u64, decoded_hdr.header_len)),
                    );
                }
                const body_len = inflated.len - decoded_hdr.header_len;
                if (@as(u64, body_len) != decoded_hdr.size) {
                    freeBytes(inflated);
                    return FindResult.failure(
                        OdbError.sizeMismatch(@as(u64, body_len), decoded_hdr.size),
                    );
                }
                out_buf.clear();
                out_buf.pushSlice(inflated[decoded_hdr.header_len..inflated.len]);
                freeBytes(inflated);
                return FindResult.hit(Data.new(decoded_hdr.kind, id.kind(), out_buf.asSlice()), null);
            }
            return FindResult.failure(
                OdbError.fail(OdbErrorKind.CorruptZlib, "Could not inflate loose object"),
            );
        }
        return FindResult.miss();
    }

    /// Alias for `tryFind` returning `NotFound` error if missing.
    pub fn find(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        const res = _.tryFind(id, out_buf);
        if (!res.ok) return res;
        if (!res.found) {
            return FindResult.failure(
                OdbError.fail(OdbErrorKind.NotFound, "Loose object not found"),
            );
        }
        return res;
    }

    /// Alias matching upstream `locate(...)` terminology.
    pub fn locate(id: ObjectId, out_buf: *OdbList<u8>): FindResult {
        return _.tryFind(id, out_buf);
    }

    /// Write an object buffer (`kind` + `payload`) to the loose object store, computing its OID.
    pub fn writeBuf(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        const id = computeObjectId(_.object_hash, kind, payload);
        return _.writeBufWithKnownId(kind, payload, id);
    }

    /// Alias for `writeBuf`.
    pub fn write(*_, kind: ObjectKind, payload: []const u8): WriteResult {
        return _.writeBuf(kind, payload);
    }

    /// Write an object buffer whose `ObjectId` has already been computed.
    /// Uses atomic write-to-temp-file + rename into `<objects>/<xx>/<yyyy...>`.
    pub fn writeBufWithKnownId(*_, kind: ObjectKind, payload: []const u8, id: ObjectId): WriteResult {
        const hdr = encodeLooseObjectHeader(kind, @as(u64, payload.len));
        const hdr_slice = hdr.asSlice();

        let raw = OdbList<u8>.withCapacity(hdr_slice.len + payload.len);
        raw.pushSlice(hdr_slice);
        raw.pushSlice(payload);

        const compressed_opt = compressLooseBytes(raw.asSlice(), _.compression);
        raw.deinit();

        const compressed = compressed_opt ?? {
            return WriteResult.failure(
                OdbError.fail(OdbErrorKind.CorruptZlib, "Could not compress loose object"),
            );
        };

        // Ensure root objects directory and 2-hex-char fanout subdirectory exist.
        mkdirRecursive(_.path);

        let hex_buf: [64]u8 = @splat(0);
        const hex = id.hexToBuf(hex_buf[0..64]);
        const fanout_dir = fanoutDirPath(_.path, hex[0..2]);
        mkdirRecursive(fanout_dir);
        freeBytes(fanout_dir);

        // Write to a temporary file inside the objects directory, then atomically rename.
        _.tmp_seq += 1;
        let tmp_name_buf: [64]u8 = @splat(0);
        const tmp_name = std.fmt.bufPrint(tmp_name_buf[0..64], ".tmp_obj_{d}_{s}", .{ _.tmp_seq, hex[0..8] }) catch ".tmp_obj";
        let tmp_path_list = OdbList<u8>.withCapacity(_.path.len + tmp_name.len + 2);
        tmp_path_list.pushSlice(_.path);
        if (_.path.len > 0 && _.path[_.path.len - 1] != '/') {
            tmp_path_list.push('/');
        }
        tmp_path_list.pushSlice(tmp_name);
        const tmp_path = dupBytes(tmp_path_list.asSlice());
        tmp_path_list.deinit();

        fsWriteFileSync(tmp_path, compressed);
        freeBytes(compressed);

        const dest_path = hashPath(id, _.path);
        fsRename(tmp_path, dest_path);
        if (!fsExists(dest_path)) {
            if (fsExists(tmp_path)) fsRemove(tmp_path);
            freeBytes(tmp_path);
            freeBytes(dest_path);
            return WriteResult.failure(
                OdbError.fail(OdbErrorKind.Io, "Could not persist loose object"),
            );
        }
        freeBytes(tmp_path);
        freeBytes(dest_path);
        return WriteResult.success(id);
    }

    /// Write a stream-sized buffer, verifying `size == payload.len`.
    pub fn writeStream(*_, kind: ObjectKind, size: u64, payload: []const u8): WriteResult {
        if (@as(u64, payload.len) != size) {
            return WriteResult.failure(OdbError.sizeMismatch(@as(u64, payload.len), size));
        }
        return _.writeBuf(kind, payload);
    }

    /// Iterate all valid loose object IDs in the sharded `<root>/<xx>/<yyyy...>` layout.
    pub fn iter(): LooseIter {
        let result = LooseIter.empty();
        const expected_hex_len = _.object_hash.lenInHex();
        const rest_hex_len = expected_hex_len - 2;

        const root_entries_opt = listDirEntries(_.path);
        if (root_val := root_entries_opt) {
            let root_entries = root_val;
            let ri: usize = 0;
            while (ri < root_entries.len) {
                const fanout_name = root_entries.ptr[ri];
                if (isFanoutDirName(fanout_name)) {
                    const sub_path = fanoutDirPath(_.path, fanout_name);
                    if (sub_val := listDirEntries(sub_path)) {
                        let sub_entries = sub_val;
                        let si: usize = 0;
                        while (si < sub_entries.len) {
                            const sub_name = sub_entries.ptr[si];
                            if (sub_name.len == rest_hex_len) {
                                let full_hex: [64]u8 = @splat(0);
                                full_hex[0] = fanout_name[0];
                                full_hex[1] = fanout_name[1];
                                let k: usize = 0;
                                while (k < rest_hex_len) {
                                    full_hex[2 + k] = sub_name[k];
                                    k += 1;
                                }
                                const decoded = ObjectId.fromHex(full_hex[0..expected_hex_len]);
                                if (decoded.ok) {
                                    result.ids.push(decoded.value);
                                }
                            }
                            si += 1;
                        }
                        freeStringList(&sub_entries);
                    }
                    freeBytes(sub_path);
                }
                ri += 1;
            }
            freeStringList(&root_entries);
        }
        return result;
    }

    /// Look up objects matching `prefix` by scanning only the single 2-hex-char fanout directory
    /// (mirrors `gix_odb::loose::Store::lookup_prefix`).
    pub fn lookupPrefix(prefix: Prefix, candidates: (*OdbList<ObjectId>)?): LoosePrefixOutcome {
        const expected_hex_len = _.object_hash.lenInHex();
        if (prefix.hexLen() > expected_hex_len || prefix.hexLen() < 2) {
            return LoosePrefixOutcome.notFound();
        }
        let phex_buf: [64]u8 = @splat(0);
        const phex = prefix.hexToBuf(phex_buf[0..64]);
        const fanout_path = fanoutDirPath(_.path, phex[0..2]);

        const sub_entries_opt = listDirEntries(fanout_path);
        freeBytes(fanout_path);
        if (sub_entries_opt == null) {
            return LoosePrefixOutcome.notFound();
        }
        let sub_entries = sub_entries_opt.?;

        const rest_hex_len = expected_hex_len - 2;
        let candidate: ObjectId? = null;
        let si: usize = 0;
        while (si < sub_entries.len) {
            const name = sub_entries.ptr[si];
            si += 1;
            if (name.len != rest_hex_len) continue;

            let full_hex: [64]u8 = @splat(0);
            full_hex[0] = phex[0];
            full_hex[1] = phex[1];
            let k: usize = 0;
            while (k < rest_hex_len) {
                full_hex[2 + k] = name[k];
                k += 1;
            }
            const decoded = ObjectId.fromHex(full_hex[0..expected_hex_len]);
            if (!decoded.ok) continue;

            if (prefix.cmpObjectId(decoded.value) == Ordering.Equal) {
                if (cands := candidates) {
                    pushUniqueCandidate(cands, decoded.value);
                } else {
                    if (candidate != null) {
                        freeStringList(&sub_entries);
                        return LoosePrefixOutcome.ambiguous();
                    }
                    candidate = decoded.value;
                }
            }
        }
        freeStringList(&sub_entries);

        if (cands := candidates) {
            if (cands.len == 0) return LoosePrefixOutcome.notFound();
            if (cands.len == 1) return LoosePrefixOutcome.unique(cands.ptr[0]);
            return LoosePrefixOutcome.ambiguous();
        }
        if (oid := candidate) {
            return LoosePrefixOutcome.unique(oid);
        }
        return LoosePrefixOutcome.notFound();
    }

    /// Verify the integrity of every loose object in this store by reading, inflating,
    /// and re-hashing each object and comparing against its sharded filename OID
    /// (mirrors `gix_odb::loose::Store::verify_integrity`).
    pub fn verifyIntegrity(): LooseVerifyResult {
        let it = _.iter();
        let buf = OdbList<u8>.new();
        let num_objects: usize = 0;

        while (id := it.next()) {
            const found = _.tryFind(id, &buf);
            if (!found.ok) {
                it.deinit();
                buf.deinit();
                return LooseVerifyResult.failure(found.err);
            }
            if (!found.found) {
                it.deinit();
                buf.deinit();
                return LooseVerifyResult.failure(
                    OdbError.retryableErr("Objects were deleted during iteration - try again"),
                );
            }
            const actual_id = computeObjectId(_.object_hash, found.data.kind, found.data.data);
            if (!actual_id.eql(id)) {
                it.deinit();
                buf.deinit();
                return LooseVerifyResult.failure(
                    OdbError.fail(OdbErrorKind.HashMismatch, "Loose object hash does not match its filename OID"),
                );
            }
            num_objects += 1;
        }

        it.deinit();
        buf.deinit();
        return LooseVerifyResult.success(_.path, num_objects);
    }
}
