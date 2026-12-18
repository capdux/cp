// Multi-pack-index (MIDX) chunk decoding/encoding, lookup, prefix disambiguation, writing, and verification (crates.io/gix-pack@0.78.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, Prefix, Ordering, Hasher, hasher, compareBytes } from "gix-hash";
import { ObjectKind } from "gix-object";
import {
    Id as ChunkId,
    Index as ChunkIndex,
    ChunkWriter,
    idEquals,
} from "gix-chunk";
import {
    Offset,
    EntryIndex,
    PackIndex,
    FAN_LEN,
    MultiIndexVersion,
    PackList,
    PackError,
    PackErrorKind,
    PrefixLookupOutcome,
    ChecksumVerifyResult,
    TraverseStatistics,
    VerificationMode,
    InterruptFlag,
    ProgressCounter,
    readBeU32,
    readBeU64,
    pushBeU32,
    pushBeU64,
    fanIsMonotonicallyIncreasing,
    verifyFan,
    verifyChecksumOnDiskOrMem,
    compareObjectIds,
    dupBytes,
    freeBytes,
    freeByteSlices,
    readAllFileBytes,
} from "./types.cp";
import {
    IndexFile,
    IndexEntry,
    commonHexPrefixLen,
} from "./index_file.cp";

/// 4-byte magic signature at the start of a multi-pack-index file (`"MIDX"`).
pub const MIDX_SIGNATURE: [4]u8 = ['M', 'I', 'D', 'X'];

/// Byte size of the fixed MIDX header (4 sig + 1 ver + 1 hash_id + 1 num_chunks + 1 base_midx + 4 num_packs).
pub const MIDX_HEADER_SIZE: usize = 12;

/// Alignment of PNAM chunk payload in bytes.
pub const MIDX_CHUNK_ALIGNMENT: usize = 4;

/// High bit set in OOFF 32-bit pack offset to indicate an index into the 64-bit LOFF chunk.
pub const MIDX_LARGE_OFFSET_FLAG: u32 = 0x80000000;

/// Standard MIDX chunk IDs (`[4]u8` compatible with `gix_chunk::Id`).
pub const CHUNK_PNAM: [4]u8 = ['P', 'N', 'A', 'M'];
pub const CHUNK_OIDF: [4]u8 = ['O', 'I', 'D', 'F'];
pub const CHUNK_OIDL: [4]u8 = ['O', 'I', 'D', 'L'];
pub const CHUNK_OOFF: [4]u8 = ['O', 'O', 'F', 'F'];
pub const CHUNK_LOFF: [4]u8 = ['L', 'O', 'F', 'F'];
pub const CHUNK_BTMP: [4]u8 = ['B', 'T', 'M', 'P'];
pub const CHUNK_RIDX: [4]u8 = ['R', 'I', 'D', 'X'];

/// Represents an entry within a multi-pack-index (`gix_pack::multi_index::Entry`).
pub struct MultiIndexEntry {
    pub oid: ObjectId,
    pub pack_offset: Offset,
    pub pack_index: PackIndex,

    pub static fn new(oid: ObjectId, pack_offset: Offset, pack_index: PackIndex): MultiIndexEntry {
        return MultiIndexEntry{
            oid: oid,
            pack_offset: pack_offset,
            pack_index: pack_index,
        };
    }

    pub fn eql(other: MultiIndexEntry): bool {
        return _.oid.eql(other.oid) &&
            _.pack_offset == other.pack_offset &&
            _.pack_index == other.pack_index;
    }
}

/// Pair `(pack_index, pack_offset)` returned by MIDX offset lookups.
pub struct MultiIndexPackLocation {
    pub pack_index: PackIndex,
    pub pack_offset: Offset,
}

/// Byte slice range `[start, end)` within a MIDX buffer.
pub struct ChunkByteRange {
    pub start: usize,
    pub end: usize,

    pub fn len(): usize {
        if (_.end <= _.start) return 0;
        return _.end - _.start;
    }
}

// =============================================================================
// MIDX Chunk Decoders & Encoders (`gix_pack::multi_index::chunk`)
// =============================================================================

/// Result of parsing the `PNAM` (pack index names) chunk.
pub struct ParseIndexNamesResult {
    pub ok: bool,
    pub names: PackList<[]u8>,
    pub err: PackError,

    pub fn deinit(*_) {
        freeByteSlices(&_.names);
    }
}

/// Parse null-terminated, alphabetically ordered pack index names from a `PNAM` chunk
/// (`gix_pack::multi_index::chunk::index_names::from_bytes`).
pub fn parseIndexNamesChunk(
    chunk: []const u8,
    num_packs: u32,
    alloc_limit_bytes: usize?,
): ParseIndexNamesResult {
    const n: usize = @as(usize, num_packs);
    if (n > chunk.len) {
        return ParseIndexNamesResult{
            ok: false,
            names: PackList<[]u8>.init(),
            err: PackError.fail(PackErrorKind.CorruptMultiIndex, "Pack count exceeds available PNAM chunk bytes"),
        };
    }
    if (lim := alloc_limit_bytes) {
        if (n * 16 > lim) {
            return ParseIndexNamesResult{
                ok: false,
                names: PackList<[]u8>.init(),
                err: PackError.fail(PackErrorKind.AllocationLimit, "Pack names table exceeds allocation limit"),
            };
        }
    }

    let out = PackList<[]u8>.initCapacity(n);
    let pos: usize = 0;
    let count: usize = 0;

    while (count < n) {
        let null_pos: usize? = null;
        let scan = pos;
        while (scan < chunk.len) {
            if (chunk[scan] == 0) {
                null_pos = scan;
                break;
            }
            scan += 1;
        }
        let end: usize = 0;
        if (np := null_pos) {
            end = np;
        } else {
            freeByteSlices(&out);
            return ParseIndexNamesResult{
                ok: false,
                names: PackList<[]u8>.init(),
                err: PackError.fail(PackErrorKind.CorruptMultiIndex, "PNAM pack index name is missing null terminator"),
            };
        }
        const name_slice = chunk[pos..end];
        if (name_slice.len == 0) {
            freeByteSlices(&out);
            return ParseIndexNamesResult{
                ok: false,
                names: PackList<[]u8>.init(),
                err: PackError.fail(PackErrorKind.CorruptMultiIndex, "PNAM contains an empty pack index name"),
            };
        }
        if (lim := alloc_limit_bytes) {
            if (name_slice.len > lim) {
                freeByteSlices(&out);
                return ParseIndexNamesResult{
                    ok: false,
                    names: PackList<[]u8>.init(),
                    err: PackError.fail(PackErrorKind.AllocationLimit, "PNAM pack path exceeds allocation limit"),
                };
            }
        }
        if (out.len() > 0) {
            const prev = out.items.items[out.len() - 1];
            if (compareBytes(prev, name_slice) != Ordering.Less) {
                freeByteSlices(&out);
                return ParseIndexNamesResult{
                    ok: false,
                    names: PackList<[]u8>.init(),
                    err: PackError.fail(PackErrorKind.CorruptMultiIndex, "PNAM pack names are not strictly ordered alphabetically"),
                };
            }
        }
        out.push(dupBytes(name_slice));
        pos = end + 1;
        count += 1;
    }

    // Remaining padding bytes must be zero
    while (pos < chunk.len) {
        if (chunk[pos] != 0) {
            freeByteSlices(&out);
            return ParseIndexNamesResult{
                ok: false,
                names: PackList<[]u8>.init(),
                err: PackError.fail(PackErrorKind.CorruptMultiIndex, "Non-zero padding byte found after PNAM pack names"),
            };
        }
        pos += 1;
    }

    return ParseIndexNamesResult{
        ok: true,
        names: out,
        err: PackError.ok(),
    };
}

/// Calculate the 4-byte-aligned byte size required to encode `names` in a `PNAM` chunk.
pub fn indexNamesStorageSize(names: []const []const u8): u64 {
    let total: u64 = 0;
    let i: usize = 0;
    while (i < names.len) {
        total += @as(u64, names[i].len + 1);
        i += 1;
    }
    const rem = total % @as(u64, MIDX_CHUNK_ALIGNMENT);
    if (rem != 0) {
        total += @as(u64, MIDX_CHUNK_ALIGNMENT) - rem;
    }
    return total;
}

/// Encode `names` into `out` as null-terminated strings with zero padding to 4-byte alignment.
pub fn encodeIndexNamesChunk(names: []const []const u8, out: *PackList<u8>) {
    const start = out.len();
    let i: usize = 0;
    while (i < names.len) {
        out.pushSlice(names[i]);
        out.push(0);
        i += 1;
    }
    const written = out.len() - start;
    const rem = written % MIDX_CHUNK_ALIGNMENT;
    if (rem != 0) {
        let pad = MIDX_CHUNK_ALIGNMENT - rem;
        while (pad > 0) {
            out.push(0);
            pad -= 1;
        }
    }
}

/// Result of parsing the `OIDF` fanout chunk.
pub struct ParseFanoutResult {
    pub ok: bool,
    pub fan: [256]u32,
    pub err: PackError,
}

/// Parse the 256-entry `OIDF` fanout chunk.
pub fn parseFanoutChunk(chunk: []const u8): ParseFanoutResult {
    let fan: [256]u32 = @splat(0);
    if (chunk.len != FAN_LEN * 4) {
        return ParseFanoutResult{
            ok: false,
            fan: fan,
            err: PackError.mismatch(
                PackErrorKind.CorruptMultiIndex,
                "OIDF chunk size is not 1024 bytes",
                @as(u64, FAN_LEN * 4),
                @as(u64, chunk.len),
            ),
        };
    }
    let i: usize = 0;
    while (i < FAN_LEN) {
        fan[i] = readBeU32(chunk, i * 4);
        i += 1;
    }
    if (!fanIsMonotonicallyIncreasing(fan[0..FAN_LEN])) {
        return ParseFanoutResult{
            ok: false,
            fan: fan,
            err: PackError.fail(PackErrorKind.CorruptFanout, "MIDX OIDF fanout table is not monotonically increasing"),
        };
    }
    return ParseFanoutResult{ ok: true, fan: fan, err: PackError.ok() };
}

// =============================================================================
// MultiIndexFile (`gix_pack::multi_index::File`)
// =============================================================================

/// Result of opening or parsing a `MultiIndexFile`.
pub struct OpenMultiIndexResult {
    pub ok: bool,
    pub file: MultiIndexFile,
    pub err: PackError,

    pub static fn success(f: MultiIndexFile): OpenMultiIndexResult {
        return OpenMultiIndexResult{ ok: true, file: f, err: PackError.ok() };
    }

    pub static fn failure(err: PackError): OpenMultiIndexResult {
        return OpenMultiIndexResult{
            ok: false,
            file: MultiIndexFile.empty(),
            err: err,
        };
    }
}

/// A Git multi-pack-index (`multi-pack-index`) loaded into memory (`gix_pack::multi_index::File`).
pub struct MultiIndexFile {
    data: []u8,
    path: []u8,
    version: MultiIndexVersion,
    hash_len: usize,
    object_hash: HashKind,
    num_indices: u32,
    num_objects: u32,
    pub alloc_limit_bytes: usize?,
    fan: [256]u32,
    index_names: PackList<[]u8>,
    lookup_ofs: usize,
    offsets_ofs: usize,
    large_offsets: ChunkByteRange?,

    pub static fn empty(): MultiIndexFile {
        return MultiIndexFile{
            data: dupBytes(""),
            path: dupBytes(""),
            version: MultiIndexVersion.V1,
            hash_len: 20,
            object_hash: HashKind.Sha1,
            num_indices: 0,
            num_objects: 0,
            alloc_limit_bytes: null,
            fan: @splat(0),
            index_names: PackList<[]u8>.init(),
            lookup_ofs: 0,
            offsets_ofs: 0,
            large_offsets: null,
        };
    }

    /// Open a `multi-pack-index` file from disk at `path`.
    pub static fn at(path: []const u8): OpenMultiIndexResult {
        const raw = readAllFileBytes(path) ?? return OpenMultiIndexResult.failure(
            PackError.fail(PackErrorKind.Io, "Could not read multi-pack-index file from disk"),
        );
        return MultiIndexFile.fromOwnedBytes(raw, path, null);
    }

    /// Parse a `multi-pack-index` from an in-memory byte slice (copied).
    pub static fn fromBytes(bytes: []const u8, path: []const u8): OpenMultiIndexResult {
        return MultiIndexFile.fromOwnedBytes(dupBytes(bytes), path, null);
    }

    /// Parse a `multi-pack-index` from an in-memory byte slice with an explicit allocation cap.
    pub static fn fromBytesWithLimit(bytes: []const u8, path: []const u8, alloc_limit: usize?): OpenMultiIndexResult {
        return MultiIndexFile.fromOwnedBytes(dupBytes(bytes), path, alloc_limit);
    }

    static fn fromOwnedBytes(raw: []u8, path: []const u8, alloc_limit: usize?): OpenMultiIndexResult {
        if (raw.len < MIDX_HEADER_SIZE + 20) {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.fail(PackErrorKind.CorruptMultiIndex, "Multi-pack-index file is too short"),
            );
        }
        if (raw[0] != MIDX_SIGNATURE[0] || raw[1] != MIDX_SIGNATURE[1] ||
            raw[2] != MIDX_SIGNATURE[2] || raw[3] != MIDX_SIGNATURE[3])
        {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.fail(PackErrorKind.CorruptMultiIndex, "Invalid MIDX signature"),
            );
        }
        let ver = MultiIndexVersion.V1;
        if (v := MultiIndexVersion.fromU8(raw[4])) {
            ver = v;
        } else {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.mismatch(PackErrorKind.UnsupportedVersion, "Unsupported MIDX version", 1, @as(u64, raw[4])),
            );
        }
        const hash_id = raw[5];
        let obj_hash = HashKind.Sha1;
        if (hash_id == 1) {
            obj_hash = HashKind.Sha1;
        } else if (hash_id == 2) {
            obj_hash = HashKind.Sha256;
        } else {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.mismatch(PackErrorKind.UnsupportedVersion, "Unsupported MIDX hash version", 1, @as(u64, hash_id)),
            );
        }
        const num_chunks = raw[6];
        const base_midx_files = raw[7];
        if (base_midx_files != 0) {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.fail(PackErrorKind.Unsupported, "Incremental/base multi-pack-index chains are not supported"),
            );
        }
        const num_indices = readBeU32(raw, 8);
        const hlen = obj_hash.lenInBytes();
        if (raw.len < MIDX_HEADER_SIZE + hlen) {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX file is shorter than header + checksum"),
            );
        }

        // Decode chunk table using `gix-chunk`
        const toc_res = ChunkIndex.fromBytes(
            std.heap.page_allocator,
            raw[0..raw.len - hlen],
            MIDX_HEADER_SIZE,
            num_chunks,
        );
        let toc = switch (toc_res) {
            .ok => |v| v,
            .err => {
                freeBytes(raw);
                return OpenMultiIndexResult.failure(
                    PackError.fail(PackErrorKind.CorruptMultiIndex, "Failed to parse MIDX chunk table of contents"),
                );
            },
        };
        defer toc.deinit(std.heap.page_allocator);

        // Required chunk: PNAM
        const pnam_range = switch (toc.usizeOffsetById(CHUNK_PNAM)) {
            .ok => |r| r,
            .err => {
                freeBytes(raw);
                return OpenMultiIndexResult.failure(
                    PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX is missing required PNAM chunk"),
                );
            },
        };
        const pnam_slice = raw[pnam_range.start..pnam_range.end];
        const parsed_names = parseIndexNamesChunk(pnam_slice, num_indices, alloc_limit);
        if (!parsed_names.ok) {
            freeBytes(raw);
            return OpenMultiIndexResult.failure(parsed_names.err);
        }
        let index_names = parsed_names.names;

        // Required chunk: OIDF
        const oidf_range = switch (toc.usizeOffsetById(CHUNK_OIDF)) {
            .ok => |r| r,
            .err => {
                freeByteSlices(&index_names);
                freeBytes(raw);
                return OpenMultiIndexResult.failure(
                    PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX is missing required OIDF chunk"),
                );
            },
        };
        const fan_res = parseFanoutChunk(raw[oidf_range.start..oidf_range.end]);
        if (!fan_res.ok) {
            freeByteSlices(&index_names);
            freeBytes(raw);
            return OpenMultiIndexResult.failure(fan_res.err);
        }
        const fan = fan_res.fan;
        const num_objects = fan[255];

        // Required chunk: OIDL
        const oidl_range = switch (toc.usizeOffsetById(CHUNK_OIDL)) {
            .ok => |r| r,
            .err => {
                freeByteSlices(&index_names);
                freeBytes(raw);
                return OpenMultiIndexResult.failure(
                    PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX is missing required OIDL chunk"),
                );
            },
        };
        const expected_oidl = @as(usize, num_objects) * hlen;
        if (oidl_range.len() != expected_oidl) {
            freeByteSlices(&index_names);
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.mismatch(
                    PackErrorKind.CorruptMultiIndex,
                    "MIDX OIDL chunk length does not match num_objects * hash_len",
                    @as(u64, expected_oidl),
                    @as(u64, oidl_range.len()),
                ),
            );
        }

        // Required chunk: OOFF
        const ooff_range = switch (toc.usizeOffsetById(CHUNK_OOFF)) {
            .ok => |r| r,
            .err => {
                freeByteSlices(&index_names);
                freeBytes(raw);
                return OpenMultiIndexResult.failure(
                    PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX is missing required OOFF chunk"),
                );
            },
        };
        const expected_ooff = @as(usize, num_objects) * 8;
        if (ooff_range.len() != expected_ooff) {
            freeByteSlices(&index_names);
            freeBytes(raw);
            return OpenMultiIndexResult.failure(
                PackError.mismatch(
                    PackErrorKind.CorruptMultiIndex,
                    "MIDX OOFF chunk length does not match num_objects * 8",
                    @as(u64, expected_ooff),
                    @as(u64, ooff_range.len()),
                ),
            );
        }

        // Optional chunk: LOFF
        let loff_opt: ChunkByteRange? = null;
        switch (toc.usizeOffsetById(CHUNK_LOFF)) {
            .ok => |loff_range| {
                if ((loff_range.len() % 8) != 0) {
                    freeByteSlices(&index_names);
                    freeBytes(raw);
                    return OpenMultiIndexResult.failure(
                        PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX LOFF chunk length is not a multiple of 8"),
                    );
                }
                loff_opt = ChunkByteRange{ start: loff_range.start, end: loff_range.end };
            },
            .err => {},
        }

        return OpenMultiIndexResult.success(MultiIndexFile{
            data: raw,
            path: dupBytes(path),
            version: ver,
            hash_len: hlen,
            object_hash: obj_hash,
            num_indices: num_indices,
            num_objects: num_objects,
            alloc_limit_bytes: alloc_limit,
            fan: fan,
            index_names: index_names,
            lookup_ofs: oidl_range.start,
            offsets_ofs: ooff_range.start,
            large_offsets: loff_opt,
        });
    }

    pub fn deinit(*_) {
        freeBytes(_.data);
        freeBytes(_.path);
        freeByteSlices(&_.index_names);
        _.data = dupBytes("");
        _.path = dupBytes("");
    }

    pub fn getVersion(): MultiIndexVersion {
        return _.version;
    }

    pub fn getPath(): []const u8 {
        return _.path;
    }

    pub fn rawBytes(): []const u8 {
        return _.data;
    }

    pub fn objectHash(): HashKind {
        return _.object_hash;
    }

    pub fn numIndices(): u32 {
        return _.num_indices;
    }

    pub fn numObjects(): EntryIndex {
        return _.num_objects;
    }

    pub fn fanout(): [256]u32 {
        return _.fan;
    }

    pub fn indexNameAt(pack_idx: PackIndex): ([]const u8)? {
        const idx: usize = @as(usize, pack_idx);
        if (idx >= _.index_names.len()) return null;
        return _.index_names.items.items[idx];
    }

    /// Return the trailing checksum stored at the end of the MIDX file.
    pub fn checksum(): ObjectId {
        if (_.data.len < _.hash_len) return ObjectId.nullId(_.object_hash);
        const start = _.data.len - _.hash_len;
        return ObjectId.tryFromBytes(_.data[start.._.data.len]) ?? ObjectId.nullId(_.object_hash);
    }

    /// Return raw OID slice at `index`.
    pub fn oidSliceAtIndex(index: EntryIndex): ([]const u8)? {
        if (index >= _.num_objects) return null;
        const pos = _.lookup_ofs + @as(usize, index) * _.hash_len;
        return _.data[pos..pos + _.hash_len];
    }

    /// Return `ObjectId` at `index`.
    pub fn oidAtIndex(index: EntryIndex): ObjectId? {
        const slice = _.oidSliceAtIndex(index) ?? return null;
        return ObjectId.tryFromBytes(slice);
    }

    /// Return `(pack_index, pack_offset)` for entry `index`.
    pub fn packIdAndPackOffsetAtIndex(index: EntryIndex): MultiIndexPackLocation? {
        if (index >= _.num_objects) return null;
        const pos = _.offsets_ofs + @as(usize, index) * 8;
        const pack_idx = readBeU32(_.data, pos);
        const raw_off = readBeU32(_.data, pos + 4);
        if ((raw_off & MIDX_LARGE_OFFSET_FLAG) == 0) {
            return MultiIndexPackLocation{
                pack_index: pack_idx,
                pack_offset: @as(Offset, raw_off),
            };
        }
        const loff = _.large_offsets ?? return null;
        const large_idx: usize = @as(usize, raw_off & ~MIDX_LARGE_OFFSET_FLAG);
        const byte_pos = loff.start + large_idx * 8;
        if (byte_pos + 8 > loff.end) return null;
        return MultiIndexPackLocation{
            pack_index: pack_idx,
            pack_offset: @as(Offset, readBeU64(_.data, byte_pos)),
        };
    }

    /// Return full `MultiIndexEntry` at `index`.
    pub fn entryAtIndex(index: EntryIndex): MultiIndexEntry? {
        const oid = _.oidAtIndex(index) ?? return null;
        const loc = _.packIdAndPackOffsetAtIndex(index) ?? return null;
        return MultiIndexEntry.new(oid, loc.pack_offset, loc.pack_index);
    }

    /// Binary search for exact `oid`, returning its `EntryIndex`.
    pub fn lookupIndex(oid: ObjectId): EntryIndex? {
        if (_.num_objects == 0) return null;
        const fb: usize = @as(usize, oid.firstByte());
        let lo: u32 = if (fb == 0) 0 else _.fan[fb - 1];
        let hi: u32 = _.fan[fb];
        const target = oid.asSlice();

        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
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

    /// Look up `oid` and return its `(pack_index, pack_offset)`.
    pub fn lookup(oid: ObjectId): MultiIndexPackLocation? {
        const idx = _.lookupIndex(oid) ?? return null;
        return _.packIdAndPackOffsetAtIndex(idx);
    }

    /// Look up an abbreviated hex `prefix` in the MIDX, detecting unique vs ambiguous matches.
    pub fn lookupPrefix(prefix: Prefix): PrefixLookupOutcome {
        if (_.num_objects == 0) return PrefixLookupOutcome.notFound();
        const fb: usize = @as(usize, prefix.asObjectId().firstByte());
        let lo: u32 = if (fb == 0) 0 else _.fan[fb - 1];
        let hi: u32 = _.fan[fb];
        if (lo >= hi) return PrefixLookupOutcome.notFound();

        let search_lo = lo;
        let search_hi = hi;
        while (search_lo < search_hi) {
            const mid = search_lo + (search_hi - search_lo) / 2;
            const cur = _.oidSliceAtIndex(mid) ?? return PrefixLookupOutcome.notFound();
            const cmp = prefix.cmpOid(cur);
            if (cmp == Ordering.Greater) {
                search_lo = mid + 1;
            } else {
                search_hi = mid;
            }
        }
        if (search_lo >= hi) return PrefixLookupOutcome.notFound();
        const first_slice = _.oidSliceAtIndex(search_lo) ?? return PrefixLookupOutcome.notFound();
        if (prefix.cmpOid(first_slice) != Ordering.Equal) {
            return PrefixLookupOutcome.notFound();
        }
        if (search_lo + 1 < hi) {
            const next_slice = _.oidSliceAtIndex(search_lo + 1) ?? return PrefixLookupOutcome.unique(search_lo);
            if (prefix.cmpOid(next_slice) == Ordering.Equal) {
                return PrefixLookupOutcome.ambiguous();
            }
        }
        return PrefixLookupOutcome.unique(search_lo);
    }

    /// Compute the shortest unique hex prefix length (>= `min_hex_len`) for `oid` in this MIDX.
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

    /// Collect all `MultiIndexEntry` items in OID-sorted order.
    pub fn collectEntries(out: *PackList<MultiIndexEntry>) {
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
}

// =============================================================================
// MIDX Writing (`gix_pack::multi_index::write`)
// =============================================================================

/// Named index input passed to `writeMultiIndex`.
pub struct MultiIndexInput {
    /// File name stored in the `PNAM` chunk (e.g. `"pack-<hex>.idx"`).
    pub name: []const u8,
    /// Pointer to the opened `IndexFile`.
    pub index: *const IndexFile,
}

/// Result of encoding/writing a `multi-pack-index` file.
pub struct WriteMultiIndexResult {
    pub ok: bool,
    pub midx_bytes: []u8,
    pub checksum: ObjectId,
    pub num_objects: u32,
    pub num_indices: u32,
    pub err: PackError,

    pub fn deinit(*_) {
        freeBytes(_.midx_bytes);
        _.midx_bytes = dupBytes("");
    }
}

/// Sort `MultiIndexEntry` items by `(oid ASC, pack_index ASC)`.
fn sortMultiIndexEntries(items: []MultiIndexEntry) {
    const n = items.len;
    if (n < 2) return;
    let start = n / 2;
    while (start > 0) {
        start -= 1;
        siftDownMidx(items, start, n);
    }
    let end = n;
    while (end > 1) {
        end -= 1;
        const tmp = items[0];
        items[0] = items[end];
        items[end] = tmp;
        siftDownMidx(items, 0, end);
    }
}

fn midxEntryLess(a: MultiIndexEntry, b: MultiIndexEntry): bool {
    const cmp = compareObjectIds(a.oid, b.oid);
    if (cmp != Ordering.Equal) return cmp == Ordering.Less;
    return a.pack_index < b.pack_index;
}

fn siftDownMidx(items: []MultiIndexEntry, start_in: usize, end: usize) {
    let root = start_in;
    while (root * 2 + 1 < end) {
        let child = root * 2 + 1;
        let swap = root;
        if (midxEntryLess(items[swap], items[child])) {
            swap = child;
        }
        if (child + 1 < end && midxEntryLess(items[swap], items[child + 1])) {
            swap = child + 1;
        }
        if (swap == root) return;
        const tmp = items[root];
        items[root] = items[swap];
        items[swap] = tmp;
        root = swap;
    }
}

/// Encode a complete `multi-pack-index` binary file from one or more `IndexFile`s
/// (`gix_pack::multi_index::write_from_index_paths`).
/// Inputs are sorted alphabetically by name; duplicate OIDs across packs keep the lowest `pack_index`.
pub fn writeMultiIndex(
    inputs: []const MultiIndexInput,
    object_hash: HashKind,
): WriteMultiIndexResult {
    if (inputs.len == 0) {
        return WriteMultiIndexResult{
            ok: false,
            midx_bytes: dupBytes(""),
            checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            num_indices: 0,
            err: PackError.fail(PackErrorKind.CorruptMultiIndex, "Cannot write MIDX with zero pack indices"),
        };
    }

    // Sort inputs alphabetically by index name
    let sorted_inputs = PackList<MultiIndexInput>.initCapacity(inputs.len);
    defer sorted_inputs.deinit();
    sorted_inputs.pushSlice(inputs);

    let i: usize = 1;
    while (i < sorted_inputs.len()) {
        const key = sorted_inputs.items.items[i];
        let j = i;
        while (j > 0 && compareBytes(key.name, sorted_inputs.items.items[j - 1].name) == Ordering.Less) {
            sorted_inputs.items.items[j] = sorted_inputs.items.items[j - 1];
            j -= 1;
        }
        sorted_inputs.items.items[j] = key;
        i += 1;
    }

    // Collect names slice and all entries
    let name_slices = PackList<[]const u8>.initCapacity(sorted_inputs.len());
    defer name_slices.deinit();
    let all_entries = PackList<MultiIndexEntry>.init();
    defer all_entries.deinit();

    i = 0;
    while (i < sorted_inputs.len()) {
        const inp = sorted_inputs.items.items[i];
        if (i > 0 && std.mem.eql(u8, inp.name, sorted_inputs.items.items[i - 1].name)) {
            return WriteMultiIndexResult{
                ok: false,
                midx_bytes: dupBytes(""),
                checksum: ObjectId.nullId(object_hash),
                num_objects: 0,
                num_indices: 0,
                err: PackError.fail(PackErrorKind.DuplicateEntry, "Duplicate pack index name in MIDX input"),
            };
        }
        name_slices.push(inp.name);
        const n_obj = inp.index.numObjects();
        let oi: u32 = 0;
        while (oi < n_obj) {
            if (e := inp.index.entryAtIndex(oi)) {
                all_entries.push(MultiIndexEntry.new(e.oid, e.pack_offset, @as(PackIndex, @intCast(i))));
            }
            oi += 1;
        }
        i += 1;
    }

    // Sort and deduplicate entries (keeping lowest pack_index for each OID)
    sortMultiIndexEntries(all_entries.asMutSlice());
    let dedup = PackList<MultiIndexEntry>.initCapacity(all_entries.len());
    defer dedup.deinit();

    i = 0;
    while (i < all_entries.len()) {
        const cur = all_entries.items.items[i];
        if (dedup.len() == 0 || !dedup.items.items[dedup.len() - 1].oid.eql(cur.oid)) {
            dedup.push(cur);
        }
        i += 1;
    }

    // Build fanout and identify large offsets
    let fan: [256]u32 = @splat(0);
    let large_offsets = PackList<u64>.init();
    defer large_offsets.deinit();

    i = 0;
    while (i < dedup.len()) {
        const cur = dedup.items.items[i];
        const fb: usize = @as(usize, cur.oid.firstByte());
        fan[fb] += 1;
        if (@as(u64, cur.pack_offset) >= @as(u64, MIDX_LARGE_OFFSET_FLAG)) {
            large_offsets.push(@as(u64, cur.pack_offset));
        }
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
    const pnam_size = indexNamesStorageSize(name_slices.asSlice());
    const oidf_size: u64 = @as(u64, FAN_LEN * 4);
    const oidl_size: u64 = @as(u64, dedup.len() * hlen);
    const ooff_size: u64 = @as(u64, dedup.len() * 8);
    const loff_size: u64 = @as(u64, large_offsets.len() * 8);
    const has_loff = large_offsets.len() > 0;

    // Plan chunk table via `gix-chunk`
    let chunk_idx = ChunkIndex.forWriting();
    defer chunk_idx.deinit(std.heap.page_allocator);

    chunk_idx.planChunk(std.heap.page_allocator, CHUNK_PNAM, pnam_size) catch {
        return WriteMultiIndexResult{
            ok: false,
            midx_bytes: dupBytes(""),
            checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            num_indices: 0,
            err: PackError.fail(PackErrorKind.AllocationLimit, "Failed to plan PNAM chunk"),
        };
    };
    chunk_idx.planChunk(std.heap.page_allocator, CHUNK_OIDF, oidf_size) catch {
        return WriteMultiIndexResult{
            ok: false,
            midx_bytes: dupBytes(""),
            checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            num_indices: 0,
            err: PackError.fail(PackErrorKind.AllocationLimit, "Failed to plan OIDF chunk"),
        };
    };
    chunk_idx.planChunk(std.heap.page_allocator, CHUNK_OIDL, oidl_size) catch {
        return WriteMultiIndexResult{
            ok: false,
            midx_bytes: dupBytes(""),
            checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            num_indices: 0,
            err: PackError.fail(PackErrorKind.AllocationLimit, "Failed to plan OIDL chunk"),
        };
    };
    chunk_idx.planChunk(std.heap.page_allocator, CHUNK_OOFF, ooff_size) catch {
        return WriteMultiIndexResult{
            ok: false,
            midx_bytes: dupBytes(""),
            checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            num_indices: 0,
            err: PackError.fail(PackErrorKind.AllocationLimit, "Failed to plan OOFF chunk"),
        };
    };
    if (has_loff) {
        chunk_idx.planChunk(std.heap.page_allocator, CHUNK_LOFF, loff_size) catch {
            return WriteMultiIndexResult{
                ok: false,
                midx_bytes: dupBytes(""),
                checksum: ObjectId.nullId(object_hash),
                num_objects: 0,
                num_indices: 0,
                err: PackError.fail(PackErrorKind.AllocationLimit, "Failed to plan LOFF chunk"),
            };
        };
    }

    let out = PackList<u8>.initCapacity(MIDX_HEADER_SIZE + @as(usize, @intCast(chunk_idx.plannedStorageSize())) + 128 + hlen);

    // 12-byte MIDX header
    out.pushSlice(MIDX_SIGNATURE[0..4]);
    out.push(MultiIndexVersion.V1.asU8());
    out.push(if (object_hash == HashKind.Sha1) 1 else 2);
    out.push(@as(u8, @intCast(chunk_idx.numChunks())));
    out.push(0); // base MIDX count = 0
    pushBeU32(&out, @as(u32, @intCast(sorted_inputs.len())));

    // Chunk table of contents
    const toc_buf: std.ArrayList(u8) = .empty;
    let cw = chunk_idx.intoWrite(std.heap.page_allocator, toc_buf, MIDX_HEADER_SIZE) catch {
        out.deinit();
        return WriteMultiIndexResult{
            ok: false,
            midx_bytes: dupBytes(""),
            checksum: ObjectId.nullId(object_hash),
            num_objects: 0,
            num_indices: 0,
            err: PackError.fail(PackErrorKind.CorruptMultiIndex, "Failed to encode MIDX chunk TOC"),
        };
    };
    let toc_out = cw.intoInner(std.heap.page_allocator);
    defer toc_out.deinit(std.heap.page_allocator);
    out.pushSlice(toc_out.items);

    // Chunk 1: PNAM
    encodeIndexNamesChunk(name_slices.asSlice(), &out);

    // Chunk 2: OIDF
    f = 0;
    while (f < FAN_LEN) {
        pushBeU32(&out, fan[f]);
        f += 1;
    }

    // Chunk 3: OIDL
    i = 0;
    while (i < dedup.len()) {
        out.pushSlice(dedup.items.items[i].oid.asSlice());
        i += 1;
    }

    // Chunk 4: OOFF
    let next_large: u32 = 0;
    i = 0;
    while (i < dedup.len()) {
        const cur = dedup.items.items[i];
        pushBeU32(&out, cur.pack_index);
        const off64: u64 = @as(u64, cur.pack_offset);
        if (off64 >= @as(u64, MIDX_LARGE_OFFSET_FLAG)) {
            pushBeU32(&out, MIDX_LARGE_OFFSET_FLAG | next_large);
            next_large += 1;
        } else {
            pushBeU32(&out, @as(u32, @intCast(off64)));
        }
        i += 1;
    }

    // Chunk 5 (optional): LOFF
    if (has_loff) {
        i = 0;
        while (i < large_offsets.len()) {
            pushBeU64(&out, large_offsets.items.items[i]);
            i += 1;
        }
    }

    // Trailing MIDX checksum
    let h = hasher(object_hash);
    h.update(out.asSlice());
    const digest = h.finalize();
    out.pushSlice(digest.asSlice());

    return WriteMultiIndexResult{
        ok: true,
        midx_bytes: out.toOwnedSlice(),
        checksum: digest,
        num_objects: @as(u32, @intCast(dedup.len())),
        num_indices: @as(u32, @intCast(sorted_inputs.len())),
        err: PackError.ok(),
    };
}

// =============================================================================
// MIDX Verification (`gix_pack::multi_index::verify`)
// =============================================================================

/// Verify the trailing checksum of a `MultiIndexFile` (`gix_pack::multi_index::File::verify_checksum`).
pub fn verifyMultiIndexChecksum(
    midx: *const MultiIndexFile,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): ChecksumVerifyResult {
    return verifyChecksumOnDiskOrMem(
        midx.getPath(),
        midx.rawBytes(),
        midx.checksum(),
        midx.objectHash(),
        progress,
        interrupt,
    );
}

/// Verify structural invariants of a `MultiIndexFile`:
/// - Checksum matches trailer
/// - Fanout table is monotonic and `fan[255] == num_objects`
/// - All OIDs are strictly sorted and sit inside their fanout buckets
/// - Every `pack_index` is `< num_indices` and every large offset index is in bounds
pub fn verifyMultiIndexIntegrity(
    midx: *const MultiIndexFile,
    progress: *ProgressCounter,
    interrupt: *InterruptFlag,
): ChecksumVerifyResult {
    const chk = verifyMultiIndexChecksum(midx, progress, interrupt);
    if (!chk.ok) return chk;

    const fan = midx.fanout();
    if (verifyFan(fan[0..FAN_LEN]) != null) {
        return ChecksumVerifyResult.failure(
            midx.objectHash(),
            PackError.fail(PackErrorKind.CorruptFanout, "MIDX fanout table is not monotonic"),
        );
    }

    const n = midx.numObjects();
    const num_packs = midx.numIndices();
    let prev_oid = ObjectId.nullId(midx.objectHash());
    let has_prev = false;

    let i: u32 = 0;
    while (i < n) {
        if (interrupt.isCancelled()) {
            return ChecksumVerifyResult.failure(
                midx.objectHash(),
                PackError.fail(PackErrorKind.Interrupted, "MIDX integrity verification cancelled"),
            );
        }
        const oid = midx.oidAtIndex(i) ?? return ChecksumVerifyResult.failure(
            midx.objectHash(),
            PackError.fail(PackErrorKind.CorruptMultiIndex, "Failed to read OID from MIDX"),
        );
        if (has_prev) {
            if (compareObjectIds(prev_oid, oid) != Ordering.Less) {
                return ChecksumVerifyResult.failure(
                    midx.objectHash(),
                    PackError.fail(PackErrorKind.UnsortedInput, "MIDX OIDL table is not strictly sorted"),
                );
            }
        }
        const fb: usize = @as(usize, oid.firstByte());
        const lo: u32 = if (fb == 0) 0 else fan[fb - 1];
        const hi: u32 = fan[fb];
        if (i < lo || i >= hi) {
            return ChecksumVerifyResult.failure(
                midx.objectHash(),
                PackError.fail(PackErrorKind.CorruptFanout, "MIDX OID falls outside its fanout bucket"),
            );
        }
        const loc = midx.packIdAndPackOffsetAtIndex(i) ?? return ChecksumVerifyResult.failure(
            midx.objectHash(),
            PackError.fail(PackErrorKind.CorruptMultiIndex, "MIDX entry has out-of-bounds large offset"),
        );
        if (loc.pack_index >= num_packs) {
            return ChecksumVerifyResult.failure(
                midx.objectHash(),
                PackError.mismatch(
                    PackErrorKind.CorruptMultiIndex,
                    "MIDX entry pack_index exceeds num_indices",
                    @as(u64, num_packs),
                    @as(u64, loc.pack_index),
                ),
            );
        }
        prev_oid = oid;
        has_prev = true;
        i += 1;
    }

    return chk;
}
