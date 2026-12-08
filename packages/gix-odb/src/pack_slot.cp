// Pack index (.idx v2), multi-pack-index (MIDX), packfile (.pack) delta decoder, PackSlot abstraction, and prefix disambiguation (crates.io/gix-odb@0.88.0)
const std = @import("std");
import { exists as fsExists, isDirectory as fsIsDirectory, readFileSync as fsReadFileSync } from "cap:fs";
import { decompressZlib, compressZlib, crc32 } from "cap:deflate";
import {
    HashKind,
    ObjectId,
    Prefix,
    Ordering,
    Hasher,
    hasher,
    PREFIX_MIN_HEX_LEN,
    ObjectKind,
    computeObjectId,
    OdbList,
    OdbError,
    OdbErrorKind,
    CompressionLevel,
    OnDiskFileState,
    Header,
    PackedHeaderOutcome,
    Data,
    Location,
    PackId,
    FindResult,
    HeaderResult,
    DEFAULT_MAX_RECURSION_DEPTH,
    dupBytes,
    freeBytes,
} from "./types.cp";
import { DEFAULT_LOOSE_DECOMPRESS_LIMIT } from "./loose.cp";

/// Read a big-endian `u32` from `buf[off..off+4]`.
pub fn readBeU32(buf: []const u8, off: usize): u32 {
    return (@as(u32, buf[off]) << 24) |
        (@as(u32, buf[off + 1]) << 16) |
        (@as(u32, buf[off + 2]) << 8) |
        @as(u32, buf[off + 3]);
}

/// Read a big-endian `u64` from `buf[off..off+8]`.
pub fn readBeU64(buf: []const u8, off: usize): u64 {
    return (@as(u64, readBeU32(buf, off)) << 32) | @as(u64, readBeU32(buf, off + 4));
}

/// Append a big-endian `u32` to `out`.
pub fn pushBeU32(out: *OdbList<u8>, v: u32) {
    out.push(@as(u8, @truncate((v >> 24) & 0xff)));
    out.push(@as(u8, @truncate((v >> 16) & 0xff)));
    out.push(@as(u8, @truncate((v >> 8) & 0xff)));
    out.push(@as(u8, @truncate(v & 0xff)));
}

/// Append a big-endian `u64` to `out`.
pub fn pushBeU64(out: *OdbList<u8>, v: u64) {
    pushBeU32(out, @as(u32, @truncate((v >> 32) & 0xffffffff)));
    pushBeU32(out, @as(u32, @truncate(v & 0xffffffff)));
}

/// Outcome classification for prefix lookup and disambiguation.
pub enum DisambiguationStatus {
    NotFound,
    Unique,
    Ambiguous,
    Error,
}

/// Result of prefix lookup or prefix disambiguation
/// (mirrors `gix_odb::store::prefix::lookup::Outcome` and `disambiguate_prefix`).
pub struct DisambiguationResult {
    pub status: DisambiguationStatus,
    pub id: ObjectId,
    pub prefix: Prefix,
    pub err: OdbError,

    pub static fn notFound(): DisambiguationResult {
        return DisambiguationResult{
            status: DisambiguationStatus.NotFound,
            id: ObjectId.nullSha1(),
            prefix: Prefix.fromObjectId(ObjectId.nullSha1()),
            err: OdbError.ok(),
        };
    }

    pub static fn unique(id: ObjectId): DisambiguationResult {
        return DisambiguationResult{
            status: DisambiguationStatus.Unique,
            id: id,
            prefix: Prefix.fromObjectId(id),
            err: OdbError.ok(),
        };
    }

    pub static fn uniquePrefix(id: ObjectId, prefix: Prefix): DisambiguationResult {
        return DisambiguationResult{
            status: DisambiguationStatus.Unique,
            id: id,
            prefix: prefix,
            err: OdbError.ok(),
        };
    }

    pub static fn ambiguous(): DisambiguationResult {
        return DisambiguationResult{
            status: DisambiguationStatus.Ambiguous,
            id: ObjectId.nullSha1(),
            prefix: Prefix.fromObjectId(ObjectId.nullSha1()),
            err: OdbError.fail(OdbErrorKind.AmbiguousPrefix, "Object prefix is ambiguous"),
        };
    }

    pub static fn failure(err: OdbError): DisambiguationResult {
        return DisambiguationResult{
            status: DisambiguationStatus.Error,
            id: ObjectId.nullSha1(),
            prefix: Prefix.fromObjectId(ObjectId.nullSha1()),
            err: err,
        };
    }

    pub fn isUnique(): bool {
        return _.status == DisambiguationStatus.Unique;
    }

    pub fn isAmbiguous(): bool {
        return _.status == DisambiguationStatus.Ambiguous;
    }

    pub fn isNotFound(): bool {
        return _.status == DisambiguationStatus.NotFound;
    }

    pub fn isError(): bool {
        return _.status == DisambiguationStatus.Error;
    }
}

/// A potentially ambiguous prefix candidate for `disambiguatePrefix`
/// (mirrors `gix_odb::store::prefix::disambiguate::Candidate`).
pub struct PrefixCandidate {
    pub id: ObjectId,
    pub hex_len: usize,

    pub static fn new(id: ObjectId, hex_len: usize): PrefixCandidate? {
        const res = Prefix.new(id, hex_len);
        if (!res.ok) {
            return null;
        }
        return PrefixCandidate{ id: id, hex_len: hex_len };
    }

    pub fn toPrefix(): Prefix {
        const res = Prefix.new(_.id, _.hex_len);
        return res.value;
    }

    pub fn incHexLen(*_): bool {
        const max_len = _.id.kind().lenInHex();
        if (_.hex_len >= max_len) {
            return false;
        }
        _.hex_len += 1;
        return true;
    }

    pub fn hexLen(): usize {
        return _.hex_len;
    }
}

/// Append `oid` to `candidates` only if not already present.
pub fn pushUniqueOid(candidates: *OdbList<ObjectId>, oid: ObjectId) {
    let i: usize = 0;
    while (i < candidates.len) {
        if (candidates.ptr[i].eql(oid)) {
            return;
        }
        i += 1;
    }
    candidates.push(oid);
}

/// A single entry in a Git pack index (`.idx`).
pub struct IndexEntry {
    pub oid: ObjectId,
    pub pack_offset: u64,
    pub crc32_val: u32,
    pub has_crc32: bool,

    pub static fn new(oid: ObjectId, pack_offset: u64, crc32_val: u32): IndexEntry {
        return IndexEntry{
            oid: oid,
            pack_offset: pack_offset,
            crc32_val: crc32_val,
            has_crc32: true,
        };
    }
}

/// Sort `IndexEntry` slice ascending by `oid`.
fn sortIndexEntries(items: []IndexEntry) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].oid.cmp(key.oid) == Ordering.Greater) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Parsed Git pack index file (`.idx` v2) supporting O(log N) OID lookup and prefix lookup
/// via its 256-entry fanout table.
pub struct IndexFile {
    pub path: []u8,
    pub object_hash: HashKind,
    pub version: u32,
    pub fanout: [256]u32,
    pub entries: OdbList<IndexEntry>,
    pub pack_checksum: ObjectId,
    pub idx_checksum: ObjectId,

    pub static fn empty(path: []const u8, object_hash: HashKind): IndexFile {
        return IndexFile{
            path: dupBytes(path),
            object_hash: object_hash,
            version: 2,
            fanout: @splat(0),
            entries: OdbList<IndexEntry>.new(),
            pack_checksum: ObjectId.nullId(object_hash),
            idx_checksum: ObjectId.nullId(object_hash),
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.path);
        _.path = dupBytes("");
        _.entries.deinit();
    }

    /// Build an `IndexFile` from an unsorted slice of `IndexEntry`, sorting OIDs and populating the fanout table.
    pub static fn fromEntries(path: []const u8, object_hash: HashKind, raw_entries: []const IndexEntry): IndexFile {
        let idx = IndexFile.empty(path, object_hash);
        idx.entries.pushSlice(raw_entries);
        sortIndexEntries(idx.entries.asMutSlice());
        idx.rebuildFanout();
        return idx;
    }

    /// Recompute the 256-entry cumulative fanout table from sorted `entries`.
    pub fn rebuildFanout(*_) {
        let b: usize = 0;
        while (b < 256) {
            _.fanout[b] = 0;
            b += 1;
        }
        let i: usize = 0;
        while (i < _.entries.len) {
            const fb = @as(usize, _.entries.ptr[i].oid.firstByte());
            _.fanout[fb] += 1;
            i += 1;
        }
        let acc: u32 = 0;
        b = 0;
        while (b < 256) {
            acc += _.fanout[b];
            _.fanout[b] = acc;
            b += 1;
        }
    }

    /// Parse a Git `.idx` v2 binary buffer into an `IndexFile`.
    pub static fn fromBytes(path: []const u8, bytes: []const u8, object_hash: HashKind): IndexFile? {
        const hash_len = object_hash.lenInBytes();
        // Header: 4 magic + 4 version + 256*4 fanout = 1032 bytes minimum
        if (bytes.len < 8 + 256 * 4 + hash_len * 2) {
            return null;
        }
        // Check v2 magic: 0xff, 't', 'O', 'c'
        if (bytes[0] != 0xff || bytes[1] != 't' || bytes[2] != 'O' || bytes[3] != 'c') {
            return null;
        }
        const ver = readBeU32(bytes, 4);
        if (ver != 2) {
            return null;
        }

        let idx = IndexFile.empty(path, object_hash);
        idx.version = ver;
        let b: usize = 0;
        let prev: u32 = 0;
        while (b < 256) {
            const val = readBeU32(bytes, 8 + b * 4);
            if (val < prev) {
                idx.deinit();
                return null;
            }
            idx.fanout[b] = val;
            prev = val;
            b += 1;
        }

        const num_objs = @as(usize, idx.fanout[255]);
        const oid_table_off: usize = 8 + 256 * 4;
        const crc_table_off: usize = oid_table_off + num_objs * hash_len;
        const off32_table_off: usize = crc_table_off + num_objs * 4;
        const off64_table_off: usize = off32_table_off + num_objs * 4;

        if (off64_table_off + hash_len * 2 > bytes.len) {
            idx.deinit();
            return null;
        }

        * = idx.entries.reserve(num_objs);
        let i: usize = 0;
        while (i < num_objs) {
            const oid_start = oid_table_off + i * hash_len;
            const oid_opt = ObjectId.tryFromBytes(bytes[oid_start..(oid_start + hash_len)]);
            let oid = ObjectId.nullId(object_hash);
            if (oid_val := oid_opt) {
                oid = oid_val;
            } else {
                idx.deinit();
                return null;
            }
            const crc_val = readBeU32(bytes, crc_table_off + i * 4);
            const raw_off32 = readBeU32(bytes, off32_table_off + i * 4);
            let pack_offset: u64 = 0;
            if ((raw_off32 & 0x80000000) != 0) {
                const large_idx = @as(usize, raw_off32 & 0x7fffffff);
                const pos64 = off64_table_off + large_idx * 8;
                if (pos64 + 8 > bytes.len - hash_len * 2) {
                    idx.deinit();
                    return null;
                }
                pack_offset = readBeU64(bytes, pos64);
            } else {
                pack_offset = @as(u64, raw_off32);
            }
            idx.entries.push(IndexEntry.new(oid, pack_offset, crc_val));
            i += 1;
        }

        const trailer_start = bytes.len - hash_len * 2;
        if (pchk := ObjectId.tryFromBytes(bytes[trailer_start..(trailer_start + hash_len)])) {
            idx.pack_checksum = pchk;
        }
        if (ichk := ObjectId.tryFromBytes(bytes[(trailer_start + hash_len)..bytes.len])) {
            idx.idx_checksum = ichk;
        }
        return idx;
    }

    /// Load and parse a Git `.idx` v2 file from disk.
    pub static fn fromFile(path: []const u8, object_hash: HashKind): IndexFile? {
        if (!fsExists(path) || fsIsDirectory(path)) return null;
        const bytes = fsReadFileSync(path);
        return IndexFile.fromBytes(path, bytes, object_hash);
    }

    /// Encode this `IndexFile` into a valid Git `.idx` v2 binary buffer.
    pub fn encodeV2(): OdbList<u8> {
        let out = OdbList<u8>.new();
        // Magic + version 2
        out.push(0xff);
        out.push('t');
        out.push('O');
        out.push('c');
        pushBeU32(&out, 2);

        // Fanout table
        let b: usize = 0;
        while (b < 256) {
            pushBeU32(&out, _.fanout[b]);
            b += 1;
        }

        // OID table
        let i: usize = 0;
        while (i < _.entries.len) {
            out.pushSlice(_.entries.ptr[i].oid.asSlice());
            i += 1;
        }

        // CRC32 table
        i = 0;
        while (i < _.entries.len) {
            pushBeU32(&out, _.entries.ptr[i].crc32_val);
            i += 1;
        }

        // 32-bit offset table + collect 64-bit offsets
        let large_offsets = OdbList<u64>.new();
        i = 0;
        while (i < _.entries.len) {
            const off = _.entries.ptr[i].pack_offset;
            if (off >= 0x80000000) {
                const large_idx = @as(u32, @truncate(large_offsets.len));
                large_offsets.push(off);
                pushBeU32(&out, 0x80000000 | large_idx);
            } else {
                pushBeU32(&out, @as(u32, @truncate(off)));
            }
            i += 1;
        }

        // 64-bit offset table
        i = 0;
        while (i < large_offsets.len) {
            pushBeU64(&out, large_offsets.ptr[i]);
            i += 1;
        }
        large_offsets.deinit();

        // Pack checksum
        out.pushSlice(_.pack_checksum.asSlice());

        // Index checksum over all preceding bytes
        let h = hasher(_.object_hash);
        h.update(out.asSlice());
        const idx_hash = h.tryFinalize();
        out.pushSlice(idx_hash.asSlice());
        return out;
    }

    pub fn numObjects(): u32 {
        return @as(u32, @truncate(_.entries.len));
    }

    pub fn oidAtIndex(entry_index: u32): ObjectId {
        return _.entries.ptr[@as(usize, entry_index)].oid;
    }

    pub fn packOffsetAtIndex(entry_index: u32): u64 {
        return _.entries.ptr[@as(usize, entry_index)].pack_offset;
    }

    /// O(log N) binary search for `id` using the 256-entry fanout table.
    pub fn lookup(id: ObjectId): u32? {
        if (_.entries.len == 0) return null;
        const fb = @as(usize, id.firstByte());
        let lo: usize = if (fb == 0) 0 else @as(usize, _.fanout[fb - 1]);
        let hi: usize = @as(usize, _.fanout[fb]);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = _.entries.ptr[mid].oid.cmp(id);
            if (ord == Ordering.Equal) {
                return @as(u32, @truncate(mid));
            } else if (ord == Ordering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    /// Look up objects matching `prefix` using the fanout bounds.
    /// If `candidates` is non-null, appends all matching OIDs without early abort.
    pub fn lookupPrefix(prefix: Prefix, candidates: (*OdbList<ObjectId>)?): DisambiguationResult {
        if (_.entries.len == 0 || prefix.hexLen() < 2) {
            return DisambiguationResult.notFound();
        }
        const fb = @as(usize, prefix.asObjectId().firstByte());
        let lo: usize = if (fb == 0) 0 else @as(usize, _.fanout[fb - 1]);
        let hi: usize = @as(usize, _.fanout[fb]);
        if (lo >= hi) {
            return DisambiguationResult.notFound();
        }

        // Binary search to locate any matching entry or lower bound.
        let left = lo;
        let right = hi;
        while (left < right) {
            const mid = left + (right - left) / 2;
            const ord = prefix.cmpObjectId(_.entries.ptr[mid].oid);
            if (ord == Ordering.Greater) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }

        let match_count: usize = 0;
        let first_match = ObjectId.nullId(_.object_hash);
        let idx = left;
        while (idx < hi) {
            const oid = _.entries.ptr[idx].oid;
            if (prefix.cmpObjectId(oid) != Ordering.Equal) {
                break;
            }
            if (cands := candidates) {
                pushUniqueOid(cands, oid);
            }
            if (match_count == 0) {
                first_match = oid;
            }
            match_count += 1;
            if (candidates == null && match_count > 1) {
                return DisambiguationResult.ambiguous();
            }
            idx += 1;
        }

        if (match_count == 0) {
            return DisambiguationResult.notFound();
        }
        if (match_count == 1) {
            return DisambiguationResult.unique(first_match);
        }
        return DisambiguationResult.ambiguous();
    }
}

/// Entry inside a Git multi-pack-index (`MIDX`).
pub struct MultiIndexEntry {
    pub oid: ObjectId,
    pub pack_index: u32,
    pub pack_offset: u64,

    pub static fn new(oid: ObjectId, pack_index: u32, pack_offset: u64): MultiIndexEntry {
        return MultiIndexEntry{
            oid: oid,
            pack_index: pack_index,
            pack_offset: pack_offset,
        };
    }
}

fn sortMultiIndexEntries(items: []MultiIndexEntry) {
    let i: usize = 1;
    while (i < items.len) {
        const key = items[i];
        let j: usize = i;
        while (j > 0 && items[j - 1].oid.cmp(key.oid) == Ordering.Greater) {
            items[j] = items[j - 1];
            j -= 1;
        }
        items[j] = key;
        i += 1;
    }
}

/// Parsed Git multi-pack-index (`multi-pack-index` / `MIDX`) covering multiple packs.
pub struct MultiIndexFile {
    pub path: []u8,
    pub object_hash: HashKind,
    pub pack_names: OdbList<[]u8>,
    pub fanout: [256]u32,
    pub entries: OdbList<MultiIndexEntry>,

    pub static fn empty(path: []const u8, object_hash: HashKind): MultiIndexFile {
        return MultiIndexFile{
            path: dupBytes(path),
            object_hash: object_hash,
            pack_names: OdbList<[]u8>.new(),
            fanout: @splat(0),
            entries: OdbList<MultiIndexEntry>.new(),
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.path);
        _.path = dupBytes("");
        let i: usize = 0;
        while (i < _.pack_names.len) {
            freeBytes(_.pack_names.ptr[i]);
            i += 1;
        }
        _.pack_names.deinit();
        _.entries.deinit();
    }

    pub static fn fromEntries(
        path: []const u8,
        object_hash: HashKind,
        names: []const []const u8,
        raw_entries: []const MultiIndexEntry,
    ): MultiIndexFile {
        let midx = MultiIndexFile.empty(path, object_hash);
        let i: usize = 0;
        while (i < names.len) {
            midx.pack_names.push(dupBytes(names[i]));
            i += 1;
        }
        midx.entries.pushSlice(raw_entries);
        sortMultiIndexEntries(midx.entries.asMutSlice());
        midx.rebuildFanout();
        return midx;
    }

    pub fn rebuildFanout(*_) {
        let b: usize = 0;
        while (b < 256) {
            _.fanout[b] = 0;
            b += 1;
        }
        let i: usize = 0;
        while (i < _.entries.len) {
            const fb = @as(usize, _.entries.ptr[i].oid.firstByte());
            _.fanout[fb] += 1;
            i += 1;
        }
        let acc: u32 = 0;
        b = 0;
        while (b < 256) {
            acc += _.fanout[b];
            _.fanout[b] = acc;
            b += 1;
        }
    }

    /// Parse a Git `MIDX` v1 binary buffer (chunks: `PNAM`, `OIDF`, `OIDL`, `OOFF`, `LOFF`).
    pub static fn fromBytes(path: []const u8, bytes: []const u8, object_hash: HashKind): MultiIndexFile? {
        if (bytes.len < 12) return null;
        if (!std.mem.eql(u8, bytes[0..4], "MIDX")) return null;
        const version = bytes[4];
        const hash_ver = bytes[5];
        const num_chunks = @as(usize, bytes[6]);
        // hash_ver: 1 = SHA-1, 2 = SHA-256
        if (object_hash == HashKind.Sha1 && hash_ver != 1) return null;
        if (object_hash == HashKind.Sha256 && hash_ver != 2) return null;
        if (version != 1) return null;

        const toc_end = 12 + (num_chunks + 1) * 12;
        if (toc_end > bytes.len) return null;

        let pnam_start: usize = 0;
        let pnam_end: usize = 0;
        let oidf_start: usize = 0;
        let oidl_start: usize = 0;
        let ooff_start: usize = 0;
        let loff_start: usize = 0;
        let has_oidf = false;
        let has_oidl = false;
        let has_ooff = false;
        let has_loff = false;

        let c: usize = 0;
        while (c < num_chunks) {
            const entry_off = 12 + c * 12;
            const cid = bytes[entry_off..(entry_off + 4)];
            const c_start = @as(usize, @truncate(readBeU64(bytes, entry_off + 4)));
            const c_next = @as(usize, @truncate(readBeU64(bytes, entry_off + 12 + 4)));
            if (c_start > bytes.len || c_next > bytes.len || c_next < c_start) {
                return null;
            }
            if (std.mem.eql(u8, cid, "PNAM")) {
                pnam_start = c_start;
                pnam_end = c_next;
            } else if (std.mem.eql(u8, cid, "OIDF")) {
                oidf_start = c_start;
                has_oidf = true;
            } else if (std.mem.eql(u8, cid, "OIDL")) {
                oidl_start = c_start;
                has_oidl = true;
            } else if (std.mem.eql(u8, cid, "OOFF")) {
                ooff_start = c_start;
                has_ooff = true;
            } else if (std.mem.eql(u8, cid, "LOFF")) {
                loff_start = c_start;
                has_loff = true;
            }
            c += 1;
        }

        if (!has_oidf || !has_oidl || !has_ooff) {
            return null;
        }

        let midx = MultiIndexFile.empty(path, object_hash);
        // Parse NUL-delimited pack names from PNAM
        if (pnam_end > pnam_start) {
            let p = pnam_start;
            while (p < pnam_end) {
                let end = p;
                while (end < pnam_end && bytes[end] != 0) {
                    end += 1;
                }
                if (end > p) {
                    midx.pack_names.push(dupBytes(bytes[p..end]));
                }
                p = end + 1;
            }
        }

        // Parse 256-entry fanout from OIDF
        if (oidf_start + 256 * 4 > bytes.len) {
            midx.deinit();
            return null;
        }
        let b: usize = 0;
        while (b < 256) {
            midx.fanout[b] = readBeU32(bytes, oidf_start + b * 4);
            b += 1;
        }

        const num_objs = @as(usize, midx.fanout[255]);
        const hash_len = object_hash.lenInBytes();
        if (oidl_start + num_objs * hash_len > bytes.len || ooff_start + num_objs * 8 > bytes.len) {
            midx.deinit();
            return null;
        }

        * = midx.entries.reserve(num_objs);
        let i: usize = 0;
        while (i < num_objs) {
            const oid_opt = ObjectId.tryFromBytes(bytes[(oidl_start + i * hash_len)..(oidl_start + (i + 1) * hash_len)]);
            let oid = ObjectId.nullId(object_hash);
            if (oid_val := oid_opt) {
                oid = oid_val;
            } else {
                midx.deinit();
                return null;
            }
            const pack_idx = readBeU32(bytes, ooff_start + i * 8);
            const raw_off = readBeU32(bytes, ooff_start + i * 8 + 4);
            let pack_off: u64 = 0;
            if ((raw_off & 0x80000000) != 0 && has_loff) {
                const lidx = @as(usize, raw_off & 0x7fffffff);
                if (loff_start + (lidx + 1) * 8 > bytes.len) {
                    midx.deinit();
                    return null;
                }
                pack_off = readBeU64(bytes, loff_start + lidx * 8);
            } else {
                pack_off = @as(u64, raw_off);
            }
            midx.entries.push(MultiIndexEntry.new(oid, pack_idx, pack_off));
            i += 1;
        }
        return midx;
    }

    pub static fn fromFile(path: []const u8, object_hash: HashKind): MultiIndexFile? {
        if (!fsExists(path) || fsIsDirectory(path)) return null;
        const bytes = fsReadFileSync(path);
        return MultiIndexFile.fromBytes(path, bytes, object_hash);
    }

    pub fn numObjects(): u32 {
        return @as(u32, @truncate(_.entries.len));
    }

    pub fn numPacks(): u32 {
        return @as(u32, @truncate(_.pack_names.len));
    }

    pub fn oidAtIndex(entry_index: u32): ObjectId {
        return _.entries.ptr[@as(usize, entry_index)].oid;
    }

    pub fn lookup(id: ObjectId): u32? {
        if (_.entries.len == 0) return null;
        const fb = @as(usize, id.firstByte());
        let lo: usize = if (fb == 0) 0 else @as(usize, _.fanout[fb - 1]);
        let hi: usize = @as(usize, _.fanout[fb]);
        while (lo < hi) {
            const mid = lo + (hi - lo) / 2;
            const ord = _.entries.ptr[mid].oid.cmp(id);
            if (ord == Ordering.Equal) {
                return @as(u32, @truncate(mid));
            } else if (ord == Ordering.Less) {
                lo = mid + 1;
            } else {
                hi = mid;
            }
        }
        return null;
    }

    pub fn lookupPrefix(prefix: Prefix, candidates: (*OdbList<ObjectId>)?): DisambiguationResult {
        if (_.entries.len == 0 || prefix.hexLen() < 2) {
            return DisambiguationResult.notFound();
        }
        const fb = @as(usize, prefix.asObjectId().firstByte());
        let lo: usize = if (fb == 0) 0 else @as(usize, _.fanout[fb - 1]);
        let hi: usize = @as(usize, _.fanout[fb]);
        if (lo >= hi) {
            return DisambiguationResult.notFound();
        }

        let left = lo;
        let right = hi;
        while (left < right) {
            const mid = left + (right - left) / 2;
            const ord = prefix.cmpObjectId(_.entries.ptr[mid].oid);
            if (ord == Ordering.Greater) {
                left = mid + 1;
            } else {
                right = mid;
            }
        }

        let match_count: usize = 0;
        let first_match = ObjectId.nullId(_.object_hash);
        let idx = left;
        while (idx < hi) {
            const oid = _.entries.ptr[idx].oid;
            if (prefix.cmpObjectId(oid) != Ordering.Equal) {
                break;
            }
            if (cands := candidates) {
                pushUniqueOid(cands, oid);
            }
            if (match_count == 0) {
                first_match = oid;
            }
            match_count += 1;
            if (candidates == null && match_count > 1) {
                return DisambiguationResult.ambiguous();
            }
            idx += 1;
        }

        if (match_count == 0) return DisambiguationResult.notFound();
        if (match_count == 1) return DisambiguationResult.unique(first_match);
        return DisambiguationResult.ambiguous();
    }
}

/// Apply a Git pack delta instruction stream to `base`, writing the reconstructed object into `out`.
pub fn applyGitDelta(base: []const u8, delta: []const u8, out: *OdbList<u8>): OdbError {
    let pos: usize = 0;
    // Decode base size varint
    let base_size: u64 = 0;
    let shift: u6 = 0;
    while (pos < delta.len) {
        const b = delta[pos];
        pos += 1;
        base_size |= @as(u64, b & 0x7f) << shift;
        if ((b & 0x80) == 0) break;
        if (shift >= 56) {
            return OdbError.fail(OdbErrorKind.CorruptPackData, "Delta base size varint overflow");
        }
        shift += 7;
    }
    if (base_size != @as(u64, base.len)) {
        return OdbError.sizeMismatch(@as(u64, base.len), base_size);
    }

    // Decode target size varint
    let target_size: u64 = 0;
    shift = 0;
    while (pos < delta.len) {
        const b = delta[pos];
        pos += 1;
        target_size |= @as(u64, b & 0x7f) << shift;
        if ((b & 0x80) == 0) break;
        if (shift >= 56) {
            return OdbError.fail(OdbErrorKind.CorruptPackData, "Delta target size varint overflow");
        }
        shift += 7;
    }

    out.clear();
    * = out.reserve(@as(usize, @truncate(target_size)));

    while (pos < delta.len) {
        const cmd = delta[pos];
        pos += 1;
        if ((cmd & 0x80) != 0) {
            // Copy from base
            let cp_off: usize = 0;
            let cp_size: usize = 0;
            if ((cmd & 0x01) != 0 && pos < delta.len) { cp_off |= @as(usize, delta[pos]); pos += 1; }
            if ((cmd & 0x02) != 0 && pos < delta.len) { cp_off |= @as(usize, delta[pos]) << 8; pos += 1; }
            if ((cmd & 0x04) != 0 && pos < delta.len) { cp_off |= @as(usize, delta[pos]) << 16; pos += 1; }
            if ((cmd & 0x08) != 0 && pos < delta.len) { cp_off |= @as(usize, delta[pos]) << 24; pos += 1; }
            if ((cmd & 0x10) != 0 && pos < delta.len) { cp_size |= @as(usize, delta[pos]); pos += 1; }
            if ((cmd & 0x20) != 0 && pos < delta.len) { cp_size |= @as(usize, delta[pos]) << 8; pos += 1; }
            if ((cmd & 0x40) != 0 && pos < delta.len) { cp_size |= @as(usize, delta[pos]) << 16; pos += 1; }
            if (cp_size == 0) {
                cp_size = 0x10000;
            }
            if (cp_off + cp_size > base.len) {
                return OdbError.fail(OdbErrorKind.CorruptPackData, "Delta copy range out of bounds");
            }
            out.pushSlice(base[cp_off..(cp_off + cp_size)]);
        } else if (cmd > 0) {
            // Insert literal bytes
            const ins_len = @as(usize, cmd);
            if (pos + ins_len > delta.len) {
                return OdbError.fail(OdbErrorKind.CorruptPackData, "Delta insert length out of bounds");
            }
            out.pushSlice(delta[pos..(pos + ins_len)]);
            pos += ins_len;
        } else {
            return OdbError.fail(OdbErrorKind.CorruptPackData, "Reserved delta opcode 0x00");
        }
    }

    if (@as(u64, out.len) != target_size) {
        return OdbError.sizeMismatch(@as(u64, out.len), target_size);
    }
    return OdbError.ok();
}

/// Decoded raw pack entry header.
pub struct PackEntryHeader {
    pub type_code: u8,
    pub size: u64,
    pub data_offset: usize,
    pub ofs_delta_base: u64,
    pub ref_delta_base: ObjectId,
    pub ok: bool,
}

/// Git packfile (`.pack`) reader supporting direct and delta-compressed entries.
pub struct PackDataFile {
    pub path: []u8,
    pub object_hash: HashKind,
    pub version: u32,
    pub num_objects: u32,
    pub raw: []u8,

    pub static fn fromBytes(path: []const u8, bytes: []const u8, object_hash: HashKind): PackDataFile? {
        const hash_len = object_hash.lenInBytes();
        if (bytes.len < 12 + hash_len) return null;
        if (!std.mem.eql(u8, bytes[0..4], "PACK")) return null;
        const ver = readBeU32(bytes, 4);
        if (ver != 2 && ver != 3) return null;
        const count = readBeU32(bytes, 8);
        return PackDataFile{
            path: dupBytes(path),
            object_hash: object_hash,
            version: ver,
            num_objects: count,
            raw: dupBytes(bytes),
        };
    }

    pub static fn fromFile(path: []const u8, object_hash: HashKind): PackDataFile? {
        if (!fsExists(path) || fsIsDirectory(path)) return null;
        const bytes = fsReadFileSync(path);
        return PackDataFile.fromBytes(path, bytes, object_hash);
    }

    pub fn deinit(*_) {
        freeBytes(_.path);
        freeBytes(_.raw);
        _.path = dupBytes("");
        _.raw = dupBytes("");
    }

    /// Decode the pack entry header starting at byte `offset` in `.pack`.
    pub fn decodeEntryHeader(offset: u64): PackEntryHeader {
        const bad = PackEntryHeader{
            type_code: 0,
            size: 0,
            data_offset: 0,
            ofs_delta_base: 0,
            ref_delta_base: ObjectId.nullId(_.object_hash),
            ok: false,
        };
        const off = @as(usize, @truncate(offset));
        if (off >= _.raw.len) return bad;

        let pos = off;
        const first = _.raw[pos];
        pos += 1;
        const type_code: u8 = (first >> 4) & 0x07;
        let size: u64 = @as(u64, first & 0x0f);
        let shift: u6 = 4;
        let cont = (first & 0x80) != 0;
        while (cont) {
            if (pos >= _.raw.len) return bad;
            const b = _.raw[pos];
            pos += 1;
            size |= @as(u64, b & 0x7f) << shift;
            cont = (b & 0x80) != 0;
            if (shift >= 56 && cont) return bad;
            shift += 7;
        }

        let ofs_base: u64 = 0;
        let ref_base = ObjectId.nullId(_.object_hash);
        if (type_code == 6) {
            // OFS_DELTA negative offset encoding
            if (pos >= _.raw.len) return bad;
            let b = _.raw[pos];
            pos += 1;
            let neg: u64 = @as(u64, b & 0x7f);
            while ((b & 0x80) != 0) {
                if (pos >= _.raw.len) return bad;
                b = _.raw[pos];
                pos += 1;
                neg = ((neg + 1) << 7) | @as(u64, b & 0x7f);
            }
            if (neg > offset) return bad;
            ofs_base = offset - neg;
        } else if (type_code == 7) {
            // REF_DELTA base OID
            const hlen = _.object_hash.lenInBytes();
            if (pos + hlen > _.raw.len) return bad;
            const oid_opt = ObjectId.tryFromBytes(_.raw[pos..(pos + hlen)]);
            ref_base = oid_opt ?? return bad;
            pos += hlen;
        }

        return PackEntryHeader{
            type_code: type_code,
            size: size,
            data_offset: pos,
            ofs_delta_base: ofs_base,
            ref_delta_base: ref_base,
            ok: true,
        };
    }

    static fn typeCodeToKind(type_code: u8): ObjectKind? {
        if (type_code == 1) return ObjectKind.Commit;
        if (type_code == 2) return ObjectKind.Tree;
        if (type_code == 3) return ObjectKind.Blob;
        if (type_code == 4) return ObjectKind.Tag;
        return null;
    }

    /// Decode only the header of the packed object at `offset`.
    pub fn tryHeaderAt(offset: u64, idx_file: (*IndexFile)?): HeaderResult {
        let cur_offset = offset;
        let num_deltas: u32 = 0;
        let top_size: u64 = 0;

        while (num_deltas <= @as(u32, @truncate(DEFAULT_MAX_RECURSION_DEPTH))) {
            const eh = _.decodeEntryHeader(cur_offset);
            if (!eh.ok) {
                return HeaderResult.failure(
                    OdbError.fail(OdbErrorKind.CorruptPackData, "Invalid pack entry header"),
                );
            }
            if (num_deltas == 0) {
                top_size = eh.size;
            }
            if (kind := PackDataFile.typeCodeToKind(eh.type_code)) {
                return HeaderResult.hit(
                    Header.fromPacked(PackedHeaderOutcome.new(kind, top_size, num_deltas, offset, 0)),
                );
            }
            if (eh.type_code == 6) {
                cur_offset = eh.ofs_delta_base;
                num_deltas += 1;
            } else if (eh.type_code == 7) {
                if (idx := idx_file) {
                    if (entry_i := idx.lookup(eh.ref_delta_base)) {
                        cur_offset = idx.packOffsetAtIndex(entry_i);
                        num_deltas += 1;
                    } else {
                        return HeaderResult.failure(
                            OdbError.fail(OdbErrorKind.NotFound, "Ref-delta base not found in pack index"),
                        );
                    }
                } else {
                    return HeaderResult.failure(
                        OdbError.fail(OdbErrorKind.CorruptPackData, "Ref-delta requires pack index"),
                    );
                }
            } else {
                return HeaderResult.failure(
                    OdbError.fail(OdbErrorKind.CorruptPackData, "Unknown pack object type code"),
                );
            }
        }
        return HeaderResult.failure(
            OdbError.fail(OdbErrorKind.DeltaDepthExceeded, "Pack delta chain exceeded recursion limit"),
        );
    }

    /// Fully decode a packed object (direct or delta-compressed) at `offset` into `out_buf`.
    pub fn decodeObjectAt(
        offset: u64,
        out_buf: *OdbList<u8>,
        idx_file: (*IndexFile)?,
        pack_id: u32,
        max_depth: usize,
    ): FindResult {
        const eh = _.decodeEntryHeader(offset);
        if (!eh.ok) {
            return FindResult.failure(OdbError.fail(OdbErrorKind.CorruptPackData, "Invalid pack entry header"));
        }

        const hash_len = _.object_hash.lenInBytes();
        const data_end = if (_.raw.len > hash_len) _.raw.len - hash_len else _.raw.len;
        if (eh.data_offset > data_end) {
            return FindResult.failure(OdbError.fail(OdbErrorKind.CorruptPackData, "Pack entry offset past end of pack"));
        }

        const inflated = decompressZlib(std.heap.page_allocator, _.raw[eh.data_offset..data_end]) catch {
            return FindResult.failure(OdbError.fail(OdbErrorKind.CorruptZlib, "Failed to inflate pack entry"));
        };

        if (kind := PackDataFile.typeCodeToKind(eh.type_code)) {
            out_buf.clear();
            out_buf.pushSlice(inflated);
            freeBytes(inflated);
            return FindResult.hit(
                Data.new(kind, _.object_hash, out_buf.asSlice()),
                Location.new(pack_id, offset, eh.data_offset - @as(usize, @truncate(offset))),
            );
        }

        if (max_depth == 0) {
            freeBytes(inflated);
            return FindResult.failure(OdbError.fail(OdbErrorKind.DeltaDepthExceeded, "Delta recursion depth exceeded"));
        }

        let base_offset: u64 = 0;
        if (eh.type_code == 6) {
            base_offset = eh.ofs_delta_base;
        } else if (eh.type_code == 7) {
            if (idx := idx_file) {
                if (entry_i := idx.lookup(eh.ref_delta_base)) {
                    base_offset = idx.packOffsetAtIndex(entry_i);
                } else {
                    freeBytes(inflated);
                    return FindResult.failure(OdbError.fail(OdbErrorKind.NotFound, "Ref-delta base object missing"));
                }
            } else {
                freeBytes(inflated);
                return FindResult.failure(OdbError.fail(OdbErrorKind.CorruptPackData, "Ref-delta requires pack index"));
            }
        } else {
            freeBytes(inflated);
            return FindResult.failure(OdbError.fail(OdbErrorKind.CorruptPackData, "Unknown pack entry type"));
        }

        let base_buf = OdbList<u8>.new();
        const base_res = _.decodeObjectAt(base_offset, &base_buf, idx_file, pack_id, max_depth - 1);
        if (!base_res.ok || !base_res.found) {
            freeBytes(inflated);
            base_buf.deinit();
            return base_res;
        }

        const delta_err = applyGitDelta(base_buf.asSlice(), inflated, out_buf);
        const resolved_kind = base_res.data.kind;
        freeBytes(inflated);
        base_buf.deinit();
        if (delta_err.isErr()) {
            return FindResult.failure(delta_err);
        }
        return FindResult.hit(
            Data.new(resolved_kind, _.object_hash, out_buf.asSlice()),
            Location.new(pack_id, offset, 0),
        );
    }
}

/// Kind of pack index occupying a `PackSlot`.
pub enum PackSlotKind {
    Empty,
    SingleIndex,
    MultiIndex,
}

/// A slot inside the dynamic store's slot map holding either a single `.idx`/`.pack` pair
/// or a `multi-pack-index` (`MIDX`) bundle (mirrors `gix_odb::store::types::MutableIndexAndPack`).
pub struct PackSlot {
    pub slot_id: usize,
    pub generation: u32,
    pub kind: PackSlotKind,
    pub object_hash: HashKind,
    pub index_path: []u8,
    pub pack_path: []u8,
    pub mtime_ns: i128,
    pub index_state: OnDiskFileState,
    pub pack_state: OnDiskFileState,
    pub single_index: IndexFile?,
    pub multi_index: MultiIndexFile?,
    pub pack_data: PackDataFile?,

    pub static fn empty(slot_id: usize, object_hash: HashKind): PackSlot {
        return PackSlot{
            slot_id: slot_id,
            generation: 0,
            kind: PackSlotKind.Empty,
            object_hash: object_hash,
            index_path: dupBytes(""),
            pack_path: dupBytes(""),
            mtime_ns: 0,
            index_state: OnDiskFileState.Unloaded,
            pack_state: OnDiskFileState.Unloaded,
            single_index: null,
            multi_index: null,
            pack_data: null,
        };
    }

    pub static fn fromIndexPath(slot_id: usize, idx_path: []const u8, pack_path: []const u8, object_hash: HashKind, mtime_ns: i128): PackSlot {
        return PackSlot{
            slot_id: slot_id,
            generation: 0,
            kind: PackSlotKind.SingleIndex,
            object_hash: object_hash,
            index_path: dupBytes(idx_path),
            pack_path: dupBytes(pack_path),
            mtime_ns: mtime_ns,
            index_state: OnDiskFileState.Unloaded,
            pack_state: OnDiskFileState.Unloaded,
            single_index: null,
            multi_index: null,
            pack_data: null,
        };
    }

    pub static fn fromMultiIndexPath(slot_id: usize, midx_path: []const u8, object_hash: HashKind, mtime_ns: i128): PackSlot {
        return PackSlot{
            slot_id: slot_id,
            generation: 0,
            kind: PackSlotKind.MultiIndex,
            object_hash: object_hash,
            index_path: dupBytes(midx_path),
            pack_path: dupBytes(""),
            mtime_ns: mtime_ns,
            index_state: OnDiskFileState.Unloaded,
            pack_state: OnDiskFileState.Unloaded,
            single_index: null,
            multi_index: null,
            pack_data: null,
        };
    }

    pub static fn fromLoadedIndex(slot_id: usize, idx: IndexFile, pack: PackDataFile?): PackSlot {
        let ppath = dupBytes("");
        let pstate = OnDiskFileState.Unloaded;
        if (pk := pack) {
            freeBytes(ppath);
            ppath = dupBytes(pk.path);
            pstate = OnDiskFileState.Loaded;
        }
        return PackSlot{
            slot_id: slot_id,
            generation: 0,
            kind: PackSlotKind.SingleIndex,
            object_hash: idx.object_hash,
            index_path: dupBytes(idx.path),
            pack_path: ppath,
            mtime_ns: 0,
            index_state: OnDiskFileState.Loaded,
            pack_state: pstate,
            single_index: idx,
            multi_index: null,
            pack_data: pack,
        };
    }

    pub fn deinit(*_) {
        freeBytes(_.index_path);
        freeBytes(_.pack_path);
        _.index_path = dupBytes("");
        _.pack_path = dupBytes("");
        if (idx := _.single_index) {
            let mut_idx = idx;
            mut_idx.deinit();
            _.single_index = null;
        }
        if (midx := _.multi_index) {
            let mut_midx = midx;
            mut_midx.deinit();
            _.multi_index = null;
        }
        if (pk := _.pack_data) {
            let mut_pk = pk;
            mut_pk.deinit();
            _.pack_data = null;
        }
    }

    pub fn isEmpty(): bool {
        return _.kind == PackSlotKind.Empty;
    }

    pub fn isIndexLoaded(): bool {
        return _.index_state.isLoaded();
    }

    pub fn isPackLoaded(): bool {
        return _.pack_state.isLoaded();
    }

    pub fn isDisposable(): bool {
        return _.index_state.isDisposable();
    }

    /// Mark this slot as garbage/disposable when its on-disk file disappeared during refresh.
    pub fn trash(*_) {
        if (_.index_state == OnDiskFileState.Loaded) {
            _.index_state = OnDiskFileState.Garbage;
        } else if (_.index_state == OnDiskFileState.Unloaded) {
            _.index_state = OnDiskFileState.Missing;
        }
        if (_.pack_state == OnDiskFileState.Loaded) {
            _.pack_state = OnDiskFileState.Garbage;
        } else if (_.pack_state == OnDiskFileState.Unloaded) {
            _.pack_state = OnDiskFileState.Missing;
        }
    }

    /// Restore a trashed slot if the file reappeared on disk.
    pub fn putBack(*_) {
        if (_.index_state == OnDiskFileState.Garbage) {
            _.index_state = OnDiskFileState.Loaded;
        } else if (_.index_state == OnDiskFileState.Missing) {
            _.index_state = OnDiskFileState.Unloaded;
        }
        if (_.pack_state == OnDiskFileState.Garbage) {
            _.pack_state = OnDiskFileState.Loaded;
        } else if (_.pack_state == OnDiskFileState.Missing) {
            _.pack_state = OnDiskFileState.Unloaded;
        }
    }

    /// Lazily load the index file from disk if not yet loaded.
    pub fn ensureIndexLoaded(*_): bool {
        if (_.index_state.isLoaded()) return true;
        if (_.kind == PackSlotKind.SingleIndex) {
            if (parsed := IndexFile.fromFile(_.index_path, _.object_hash)) {
                _.single_index = parsed;
                _.index_state = OnDiskFileState.Loaded;
                return true;
            }
            _.index_state = OnDiskFileState.Missing;
            return false;
        }
        if (_.kind == PackSlotKind.MultiIndex) {
            if (parsed := MultiIndexFile.fromFile(_.index_path, _.object_hash)) {
                _.multi_index = parsed;
                _.index_state = OnDiskFileState.Loaded;
                return true;
            }
            _.index_state = OnDiskFileState.Missing;
            return false;
        }
        return false;
    }

    /// Lazily load the companion `.pack` data file for a single-index slot.
    pub fn ensurePackLoaded(*_): bool {
        if (_.pack_state.isLoaded()) return true;
        if (_.kind == PackSlotKind.SingleIndex && _.pack_path.len > 0) {
            if (parsed := PackDataFile.fromFile(_.pack_path, _.object_hash)) {
                _.pack_data = parsed;
                _.pack_state = OnDiskFileState.Loaded;
                return true;
            }
            _.pack_state = OnDiskFileState.Missing;
            return false;
        }
        return false;
    }

    pub fn numObjects(): u32 {
        if (idx := _.single_index) {
            return idx.numObjects();
        }
        if (midx := _.multi_index) {
            return midx.numObjects();
        }
        return 0;
    }

    pub fn contains(id: ObjectId): bool {
        if (idx := _.single_index) {
            return idx.lookup(id) != null;
        }
        if (midx := _.multi_index) {
            return midx.lookup(id) != null;
        }
        return false;
    }

    pub fn lookupPrefix(prefix: Prefix, candidates: (*OdbList<ObjectId>)?): DisambiguationResult {
        if (idx := _.single_index) {
            return idx.lookupPrefix(prefix, candidates);
        }
        if (midx := _.multi_index) {
            return midx.lookupPrefix(prefix, candidates);
        }
        return DisambiguationResult.notFound();
    }
}

/// Derive the companion `.pack` path from an `.idx` path (replacing trailing `.idx` with `.pack`).
pub fn idxPathToPackPath(idx_path: []const u8): []u8 {
    if (idx_path.len >= 4 && std.mem.eql(u8, idx_path[(idx_path.len - 4)..idx_path.len], ".idx")) {
        let out = OdbList<u8>.withCapacity(idx_path.len + 1);
        out.pushSlice(idx_path[0..(idx_path.len - 4)]);
        out.pushSlice(".pack");
        const res = dupBytes(out.asSlice());
        out.deinit();
        return res;
    }
    return dupBytes(idx_path);
}
