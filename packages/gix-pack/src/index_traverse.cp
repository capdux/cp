// Pack index traversal (with_lookup & with_index / DeltaTree) and integrity verification (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Ordering } from "gix-hash";
import { ObjectKind, computeObjectId } from "gix-object";
import {
    Offset,
    EntryIndex,
    FAN_LEN,
    IndexVersion,
    PackList,
    PackError,
    PackErrorKind,
    TraversalAlgorithm,
    VerificationMode,
    TraverseStatistics,
    ChecksumVerifyResult,
    InterruptFlag,
    ProgressCounter,
    verifyChecksumOnDiskOrMem,
    verifyFan,
    compareObjectIds,
    dupBytes,
    freeBytes,
} from "./types.cp";
import {
    PACK_HEADER_SIZE,
    EntryHeaderKind,
    applyDelta,
} from "./data_entry.cp";
import {
    DataFile,
    RefBaseMap,
} from "./data_file.cp";
import {
    DecodeCache,
    DeltaTree,
    DeltaTraversalStep,
} from "./cache.cp";
import {
    IndexFile,
    PackOffsetEntry,
} from "./index_file.cp";

/// Options controlling pack traversal (`gix_pack::index::traverse::Options`).
pub struct TraverseOptions {
    pub traversal: TraversalAlgorithm,
    pub verification: VerificationMode,
    pub check_pack_checksum: bool,

    pub static fn defaultOptions(): TraverseOptions {
        return TraverseOptions{
            traversal: TraversalAlgorithm.DeltaTreeLookup,
            verification: VerificationMode.HashCrc32DecodeEncode,
            check_pack_checksum: true,
        };
    }
}

/// Outcome returned by `traverseWithLookup`, `traverseWithIndex`, or `traverseIndex`.
pub struct TraverseOutcome {
    pub ok: bool,
    pub actual_index_checksum: ObjectId,
    pub statistics: TraverseStatistics,
    pub err: PackError,

    pub static fn success(idx_checksum: ObjectId, stats: TraverseStatistics): TraverseOutcome {
        return TraverseOutcome{
            ok: true,
            actual_index_checksum: idx_checksum,
            statistics: stats,
            err: PackError.ok(),
        };
    }

    pub static fn failure(hash_kind: HashKind, err: PackError): TraverseOutcome {
        return TraverseOutcome{
            ok: false,
            actual_index_checksum: ObjectId.nullId(hash_kind),
            statistics: TraverseStatistics.zero(0),
            err: err,
        };
    }
}

/// Options for `verifyIndexIntegrity` (`gix_pack::index::verify::integrity::Options`).
pub struct VerifyIntegrityOptions {
    pub verify_mode: VerificationMode,
    pub traversal: TraversalAlgorithm,

    pub static fn defaultOptions(): VerifyIntegrityOptions {
        return VerifyIntegrityOptions{
            verify_mode: VerificationMode.HashCrc32DecodeEncode,
            traversal: TraversalAlgorithm.DeltaTreeLookup,
        };
    }
}

/// Outcome returned by `verifyIndexIntegrity` (`gix_pack::index::verify::integrity::Outcome`).
pub struct VerifyIntegrityOutcome {
    pub ok: bool,
    pub actual_index_checksum: ObjectId,
    pub pack_traverse_statistics: TraverseStatistics?,
    pub err: PackError,

    pub static fn success(idx_checksum: ObjectId, stats: TraverseStatistics?): VerifyIntegrityOutcome {
        return VerifyIntegrityOutcome{
            ok: true,
            actual_index_checksum: idx_checksum,
            pack_traverse_statistics: stats,
            err: PackError.ok(),
        };
    }

    pub static fn failure(hash_kind: HashKind, err: PackError): VerifyIntegrityOutcome {
        return VerifyIntegrityOutcome{
            ok: false,
            actual_index_checksum: ObjectId.nullId(hash_kind),
            pack_traverse_statistics: null,
            err: err,
        };
    }
}

/// Verify the `.idx` file's trailing checksum (`gix_pack::index::File::verify_checksum`).
pub fn verifyIndexChecksum(
    index: *const IndexFile,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): ChecksumVerifyResult {
    return verifyChecksumOnDiskOrMem(
        index.getPath(),
        index.rawBytes(),
        index.indexChecksum(),
        index.objectHash(),
        progress,
        interrupt,
    );
}

/// Verify internal structural invariants of `index`:
/// - Fanout table is monotonically non-decreasing.
/// - All OIDs are in strictly ascending lexicographical order.
/// - Every OID sits inside its corresponding fanout bucket.
pub fn verifyIndexStructure(index: *const IndexFile): PackError {
    const fan = index.fanout();
    if (verifyFan(fan[0..FAN_LEN]) != null) {
        return PackError.fail(PackErrorKind.CorruptFanout, "Index fanout table is not monotonic");
    }

    const n = index.numObjects();
    if (fan[255] != n) {
        return PackError.mismatch(
            PackErrorKind.CorruptFanout,
            "Index fanout[255] does not match num_objects",
            @as(u64, n),
            @as(u64, fan[255]),
        );
    }

    let prev_oid = ObjectId.nullId(index.objectHash());
    let has_prev = false;
    let i: u32 = 0;
    while (i < n) {
        const oid = index.oidAtIndex(i) ?? return PackError.fail(
            PackErrorKind.CorruptIndex,
            "Failed to read OID from index",
        );
        if (has_prev) {
            const cmp = compareObjectIds(prev_oid, oid);
            if (cmp != Ordering.Less) {
                return PackError.fail(PackErrorKind.UnsortedInput, "Index OID table is not strictly sorted");
            }
        }
        const fb: usize = @as(usize, oid.firstByte());
        const lo: u32 = if (fb == 0) 0 else fan[fb - 1];
        const hi: u32 = fan[fb];
        if (i < lo || i >= hi) {
            return PackError.fail(PackErrorKind.CorruptFanout, "Index OID falls outside its fanout bucket");
        }
        if (index.packOffsetAtIndex(i) == null) {
            return PackError.fail(PackErrorKind.CorruptIndex, "Index entry has invalid or out-of-bounds pack offset");
        }
        prev_oid = oid;
        has_prev = true;
        i += 1;
    }

    return PackError.ok();
}

/// Traverse every entry in `index` in OID order, decoding each object via `DataFile.decodeEntry`
/// with `cache`, verifying its hash and optional CRC32 (`gix_pack::index::File::traverse_with_lookup`).
pub fn traverseWithLookup(
    index: *const IndexFile,
    pack: *const DataFile,
    cache: *DecodeCache,
    options: TraverseOptions,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): TraverseOutcome {
    const hash_kind = index.objectHash();
    const idx_chk = verifyIndexChecksum(index, progress, interrupt);
    if (!idx_chk.ok) {
        return TraverseOutcome.failure(hash_kind, idx_chk.err);
    }
    if (options.check_pack_checksum) {
        const pack_chk = pack.verifyChecksum(progress, interrupt);
        if (!pack_chk.ok) {
            return TraverseOutcome.failure(hash_kind, pack_chk.err);
        }
        if (!pack_chk.actual.eql(index.packChecksum())) {
            return TraverseOutcome.failure(
                hash_kind,
                PackError.fail(PackErrorKind.ChecksumMismatch, "Pack checksum does not match index pack_checksum"),
            );
        }
    }

    let sorted = PackList<PackOffsetEntry>.init();
    defer sorted.deinit();
    index.collectSortedByPackOffset(&sorted);

    let ref_map = index.buildRefBaseMap();
    defer ref_map.deinit();

    let stats = TraverseStatistics.zero(@as(u64, pack.dataLen()));
    let obj_buf = PackList<u8>.init();
    defer obj_buf.deinit();

    const pack_end: Offset = @as(Offset, pack.packEnd());
    let i: usize = 0;
    while (i < sorted.len()) {
        if (interrupt.isCancelled()) {
            return TraverseOutcome.failure(
                hash_kind,
                PackError.fail(PackErrorKind.Interrupted, "Pack traversal cancelled"),
            );
        }
        const item = sorted.items.items[i];
        const next_off: Offset = if (i + 1 < sorted.len())
            sorted.items.items[i + 1].pack_offset
        else
            pack_end;
        if (next_off <= item.pack_offset) {
            return TraverseOutcome.failure(
                hash_kind,
                PackError.atOffset(PackErrorKind.CorruptIndex, "Duplicate or out-of-order pack offset in index", item.pack_offset),
            );
        }
        const entry_byte_len: usize = @as(usize, @intCast(@as(u64, next_off) - @as(u64, item.pack_offset)));

        // Verify CRC32 for v2 indices when requested
        if (options.verification == VerificationMode.HashCrc32DecodeEncode && index.version == IndexVersion.V2) {
            const actual_crc = pack.entryCrc32(item.pack_offset, entry_byte_len) ?? return TraverseOutcome.failure(
                hash_kind,
                PackError.atOffset(PackErrorKind.OutOfBounds, "Pack entry slice out of bounds during CRC32 check", item.pack_offset),
            );
            if (actual_crc != item.crc32) {
                return TraverseOutcome.failure(
                    hash_kind,
                    PackError.mismatch(PackErrorKind.Crc32Mismatch, "Pack entry CRC32 mismatch", @as(u64, item.crc32), @as(u64, actual_crc)),
                );
            }
        }

        if (options.verification != VerificationMode.Less) {
            const dec_res = pack.decodeAtOffset(item.pack_offset, &obj_buf, cache, &ref_map);
            if (!dec_res.ok) {
                return TraverseOutcome.failure(hash_kind, dec_res.err);
            }
            const actual_oid = computeObjectId(hash_kind, dec_res.kind, obj_buf.asSlice());
            if (!actual_oid.eql(item.oid)) {
                return TraverseOutcome.failure(
                    hash_kind,
                    PackError.atOffset(PackErrorKind.OidMismatch, "Decoded object OID does not match index entry", item.pack_offset),
                );
            }
            stats.record(
                dec_res.kind,
                dec_res.num_deltas,
                @as(u64, entry_byte_len),
                dec_res.decompressed_size,
                dec_res.object_size,
            );
        }

        progress.inc();
        i += 1;
    }

    return TraverseOutcome.success(idx_chk.actual, stats);
}

/// Resolved state of a single step during `DeltaTree` DFS traversal.
struct ResolvedStepBuffer {
    kind: ObjectKind,
    data: []u8,

    fn deinit(*_) {
        freeBytes(_.data);
        _.data = dupBytes("");
    }
}

/// Traverse every entry in `index` by building a `DeltaTree` from sorted pack offsets and resolving
/// each base object once in depth-first order (`gix_pack::index::File::traverse_with_index`).
pub fn traverseWithIndex(
    index: *const IndexFile,
    pack: *const DataFile,
    options: TraverseOptions,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): TraverseOutcome {
    const hash_kind = index.objectHash();
    const idx_chk = verifyIndexChecksum(index, progress, interrupt);
    if (!idx_chk.ok) {
        return TraverseOutcome.failure(hash_kind, idx_chk.err);
    }
    if (options.check_pack_checksum) {
        const pack_chk = pack.verifyChecksum(progress, interrupt);
        if (!pack_chk.ok) {
            return TraverseOutcome.failure(hash_kind, pack_chk.err);
        }
        if (!pack_chk.actual.eql(index.packChecksum())) {
            return TraverseOutcome.failure(
                hash_kind,
                PackError.fail(PackErrorKind.ChecksumMismatch, "Pack checksum does not match index pack_checksum"),
            );
        }
    }

    let sorted = PackList<PackOffsetEntry>.init();
    defer sorted.deinit();
    index.collectSortedByPackOffset(&sorted);

    let offsets = PackList<Offset>.initCapacity(sorted.len());
    defer offsets.deinit();
    let entry_ids = PackList<u32>.initCapacity(sorted.len());
    defer entry_ids.deinit();
    let crcs = PackList<u32>.initCapacity(sorted.len());
    defer crcs.deinit();

    let i: usize = 0;
    while (i < sorted.len()) {
        const it = sorted.items.items[i];
        offsets.push(it.pack_offset);
        entry_ids.push(it.entry_index);
        crcs.push(it.crc32);
        i += 1;
    }

    let ref_map = index.buildRefBaseMap();
    defer ref_map.deinit();

    let tree_res = pack.buildDeltaTreeFromOffsets(
        offsets.asSlice(),
        entry_ids.asSlice(),
        crcs.asSlice(),
        &ref_map,
        interrupt,
    );
    if (!tree_res.ok) {
        return TraverseOutcome.failure(hash_kind, tree_res.err);
    }
    let tree = tree_res.tree;
    defer tree.deinit();

    if (tree.ref_child_buckets.len() > 0) {
        return TraverseOutcome.failure(
            hash_kind,
            PackError.fail(PackErrorKind.DeltaBaseNotFound, "Pack contains unresolved thin-pack REF_DELTA entries"),
        );
    }

    let schedule = PackList<DeltaTraversalStep>.init();
    defer schedule.deinit();
    const sched_err = tree.buildTraversalSchedule(&schedule);
    if (sched_err.isErr()) {
        return TraverseOutcome.failure(hash_kind, sched_err);
    }

    let step_buffers = PackList<ResolvedStepBuffer>.initCapacity(schedule.len());
    defer {
        let bi: usize = 0;
        while (bi < step_buffers.len()) {
            if (p := step_buffers.getPtr(bi)) p.deinit();
            bi += 1;
        }
        step_buffers.deinit();
    }

    let stats = TraverseStatistics.zero(@as(u64, pack.dataLen()));
    let raw_buf = PackList<u8>.init();
    defer raw_buf.deinit();
    let applied_buf = PackList<u8>.init();
    defer applied_buf.deinit();

    let si: usize = 0;
    while (si < schedule.len()) {
        if (interrupt.isCancelled()) {
            return TraverseOutcome.failure(
                hash_kind,
                PackError.fail(PackErrorKind.Interrupted, "DeltaTree traversal cancelled"),
            );
        }
        const step = schedule.items.items[si];
        const node = if (step.is_root)
            tree.root_items.items.items[@as(usize, step.item_index)]
        else
            tree.child_items.items.items[@as(usize, step.item_index)];

        const entry_size: usize = @as(usize, @intCast(node.entrySize()));
        if (options.verification == VerificationMode.HashCrc32DecodeEncode && index.version == IndexVersion.V2) {
            const actual_crc = pack.entryCrc32(node.offset, entry_size) ?? return TraverseOutcome.failure(
                hash_kind,
                PackError.atOffset(PackErrorKind.OutOfBounds, "Pack entry slice out of bounds during CRC32 check", node.offset),
            );
            if (actual_crc != node.expected_crc32) {
                return TraverseOutcome.failure(
                    hash_kind,
                    PackError.mismatch(
                        PackErrorKind.Crc32Mismatch,
                        "Pack entry CRC32 mismatch during DeltaTree traversal",
                        @as(u64, node.expected_crc32),
                        @as(u64, actual_crc),
                    ),
                );
            }
        }

        const pe = pack.entry(node.offset) ?? return TraverseOutcome.failure(
            hash_kind,
            PackError.atOffset(PackErrorKind.CorruptEntry, "Failed to decode pack entry header during DeltaTree traversal", node.offset),
        );
        const inf = pack.decompressEntry(pe, &raw_buf);
        if (!inf.ok) {
            return TraverseOutcome.failure(hash_kind, inf.err);
        }

        let obj_kind = ObjectKind.Blob;
        let final_slice: []const u8 = raw_buf.asSlice();

        if (step.is_root) {
            obj_kind = pe.header.asKind() ?? return TraverseOutcome.failure(
                hash_kind,
                PackError.atOffset(PackErrorKind.CorruptEntry, "DeltaTree root item is not a base object", node.offset),
            );
        } else {
            const parent_idx: usize = @as(usize, step.parent_step);
            if (parent_idx >= step_buffers.len()) {
                return TraverseOutcome.failure(
                    hash_kind,
                    PackError.fail(PackErrorKind.CorruptDelta, "DeltaTree parent step buffer missing"),
                );
            }
            const parent = step_buffers.items.items[parent_idx];
            obj_kind = parent.kind;
            const derr = applyDelta(parent.data, raw_buf.asSlice(), &applied_buf, pack.alloc_limit_bytes);
            if (derr.isErr()) {
                return TraverseOutcome.failure(hash_kind, derr);
            }
            final_slice = applied_buf.asSlice();
        }

        // Verify OID against index entry
        if (options.verification != VerificationMode.Less) {
            const expected_oid = index.oidAtIndex(node.index_entry_id) ?? return TraverseOutcome.failure(
                hash_kind,
                PackError.fail(PackErrorKind.CorruptIndex, "Missing index OID for DeltaTree node"),
            );
            const actual_oid = computeObjectId(hash_kind, obj_kind, final_slice);
            if (!actual_oid.eql(expected_oid)) {
                return TraverseOutcome.failure(
                    hash_kind,
                    PackError.atOffset(PackErrorKind.OidMismatch, "Reconstructed object OID mismatch during DeltaTree traversal", node.offset),
                );
            }
        }

        // Only retain reconstructed bytes if this node has children that will need it as a base
        let stored_bytes: []u8 = dupBytes("");
        if (node.children.len() > 0) {
            stored_bytes = dupBytes(final_slice);
        }
        step_buffers.push(ResolvedStepBuffer{
            kind: obj_kind,
            data: stored_bytes,
        });

        stats.record(
            obj_kind,
            step.depth,
            @as(u64, entry_size),
            pe.decompressed_size,
            @as(u64, final_slice.len),
        );

        progress.inc();
        si += 1;
    }

    if (stats.totalObjects() != index.numObjects()) {
        return TraverseOutcome.failure(
            hash_kind,
            PackError.mismatch(
                PackErrorKind.CorruptIndex,
                "DeltaTree traversal object count does not match index object count",
                @as(u64, index.numObjects()),
                @as(u64, stats.totalObjects()),
            ),
        );
    }

    return TraverseOutcome.success(idx_chk.actual, stats);
}

/// Dispatch pack traversal according to `options.traversal`.
pub fn traverseIndex(
    index: *const IndexFile,
    pack: *const DataFile,
    cache: *DecodeCache,
    options: TraverseOptions,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): TraverseOutcome {
    if (options.traversal == TraversalAlgorithm.Lookup) {
        return traverseWithLookup(index, pack, cache, options, progress, interrupt);
    }
    return traverseWithIndex(index, pack, options, progress, interrupt);
}

/// Verify the integrity of an `IndexFile`, and if `pack_opt` is provided, also verify the pack
/// checksum and traverse every object (`gix_pack::index::File::verify_integrity`).
pub fn verifyIndexIntegrity(
    index: *const IndexFile,
    pack_opt: (*const DataFile)?,
    cache: *DecodeCache,
    options: VerifyIntegrityOptions,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): VerifyIntegrityOutcome {
    const hash_kind = index.objectHash();

    const struct_err = verifyIndexStructure(index);
    if (struct_err.isErr()) {
        return VerifyIntegrityOutcome.failure(hash_kind, struct_err);
    }

    const idx_chk = verifyIndexChecksum(index, progress, interrupt);
    if (!idx_chk.ok) {
        return VerifyIntegrityOutcome.failure(hash_kind, idx_chk.err);
    }

    if (pack := pack_opt) {
        if (options.verify_mode == VerificationMode.Less) {
            const pchk = pack.verifyChecksum(progress, interrupt);
            if (!pchk.ok) return VerifyIntegrityOutcome.failure(hash_kind, pchk.err);
            if (!pchk.actual.eql(index.packChecksum())) {
                return VerifyIntegrityOutcome.failure(
                    hash_kind,
                    PackError.fail(PackErrorKind.ChecksumMismatch, "Pack checksum does not match index pack_checksum"),
                );
            }
            return VerifyIntegrityOutcome.success(idx_chk.actual, TraverseStatistics.zero(@as(u64, pack.dataLen())));
        }

        const trav_opts = TraverseOptions{
            traversal: options.traversal,
            verification: options.verify_mode,
            check_pack_checksum: true,
        };
        const res = traverseIndex(index, pack, cache, trav_opts, progress, interrupt);
        if (!res.ok) {
            return VerifyIntegrityOutcome.failure(hash_kind, res.err);
        }
        return VerifyIntegrityOutcome.success(res.actual_index_checksum, res.statistics);
    }

    return VerifyIntegrityOutcome.success(idx_chk.actual, null);
}
