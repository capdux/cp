// Pack data file (.pack) representation, entry/header decoding, delta chain resolution, and checksum verification (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId } from "gix-hash";
import { ObjectKind } from "gix-object";
import {
    Offset,
    PackId,
    EntryRange,
    PackVersion,
    PackList,
    PackError,
    PackErrorKind,
    InterruptFlag,
    ProgressCounter,
    ChecksumVerifyResult,
    DEFAULT_MAX_DELTA_DEPTH,
    dupBytes,
    freeBytes,
    readAllFileBytes,
    verifyChecksumOnDiskOrMem,
} from "./types.cp";
import {
    PACK_HEADER_SIZE,
    EntryHeader,
    EntryHeaderKind,
    PackEntry,
    decodePackHeader,
    decodePackEntryFromBytes,
    decodeDeltaHeader,
    applyDelta,
    inflateZlibPrefix,
    computeCrc32,
} from "./data_entry.cp";
import {
    DecodeCache,
    DeltaTree,
} from "./cache.cp";

/// Outcome of resolving a `RefDelta` base OID (`gix_pack::data::file::decode::entry::ResolvedBase`).
pub enum ResolvedBaseKind {
    NotFound,
    InPackOffset,
    OutOfPackData,
}

/// Resolved base for a `RefDelta` entry: either an offset in the current pack or decoded bytes from another pack/loose store.
pub struct ResolvedBase {
    pub kind: ResolvedBaseKind,
    pub pack_offset: Offset,
    pub obj_kind: ObjectKind,
    pub data: []u8,

    pub static fn notFound(): ResolvedBase {
        return ResolvedBase{
            kind: ResolvedBaseKind.NotFound,
            pack_offset: 0,
            obj_kind: ObjectKind.Blob,
            data: dupBytes(""),
        };
    }

    pub static fn inPack(offset: Offset): ResolvedBase {
        return ResolvedBase{
            kind: ResolvedBaseKind.InPackOffset,
            pack_offset: offset,
            obj_kind: ObjectKind.Blob,
            data: dupBytes(""),
        };
    }

    pub static fn outOfPack(obj_kind: ObjectKind, data: []const u8): ResolvedBase {
        return ResolvedBase{
            kind: ResolvedBaseKind.OutOfPackData,
            pack_offset: 0,
            obj_kind: obj_kind,
            data: dupBytes(data),
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Optional external base map for resolving `REF_DELTA` entries in thin packs or self-contained packs.
pub struct RefBaseMap {
    pub in_pack_oids: PackList<ObjectId>,
    pub in_pack_offsets: PackList<Offset>,
    pub ext_oids: PackList<ObjectId>,
    pub ext_kinds: PackList<ObjectKind>,
    pub ext_data: PackList<[]u8>,

    pub static fn init(): RefBaseMap {
        return RefBaseMap{
            in_pack_oids: PackList<ObjectId>.init(),
            in_pack_offsets: PackList<Offset>.init(),
            ext_oids: PackList<ObjectId>.init(),
            ext_kinds: PackList<ObjectKind>.init(),
            ext_data: PackList<[]u8>.init(),
        };
    }

    pub fn deinit(*_) {
        _.in_pack_oids.deinit();
        _.in_pack_offsets.deinit();
        _.ext_oids.deinit();
        _.ext_kinds.deinit();
        let i: usize = 0;
        while (i < _.ext_data.len()) {
            if (d := _.ext_data.get(i)) {
                freeBytes(d);
            }
            i += 1;
        }
        _.ext_data.deinit();
    }

    pub fn addInPack(*_, oid: ObjectId, offset: Offset) {
        _.in_pack_oids.push(oid);
        _.in_pack_offsets.push(offset);
    }

    pub fn addExternal(*_, oid: ObjectId, kind: ObjectKind, data: []const u8) {
        _.ext_oids.push(oid);
        _.ext_kinds.push(kind);
        _.ext_data.push(dupBytes(data));
    }

    pub fn resolve(oid: ObjectId): ResolvedBase {
        let i: usize = 0;
        while (i < _.in_pack_oids.len()) {
            if (_.in_pack_oids.items.items[i].eql(oid)) {
                return ResolvedBase.inPack(_.in_pack_offsets.items.items[i]);
            }
            i += 1;
        }
        i = 0;
        while (i < _.ext_oids.len()) {
            if (_.ext_oids.items.items[i].eql(oid)) {
                return ResolvedBase.outOfPack(_.ext_kinds.items.items[i], _.ext_data.items.items[i]);
            }
            i += 1;
        }
        return ResolvedBase.notFound();
    }
}

/// Outcome of decoding a full object from a `DataFile` (`gix_pack::data::decode::entry::Outcome`).
pub struct DecodeEntryOutcome {
    pub ok: bool,
    pub kind: ObjectKind,
    pub num_deltas: u32,
    pub decompressed_size: u64,
    pub compressed_size: usize,
    pub object_size: u64,
    pub err: PackError,

    pub static fn success(
        kind: ObjectKind,
        num_deltas: u32,
        decompressed_size: u64,
        compressed_size: usize,
        object_size: u64,
    ): DecodeEntryOutcome {
        return DecodeEntryOutcome{
            ok: true,
            kind: kind,
            num_deltas: num_deltas,
            decompressed_size: decompressed_size,
            compressed_size: compressed_size,
            object_size: object_size,
            err: PackError.ok(),
        };
    }

    pub static fn failure(err: PackError): DecodeEntryOutcome {
        return DecodeEntryOutcome{
            ok: false,
            kind: ObjectKind.Blob,
            num_deltas: 0,
            decompressed_size: 0,
            compressed_size: 0,
            object_size: 0,
            err: err,
        };
    }
}

/// Outcome of decoding only the header (kind + final object size + chain length) of a pack entry
/// (`gix_pack::data::decode::header::Outcome`).
pub struct DecodeHeaderOutcome {
    pub ok: bool,
    pub kind: ObjectKind,
    pub object_size: u64,
    pub num_deltas: u32,
    pub err: PackError,

    pub static fn success(kind: ObjectKind, object_size: u64, num_deltas: u32): DecodeHeaderOutcome {
        return DecodeHeaderOutcome{
            ok: true,
            kind: kind,
            object_size: object_size,
            num_deltas: num_deltas,
            err: PackError.ok(),
        };
    }

    pub static fn failure(err: PackError): DecodeHeaderOutcome {
        return DecodeHeaderOutcome{
            ok: false,
            kind: ObjectKind.Blob,
            object_size: 0,
            num_deltas: 0,
            err: err,
        };
    }
}

/// Internal delta chain frame captured while walking backwards from a target entry to its base.
struct DeltaChainLink {
    pack_offset: Offset,
    delta_bytes: []u8,
    compressed_size: usize,
    decompressed_size: u64,

    fn deinit(*_) {
        freeBytes(_.delta_bytes);
        _.delta_bytes = dupBytes("");
    }
}

/// Result of opening a `DataFile` from disk or memory.
pub struct OpenDataFileResult {
    pub ok: bool,
    pub file: DataFile,
    pub err: PackError,

    pub static fn success(f: DataFile): OpenDataFileResult {
        return OpenDataFileResult{ ok: true, file: f, err: PackError.ok() };
    }

    pub static fn failure(err: PackError): OpenDataFileResult {
        return OpenDataFileResult{
            ok: false,
            file: DataFile.empty(),
            err: err,
        };
    }
}

/// Result of decompressing a single pack entry.
pub struct DecompressEntryResult {
    pub ok: bool,
    pub compressed_size: usize,
    pub err: PackError,
}

/// Result of building a `DeltaTree` from sorted pack offsets.
pub struct BuildDeltaTreeResult {
    pub ok: bool,
    pub tree: DeltaTree,
    pub err: PackError,
}

/// A Git pack data file (`.pack`) loaded into memory (`gix_pack::data::File`).
pub struct DataFile {
    data: []u8,
    path: []u8,
    pub id: PackId,
    version: PackVersion,
    num_objects: u32,
    object_hash: HashKind,
    pub alloc_limit_bytes: usize?,

    pub static fn empty(): DataFile {
        return DataFile{
            data: dupBytes(""),
            path: dupBytes(""),
            id: 0,
            version: PackVersion.V2,
            num_objects: 0,
            object_hash: HashKind.Sha1,
            alloc_limit_bytes: null,
        };
    }

    /// Open a pack data file from disk at `path`.
    pub static fn at(path: []const u8, object_hash: HashKind, id: PackId): OpenDataFileResult {
        const raw = readAllFileBytes(path) ?? return OpenDataFileResult.failure(
            PackError.fail(PackErrorKind.Io, "Could not read pack data file from disk"),
        );
        return DataFile.fromOwnedBytes(raw, path, object_hash, id);
    }

    /// Construct a `DataFile` from an in-memory byte slice (copied).
    pub static fn fromBytes(bytes: []const u8, path: []const u8, object_hash: HashKind, id: PackId): OpenDataFileResult {
        return DataFile.fromOwnedBytes(dupBytes(bytes), path, object_hash, id);
    }

    static fn fromOwnedBytes(raw: []u8, path: []const u8, object_hash: HashKind, id: PackId): OpenDataFileResult {
        const min_len = PACK_HEADER_SIZE + object_hash.lenInBytes();
        if (raw.len < min_len) {
            freeBytes(raw);
            return OpenDataFileResult.failure(
                PackError.fail(PackErrorKind.CorruptHeader, "Pack file is smaller than header + trailing checksum"),
            );
        }
        const hdr = decodePackHeader(raw);
        if (!hdr.ok) {
            freeBytes(raw);
            return OpenDataFileResult.failure(hdr.err);
        }
        return OpenDataFileResult.success(DataFile{
            data: raw,
            path: dupBytes(path),
            id: id,
            version: hdr.version,
            num_objects: hdr.num_objects,
            object_hash: object_hash,
            alloc_limit_bytes: null,
        });
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        freeBytes(_.path);
        _.data = dupBytes("");
        _.path = dupBytes("");
    }

    pub fn setAllocLimit(*_, limit: usize?) {
        _.alloc_limit_bytes = limit;
    }

    pub fn getVersion(): PackVersion {
        return _.version;
    }

    pub fn numObjects(): u32 {
        return _.num_objects;
    }

    pub fn dataLen(): usize {
        return _.data.len;
    }

    pub fn rawBytes(): []const u8 {
        return _.data;
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    /// Byte position immediately past the last pack entry (start of the trailing checksum).
    pub fn packEnd(): usize {
        const hlen = _.object_hash.lenInBytes();
        if (_.data.len < hlen) return 0;
        return _.data.len - hlen;
    }

    pub fn getPath(): []const u8 {
        return _.path;
    }

    /// Return the trailing checksum stored at the end of the pack file.
    pub fn checksum(): ObjectId {
        const hlen = _.object_hash.lenInBytes();
        if (_.data.len < hlen) return ObjectId.nullId(_.object_hash);
        const start = _.data.len - hlen;
        return ObjectId.tryFromBytes(_.data[start.._.data.len]) ?? ObjectId.nullId(_.object_hash);
    }

    /// Return the raw slice of pack bytes for `range`, or `null` if out of bounds.
    pub fn entrySlice(range: EntryRange): ([]const u8)? {
        const s: usize = @as(usize, @intCast(range.start));
        const e: usize = @as(usize, @intCast(range.end));
        if (s > e || e > _.data.len) return null;
        return _.data[s..e];
    }

    /// Compute CRC32 over `[pack_offset, pack_offset + size)`.
    pub fn entryCrc32(pack_offset: Offset, size: usize): u32? {
        const s: usize = @as(usize, @intCast(pack_offset));
        if (s > _.data.len || size > _.data.len - s) return null;
        return computeCrc32(_.data[s..s + size]);
    }

    /// Decode the `PackEntry` header at `pack_offset`.
    pub fn entry(pack_offset: Offset): PackEntry? {
        const s: usize = @as(usize, @intCast(pack_offset));
        const end = _.packEnd();
        if (s < PACK_HEADER_SIZE || s >= end) return null;
        const res = decodePackEntryFromBytes(_.data[s..end], pack_offset, _.object_hash);
        if (!res.ok) return null;
        return res.entry;
    }

    /// Decode the `PackEntry` header at `pack_offset`, returning detailed error on failure.
    pub fn tryEntry(pack_offset: Offset): PackError {
        const s: usize = @as(usize, @intCast(pack_offset));
        const end = _.packEnd();
        if (s < PACK_HEADER_SIZE || s >= end) {
            return PackError.atOffset(PackErrorKind.OutOfBounds, "Pack entry offset is out of bounds", pack_offset);
        }
        const res = decodePackEntryFromBytes(_.data[s..end], pack_offset, _.object_hash);
        return res.err;
    }

    /// Decompress a single pack entry's raw zlib payload into `out`, returning `(compressed_size, err)`.
    /// Verifies that the decompressed length matches `entry.decompressed_size`.
    pub fn decompressEntry(
        pack_entry: PackEntry,
        out: *PackList<u8>,
    ): DecompressEntryResult {
        const data_start: usize = @as(usize, @intCast(pack_entry.data_offset));
        const end = _.packEnd();
        if (data_start >= end) {
            return DecompressEntryResult{
                ok: false,
                compressed_size: 0,
                err: PackError.atOffset(PackErrorKind.OutOfBounds, "Pack entry data offset exceeds pack end", pack_entry.data_offset),
            };
        }
        if (lim := _.alloc_limit_bytes) {
            if (pack_entry.decompressed_size > @as(u64, lim)) {
                return DecompressEntryResult{
                    ok: false,
                    compressed_size: 0,
                    err: PackError.mismatch(
                        PackErrorKind.AllocationLimit,
                        "Pack entry decompressed size exceeds allocation limit",
                        @as(u64, lim),
                        pack_entry.decompressed_size,
                    ),
                };
            }
        }
        let inf = inflateZlibPrefix(_.data[data_start..end], _.alloc_limit_bytes);
        if (!inf.ok) {
            return DecompressEntryResult{ ok: false, compressed_size: 0, err: inf.err };
        }
        defer inf.deinit();

        if (@as(u64, inf.data.len) != pack_entry.decompressed_size) {
            return DecompressEntryResult{
                ok: false,
                compressed_size: inf.bytes_consumed,
                err: PackError.mismatch(
                    PackErrorKind.SizeMismatch,
                    "Decompressed pack entry length does not match header size",
                    pack_entry.decompressed_size,
                    @as(u64, inf.data.len),
                ),
            };
        }
        out.clear();
        out.pushSlice(inf.data);
        return DecompressEntryResult{
            ok: true,
            compressed_size: inf.bytes_consumed,
            err: PackError.ok(),
        };
    }

    /// Decode the header (final object kind, final object size, and delta chain depth) of `entry`
    /// without reconstructing intermediate delta payloads.
    pub fn decodeHeader(
        pack_entry: PackEntry,
        ref_map: (*const RefBaseMap)?,
    ): DecodeHeaderOutcome {
        if (base_kind := pack_entry.header.asKind()) {
            return DecodeHeaderOutcome.success(base_kind, pack_entry.decompressed_size, 0);
        }

        // First delta's target_size is the final object's size
        let first_delta_buf = PackList<u8>.init();
        defer first_delta_buf.deinit();
        const first_inf = _.decompressEntry(pack_entry, &first_delta_buf);
        if (!first_inf.ok) return DecodeHeaderOutcome.failure(first_inf.err);
        const first_hdr = decodeDeltaHeader(first_delta_buf.asSlice());
        if (!first_hdr.ok) return DecodeHeaderOutcome.failure(first_hdr.err);
        const final_size = first_hdr.target_size;

        let cur = pack_entry;
        let depth: u32 = 0;
        while (cur.header.isDelta()) {
            depth += 1;
            if (@as(usize, depth) > DEFAULT_MAX_DELTA_DEPTH) {
                return DecodeHeaderOutcome.failure(
                    PackError.fail(PackErrorKind.DeltaDepthExceeded, "Delta chain exceeds maximum depth"),
                );
            }
            if (cur.header.kind == EntryHeaderKind.OfsDelta) {
                const base_off = cur.basePackOffset() ?? return DecodeHeaderOutcome.failure(
                    PackError.atOffset(PackErrorKind.CorruptEntry, "Invalid OFS_DELTA base offset", cur.packOffset()),
                );
                cur = _.entry(base_off) ?? return DecodeHeaderOutcome.failure(
                    PackError.atOffset(PackErrorKind.DeltaBaseNotFound, "OFS_DELTA base entry not found in pack", base_off),
                );
            } else {
                const rmap = ref_map ?? return DecodeHeaderOutcome.failure(
                    PackError.fail(PackErrorKind.DeltaBaseNotFound, "REF_DELTA requires a RefBaseMap resolver"),
                );
                let resolved = rmap.resolve(cur.header.base_id);
                defer resolved.deinit();
                if (resolved.kind == ResolvedBaseKind.NotFound) {
                    return DecodeHeaderOutcome.failure(
                        PackError.fail(PackErrorKind.DeltaBaseNotFound, "REF_DELTA base OID not found"),
                    );
                }
                if (resolved.kind == ResolvedBaseKind.OutOfPackData) {
                    return DecodeHeaderOutcome.success(resolved.obj_kind, final_size, depth);
                }
                cur = _.entry(resolved.pack_offset) ?? return DecodeHeaderOutcome.failure(
                    PackError.atOffset(PackErrorKind.DeltaBaseNotFound, "REF_DELTA in-pack base entry not found", resolved.pack_offset),
                );
            }
        }

        const final_kind = cur.header.asKind() ?? return DecodeHeaderOutcome.failure(
            PackError.fail(PackErrorKind.CorruptEntry, "Delta chain terminated at non-base entry"),
        );
        return DecodeHeaderOutcome.success(final_kind, final_size, depth);
    }

    /// Fully decode the object represented by `entry` into `out`, resolving any OFS_DELTA / REF_DELTA
    /// chains and consulting/populating `cache`.
    pub fn decodeEntry(
        pack_entry: PackEntry,
        out: *PackList<u8>,
        cache: *DecodeCache,
        ref_map: (*const RefBaseMap)?,
    ): DecodeEntryOutcome {
        const entry_off = pack_entry.packOffset();

        // Fast-path cache hit on the requested entry itself
        if (hit := cache.get(_.id, entry_off, out)) {
            return DecodeEntryOutcome.success(
                hit.kind,
                0,
                @as(u64, out.len()),
                hit.compressed_size,
                @as(u64, out.len()),
            );
        }

        // Fast-path non-delta full object
        if (obj_kind := pack_entry.header.asKind()) {
            const inf = _.decompressEntry(pack_entry, out);
            if (!inf.ok) return DecodeEntryOutcome.failure(inf.err);
            cache.put(_.id, entry_off, out.asSlice(), obj_kind, inf.compressed_size);
            return DecodeEntryOutcome.success(
                obj_kind,
                0,
                pack_entry.decompressed_size,
                inf.compressed_size,
                @as(u64, out.len()),
            );
        }

        // Walk delta chain backwards until we hit a cached base, an in-pack base, or an external base
        let chain = PackList<DeltaChainLink>.init();
        defer {
            let ci: usize = 0;
            while (ci < chain.len()) {
                if (p := chain.getPtr(ci)) p.deinit();
                ci += 1;
            }
            chain.deinit();
        }

        let cur = pack_entry;
        let base_kind = ObjectKind.Blob;
        let base_buf = PackList<u8>.init();
        defer base_buf.deinit();
        let total_compressed: usize = 0;
        let total_decompressed: u64 = 0;

        while (true) {
            const cur_off = cur.packOffset();
            // Check cache for intermediate base (skip for index 0 since we checked above)
            if (chain.len() > 0) {
                if (hit := cache.get(_.id, cur_off, &base_buf)) {
                    base_kind = hit.kind;
                    break;
                }
            }

            if (bk := cur.header.asKind()) {
                const inf = _.decompressEntry(cur, &base_buf);
                if (!inf.ok) return DecodeEntryOutcome.failure(inf.err);
                base_kind = bk;
                total_compressed += inf.compressed_size;
                total_decompressed += cur.decompressed_size;
                cache.put(_.id, cur_off, base_buf.asSlice(), bk, inf.compressed_size);
                break;
            }

            if (chain.len() >= DEFAULT_MAX_DELTA_DEPTH) {
                return DecodeEntryOutcome.failure(
                    PackError.fail(PackErrorKind.DeltaDepthExceeded, "Delta chain exceeds maximum recursion depth"),
                );
            }

            let delta_tmp = PackList<u8>.init();
            const inf = _.decompressEntry(cur, &delta_tmp);
            if (!inf.ok) {
                delta_tmp.deinit();
                return DecodeEntryOutcome.failure(inf.err);
            }
            const owned_delta = delta_tmp.toOwnedSlice();
            total_compressed += inf.compressed_size;
            total_decompressed += cur.decompressed_size;

            chain.push(DeltaChainLink{
                pack_offset: cur_off,
                delta_bytes: owned_delta,
                compressed_size: inf.compressed_size,
                decompressed_size: cur.decompressed_size,
            });

            if (cur.header.kind == EntryHeaderKind.OfsDelta) {
                const base_off = cur.basePackOffset() ?? return DecodeEntryOutcome.failure(
                    PackError.atOffset(PackErrorKind.CorruptEntry, "Invalid OFS_DELTA base distance", cur_off),
                );
                cur = _.entry(base_off) ?? return DecodeEntryOutcome.failure(
                    PackError.atOffset(PackErrorKind.DeltaBaseNotFound, "OFS_DELTA base entry not found in pack", base_off),
                );
            } else {
                const rmap = ref_map ?? return DecodeEntryOutcome.failure(
                    PackError.fail(PackErrorKind.DeltaBaseNotFound, "REF_DELTA requires a RefBaseMap resolver"),
                );
                let resolved = rmap.resolve(cur.header.base_id);
                defer resolved.deinit();
                if (resolved.kind == ResolvedBaseKind.NotFound) {
                    return DecodeEntryOutcome.failure(
                        PackError.fail(PackErrorKind.DeltaBaseNotFound, "REF_DELTA base OID not found"),
                    );
                }
                if (resolved.kind == ResolvedBaseKind.OutOfPackData) {
                    base_kind = resolved.obj_kind;
                    base_buf.clear();
                    base_buf.pushSlice(resolved.data);
                    break;
                }
                cur = _.entry(resolved.pack_offset) ?? return DecodeEntryOutcome.failure(
                    PackError.atOffset(PackErrorKind.DeltaBaseNotFound, "REF_DELTA in-pack base entry not found", resolved.pack_offset),
                );
            }
        }

        // Apply deltas forward from base to target
        let target_buf = PackList<u8>.init();
        defer target_buf.deinit();

        let idx = chain.len();
        while (idx > 0) {
            idx -= 1;
            const link = chain.items.items[idx];
            const derr = applyDelta(base_buf.asSlice(), link.delta_bytes, &target_buf, _.alloc_limit_bytes);
            if (derr.isErr()) {
                return DecodeEntryOutcome.failure(derr);
            }
            // Cache intermediate and final objects
            cache.put(_.id, link.pack_offset, target_buf.asSlice(), base_kind, link.compressed_size);
            // Swap target into base for next iteration
            base_buf.clear();
            base_buf.pushSlice(target_buf.asSlice());
        }

        out.clear();
        out.pushSlice(base_buf.asSlice());

        return DecodeEntryOutcome.success(
            base_kind,
            @as(u32, @intCast(chain.len())),
            total_decompressed,
            total_compressed,
            @as(u64, out.len()),
        );
    }

    /// Decode the object located at `pack_offset` into `out`.
    pub fn decodeAtOffset(
        pack_offset: Offset,
        out: *PackList<u8>,
        cache: *DecodeCache,
        ref_map: (*const RefBaseMap)?,
    ): DecodeEntryOutcome {
        const e = _.entry(pack_offset) ?? return DecodeEntryOutcome.failure(
            PackError.atOffset(PackErrorKind.OutOfBounds, "Invalid pack entry offset", pack_offset),
        );
        return _.decodeEntry(e, out, cache, ref_map);
    }

    /// Verify the pack file's trailing SHA-1 / SHA-256 checksum (`gix_pack::data::File::verify_checksum`).
    pub fn verifyChecksum(
        progress: *ProgressCounter,
        interrupt: *InterruptFlag,
    ): ChecksumVerifyResult {
        return verifyChecksumOnDiskOrMem(
            _.path,
            _.data,
            _.checksum(),
            _.object_hash,
            progress,
            interrupt,
        );
    }

    /// Build a `DeltaTree` directly from a sorted list of pack offsets (no `.idx` required unless
    /// `ref_map` is provided to resolve REF_DELTA offsets).
    pub fn buildDeltaTreeFromOffsets(
        sorted_offsets: []const Offset,
        index_entry_ids: []const u32,
        expected_crc32s: []const u32,
        ref_map: (*const RefBaseMap)?,
        interrupt: *InterruptFlag,
    ): BuildDeltaTreeResult {
        let tree = DeltaTree.withCapacity(sorted_offsets.len, _.alloc_limit_bytes);
        let i: usize = 0;
        while (i < sorted_offsets.len) {
            if (interrupt.isCancelled()) {
                tree.deinit();
                return BuildDeltaTreeResult{
                    ok: false,
                    tree: DeltaTree.withCapacity(0, null),
                    err: PackError.fail(PackErrorKind.Interrupted, "DeltaTree build cancelled"),
                };
            }
            const off = sorted_offsets[i];
            const eid: u32 = if (i < index_entry_ids.len) index_entry_ids[i] else @as(u32, @intCast(i));
            const crc: u32 = if (i < expected_crc32s.len) expected_crc32s[i] else 0;
            const e_opt = _.entry(off);
            if (e := e_opt) {
                if (e.header.isBase()) {
                    const err = tree.addRoot(off, eid, crc);
                    if (err.isErr()) {
                        tree.deinit();
                        return BuildDeltaTreeResult{ ok: false, tree: DeltaTree.withCapacity(0, null), err: err };
                    }
                } else if (e.header.kind == EntryHeaderKind.OfsDelta) {
                    const base_opt = e.basePackOffset();
                    if (base_off := base_opt) {
                        const err = tree.addChildByOffset(off, base_off, eid, crc);
                        if (err.isErr()) {
                            tree.deinit();
                            return BuildDeltaTreeResult{ ok: false, tree: DeltaTree.withCapacity(0, null), err: err };
                        }
                    } else {
                        tree.deinit();
                        return BuildDeltaTreeResult{
                            ok: false,
                            tree: DeltaTree.withCapacity(0, null),
                            err: PackError.atOffset(PackErrorKind.CorruptEntry, "Invalid OFS_DELTA base distance", off),
                        };
                    }
                } else {
                    let resolved_in_pack: Offset? = null;
                    if (rm := ref_map) {
                        let res = rm.resolve(e.header.base_id);
                        if (res.kind == ResolvedBaseKind.InPackOffset) {
                            resolved_in_pack = res.pack_offset;
                        }
                        res.deinit();
                    }
                    if (base_off := resolved_in_pack) {
                        const err = tree.addChildByOffset(off, base_off, eid, crc);
                        if (err.isErr()) {
                            tree.deinit();
                            return BuildDeltaTreeResult{ ok: false, tree: DeltaTree.withCapacity(0, null), err: err };
                        }
                    } else {
                        const err = tree.addChildByRef(off, e.header.base_id, eid, crc);
                        if (err.isErr()) {
                            tree.deinit();
                            return BuildDeltaTreeResult{ ok: false, tree: DeltaTree.withCapacity(0, null), err: err };
                        }
                    }
                }
            } else {
                tree.deinit();
                return BuildDeltaTreeResult{
                    ok: false,
                    tree: DeltaTree.withCapacity(0, null),
                    err: PackError.atOffset(PackErrorKind.CorruptEntry, "Failed to decode pack entry while building DeltaTree", off),
                };
            }
            i += 1;
        }

        const ferr = tree.finish(@as(Offset, _.packEnd()));
        if (ferr.isErr()) {
            tree.deinit();
            return BuildDeltaTreeResult{ ok: false, tree: DeltaTree.withCapacity(0, null), err: ferr };
        }
        return BuildDeltaTreeResult{ ok: true, tree: tree, err: PackError.ok() };
    }
}
