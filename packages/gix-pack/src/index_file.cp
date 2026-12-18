// Pack index (.idx v1 and v2) parsing, lookup, prefix disambiguation, encoding, and generation from pack bytes (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Prefix, Ordering, Hasher, hasher, compareBytes } from "gix-hash";
import { ObjectKind, computeObjectId } from "gix-object";
import {
    Offset,
    EntryIndex,
    FAN_LEN,
    IndexVersion,
    PackList,
    PackError,
    PackErrorKind,
    PrefixLookupOutcome,
    PrefixLookupStatus,
    InputMode,
    InputCompressionMode,
    InterruptFlag,
    ProgressCounter,
    readBeU32,
    readBeU64,
    pushBeU32,
    pushBeU64,
    fanIsMonotonicallyIncreasing,
    compareObjectIds,
    dupBytes,
    freeBytes,
    readAllFileBytes,
} from "./types.cp";
import {
    PACK_HEADER_SIZE,
    EntryHeaderKind,
} from "./data_entry.cp";
import {
    DataFile,
    RefBaseMap,
} from "./data_file.cp";
import {
    BytesToEntriesIter,
} from "./data_io.cp";
import {
    DecodeCache,
} from "./cache.cp";

/// 4-byte magic signature at the start of a pack index v2 file (`\xfftOc`).
pub const IDX_V2_SIGNATURE: [4]u8 = [0xff, 't', 'O', 'c'];

/// Byte size of the 256-entry fanout table (`256 * 4`).
pub const IDX_FANOUT_BYTE_SIZE: usize = FAN_LEN * 4;

/// High bit set in v2 32-bit offset table to indicate a 64-bit large offset index.
pub const IDX_LARGE_OFFSET_FLAG: u32 = 0x80000000;

/// Single entry inside a pack index file (`gix_pack::index::Entry`).
pub struct IndexEntry {
    /// The hash digest of the object.
    pub oid: ObjectId,
    /// The byte offset of the object's entry header in the `.pack` file.
    pub pack_offset: Offset,
    /// CRC32 of the raw pack entry (0 for v1 index files which do not store CRC32).
    pub crc32: u32?,

    pub static fn new(oid: ObjectId, pack_offset: Offset, crc32_val: u32?): IndexEntry {
        return IndexEntry{
            oid: oid,
            pack_offset: pack_offset,
            crc32: crc32_val,
        };
    }

    pub fn eql(other: IndexEntry): bool {
        if (!_.oid.eql(other.oid)) return false;
        if (_.pack_offset != other.pack_offset) return false;
        if (a := _.crc32) {
            if (b := other.crc32) return a == b;
            return false;
        }
        return other.crc32 == null;
    }
}

/// Pack offset paired with its object ID, index entry ID, and optional CRC32.
pub struct PackOffsetEntry {
    pub pack_offset: Offset,
    pub oid: ObjectId,
    pub entry_index: EntryIndex,
    pub crc32: u32,
}

/// Result of opening an `IndexFile`.
pub struct OpenIndexFileResult {
    pub ok: bool,
    pub file: IndexFile,
    pub err: PackError,

    pub static fn success(f: IndexFile): OpenIndexFileResult {
        return OpenIndexFileResult{ ok: true, file: f, err: PackError.ok() };
    }

    pub static fn failure(err: PackError): OpenIndexFileResult {
        return OpenIndexFileResult{
            ok: false,
            file: IndexFile.empty(),
            err: err,
        };
    }
}

/// Result of encoding an index file into bytes.
pub struct EncodeIndexResult {
    pub ok: bool,
    pub index_bytes: []u8,
    pub index_checksum: ObjectId,
    pub num_objects: u32,
    pub err: PackError,

    pub fn deinit(*_) {
        freeBytes(_.index_bytes);
        _.index_bytes = dupBytes("");
    }
}

/// Result of generating an `.idx` file directly from a `.pack` buffer.
pub struct WriteIndexFromPackResult {
    pub ok: bool,
    pub index_bytes: []u8,
    pub index_checksum: ObjectId,
    pub pack_checksum: ObjectId,
    pub num_objects: u32,
    pub err: PackError,

    pub fn deinit(*_) {
        freeBytes(_.index_bytes);
        _.index_bytes = dupBytes("");
    }
}

/// A Git pack index file (`.idx` v1 or v2) loaded into memory (`gix_pack::index::File`).
pub struct IndexFile {
    data: []u8,
    path: []u8,
    version: IndexVersion,
    num_objects: u32,
    fan: [256]u32,
    hash_len: usize,
    object_hash: HashKind,

    pub static fn empty(): IndexFile {
        return IndexFile{
            data: dupBytes(""),
            path: dupBytes(""),
            version: IndexVersion.V2,
            num_objects: 0,
            fan: @splat(0),
            hash_len: 20,
            object_hash: HashKind.Sha1,
        };
    }

    /// Open a pack index file from disk at `path`.
    pub static fn at(path: []const u8, object_hash: HashKind): OpenIndexFileResult {
        const raw = readAllFileBytes(path) ?? return OpenIndexFileResult.failure(
            PackError.fail(PackErrorKind.Io, "Could not read pack index file from disk"),
        );
        return IndexFile.fromOwnedBytes(raw, path, object_hash);
    }

    /// Parse a pack index file from an in-memory byte slice (copied).
    pub static fn fromBytes(bytes: []const u8, path: []const u8, object_hash: HashKind): OpenIndexFileResult {
        return IndexFile.fromOwnedBytes(dupBytes(bytes), path, object_hash);
    }

    static fn fromOwnedBytes(raw: []u8, path: []const u8, object_hash: HashKind): OpenIndexFileResult {
        const hlen = object_hash.lenInBytes();
        const trailer_len = hlen * 2;

        if (raw.len < IDX_FANOUT_BYTE_SIZE + trailer_len) {
            freeBytes(raw);
            return OpenIndexFileResult.failure(
                PackError.fail(PackErrorKind.CorruptIndex, "Pack index file is too short"),
            );
        }

        let ver = IndexVersion.V1;
        let fan_start: usize = 0;

        if (raw[0] == IDX_V2_SIGNATURE[0] && raw[1] == IDX_V2_SIGNATURE[1] &&
            raw[2] == IDX_V2_SIGNATURE[2] && raw[3] == IDX_V2_SIGNATURE[3])
        {
            if (raw.len < 8 + IDX_FANOUT_BYTE_SIZE + trailer_len) {
                freeBytes(raw);
                return OpenIndexFileResult.failure(
                    PackError.fail(PackErrorKind.CorruptIndex, "Pack index v2 file is truncated"),
                );
            }
            const ver_num = readBeU32(raw, 4);
            if (ver_num != 2) {
                freeBytes(raw);
                return OpenIndexFileResult.failure(
                    PackError.mismatch(PackErrorKind.UnsupportedVersion, "Unsupported pack index version", 2, @as(u64, ver_num)),
                );
            }
            ver = IndexVersion.V2;
            fan_start = 8;
        } else {
            // V1 index only supports SHA-1 (20-byte hashes)
            if (object_hash != HashKind.Sha1) {
                freeBytes(raw);
                return OpenIndexFileResult.failure(
                    PackError.fail(PackErrorKind.UnsupportedVersion, "Pack index v1 only supports SHA-1"),
                );
            }
            ver = IndexVersion.V1;
            fan_start = 0;
        }

        let fan: [256]u32 = @splat(0);
        let i: usize = 0;
        while (i < FAN_LEN) {
            fan[i] = readBeU32(raw, fan_start + i * 4);
            i += 1;
        }
        if (!fanIsMonotonicallyIncreasing(fan[0..FAN_LEN])) {
            freeBytes(raw);
            return OpenIndexFileResult.failure(
                PackError.fail(PackErrorKind.CorruptFanout, "Pack index fanout table is not monotonically increasing"),
            );
        }

        const num_objects = fan[255];
        const n: usize = @as(usize, num_objects);

        if (ver == IndexVersion.V1) {
            const expected_size = IDX_FANOUT_BYTE_SIZE + n * (4 + hlen) + trailer_len;
            if (raw.len != expected_size) {
                freeBytes(raw);
                return OpenIndexFileResult.failure(
                    PackError.mismatch(
                        PackErrorKind.CorruptIndex,
                        "Pack index v1 file size does not match object count",
                        @as(u64, expected_size),
                        @as(u64, raw.len),
                    ),
                );
            }
        } else {
            const min_v2_size = 8 + IDX_FANOUT_BYTE_SIZE + n * (hlen + 4 + 4) + trailer_len;
            if (raw.len < min_v2_size) {
                freeBytes(raw);
                return OpenIndexFileResult.failure(
                    PackError.mismatch(
                        PackErrorKind.CorruptIndex,
                        "Pack index v2 file is shorter than required tables",
                        @as(u64, min_v2_size),
                        @as(u64, raw.len),
                    ),
                );
            }
            const extra = raw.len - min_v2_size;
            if ((extra % 8) != 0) {
                freeBytes(raw);
                return OpenIndexFileResult.failure(
                    PackError.fail(PackErrorKind.CorruptIndex, "Pack index v2 64-bit offset table size is not a multiple of 8"),
                );
            }
        }

        return OpenIndexFileResult.success(IndexFile{
            data: raw,
            path: dupBytes(path),
            version: ver,
            num_objects: num_objects,
            fan: fan,
            hash_len: hlen,
            object_hash: object_hash,
        });
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        freeBytes(_.path);
        _.data = dupBytes("");
        _.path = dupBytes("");
    }

    pub fn getVersion(): IndexVersion {
        return _.version;
    }

    pub fn getPath(): []const u8 {
        return _.path;
    }

    pub fn rawBytes(): []const u8 {
        return _.data;
    }

    pub fn numObjects(): EntryIndex {
        return _.num_objects;
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    pub fn fanout(): [256]u32 {
        return _.fan;
    }

    /// Return the checksum of the corresponding `.pack` file (second-to-last hash in the `.idx` trailer).
    pub fn packChecksum(): ObjectId {
        const hlen = _.hash_len;
        if (_.data.len < hlen * 2) return ObjectId.nullId(_.object_hash);
        const start = _.data.len - hlen * 2;
        return ObjectId.tryFromBytes(_.data[start..start + hlen]) ?? ObjectId.nullId(_.object_hash);
    }

    /// Return the checksum of this `.idx` file itself (last hash in the `.idx` trailer).
    pub fn indexChecksum(): ObjectId {
        const hlen = _.hash_len;
        if (_.data.len < hlen) return ObjectId.nullId(_.object_hash);
        const start = _.data.len - hlen;
        return ObjectId.tryFromBytes(_.data[start.._.data.len]) ?? ObjectId.nullId(_.object_hash);
    }

    fn v2OidsStart(): usize {
        return 8 + IDX_FANOUT_BYTE_SIZE;
    }

    fn v2CrcStart(): usize {
        return _.v2OidsStart() + @as(usize, _.num_objects) * _.hash_len;
    }

    fn v2Offsets32Start(): usize {
        return _.v2CrcStart() + @as(usize, _.num_objects) * 4;
    }

    fn v2Offsets64Start(): usize {
        return _.v2Offsets32Start() + @as(usize, _.num_objects) * 4;
    }

    fn v2NumLargeOffsets(): usize {
        const start = _.v2Offsets64Start();
        const end = _.data.len - _.hash_len * 2;
        if (end <= start) return 0;
        return (end - start) / 8;
    }

    /// Return the raw OID byte slice for entry `index`, or `null` if out of bounds.
    pub fn oidSliceAtIndex(index: EntryIndex): ([]const u8)? {
        if (index >= _.num_objects) return null;
        const idx: usize = @as(usize, index);
        if (_.version == IndexVersion.V1) {
            const off = IDX_FANOUT_BYTE_SIZE + idx * (4 + _.hash_len) + 4;
            return _.data[off..off + _.hash_len];
        }
        const off = _.v2OidsStart() + idx * _.hash_len;
        return _.data[off..off + _.hash_len];
    }

    /// Return the `ObjectId` at `index`, or `null` if out of bounds.
    pub fn oidAtIndex(index: EntryIndex): ObjectId? {
        const slice = _.oidSliceAtIndex(index) ?? return null;
        return ObjectId.tryFromBytes(slice);
    }

    /// Return the pack byte offset for entry `index`, or `null` if out of bounds or corrupt large offset.
    pub fn packOffsetAtIndex(index: EntryIndex): Offset? {
        if (index >= _.num_objects) return null;
        const idx: usize = @as(usize, index);
        if (_.version == IndexVersion.V1) {
            const off = IDX_FANOUT_BYTE_SIZE + idx * (4 + _.hash_len);
            return @as(Offset, readBeU32(_.data, off));
        }
        const off32_pos = _.v2Offsets32Start() + idx * 4;
        const raw32 = readBeU32(_.data, off32_pos);
        if ((raw32 & IDX_LARGE_OFFSET_FLAG) == 0) {
            return @as(Offset, raw32);
        }
        const large_idx: usize = @as(usize, raw32 & ~IDX_LARGE_OFFSET_FLAG);
        if (large_idx >= _.v2NumLargeOffsets()) return null;
        const off64_pos = _.v2Offsets64Start() + large_idx * 8;
        return @as(Offset, readBeU64(_.data, off64_pos));
    }

    /// Return the CRC32 for entry `index` (always `null` for v1 index files).
    pub fn crc32AtIndex(index: EntryIndex): u32? {
        if (index >= _.num_objects) return null;
        if (_.version == IndexVersion.V1) return null;
        const pos = _.v2CrcStart() + @as(usize, index) * 4;
        return readBeU32(_.data, pos);
    }

    /// Return the full `IndexEntry` at `index`.
    pub fn entryAtIndex(index: EntryIndex): IndexEntry? {
        const oid = _.oidAtIndex(index) ?? return null;
        const pack_off = _.packOffsetAtIndex(index) ?? return null;
        const crc = _.crc32AtIndex(index);
        return IndexEntry.new(oid, pack_off, crc);
    }

    /// Binary search for exact `oid`, returning its `EntryIndex` if present.
    pub fn lookupIndex(oid: ObjectId): EntryIndex? {
        if (_.num_objects == 0) return null;
        const first: usize = @as(usize, oid.firstByte());
        let lo: u32 = if (first == 0) 0 else _.fan[first - 1];
        let hi: u32 = _.fan[first];
        const target = oid.asSlice();

        while (lo < hi) {
            const mid: u32 = lo + (hi - lo) / 2;
            const cur = _.oidSliceAtIndex(mid) ?? return null;
            const cmp = compareBytes(cur, target);
            if (cmp == Ordering.Equal) return mid;
            if (cmp == Ordering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Look up `oid` and return its pack byte offset, or `null` if not found.
    pub fn lookup(oid: ObjectId): Offset? {
        const idx = _.lookupIndex(oid) ?? return null;
        return _.packOffsetAtIndex(idx);
    }

    /// Look up an abbreviated hex `prefix` in the index, detecting unique vs ambiguous matches
    /// (`gix_pack::index::File::lookup_prefix`).
    pub fn lookupPrefix(prefix: Prefix): PrefixLookupOutcome {
        if (_.num_objects == 0) return PrefixLookupOutcome.notFound();
        const first: usize = @as(usize, prefix.asObjectId().firstByte());
        let lo: u32 = if (first == 0) 0 else _.fan[first - 1];
        let hi: u32 = _.fan[first];
        if (lo >= hi) return PrefixLookupOutcome.notFound();

        // Lower-bound binary search for first OID >= prefix
        let search_lo = lo;
        let search_hi = hi;
        while (search_lo < search_hi) {
            const mid = search_lo + (search_hi - search_lo) / 2;
            const cur = _.oidSliceAtIndex(mid) ?? return PrefixLookupOutcome.notFound();
            const cmp = prefix.cmpOid(Oid.fromBytesUnchecked(cur));
            if (cmp == Ordering.Greater) {
                // prefix > cur => cur < prefix
                search_lo = mid + 1;
            } else {
                search_hi = mid;
            }
        }

        if (search_lo >= hi) return PrefixLookupOutcome.notFound();
        const first_slice = _.oidSliceAtIndex(search_lo) ?? return PrefixLookupOutcome.notFound();
        if (prefix.cmpOid(Oid.fromBytesUnchecked(first_slice)) != Ordering.Equal) {
            return PrefixLookupOutcome.notFound();
        }
        // Check if the next entry also matches the prefix => Ambiguous
        if (search_lo + 1 < hi) {
            const next_slice = _.oidSliceAtIndex(search_lo + 1) ?? return PrefixLookupOutcome.unique(search_lo);
            if (prefix.cmpOid(Oid.fromBytesUnchecked(next_slice)) == Ordering.Equal) {
                return PrefixLookupOutcome.ambiguous();
            }
        }
        return PrefixLookupOutcome.unique(search_lo);
    }

    /// Compute the shortest unique hex prefix length (>= `min_hex_len`) for `oid` within this index
    /// (`gix_pack::index::File::disambiguate_prefix`).
    pub fn disambiguatePrefix(oid: ObjectId, min_hex_len: usize): usize? {
        const idx = _.lookupIndex(oid) ?? return null;
        const max_hex = _.hash_len * 2;
        let needed: usize = if (min_hex_len < 4) 4 else min_hex_len;
        if (needed > max_hex) needed = max_hex;

        const target = oid.asSlice();
        if (idx > 0) {
            if (prev := _.oidSliceAtIndex(idx - 1)) {
                const diff = commonHexPrefixLen(target, prev) + 1;
                if (diff > needed) needed = diff;
            }
        }
        if (idx + 1 < _.num_objects) {
            if (next := _.oidSliceAtIndex(idx + 1)) {
                const diff = commonHexPrefixLen(target, next) + 1;
                if (diff > needed) needed = diff;
            }
        }
        if (needed > max_hex) needed = max_hex;
        return needed;
    }

    /// Collect all entries in index (OID-sorted) order.
    pub fn collectEntries(out: *PackList<IndexEntry>) {
        out.clear();
        out.reserve(@as(usize, _.num_objects));
        let i: u32 = 0;
        while (i < _.num_objects) {
            if (e := _.entryAtIndex(i)) {
                out.push(e);
            }
            i += 1;
        }
    }

    /// Collect all entries sorted in ascending `pack_offset` order (used for delta tree construction
    /// and exact entry size computation).
    pub fn collectSortedByPackOffset(out: *PackList<PackOffsetEntry>) {
        out.clear();
        out.reserve(@as(usize, _.num_objects));
        let i: u32 = 0;
        while (i < _.num_objects) {
            if (e := _.entryAtIndex(i)) {
                out.push(PackOffsetEntry{
                    pack_offset: e.pack_offset,
                    oid: e.oid,
                    entry_index: i,
                    crc32: e.crc32 ?? 0,
                });
            }
            i += 1;
        }
        sortPackOffsetEntries(out.asMutSlice());
    }

    /// Build a `RefBaseMap` populated with all `(oid -> pack_offset)` entries in this index.
    pub fn buildRefBaseMap(): RefBaseMap {
        let map = RefBaseMap.init();
        let i: u32 = 0;
        while (i < _.num_objects) {
            if (oid := _.oidAtIndex(i)) {
                if (off := _.packOffsetAtIndex(i)) {
                    map.addInPack(oid, off);
                }
            }
            i += 1;
        }
        return map;
    }
}

/// Count matching leading hex nibbles between two equal-length digest slices.
pub fn commonHexPrefixLen(a: []const u8, b: []const u8): usize {
    const n = if (a.len < b.len) a.len else b.len;
    let hex_len: usize = 0;
    let i: usize = 0;
    while (i < n) {
        if (a[i] == b[i]) {
            hex_len += 2;
        } else {
            if ((a[i] >> 4) == (b[i] >> 4)) {
                hex_len += 1;
            }
            break;
        }
        i += 1;
    }
    return hex_len;
}

/// Sort `PackOffsetEntry` slice in ascending `pack_offset` order (heapsort, O(n log n) worst-case).
pub fn sortPackOffsetEntries(items: []PackOffsetEntry) {
    const n = items.len;
    if (n < 2) return;
    // Build max-heap
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownPackOffset(items, start, n);
    }
    // Extract elements
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = items[0];
        items[0] = items[end];
        items[end] = tmp;
        siftDownPackOffset(items, 0, end);
    }
}

fn siftDownPackOffset(items: []PackOffsetEntry, start_in: usize, end: usize) {
    let root = start_in;
    while (root * 2 + 1 < end) {
        let child = root * 2 + 1;
        let swap = root;
        if (items[swap].pack_offset < items[child].pack_offset) {
            swap = child;
        }
        if (child + 1 < end && items[swap].pack_offset < items[child + 1].pack_offset) {
            swap = child + 1;
        }
        if (swap == root) return;
        const tmp = items[root];
        items[root] = items[swap];
        items[swap] = tmp;
        root = swap;
    }
}

/// Sort `IndexEntry` slice in ascending `oid` order (heapsort, O(n log n) worst-case).
pub fn sortIndexEntriesByOid(items: []IndexEntry) {
    const n = items.len;
    if (n < 2) return;
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownIndexEntry(items, start, n);
    }
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = items[0];
        items[0] = items[end];
        items[end] = tmp;
        siftDownIndexEntry(items, 0, end);
    }
}

fn siftDownIndexEntry(items: []IndexEntry, start_in: usize, end: usize) {
    let root = start_in;
    while (root * 2 + 1 < end) {
        let child = root * 2 + 1;
        let swap = root;
        if (compareObjectIds(items[swap].oid, items[child].oid) == Ordering.Less) {
            swap = child;
        }
        if (child + 1 < end && compareObjectIds(items[swap].oid, items[child + 1].oid) == Ordering.Less) {
            swap = child + 1;
        }
        if (swap == root) return;
        const tmp = items[root];
        items[root] = items[swap];
        items[swap] = tmp;
        root = swap;
    }
}

// =============================================================================
// Pack Index Encoding (`gix_pack::index::encode`)
// =============================================================================

/// Encode a slice of `IndexEntry` items (which will be sorted by OID automatically) into a valid
/// `.idx` v1 or v2 binary file (`gix_pack::index::encode::write_to`).
pub fn encodeIndex(
    entries_in: []const IndexEntry,
    pack_checksum: ObjectId,
    version: IndexVersion,
    object_hash: HashKind,
): EncodeIndexResult {
    if (version == IndexVersion.V1 && object_hash != HashKind.Sha1) {
        return EncodeIndexResult{
            ok: false,
            index_bytes: dupBytes(""),
            index_checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            err: PackError.fail(PackErrorKind.UnsupportedVersion, "Index v1 only supports SHA-1"),
        };
    }

    let sorted = PackList<IndexEntry>.initCapacity(entries_in.len);
    defer sorted.deinit();
    sorted.pushSlice(entries_in);
    sortIndexEntriesByOid(sorted.asMutSlice());

    // Reject duplicate OIDs
    let i: usize = 1;
    while (i < sorted.len()) {
        if (sorted.items.items[i].oid.eql(sorted.items.items[i - 1].oid)) {
            return EncodeIndexResult{
                ok: false,
                index_bytes: dupBytes(""),
                index_checksum: ObjectId.nullId(object_hash),
                num_objects: 0,
                err: PackError.fail(PackErrorKind.DuplicateEntry, "Duplicate OID found while encoding pack index"),
            };
        }
        i += 1;
    }

    // Build 256-entry fanout table
    let fan: [256]u32 = @splat(0);
    i = 0;
    while (i < sorted.len()) {
        const fb: usize = @as(usize, sorted.items.items[i].oid.firstByte());
        fan[fb] += 1;
        i += 1;
    }
    let acc: u32 = 0;
    let f: usize = 0;
    while (f < FAN_LEN) {
        acc += fan[f];
        fan[f] = acc;
        f += 1;
    }

    const hlen = object_hash.lenInBytes();
    let out = PackList<u8>.initCapacity(8 + IDX_FANOUT_BYTE_SIZE + sorted.len() * (hlen + 8) + hlen * 2);

    if (version == IndexVersion.V2) {
        out.pushSlice(IDX_V2_SIGNATURE[0..4]);
        pushBeU32(&out, 2);
    }

    f = 0;
    while (f < FAN_LEN) {
        pushBeU32(&out, fan[f]);
        f += 1;
    }

    if (version == IndexVersion.V1) {
        i = 0;
        while (i < sorted.len()) {
            const e = sorted.items.items[i];
            if (@as(u64, e.pack_offset) > std.math.maxInt(u32)) {
                out.deinit();
                return EncodeIndexResult{
                    ok: false,
                    index_bytes: dupBytes(""),
                    index_checksum: ObjectId.nullId(object_hash),
                    num_objects: 0,
                    err: PackError.fail(PackErrorKind.OutOfBounds, "Pack offset exceeds 32-bit limit of index v1"),
                };
            }
            pushBeU32(&out, @as(u32, @intCast(e.pack_offset)));
            out.pushSlice(e.oid.asSlice());
            i += 1;
        }
    } else {
        // V2: OID table
        i = 0;
        while (i < sorted.len()) {
            out.pushSlice(sorted.items.items[i].oid.asSlice());
            i += 1;
        }
        // V2: CRC32 table
        i = 0;
        while (i < sorted.len()) {
            pushBeU32(&out, sorted.items.items[i].crc32 ?? 0);
            i += 1;
        }
        // V2: 32-bit offset table + collect 64-bit large offsets
        let large_offsets = PackList<u64>.init();
        defer large_offsets.deinit();
        i = 0;
        while (i < sorted.len()) {
            const off64: u64 = @as(u64, sorted.items.items[i].pack_offset);
            if (off64 >= @as(u64, IDX_LARGE_OFFSET_FLAG)) {
                const large_idx: u32 = @as(u32, @intCast(large_offsets.len()));
                large_offsets.push(off64);
                pushBeU32(&out, IDX_LARGE_OFFSET_FLAG | large_idx);
            } else {
                pushBeU32(&out, @as(u32, @intCast(off64)));
            }
            i += 1;
        }
        // V2: 64-bit large offset table
        i = 0;
        while (i < large_offsets.len()) {
            pushBeU64(&out, large_offsets.items.items[i]);
            i += 1;
        }
    }

    // Pack checksum trailer
    out.pushSlice(pack_checksum.asSlice());

    // Index checksum trailer
    let h = hasher(object_hash);
    h.update(out.asSlice());
    const idx_checksum = h.finalize();
    out.pushSlice(idx_checksum.asSlice());

    return EncodeIndexResult{
        ok: true,
        index_bytes: out.toOwnedSlice(),
        index_checksum: idx_checksum,
        num_objects: @as(u32, @intCast(sorted.len())),
        err: PackError.ok(),
    };
}

/// Generate a complete `.idx` file directly from raw `.pack` bytes by streaming entries,
/// resolving all base/OFS_DELTA/REF_DELTA objects, computing their OIDs and CRC32s, and encoding the index
/// (`gix_pack::index::write_data_iter_to_stream`).
pub fn writeIndexFromPackBytes(
    pack_bytes: []const u8,
    version: IndexVersion,
    object_hash: HashKind,
    external_bases: (*const RefBaseMap)?,
    interrupt: *InterruptFlag,
): WriteIndexFromPackResult {
    const open_res = DataFile.fromBytes(pack_bytes, "<memory>", object_hash, 0);
    if (!open_res.ok) {
        return WriteIndexFromPackResult{
            ok: false,
            index_bytes: dupBytes(""),
            index_checksum: ObjectId.nullId(object_hash),
            pack_checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            err: open_res.err,
        };
    }
    let pack = open_res.file;
    defer pack.deinit();

    let stream_init = BytesToEntriesIter.init(
        pack_bytes,
        InputMode.Verify,
        InputCompressionMode.DiscardCompressed,
        object_hash,
    );
    if (!stream_init.ok) {
        return WriteIndexFromPackResult{
            ok: false,
            index_bytes: dupBytes(""),
            index_checksum: ObjectId.nullId(object_hash),
            pack_checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            err: stream_init.err,
        };
    }
    let iter = stream_init.iter;

    let offsets = PackList<Offset>.initCapacity(@as(usize, iter.num_objects));
    defer offsets.deinit();
    let crcs = PackList<u32>.initCapacity(@as(usize, iter.num_objects));
    defer crcs.deinit();

    while (true) {
        if (interrupt.isCancelled()) {
            return WriteIndexFromPackResult{
                ok: false,
                index_bytes: dupBytes(""),
                index_checksum: ObjectId.nullId(object_hash),
                pack_checksum: ObjectId.nullId(object_hash),
                num_objects: 0,
                err: PackError.fail(PackErrorKind.Interrupted, "Index generation cancelled"),
            };
        }
        let next = iter.next();
        if (next.err.isErr()) {
            return WriteIndexFromPackResult{
                ok: false,
                index_bytes: dupBytes(""),
                index_checksum: ObjectId.nullId(object_hash),
                pack_checksum: ObjectId.nullId(object_hash),
                num_objects: 0,
                err: next.err,
            };
        }
        if (!next.has_entry) break;
        offsets.push(next.entry.pack_offset);
        crcs.push(next.entry.crc32);
        next.entry.deinit();
    }

    const pack_checksum = iter.pack_checksum ?? pack.checksum();

    // Build combined ref_map (copy external bases + add in-pack objects as we decode them)
    let ref_map = RefBaseMap.init();
    defer ref_map.deinit();
    if (ext := external_bases) {
        let k: usize = 0;
        while (k < ext.ext_oids.len()) {
            ref_map.addExternal(ext.ext_oids.items.items[k], ext.ext_kinds.items.items[k], ext.ext_data.items.items[k]);
            k += 1;
        }
    }

    let decode_cache = DecodeCache.memoryCapped(16 * 1024 * 1024);
    defer decode_cache.deinit();

    let obj_buf = PackList<u8>.init();
    defer obj_buf.deinit();

    let idx_entries = PackList<IndexEntry>.initCapacity(offsets.len());
    defer idx_entries.deinit();

    let i: usize = 0;
    while (i < offsets.len()) {
        if (interrupt.isCancelled()) {
            return WriteIndexFromPackResult{
                ok: false,
                index_bytes: dupBytes(""),
                index_checksum: ObjectId.nullId(object_hash),
                pack_checksum: pack_checksum,
                num_objects: 0,
                err: PackError.fail(PackErrorKind.Interrupted, "Index generation cancelled"),
            };
        }
        const off = offsets.items.items[i];
        const crc = crcs.items.items[i];
        const dec_res = pack.decodeAtOffset(off, &obj_buf, &decode_cache, &ref_map);
        if (!dec_res.ok) {
            return WriteIndexFromPackResult{
                ok: false,
                index_bytes: dupBytes(""),
                index_checksum: ObjectId.nullId(object_hash),
                pack_checksum: pack_checksum,
                num_objects: 0,
                err: dec_res.err,
            };
        }
        const oid = computeObjectId(object_hash, dec_res.kind, obj_buf.asSlice());
        ref_map.addInPack(oid, off);
        idx_entries.push(IndexEntry.new(oid, off, crc));
        i += 1;
    }

    const enc = encodeIndex(idx_entries.asSlice(), pack_checksum, version, object_hash);
    if (!enc.ok) {
        return WriteIndexFromPackResult{
            ok: false,
            index_bytes: dupBytes(""),
            index_checksum: ObjectId.nullId(object_hash),
            pack_checksum: pack_checksum,
            num_objects: 0,
            err: enc.err,
        };
    }

    return WriteIndexFromPackResult{
        ok: true,
        index_bytes: enc.index_bytes,
        index_checksum: enc.index_checksum,
        pack_checksum: pack_checksum,
        num_objects: enc.num_objects,
        err: PackError.ok(),
    };
}
