// Bundle combining pack data + pack index, find, write-to-directory, locate, and verification (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { exists as fsExists, writeFileSync as fsWriteFileSync, mkdir as fsMkdir } from "cap:fs";
import { Kind as HashKind, ObjectId, Prefix } from "gix-hash";
import { ObjectKind } from "gix-object";
import {
    Offset,
    PackId,
    EntryIndex,
    EntryRange,
    IndexVersion,
    PackList,
    PackError,
    PackErrorKind,
    Location,
    FindEntry,
    BundleFindResult,
    PrefixLookupOutcome,
    TraverseStatistics,
    ChecksumVerifyResult,
    InterruptFlag,
    ProgressCounter,
    dupBytes,
    freeBytes,
    joinPath,
    withExtension,
    endsWith,
} from "./types.cp";
import {
    DataFile,
    DecodeHeaderOutcome,
    RefBaseMap,
} from "./data_file.cp";
import {
    IndexFile,
    PackOffsetEntry,
    writeIndexFromPackBytes,
} from "./index_file.cp";
import {
    VerifyIntegrityOptions,
    VerifyIntegrityOutcome,
    verifyIndexIntegrity,
    verifyIndexChecksum,
} from "./index_traverse.cp";
import {
    DecodeCache,
} from "./cache.cp";

/// Result of opening a `Bundle`.
pub struct OpenBundleResult {
    pub ok: bool,
    pub bundle: Bundle,
    pub err: PackError,

    pub static fn success(b: Bundle): OpenBundleResult {
        return OpenBundleResult{ ok: true, bundle: b, err: PackError.ok() };
    }

    pub static fn failure(err: PackError): OpenBundleResult {
        return OpenBundleResult{
            ok: false,
            bundle: Bundle.empty(),
            err: err,
        };
    }
}

/// Pair `(pack_offset, oid)` returned by `Bundle.packOffsetsAndOid`.
pub struct OffsetAndOid {
    pub offset: Offset,
    pub oid: ObjectId,
}

/// Outcome returned by `Bundle.verifyIntegrity` (`gix_pack::bundle::verify::integrity::Outcome`).
pub struct BundleVerifyOutcome {
    pub ok: bool,
    pub actual_index_checksum: ObjectId,
    pub pack_traverse_outcome: TraverseStatistics,
    pub err: PackError,
}

/// A bundle of pack data (`.pack`) and its corresponding pack index (`.idx`) (`gix_pack::Bundle`).
pub struct Bundle {
    pub pack: DataFile,
    pub index: IndexFile,

    pub static fn empty(): Bundle {
        return Bundle{
            pack: DataFile.empty(),
            index: IndexFile.empty(),
        };
    }

    /// Open a `Bundle` from either the `.pack` path or the `.idx` path on disk (`gix_pack::Bundle::at`).
    pub static fn at(path: []const u8, object_hash: HashKind): OpenBundleResult {
        return Bundle.atWithId(path, object_hash, 0);
    }

    /// Open a `Bundle` from disk assigning it a caller-chosen `pack_id`.
    pub static fn atWithId(path: []const u8, object_hash: HashKind, pack_id: PackId): OpenBundleResult {
        let pack_path: []u8 = dupBytes("");
        let idx_path: []u8 = dupBytes("");
        defer {
            freeBytes(pack_path);
            freeBytes(idx_path);
        }

        if (endsWith(path, ".idx")) {
            idx_path = dupBytes(path);
            pack_path = withExtension(path, ".pack");
        } else if (endsWith(path, ".pack")) {
            pack_path = dupBytes(path);
            idx_path = withExtension(path, ".idx");
        } else {
            return OpenBundleResult.failure(
                PackError.fail(PackErrorKind.InvalidPath, "Bundle path must end with '.idx' or '.pack'"),
            );
        }

        const idx_res = IndexFile.at(idx_path, object_hash);
        if (!idx_res.ok) {
            return OpenBundleResult.failure(idx_res.err);
        }
        let idx = idx_res.file;

        const pack_res = DataFile.at(pack_path, object_hash, pack_id);
        if (!pack_res.ok) {
            idx.deinit();
            return OpenBundleResult.failure(pack_res.err);
        }

        return OpenBundleResult.success(Bundle{
            pack: pack_res.file,
            index: idx,
        });
    }

    /// Construct a `Bundle` directly from in-memory `.pack` and `.idx` byte slices.
    pub static fn fromBytes(
        pack_bytes: []const u8,
        index_bytes: []const u8,
        object_hash: HashKind,
        pack_id: PackId,
    ): OpenBundleResult {
        const idx_res = IndexFile.fromBytes(index_bytes, "<memory.idx>", object_hash);
        if (!idx_res.ok) {
            return OpenBundleResult.failure(idx_res.err);
        }
        let idx = idx_res.file;

        const pack_res = DataFile.fromBytes(pack_bytes, "<memory.pack>", object_hash, pack_id);
        if (!pack_res.ok) {
            idx.deinit();
            return OpenBundleResult.failure(pack_res.err);
        }

        return OpenBundleResult.success(Bundle{
            pack: pack_res.file,
            index: idx,
        });
    }

    pub fn deinit(*_) {
        _.pack.deinit();
        _.index.deinit();
    }

    pub fn packId(): PackId {
        return _.pack.id;
    }

    pub fn objectHash(): HashKind {
        return _.index.objectHash();
    }

    pub fn numObjects(): EntryIndex {
        return _.index.numObjects();
    }

    /// Returns `true` if `oid` is present in this bundle's index.
    pub fn contains(oid: ObjectId): bool {
        return _.index.lookupIndex(oid) != null;
    }

    /// Compute the exact `EntryRange` `[start, end)` in the pack for the entry at `pack_offset`.
    /// Uses sorted pack offsets to locate the immediately following entry (or `packEnd()`).
    pub fn entryRangeForOffset(pack_offset: Offset): EntryRange {
        let sorted = PackList<PackOffsetEntry>.init();
        defer sorted.deinit();
        _.index.collectSortedByPackOffset(&sorted);

        let lo: usize = 0;
        let hi: usize = sorted.len();
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const cur = sorted.items.items[mid].pack_offset;
            if (cur == pack_offset) {
                const end_off: Offset = if (mid + 1 < sorted.len())
                    sorted.items.items[mid + 1].pack_offset
                else
                    @as(Offset, _.pack.packEnd());
                return EntryRange.new(pack_offset, end_off);
            }
            if (cur < pack_offset) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return EntryRange.new(pack_offset, @as(Offset, _.pack.packEnd()));
    }

    /// Find the `Location` of `oid` inside this bundle without decompressing the object.
    pub fn locationByOid(oid: ObjectId): Location? {
        const off = _.index.lookup(oid) ?? return null;
        const range = _.entryRangeForOffset(off);
        return Location.new(_.pack.id, range.start, range.end);
    }

    /// Return the raw compressed pack entry bytes for `loc` if `loc.pack_id == _.pack.id`.
    pub fn entryByLocation(loc: Location): FindEntry? {
        if (loc.pack_id != _.pack.id) return null;
        const slice = _.pack.entrySlice(loc.entry_range) ?? return null;
        return FindEntry.fromSlice(slice, _.pack.getVersion());
    }

    /// Return all `(pack_offset, oid)` pairs in index order (`Find::pack_offsets_and_oid`).
    pub fn packOffsetsAndOid(out: *PackList<OffsetAndOid>) {
        out.clear();
        const n = _.index.numObjects();
        out.reserve(@as(usize, n));
        let i: u32 = 0;
        while (i < n) {
            if (e := _.index.entryAtIndex(i)) {
                out.push(OffsetAndOid{
                    offset: e.pack_offset,
                    oid: e.oid,
                });
            }
            i += 1;
        }
    }

    /// Find and decode `oid` into `out_buf` using `cache` (`Bundle::find`).
    pub fn findCached(oid: ObjectId, out_buf: *PackList<u8>, cache: *DecodeCache): BundleFindResult {
        const pack_off = _.index.lookup(oid) ?? return BundleFindResult.notFound();
        let ref_map = _.index.buildRefBaseMap();
        defer ref_map.deinit();

        const dec_res = _.pack.decodeAtOffset(pack_off, out_buf, cache, &ref_map);
        if (!dec_res.ok) {
            return BundleFindResult.failure(dec_res.err);
        }
        const range = _.entryRangeForOffset(pack_off);
        const loc = Location.new(_.pack.id, range.start, range.end);
        return BundleFindResult.hit(
            dec_res.kind,
            loc,
            dec_res.num_deltas,
            dec_res.decompressed_size,
            dec_res.compressed_size,
        );
    }

    /// Find and decode `oid` into `out_buf` without caching (`NeverCache`).
    pub fn find(oid: ObjectId, out_buf: *PackList<u8>): BundleFindResult {
        let never = DecodeCache.never();
        return _.findCached(oid, out_buf, &never);
    }

    /// Decode only the header (kind + final object size + chain length) of `oid`.
    pub fn findHeader(oid: ObjectId): DecodeHeaderOutcome {
        const pack_off = _.index.lookup(oid) ?? return DecodeHeaderOutcome.failure(
            PackError.fail(PackErrorKind.NotFound, "Object not found in bundle"),
        );
        const e = _.pack.entry(pack_off) ?? return DecodeHeaderOutcome.failure(
            PackError.atOffset(PackErrorKind.OutOfBounds, "Pack offset out of bounds", pack_off),
        );
        let ref_map = _.index.buildRefBaseMap();
        defer ref_map.deinit();
        return _.pack.decodeHeader(e, &ref_map);
    }

    /// Look up an abbreviated hex `prefix` inside this bundle's index.
    pub fn lookupPrefix(prefix: Prefix): PrefixLookupOutcome {
        return _.index.lookupPrefix(prefix);
    }

    /// Compute shortest unique hex prefix length for `oid` inside this bundle.
    pub fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize? {
        return _.index.disambiguatePrefix(oid, min_hex_len);
    }

    /// Verify both `.idx` and `.pack` trailing checksums match and are consistent.
    pub fn verifyChecksum(progress: *ProgressCounter, interrupt: *InterruptFlag): ChecksumVerifyResult {
        const idx_chk = verifyIndexChecksum(&_.index, progress, interrupt);
        if (!idx_chk.ok) return idx_chk;
        const pack_chk = _.pack.verifyChecksum(progress, interrupt);
        if (!pack_chk.ok) return pack_chk;
        if (!pack_chk.actual.eql(_.index.packChecksum())) {
            return ChecksumVerifyResult.mismatch(
                pack_chk.actual,
                _.index.packChecksum(),
                "Bundle pack checksum does not match index pack checksum",
            );
        }
        return idx_chk;
    }

    /// Full integrity verification of the bundle (`gix_pack::Bundle::verify_integrity`).
    pub fn verifyIntegrity(
        cache: *DecodeCache,
        options: VerifyIntegrityOptions,
        progress: *ProgressCounter,
        interrupt: *InterruptFlag,
    ): BundleVerifyOutcome {
        const res = verifyIndexIntegrity(&_.index, &_.pack, cache, options, progress, interrupt);
        if (!res.ok) {
            return BundleVerifyOutcome{
                ok: false,
                actual_index_checksum: res.actual_index_checksum,
                pack_traverse_outcome: TraverseStatistics.zero(@as(u64, _.pack.dataLen())),
                err: res.err,
            };
        }
        return BundleVerifyOutcome{
            ok: true,
            actual_index_checksum: res.actual_index_checksum,
            pack_traverse_outcome: res.pack_traverse_statistics ?? TraverseStatistics.zero(@as(u64, _.pack.dataLen())),
            err: PackError.ok(),
        };
    }
}

// =============================================================================
// Bundle Write to Directory (`gix_pack::bundle::write`)
// =============================================================================

/// Options for writing a `.pack` + `.idx` bundle pair to a directory (`gix_pack::bundle::write::Options`).
pub struct BundleWriteOptions {
    pub index_version: IndexVersion,
    pub object_hash: HashKind,

    pub static fn defaultOptions(object_hash: HashKind): BundleWriteOptions {
        return BundleWriteOptions{
            index_version: IndexVersion.V2,
            object_hash: object_hash,
        };
    }
}

/// Outcome returned by `writeBundleToDirectory` (`gix_pack::bundle::write::Outcome`).
pub struct BundleWriteOutcome {
    pub ok: bool,
    pub pack_checksum: ObjectId,
    pub index_checksum: ObjectId,
    pub num_objects: u32,
    pub pack_path: []u8,
    pub index_path: []u8,
    pub err: PackError,

    pub fn deinit(*_) {
        freeBytes(_.pack_path);
        freeBytes(_.index_path);
        _.pack_path = dupBytes("");
        _.index_path = dupBytes("");
    }

    /// Re-open the written bundle directly from disk.
    pub fn toBundle(object_hash: HashKind): OpenBundleResult {
        if (!_.ok || _.index_path.len == 0) {
            return OpenBundleResult.failure(PackError.fail(PackErrorKind.InvalidPath, "Bundle was not written to disk"));
        }
        return Bundle.at(_.index_path, object_hash);
    }
}

/// Stream a `.pack` byte buffer, generate its `.idx` file, and write both
/// `pack-<hex>.pack` and `pack-<hex>.idx` into `directory` (`gix_pack::Bundle::write_to_directory`).
pub fn writeBundleToDirectory(
    pack_bytes: []const u8,
    directory: []const u8,
    options: BundleWriteOptions,
    external_bases: (*const RefBaseMap)?,
    interrupt: *InterruptFlag,
): BundleWriteOutcome {
    let idx_res = writeIndexFromPackBytes(
        pack_bytes,
        options.index_version,
        options.object_hash,
        external_bases,
        interrupt,
    );
    if (!idx_res.ok) {
        return BundleWriteOutcome{
            ok: false,
            pack_checksum: ObjectId.nullId(options.object_hash),
            index_checksum: ObjectId.nullId(options.object_hash),
            num_objects: 0,
            pack_path: dupBytes(""),
            index_path: dupBytes(""),
            err: idx_res.err,
        };
    }
    defer idx_res.deinit();

    // Format `pack-<hex>.pack` and `pack-<hex>.idx`
    let hex_buf: [64]u8 = @splat(0);
    const hex = idx_res.pack_checksum.hexToBuf(hex_buf[0..64]);

    let pack_name = PackList<u8>.initCapacity(5 + hex.len + 5);
    defer pack_name.deinit();
    pack_name.pushSlice("pack-");
    pack_name.pushSlice(hex);
    pack_name.pushSlice(".pack");

    let idx_name = PackList<u8>.initCapacity(5 + hex.len + 4);
    defer idx_name.deinit();
    idx_name.pushSlice("pack-");
    idx_name.pushSlice(hex);
    idx_name.pushSlice(".idx");

    if (directory.len > 0 && !fsExists(directory)) {
        fsMkdir(directory) catch {};
    }

    const pack_path = joinPath(directory, pack_name.asSlice());
    const idx_path = joinPath(directory, idx_name.asSlice());

    fsWriteFileSync(pack_path, pack_bytes) catch {
        freeBytes(pack_path);
        freeBytes(idx_path);
        return BundleWriteOutcome{
            ok: false,
            pack_checksum: idx_res.pack_checksum,
            index_checksum: idx_res.index_checksum,
            num_objects: idx_res.num_objects,
            pack_path: dupBytes(""),
            index_path: dupBytes(""),
            err: PackError.fail(PackErrorKind.Io, "Failed to write .pack file to directory"),
        };
    };

    fsWriteFileSync(idx_path, idx_res.index_bytes) catch {
        freeBytes(pack_path);
        freeBytes(idx_path);
        return BundleWriteOutcome{
            ok: false,
            pack_checksum: idx_res.pack_checksum,
            index_checksum: idx_res.index_checksum,
            num_objects: idx_res.num_objects,
            pack_path: dupBytes(""),
            index_path: dupBytes(""),
            err: PackError.fail(PackErrorKind.Io, "Failed to write .idx file to directory"),
        };
    };

    return BundleWriteOutcome{
        ok: true,
        pack_checksum: idx_res.pack_checksum,
        index_checksum: idx_res.index_checksum,
        num_objects: idx_res.num_objects,
        pack_path: pack_path,
        index_path: idx_path,
        err: PackError.ok(),
    };
}
