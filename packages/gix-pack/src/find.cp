// Find / FindExt typed object lookup, MultiPackBundle (MIDX + packs), PackStore, cross-pack prefix disambiguation, and pack-from-store generation (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Prefix, Ordering } from "gix-hash";
import { ObjectKind, computeObjectId } from "gix-object";
import {
    Offset,
    PackId,
    EntryIndex,
    PackIndex,
    EntryRange,
    PackVersion,
    IndexVersion,
    PackList,
    PackError,
    PackErrorKind,
    Location,
    FindEntry,
    BundleFindResult,
    PrefixLookupOutcome,
    PrefixLookupStatus,
    TraverseStatistics,
    VerificationMode,
    TraversalAlgorithm,
    OutputEntryMode,
    InterruptFlag,
    ProgressCounter,
    compareObjectIds,
    dupBytes,
    freeBytes,
    joinPath,
    withExtension,
    pathParent,
} from "./types.cp";
import {
    PACK_HEADER_SIZE,
    EntryHeader,
    EntryHeaderKind,
    decodePackEntryFromBytes,
    deflateZlibAlloc,
    createDelta,
    computeCrc32,
} from "./data_entry.cp";
import {
    DataFile,
    DecodeHeaderOutcome,
    RefBaseMap,
} from "./data_file.cp";
import {
    CountObject,
    CountOptions,
    ObjectCounter,
    OutputEntry,
    PackBytesBuilder,
    BuiltPackResult,
    WrittenEntryMeta,
} from "./data_io.cp";
import {
    IndexFile,
    IndexEntry,
    PackOffsetEntry,
} from "./index_file.cp";
import {
    VerifyIntegrityOptions,
    verifyIndexIntegrity,
} from "./index_traverse.cp";
import {
    MultiIndexFile,
    MultiIndexEntry,
    MultiIndexPackLocation,
    verifyMultiIndexIntegrity,
} from "./multi_index.cp";
import {
    Bundle,
    OffsetAndOid,
    BundleVerifyOutcome,
} from "./bundle.cp";
import {
    DecodeCache,
    MemoryCappedObjectCache,
    CacheStats,
} from "./cache.cp";

// =============================================================================
// FindExt Typed Lookup Results (`gix_pack::FindExt`)
// =============================================================================

/// Result of a `FindExt` typed lookup (`findBlob`, `findTree`, `findCommit`, `findTag`).
pub struct TypedObjectResult {
    pub ok: bool,
    pub kind: ObjectKind,
    pub location: Location?,
    pub err: PackError,

    pub static fn success(kind: ObjectKind, loc: Location?): TypedObjectResult {
        return TypedObjectResult{
            ok: true,
            kind: kind,
            location: loc,
            err: PackError.ok(),
        };
    }

    pub static fn failure(err: PackError): TypedObjectResult {
        return TypedObjectResult{
            ok: false,
            kind: ObjectKind.Blob,
            location: null,
            err: err,
        };
    }
}

/// Outcome of a cross-pack prefix lookup across a `MultiPackBundle` or `PackStore`.
pub struct StorePrefixLookupResult {
    pub status: PrefixLookupStatus,
    pub oid: ObjectId,
    pub pack_id: PackId,

    pub static fn notFound(hash_kind: HashKind): StorePrefixLookupResult {
        return StorePrefixLookupResult{
            status: PrefixLookupStatus.NotFound,
            oid: ObjectId.nullId(hash_kind),
            pack_id: 0,
        };
    }

    pub static fn unique(oid: ObjectId, pack_id: PackId): StorePrefixLookupResult {
        return StorePrefixLookupResult{
            status: PrefixLookupStatus.Unique,
            oid: oid,
            pack_id: pack_id,
        };
    }

    pub static fn ambiguous(hash_kind: HashKind): StorePrefixLookupResult {
        return StorePrefixLookupResult{
            status: PrefixLookupStatus.Ambiguous,
            oid: ObjectId.nullId(hash_kind),
            pack_id: 0,
        };
    }
}

/// Summary statistics for verifying all packs in a `PackStore` or `MultiPackBundle`.
pub struct StoreVerifySummary {
    pub ok: bool,
    pub bundles_verified: u32,
    pub midx_verified: bool,
    pub aggregate_stats: TraverseStatistics,
    pub err: PackError,
}

// =============================================================================
// MultiPackBundle: MIDX + Backing DataFiles
// =============================================================================

/// Combines a `MultiIndexFile` with its corresponding `DataFile`s (in `pack_index` order)
/// to provide fast O(log N) multi-pack object lookups, header queries, and verification.
pub struct MultiPackBundle {
    pub midx: MultiIndexFile,
    pub packs: PackList<DataFile>,
    pub base_pack_id: PackId,

    pub static fn init(midx: MultiIndexFile, base_pack_id: PackId): MultiPackBundle {
        return MultiPackBundle{
            midx: midx,
            packs: PackList<DataFile>.initCapacity(@as(usize, midx.numIndices())),
            base_pack_id: base_pack_id,
        };
    }

    pub fn deinit(*_) {
        _.midx.deinit();
        let i: usize = 0;
        while (i < _.packs.len()) {
            if (p := _.packs.getPtr(i)) p.deinit();
            i += 1;
        }
        _.packs.deinit();
    }

    /// Attach a `DataFile` corresponding to the next `pack_index` in `midx`.
    pub fn addPack(*_, pack: DataFile): PackIndex {
        const idx: PackIndex = @as(PackIndex, @intCast(_.packs.len()));
        _.packs.push(pack);
        return idx;
    }

    pub fn numPacks(): usize {
        return _.packs.len();
    }

    pub fn numObjects(): EntryIndex {
        return _.midx.numObjects();
    }

    pub fn objectHash(): HashKind {
        return _.midx.objectHash();
    }

    /// Returns `true` if `oid` is indexed by this multi-pack bundle.
    pub fn contains(oid: ObjectId): bool {
        return _.midx.lookupIndex(oid) != null;
    }

    /// Build a `RefBaseMap` for a specific `pack_index` containing all entries from that pack.
    pub fn buildRefMapForPack(pack_index: PackIndex): RefBaseMap {
        let map = RefBaseMap.init();
        const n = _.midx.numObjects();
        let i: u32 = 0;
        while (i < n) {
            if (e := _.midx.entryAtIndex(i)) {
                if (e.pack_index == pack_index) {
                    map.addInPack(e.oid, e.pack_offset);
                }
            }
            i += 1;
        }
        return map;
    }

    /// Find and decode `oid` into `out_buf` using `cache`.
    pub fn findCached(oid: ObjectId, out_buf: *PackList<u8>, cache: *DecodeCache): BundleFindResult {
        const loc_info = _.midx.lookup(oid) ?? return BundleFindResult.notFound();
        const pidx: usize = @as(usize, loc_info.pack_index);
        if (pidx >= _.packs.len()) {
            return BundleFindResult.failure(
                PackError.fail(PackErrorKind.OutOfBounds, "MIDX pack_index exceeds attached DataFile count"),
            );
        }
        const pack = &_.packs.items.items[pidx];
        let ref_map = _.buildRefMapForPack(loc_info.pack_index);
        defer ref_map.deinit();

        const dec_res = pack.decodeAtOffset(loc_info.pack_offset, out_buf, cache, &ref_map);
        if (!dec_res.ok) {
            return BundleFindResult.failure(dec_res.err);
        }

        const entry_hdr = pack.entry(loc_info.pack_offset);
        const hlen: usize = if (eh := entry_hdr) eh.headerSize() else 0;
        const end_off: Offset = @as(Offset, @as(u64, loc_info.pack_offset) + @as(u64, hlen + dec_res.compressed_size));
        const loc = Location.new(_.base_pack_id + loc_info.pack_index, loc_info.pack_offset, end_off);
        return BundleFindResult.hit(
            dec_res.kind,
            loc,
            dec_res.num_deltas,
            dec_res.decompressed_size,
            dec_res.compressed_size,
        );
    }

    /// Find and decode `oid` without caching.
    pub fn find(oid: ObjectId, out_buf: *PackList<u8>): BundleFindResult {
        let never = DecodeCache.never();
        return _.findCached(oid, out_buf, &never);
    }

    /// Decode only the header (kind + object_size + chain length) of `oid`.
    pub fn findHeader(oid: ObjectId): DecodeHeaderOutcome {
        const loc_info = _.midx.lookup(oid) ?? return DecodeHeaderOutcome.failure(
            PackError.fail(PackErrorKind.NotFound, "Object not found in MultiPackBundle"),
        );
        const pidx: usize = @as(usize, loc_info.pack_index);
        if (pidx >= _.packs.len()) {
            return DecodeHeaderOutcome.failure(
                PackError.fail(PackErrorKind.OutOfBounds, "MIDX pack_index exceeds attached DataFile count"),
            );
        }
        const pack = &_.packs.items.items[pidx];
        const e = pack.entry(loc_info.pack_offset) ?? return DecodeHeaderOutcome.failure(
            PackError.atOffset(PackErrorKind.OutOfBounds, "MIDX pack offset out of bounds", loc_info.pack_offset),
        );
        let ref_map = _.buildRefMapForPack(loc_info.pack_index);
        defer ref_map.deinit();
        return pack.decodeHeader(e, &ref_map);
    }

    /// Look up raw pack entry bytes by `Location` if it belongs to one of this MIDX's packs.
    pub fn entryByLocation(loc: Location): FindEntry? {
        if (loc.pack_id < _.base_pack_id) return null;
        const rel: usize = @as(usize, loc.pack_id - _.base_pack_id);
        if (rel >= _.packs.len()) return null;
        const pack = &_.packs.items.items[rel];
        const slice = pack.entrySlice(loc.entry_range) ?? return null;
        return FindEntry.fromSlice(slice, pack.getVersion());
    }

    /// Look up an abbreviated hex `prefix` across the MIDX.
    pub fn lookupPrefix(prefix: Prefix): StorePrefixLookupResult {
        const res = _.midx.lookupPrefix(prefix);
        if (res.status == PrefixLookupStatus.NotFound) {
            return StorePrefixLookupResult.notFound(_.midx.objectHash());
        }
        if (res.status == PrefixLookupStatus.Ambiguous) {
            return StorePrefixLookupResult.ambiguous(_.midx.objectHash());
        }
        const entry = _.midx.entryAtIndex(res.entry_index) ?? return StorePrefixLookupResult.notFound(_.midx.objectHash());
        return StorePrefixLookupResult.unique(entry.oid, _.base_pack_id + entry.pack_index);
    }

    /// Verify MIDX integrity and all attached packfile trailing checksums.
    pub fn verifyIntegrity(progress: *ProgressCounter, interrupt: *InterruptFlag): StoreVerifySummary {
        const midx_chk = verifyMultiIndexIntegrity(&_.midx, progress, interrupt);
        if (!midx_chk.ok) {
            return StoreVerifySummary{
                ok: false,
                bundles_verified: 0,
                midx_verified: false,
                aggregate_stats: TraverseStatistics.zero(0),
                err: midx_chk.err,
            };
        }

        let agg = TraverseStatistics.zero(0);
        let i: usize = 0;
        while (i < _.packs.len()) {
            const p = &_.packs.items.items[i];
            const pchk = p.verifyChecksum(progress, interrupt);
            if (!pchk.ok) {
                return StoreVerifySummary{
                    ok: false,
                    bundles_verified: @as(u32, @intCast(i)),
                    midx_verified: true,
                    aggregate_stats: agg,
                    err: pchk.err,
                };
            }
            agg.pack_size += @as(u64, p.dataLen());
            i += 1;
        }

        return StoreVerifySummary{
            ok: true,
            bundles_verified: @as(u32, @intCast(_.packs.len())),
            midx_verified: true,
            aggregate_stats: agg,
            err: PackError.ok(),
        };
    }
}

// =============================================================================
// PackStore: Unified Find + FindExt Implementation across Bundles, MIDX, & Caches
// =============================================================================

/// Multi-pack object finder implementing `gix_pack::Find` and `gix_pack::FindExt`,
/// backed by any number of `Bundle`s, optional `MultiPackBundle`s, an optional `DecodeCache`,
/// and an optional full-object `MemoryCappedObjectCache`.
pub struct PackStore {
    pub object_hash: HashKind,
    pub bundles: PackList<Bundle>,
    pub multi_bundles: PackList<MultiPackBundle>,
    pub decode_cache: DecodeCache,
    pub object_cache: MemoryCappedObjectCache,
    pub use_object_cache: bool,
    next_pack_id: PackId,

    /// Create an empty `PackStore` with a 16 MiB decode cache and optional object cache.
    pub static fn init(object_hash: HashKind): PackStore {
        return PackStore{
            object_hash: object_hash,
            bundles: PackList<Bundle>.init(),
            multi_bundles: PackList<MultiPackBundle>.init(),
            decode_cache: DecodeCache.memoryCapped(16 * 1024 * 1024),
            object_cache: MemoryCappedObjectCache.new(1),
            use_object_cache: false,
            next_pack_id: 1,
        };
    }

    /// Create a `PackStore` with explicit decode cache and object cache byte budgets.
    pub static fn withCaches(
        object_hash: HashKind,
        decode_cache_bytes: usize,
        object_cache_bytes: usize,
    ): PackStore {
        const dc = if (decode_cache_bytes > 0)
            DecodeCache.memoryCapped(decode_cache_bytes)
        else
            DecodeCache.never();
        return PackStore{
            object_hash: object_hash,
            bundles: PackList<Bundle>.init(),
            multi_bundles: PackList<MultiPackBundle>.init(),
            decode_cache: dc,
            object_cache: MemoryCappedObjectCache.new(if (object_cache_bytes > 0) object_cache_bytes else 1),
            use_object_cache: object_cache_bytes > 0,
            next_pack_id: 1,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.bundles.len()) {
            if (b := _.bundles.getPtr(i)) b.deinit();
            i += 1;
        }
        _.bundles.deinit();

        i = 0;
        while (i < _.multi_bundles.len()) {
            if (mb := _.multi_bundles.getPtr(i)) mb.deinit();
            i += 1;
        }
        _.multi_bundles.deinit();

        _.decode_cache.deinit();
        _.object_cache.deinit();
    }

    /// Add an opened `Bundle`, assigning it a unique stable `PackId`.
    pub fn addBundle(*_, bundle_in: Bundle): PackId {
        const pid = _.next_pack_id;
        _.next_pack_id += 1;
        const idx = _.bundles.len();
        _.bundles.push(bundle_in);
        _.bundles.items.items[idx].pack.id = pid;
        return pid;
    }

    /// Add an opened `MultiPackBundle`, reserving stable `PackId`s for each of its packs.
    pub fn addMultiPackBundle(*_, mb_in: MultiPackBundle): PackId {
        const base = _.next_pack_id;
        const idx = _.multi_bundles.len();
        _.multi_bundles.push(mb_in);
        _.multi_bundles.items.items[idx].base_pack_id = base;
        let i: usize = 0;
        while (i < _.multi_bundles.items.items[idx].packs.len()) {
            _.multi_bundles.items.items[idx].packs.items.items[i].id = base + @as(PackId, @intCast(i));
            i += 1;
        }
        _.next_pack_id += @as(PackId, @intCast(if (_.multi_bundles.items.items[idx].packs.len() > 0) _.multi_bundles.items.items[idx].packs.len() else 1));
        return base;
    }

    pub fn numBundles(): usize {
        return _.bundles.len();
    }

    pub fn numMultiBundles(): usize {
        return _.multi_bundles.len();
    }

    /// `Find::contains`: returns `true` if `oid` exists in any loaded bundle or MIDX.
    pub fn contains(oid: ObjectId): bool {
        let i: usize = 0;
        while (i < _.multi_bundles.len()) {
            if (_.multi_bundles.items.items[i].contains(oid)) return true;
            i += 1;
        }
        i = 0;
        while (i < _.bundles.len()) {
            if (_.bundles.items.items[i].contains(oid)) return true;
            i += 1;
        }
        return false;
    }

    /// `Find::try_find_cached`: look up `oid` across object cache, MIDXs, and bundles using an explicit `DecodeCache`.
    pub fn tryFindCached(*_, oid: ObjectId, out_buf: *PackList<u8>, cache: *DecodeCache): BundleFindResult {
        if (_.use_object_cache) {
            if (hit_kind := _.object_cache.get(oid, out_buf)) {
                return BundleFindResult.hit(hit_kind, null, 0, @as(u64, out_buf.len()), 0);
            }
        }

        let i: usize = 0;
        while (i < _.multi_bundles.len()) {
            const res = _.multi_bundles.items.items[i].findCached(oid, out_buf, cache);
            if (!res.isOk() || res.found) {
                if (res.found && _.use_object_cache) {
                    _.object_cache.put(oid, res.kind, out_buf.asSlice());
                }
                return res;
            }
            i += 1;
        }

        i = 0;
        while (i < _.bundles.len()) {
            const res = _.bundles.items.items[i].findCached(oid, out_buf, cache);
            if (!res.isOk() || res.found) {
                if (res.found && _.use_object_cache) {
                    _.object_cache.put(oid, res.kind, out_buf.asSlice());
                }
                return res;
            }
            i += 1;
        }

        return BundleFindResult.notFound();
    }

    /// `Find::try_find`: look up `oid` using the store's built-in `decode_cache`.
    pub fn tryFind(*_, oid: ObjectId, out_buf: *PackList<u8>): BundleFindResult {
        if (_.use_object_cache) {
            if (hit_kind := _.object_cache.get(oid, out_buf)) {
                return BundleFindResult.hit(hit_kind, null, 0, @as(u64, out_buf.len()), 0);
            }
        }

        let i: usize = 0;
        while (i < _.multi_bundles.len()) {
            const res = _.multi_bundles.items.items[i].findCached(oid, out_buf, &_.decode_cache);
            if (!res.isOk() || res.found) {
                if (res.found && _.use_object_cache) {
                    _.object_cache.put(oid, res.kind, out_buf.asSlice());
                }
                return res;
            }
            i += 1;
        }

        i = 0;
        while (i < _.bundles.len()) {
            const res = _.bundles.items.items[i].findCached(oid, out_buf, &_.decode_cache);
            if (!res.isOk() || res.found) {
                if (res.found && _.use_object_cache) {
                    _.object_cache.put(oid, res.kind, out_buf.asSlice());
                }
                return res;
            }
            i += 1;
        }

        return BundleFindResult.notFound();
    }

    /// Decode only the header (kind + object_size + delta chain depth) of `oid`.
    pub fn findHeader(oid: ObjectId): DecodeHeaderOutcome {
        let i: usize = 0;
        while (i < _.multi_bundles.len()) {
            const res = _.multi_bundles.items.items[i].findHeader(oid);
            if (res.ok || res.err.kind != PackErrorKind.NotFound) return res;
            i += 1;
        }
        i = 0;
        while (i < _.bundles.len()) {
            const res = _.bundles.items.items[i].findHeader(oid);
            if (res.ok || res.err.kind != PackErrorKind.NotFound) return res;
            i += 1;
        }
        return DecodeHeaderOutcome.failure(PackError.fail(PackErrorKind.NotFound, "Object not found in PackStore"));
    }

    /// `Find::location_by_oid`: locate `oid`'s pack range without decompressing its payload.
    pub fn locationByOid(oid: ObjectId): Location? {
        let i: usize = 0;
        while (i < _.bundles.len()) {
            if (loc := _.bundles.items.items[i].locationByOid(oid)) return loc;
            i += 1;
        }
        return null;
    }

    /// `Find::entry_by_location`: fetch raw compressed pack entry bytes for `loc`.
    pub fn entryByLocation(loc: Location): FindEntry? {
        let i: usize = 0;
        while (i < _.bundles.len()) {
            if (e := _.bundles.items.items[i].entryByLocation(loc)) return e;
            i += 1;
        }
        i = 0;
        while (i < _.multi_bundles.len()) {
            if (e := _.multi_bundles.items.items[i].entryByLocation(loc)) return e;
            i += 1;
        }
        return null;
    }

    /// `Find::pack_offsets_and_oid`: return all `(offset, oid)` pairs for `pack_id`.
    pub fn packOffsetsAndOid(pack_id: PackId, out: *PackList<OffsetAndOid>): bool {
        let i: usize = 0;
        while (i < _.bundles.len()) {
            if (_.bundles.items.items[i].packId() == pack_id) {
                _.bundles.items.items[i].packOffsetsAndOid(out);
                return true;
            }
            i += 1;
        }
        return false;
    }

    // -------------------------------------------------------------------------
    // `FindExt` Typed Lookups
    // -------------------------------------------------------------------------

    /// `FindExt::find`: find `oid` or return a `NotFound` error.
    pub fn findObject(*_, oid: ObjectId, out_buf: *PackList<u8>): TypedObjectResult {
        const res = _.tryFind(oid, out_buf);
        if (!res.isOk()) return TypedObjectResult.failure(res.err);
        if (!res.found) {
            return TypedObjectResult.failure(PackError.fail(PackErrorKind.NotFound, "Object could not be found in PackStore"));
        }
        return TypedObjectResult.success(res.kind, res.location);
    }

    fn findWithExpectedKind(*_, oid: ObjectId, expected: ObjectKind, out_buf: *PackList<u8>): TypedObjectResult {
        const res = _.findObject(oid, out_buf);
        if (!res.ok) return res;
        if (res.kind != expected) {
            return TypedObjectResult.failure(
                PackError.fail(PackErrorKind.WrongObjectKind, "Found object does not match expected Git object kind"),
            );
        }
        return res;
    }

    /// `FindExt::find_blob`: decode `oid` into `out_buf`, failing with `WrongObjectKind` if not a Blob.
    pub fn findBlob(*_, oid: ObjectId, out_buf: *PackList<u8>): TypedObjectResult {
        return _.findWithExpectedKind(oid, ObjectKind.Blob, out_buf);
    }

    /// `FindExt::find_tree`: decode `oid` into `out_buf`, failing with `WrongObjectKind` if not a Tree.
    pub fn findTree(*_, oid: ObjectId, out_buf: *PackList<u8>): TypedObjectResult {
        return _.findWithExpectedKind(oid, ObjectKind.Tree, out_buf);
    }

    /// `FindExt::find_commit`: decode `oid` into `out_buf`, failing with `WrongObjectKind` if not a Commit.
    pub fn findCommit(*_, oid: ObjectId, out_buf: *PackList<u8>): TypedObjectResult {
        return _.findWithExpectedKind(oid, ObjectKind.Commit, out_buf);
    }

    /// `FindExt::find_tag`: decode `oid` into `out_buf`, failing with `WrongObjectKind` if not a Tag.
    pub fn findTag(*_, oid: ObjectId, out_buf: *PackList<u8>): TypedObjectResult {
        return _.findWithExpectedKind(oid, ObjectKind.Tag, out_buf);
    }

    // -------------------------------------------------------------------------
    // Cross-pack Prefix Lookup & Disambiguation
    // -------------------------------------------------------------------------

    /// Look up `prefix` across all loaded `MultiPackBundle`s and `Bundle`s.
    /// Returns `Ambiguous` if two distinct OIDs match `prefix` (even across different packs).
    pub fn lookupPrefix(prefix: Prefix): StorePrefixLookupResult {
        let matched_oid: ObjectId? = null;
        let matched_pack: u32 = 0;

        let i: usize = 0;
        while (i < _.multi_bundles.len()) {
            const r = _.multi_bundles.items.items[i].lookupPrefix(prefix);
            if (r.status == PrefixLookupStatus.Ambiguous) {
                return StorePrefixLookupResult.ambiguous(_.object_hash);
            }
            if (r.status == PrefixLookupStatus.Unique) {
                if (prev := matched_oid) {
                    if (!prev.eql(r.oid)) {
                        return StorePrefixLookupResult.ambiguous(_.object_hash);
                    }
                } else {
                    matched_oid = r.oid;
                    matched_pack = r.pack_id;
                }
            }
            i += 1;
        }

        i = 0;
        while (i < _.bundles.len()) {
            const b = &_.bundles.items.items[i];
            const r = b.lookupPrefix(prefix);
            if (r.status == PrefixLookupStatus.Ambiguous) {
                return StorePrefixLookupResult.ambiguous(_.object_hash);
            }
            if (r.status == PrefixLookupStatus.Unique) {
                if (oid := b.index.oidAtIndex(r.entry_index)) {
                    if (prev := matched_oid) {
                        if (!prev.eql(oid)) {
                            return StorePrefixLookupResult.ambiguous(_.object_hash);
                        }
                    } else {
                        matched_oid = oid;
                        matched_pack = b.packId();
                    }
                }
            }
            i += 1;
        }

        if (found := matched_oid) {
            return StorePrefixLookupResult.unique(found, matched_pack);
        }
        return StorePrefixLookupResult.notFound(_.object_hash);
    }

    /// Compute the shortest unique hex prefix length (>= `min_hex_len`) for `oid` across the entire store.
    pub fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize? {
        if (!_.contains(oid)) return null;
        const max_hex = _.object_hash.lenInHex();
        let needed: usize = if (min_hex_len < 4) 4 else min_hex_len;
        if (needed > max_hex) needed = max_hex;

        // Check each bundle and MIDX and take the maximum required length
        let i: usize = 0;
        while (i < _.multi_bundles.len()) {
            if (n := _.multi_bundles.items.items[i].midx.disambiguatePrefix(oid, needed)) {
                if (n > needed) needed = n;
            }
            i += 1;
        }
        i = 0;
        while (i < _.bundles.len()) {
            if (n := _.bundles.items.items[i].disambiguatePrefix(oid, needed)) {
                if (n > needed) needed = n;
            }
            i += 1;
        }

        // Verify cross-pack uniqueness by widening prefix until lookupPrefix is Unique
        let hex_buf: [64]u8 = @splat(0);
        const full_hex = oid.hexToBuf(hex_buf[0..64]);
        while (needed < max_hex) {
            const p_res = Prefix.fromHex(full_hex[0..needed]);
            if (p_res.ok) {
                const lr = _.lookupPrefix(p_res.value);
                if (lr.status == PrefixLookupStatus.Unique) {
                    return needed;
                }
            }
            needed += 1;
        }
        return max_hex;
    }

    // -------------------------------------------------------------------------
    // Repacking / Pack Generation from Store
    // -------------------------------------------------------------------------

    /// Generate a new self-contained `.pack` buffer containing all objects in `oids` fetched from this store.
    pub fn buildPackFromOids(*_, oids: []const ObjectId, version: PackVersion): BuiltPackResult {
        let counter = ObjectCounter.init(CountOptions.defaultOptions());
        defer counter.deinit();

        let i: usize = 0;
        while (i < oids.len) {
            const id = oids[i];
            if (loc := _.locationByOid(id)) {
                * = counter.add(CountObject.fromPacked(id, loc));
            } else {
                * = counter.add(CountObject.loose(id));
            }
            i += 1;
        }
        counter.sortForPackLocality();

        let builder = PackBytesBuilder.init(version, _.object_hash);
        defer builder.deinit();

        let tmp_buf = PackList<u8>.init();
        defer tmp_buf.deinit();

        i = 0;
        while (i < counter.objects.len()) {
            const co = counter.objects.items.items[i];
            const found = _.tryFind(co.id, &tmp_buf);
            if (!found.isOk()) {
                return BuiltPackResult{
                    ok: false,
                    pack_bytes: dupBytes(""),
                    checksum: ObjectId.nullId(_.object_hash),
                    entries: PackList<WrittenEntryMeta>.init(),
                    stats: builder.stats,
                    err: found.err,
                };
            }
            if (!found.found) {
                return BuiltPackResult{
                    ok: false,
                    pack_bytes: dupBytes(""),
                    checksum: ObjectId.nullId(_.object_hash),
                    entries: PackList<WrittenEntryMeta>.init(),
                    stats: builder.stats,
                    err: PackError.fail(PackErrorKind.NotFound, "Requested OID for pack generation not found in store"),
                };
            }
            if (builder.addObject(found.kind, tmp_buf.asSlice()) == null) {
                return BuiltPackResult{
                    ok: false,
                    pack_bytes: dupBytes(""),
                    checksum: ObjectId.nullId(_.object_hash),
                    entries: PackList<WrittenEntryMeta>.init(),
                    stats: builder.stats,
                    err: PackError.fail(PackErrorKind.CorruptZlib, "Failed to compress object during pack generation"),
                };
            }
            i += 1;
        }

        return builder.build();
    }

    // -------------------------------------------------------------------------
    // Full Store Integrity Verification
    // -------------------------------------------------------------------------

    /// Verify every `Bundle` and `MultiPackBundle` loaded in this store.
    pub fn verifyAll(
        *_,
        options: VerifyIntegrityOptions,
        progress: *ProgressCounter,
        interrupt: *InterruptFlag,
    ): StoreVerifySummary {
        let agg = TraverseStatistics.zero(0);
        let verified_count: u32 = 0;

        let i: usize = 0;
        while (i < _.bundles.len()) {
            const res = _.bundles.items.items[i].verifyIntegrity(&_.decode_cache, options, progress, interrupt);
            if (!res.ok) {
                return StoreVerifySummary{
                    ok: false,
                    bundles_verified: verified_count,
                    midx_verified: false,
                    aggregate_stats: agg,
                    err: res.err,
                };
            }
            agg.merge(res.pack_traverse_outcome);
            agg.pack_size += res.pack_traverse_outcome.pack_size;
            verified_count += 1;
            i += 1;
        }

        let midx_ok = true;
        i = 0;
        while (i < _.multi_bundles.len()) {
            const res = _.multi_bundles.items.items[i].verifyIntegrity(progress, interrupt);
            if (!res.ok) {
                return StoreVerifySummary{
                    ok: false,
                    bundles_verified: verified_count,
                    midx_verified: false,
                    aggregate_stats: agg,
                    err: res.err,
                };
            }
            agg.pack_size += res.aggregate_stats.pack_size;
            i += 1;
        }

        return StoreVerifySummary{
            ok: true,
            bundles_verified: verified_count,
            midx_verified: midx_ok,
            aggregate_stats: agg,
            err: PackError.ok(),
        };
    }

    pub fn decodeCacheStats(): CacheStats {
        return _.decode_cache.stats();
    }

    pub fn objectCacheStats(): CacheStats {
        return _.object_cache.stats;
    }
}
