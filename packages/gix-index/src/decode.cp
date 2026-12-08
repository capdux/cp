// Full binary DIRC index decoder (V2/V3/V4, padding, varint delta paths, extensions, checksum) (crates.io/gix-index@0.59.0)
const std = @import("std");
import { Kind as HashKind, ObjectId, hasher } from "gix-hash";
import {
    DIRC_SIGNATURE,
    HEADER_SIZE,
    Version,
    IndexError,
    IndexErrorKind,
    FileTime,
    ByteRange,
    decodeVarInt,
    readBeU16,
    readBeU32,
    fromBeU32,
    splitAtByteExclusive,
    sliceEql,
} from "./version.cp";
import {
    Entry,
    EntryMode,
    Flags,
    AtRestFlags,
    AtRestFlagsExtended,
    Stat,
    Time,
} from "./entry.cp";
import { decodeEndOfIndexEntry } from "./extensions_tree.cp";
import { decodeAllExtensions } from "./extensions.cp";
import { State } from "./state.cp";

/// Heuristic average V4 path length in bytes (taken from Git sources).
pub const AVERAGE_V4_DELTA_PATH_LEN_IN_BYTES: usize = 80;

/// Options controlling how an index `State` is decoded from bytes.
/// Mirrors `gix_index::decode::Options`.
pub struct DecodeOptions {
    /// Maximum thread count (`null` = single-threaded or auto).
    pub thread_limit: usize? = null,
    /// Minimum extension block size to consider parallel decoding.
    pub min_extension_block_in_bytes_for_threading: usize = 0,
    /// Expected checksum when loading a shared index referenced by a `link` extension.
    pub expected_checksum: ObjectId? = null,
    /// Optional upper bound on any single heap allocation driven by untrusted on-disk data.
    pub alloc_limit_bytes: usize? = null,

    pub static fn default(): DecodeOptions {
        return DecodeOptions{
            thread_limit: null,
            min_extension_block_in_bytes_for_threading: 0,
            expected_checksum: null,
            alloc_limit_bytes: null,
        };
    }
}

/// Decoded 12-byte DIRC header.
pub struct DecodedHeader {
    pub ok: bool,
    pub version: Version,
    pub num_entries: u32,
    pub rest: []const u8,
    pub err: IndexError,
}

/// Decode the 12-byte DIRC header (`"DIRC"` + version + entry count) from `data`.
/// Mirrors `gix_index::decode::header::decode`.
pub fn decodeHeader(data: []const u8, object_hash: HashKind): DecodedHeader {
    if (data.len < HEADER_SIZE + object_hash.lenInBytes()) {
        return DecodedHeader{
            ok: false,
            version: Version.V2,
            num_entries: 0,
            rest: data[data.len..],
            err: IndexError.fail(
                IndexErrorKind.CorruptHeader,
                "File is too small even for header with zero entries and trailing hash",
            ),
        };
    }

    if (!sliceEql(data[0..4], &DIRC_SIGNATURE)) {
        return DecodedHeader{
            ok: false,
            version: Version.V2,
            num_entries: 0,
            rest: data[data.len..],
            err: IndexError.fail(
                IndexErrorKind.CorruptHeader,
                "Signature mismatch - expected 'DIRC'",
            ),
        };
    }

    const raw_ver = fromBeU32(data[4..8]);
    const ver_opt = Version.fromU32(raw_ver);
    if (ver_opt == null) {
        return DecodedHeader{
            ok: false,
            version: Version.V2,
            num_entries: 0,
            rest: data[data.len..],
            err: IndexError.fail(
                IndexErrorKind.UnsupportedVersion,
                "Index version is not supported (expected 2, 3, or 4)",
            ),
        };
    }

    const num_entries = fromBeU32(data[8..12]);
    return DecodedHeader{
        ok: true,
        version: ver_opt.?,
        num_entries: num_entries,
        rest: data[HEADER_SIZE..],
        err: IndexError.ok(),
    };
}

/// Size of the entries block in bytes (after header, before extensions or trailing checksum).
pub fn entriesBlockSizeInBytes(
    on_disk_size: usize,
    offset_to_extensions: usize?,
    object_hash: HashKind,
): usize {
    const hash_len = object_hash.lenInBytes();
    const end_offset = if (offset_to_extensions != null)
        offset_to_extensions.?
    else if (on_disk_size >= hash_len)
        on_disk_size - hash_len
    else
        0;
    if (end_offset <= HEADER_SIZE) return 0;
    return end_offset - HEADER_SIZE;
}

/// Fixed on-disk entry size excluding path bytes (and ignoring optional 2-byte extended flags).
pub fn onDiskEntrySansPath(object_hash: HashKind): usize {
    // 8 (ctime) + 8 (mtime) + 24 (dev, ino, mode, uid, gid, size) + 2 (flags) + hash_len
    return 42 + object_hash.lenInBytes();
}

/// Lower bound on the on-disk size of a single entry for `object_hash` and `version`.
pub fn minEntrySizeInBytes(object_hash: HashKind, version: Version): usize {
    const base = onDiskEntrySansPath(object_hash);
    if (version == Version.V4) {
        return base + 2; // 1-byte varint strip_len + 1-byte NUL
    }
    // V2/V3 pad to 8-byte boundary (always at least 1 NUL byte).
    const rem = base % 8;
    if (rem == 0) return base;
    return base + (8 - rem);
}

/// Upper bound on how many entries can physically fit into the on-disk entries block.
pub fn maxEntriesPossible(
    on_disk_size: usize,
    offset_to_extensions: usize?,
    object_hash: HashKind,
    version: Version,
): usize {
    const block_size = entriesBlockSizeInBytes(on_disk_size, offset_to_extensions, object_hash);
    const min_sz = minEntrySizeInBytes(object_hash, version);
    if (min_sz == 0) return 0;
    return block_size / min_sz;
}

/// Estimate initial capacity for `path_backing` without allowing untrusted headers to overallocate.
pub fn estimatePathStorageRequirementsInBytes(
    num_entries: u32,
    on_disk_size: usize,
    offset_to_extensions: usize?,
    object_hash: HashKind,
    version: Version,
): usize {
    const block_size = entriesBlockSizeInBytes(on_disk_size, offset_to_extensions, object_hash);
    const n: usize = @as(usize, num_entries);
    if (version == Version.V4) {
        const fixed = n *| (onDiskEntrySansPath(object_hash) + 2);
        const rem = if (block_size > fixed) block_size - fixed else 0;
        const heuristic = n *| AVERAGE_V4_DELTA_PATH_LEN_IN_BYTES;
        return if (rem < heuristic) rem else heuristic;
    }
    const fixed = n *| onDiskEntrySansPath(object_hash);
    if (block_size > fixed) return block_size - fixed;
    return 0;
}

struct DecodedOneEntry {
    entry: Entry,
    rest: []const u8,
}

fn decodeOneEntry(
    alloc: std.mem.Allocator,
    data_in: []const u8,
    path_backing: *std.ArrayList(u8),
    hash_len: usize,
    has_delta_paths: bool,
    prev_path: ByteRange?,
    delta_buf: *std.ArrayList(u8),
): DecodedOneEntry? {
    const entry_start_len = data_in.len;
    const r0 = readBeU32(data_in) ?? return null;
    const r1 = readBeU32(r0.rest) ?? return null;
    const r2 = readBeU32(r1.rest) ?? return null;
    const r3 = readBeU32(r2.rest) ?? return null;
    const r4 = readBeU32(r3.rest) ?? return null;
    const r5 = readBeU32(r4.rest) ?? return null;
    const r6 = readBeU32(r5.rest) ?? return null; // mode
    const r7 = readBeU32(r6.rest) ?? return null; // uid
    const r8 = readBeU32(r7.rest) ?? return null; // gid
    const r9 = readBeU32(r8.rest) ?? return null; // size
    let data = r9.rest;

    if (data.len < hash_len) return null;
    const id = ObjectId.tryFromBytes(data[0..hash_len]) ?? return null;
    data = data[hash_len..];

    const fl_res = readBeU16(data) ?? return null;
    data = fl_res.rest;
    const raw_flags = AtRestFlags.fromBitsRetain(fl_res.value);
    let mem_flags = raw_flags.toMemory();
    if (raw_flags.contains(AtRestFlags.EXTENDED)) {
        const ext_res = readBeU16(data) ?? return null;
        data = ext_res.rest;
        const ext_flags = AtRestFlagsExtended.fromBits(ext_res.value) ?? return null;
        const ext_mem = ext_flags.toFlags() ?? return null;
        mem_flags = mem_flags.bitOr(ext_mem);
    }

    const path_start = path_backing.items.len;
    if (has_delta_paths) {
        const strip_res = decodeVarInt(data) ?? return null;
        data = strip_res.rest;
        if (prev_path != null) {
            const pp = prev_path.?;
            if (strip_res.value > pp.end) return null;
            const strip_usize: usize = @as(usize, @intCast(strip_res.value));
            const end = pp.end - strip_usize;
            if (end < pp.start) return null;
            const copy_len = end - pp.start;
            if (copy_len > 0) {
                delta_buf.clearRetainingCapacity();
                delta_buf.appendSlice(alloc, path_backing.items[pp.start..end]) catch return null;
                path_backing.appendSlice(alloc, delta_buf.items) catch return null;
            }
        }
        const suffix_split = splitAtByteExclusive(data, 0) ?? return null;
        path_backing.appendSlice(alloc, suffix_split.head) catch return null;
        data = suffix_split.tail;
    } else {
        if (mem_flags.contains(Flags.PATH_LEN)) {
            // Path length >= 0x0fff: scan until NUL, then skip remaining 8-byte alignment padding.
            const p_split = splitAtByteExclusive(data, 0) ?? return null;
            path_backing.appendSlice(alloc, p_split.head) catch return null;
            // For long paths, `p_split.tail` is right after the first NUL; compute padding from entry start.
            const consumed_before_nul = entry_start_len - p_split.tail.len - 1;
            const padded_len = (consumed_before_nul + 8) & ~@as(usize, 7);
            const total_skip = padded_len - consumed_before_nul;
            // We already skipped 1 NUL byte via `splitAtByteExclusive`, so skip `total_skip - 1` more bytes.
            const extra_pad = if (total_skip > 0) total_skip - 1 else 0;
            if (p_split.tail.len < extra_pad) return null;
            data = p_split.tail[extra_pad..];
        } else {
            const path_len: usize = @as(usize, mem_flags.bits() & Flags.PATH_LEN.bits());
            if (data.len < path_len) return null;
            path_backing.appendSlice(alloc, data[0..path_len]) catch return null;
            data = data[path_len..];
            // Skip 1..=8 NUL padding bytes to reach 8-byte alignment relative to entry start.
            const consumed = entry_start_len - data.len;
            const padded_len = (consumed + 8) & ~@as(usize, 7);
            const skip = padded_len - consumed;
            if (data.len < skip) return null;
            data = data[skip..];
        }
    }

    const path_range = ByteRange.new(path_start, path_backing.items.len);
    const cleaned_flags = mem_flags.bitAnd(Flags.PATH_LEN.bitNot());
    return DecodedOneEntry{
        entry: Entry{
            stat: Stat{
                ctime: Time{ secs: r0.value, nsecs: r1.value },
                mtime: Time{ secs: r2.value, nsecs: r3.value },
                dev: r4.value,
                ino: r5.value,
                uid: r7.value,
                gid: r8.value,
                size: r9.value,
            },
            id: id,
            flags: cleaned_flags,
            mode: EntryMode.fromBitsTruncate(r6.value),
            path: path_range,
        },
        rest: data,
    };
}

/// Result of decoding a chunk of entries.
pub struct DecodeEntriesChunkResult {
    pub ok: bool,
    pub is_sparse: bool,
    pub rest: []const u8,
    pub err: IndexError,
}

/// Decode `num_entries` sequential index entries from `data_in` into `entries` and `path_backing`.
pub fn decodeEntriesChunk(
    alloc: std.mem.Allocator,
    data_in: []const u8,
    entries: *std.ArrayList(Entry),
    path_backing: *std.ArrayList(u8),
    num_entries: u32,
    object_hash: HashKind,
    version: Version,
): DecodeEntriesChunkResult {
    let data = data_in;
    let is_sparse = false;
    const has_delta_paths = version == Version.V4;
    const hash_len = object_hash.lenInBytes();
    let prev_path: ByteRange? = null;
    let delta_buf: std.ArrayList(u8) = .empty;
    defer delta_buf.deinit(alloc);

    let idx: u32 = 0;
    while (idx < num_entries) {
        const res_opt = decodeOneEntry(alloc, data, path_backing, hash_len, has_delta_paths, prev_path, &delta_buf);
        if (res_opt == null) {
            return DecodeEntriesChunkResult{
                ok: false,
                is_sparse: false,
                rest: data[data.len..],
                err: IndexError.fail(IndexErrorKind.CorruptEntry, "Could not parse index entry"),
            };
        }
        const res = res_opt.?;
        data = res.rest;
        if (res.entry.mode.isSparse()) is_sparse = true;
        entries.append(alloc, res.entry) catch {
            return DecodeEntriesChunkResult{
                ok: false,
                is_sparse: false,
                rest: data[data.len..],
                err: IndexError.fail(IndexErrorKind.OutOfMemory, "Out of memory appending index entry"),
            };
        };
        prev_path = res.entry.path;
        idx += 1;
    }

    return DecodeEntriesChunkResult{
        ok: true,
        is_sparse: is_sparse,
        rest: data,
        err: IndexError.ok(),
    };
}

/// Result of decoding a full index `State` from bytes.
pub struct DecodeStateResult {
    pub ok: bool,
    pub state: State,
    pub checksum: ObjectId?,
    pub err: IndexError,
}

fn decodeStateErr(object_hash: HashKind, kind: IndexErrorKind, detail: []const u8): DecodeStateResult {
    return DecodeStateResult{ ok: false, state: State.new(object_hash), checksum: null, err: IndexError.fail(kind, detail) };
}

/// Verify the trailing SHA-1 / SHA-256 checksum of a raw index buffer `data`.
/// If the trailing checksum is all-zeroes (written with `index.skipHash`), verification succeeds.
pub fn verifyBytesChecksum(data: []const u8, object_hash: HashKind): IndexError {
    const hash_len = object_hash.lenInBytes();
    if (data.len < HEADER_SIZE + hash_len) {
        return IndexError.fail(IndexErrorKind.InvalidTrailer, "Index data too short for checksum");
    }
    const exp_opt = ObjectId.tryFromBytes(data[data.len - hash_len..]);
    if (exp_opt == null) {
        return IndexError.fail(IndexErrorKind.InvalidTrailer, "Invalid trailing checksum slice");
    }
    const expected = exp_opt.?;
    if (expected.isNull()) return IndexError.ok();

    let h = hasher(object_hash);
    h.update(data[0..data.len - hash_len]);
    const actual = h.tryFinalize();
    if (!actual.eql(expected)) {
        return IndexError.fail(IndexErrorKind.ChecksumMismatch, "Index trailing checksum mismatch");
    }
    return IndexError.ok();
}

/// Decode a complete Git index `State` and optional trailing checksum from `data`.
/// Mirrors `gix_index::State::from_bytes`.
pub fn decodeStateFromBytes(
    alloc: std.mem.Allocator,
    data: []const u8,
    timestamp: FileTime,
    object_hash: HashKind,
    options: DecodeOptions,
): DecodeStateResult {
    const hdr = decodeHeader(data, object_hash);
    if (!hdr.ok) return DecodeStateResult{ ok: false, state: State.new(object_hash), checksum: null, err: hdr.err };

    const start_of_ext = decodeEndOfIndexEntry(data, object_hash);
    const max_possible = maxEntriesPossible(data.len, start_of_ext, object_hash, hdr.version);
    if (@as(usize, hdr.num_entries) > max_possible) {
        return decodeStateErr(object_hash, IndexErrorKind.CorruptHeader, "Declared entry count exceeds possible entries for file size");
    }

    const path_est = estimatePathStorageRequirementsInBytes(
        hdr.num_entries,
        data.len,
        start_of_ext,
        object_hash,
        hdr.version,
    );
    if (options.alloc_limit_bytes != null) {
        const lim = options.alloc_limit_bytes.?;
        const mul = @mulWithOverflow(@as(usize, hdr.num_entries), @sizeOf(Entry));
        if (mul[1] != 0 || mul[0] > lim || path_est > lim) {
            return decodeStateErr(object_hash, IndexErrorKind.AllocationLimitExceeded, "Index data exceeds configured allocation limit");
        }
    }

    let entries: std.ArrayList(Entry) = .empty;
    entries.ensureTotalCapacity(alloc, @as(usize, hdr.num_entries)) catch {
        return decodeStateErr(object_hash, IndexErrorKind.OutOfMemory, "Could not reserve entry storage");
    };

    let path_backing: std.ArrayList(u8) = .empty;
    path_backing.ensureTotalCapacity(alloc, path_est) catch {
        entries.deinit(alloc);
        return decodeStateErr(object_hash, IndexErrorKind.OutOfMemory, "Could not reserve path storage");
    };

    const chunk_res = decodeEntriesChunk(alloc, hdr.rest, &entries, &path_backing, hdr.num_entries, object_hash, hdr.version);
    if (!chunk_res.ok) {
        entries.deinit(alloc);
        path_backing.deinit(alloc);
        return DecodeStateResult{ ok: false, state: State.new(object_hash), checksum: null, err: chunk_res.err };
    }

    const ext_res = decodeAllExtensions(alloc, chunk_res.rest, object_hash, options.alloc_limit_bytes);
    if (!ext_res.ok) {
        entries.deinit(alloc);
        path_backing.deinit(alloc);
        return DecodeStateResult{ ok: false, state: State.new(object_hash), checksum: null, err: ext_res.err };
    }

    const hash_len = object_hash.lenInBytes();
    if (ext_res.rest.len != hash_len) {
        entries.deinit(alloc);
        path_backing.deinit(alloc);
        let ext_clean = ext_res.outcome;
        ext_clean.deinit(alloc);
        return decodeStateErr(object_hash, IndexErrorKind.InvalidTrailer, "Index trailer length does not match hash length");
    }

    const raw_cs_opt = ObjectId.tryFromBytes(ext_res.rest);
    if (raw_cs_opt == null) {
        entries.deinit(alloc);
        path_backing.deinit(alloc);
        let ext_clean = ext_res.outcome;
        ext_clean.deinit(alloc);
        return decodeStateErr(object_hash, IndexErrorKind.InvalidTrailer, "Invalid trailing checksum bytes");
    }
    const raw_checksum = raw_cs_opt.?;
    const checksum: ObjectId? = if (raw_checksum.isNull()) null else raw_checksum;

    if (options.expected_checksum != null && checksum != null) {
        if (!checksum.?.eql(options.expected_checksum.?)) {
            entries.deinit(alloc);
            path_backing.deinit(alloc);
            let ext_clean = ext_res.outcome;
            ext_clean.deinit(alloc);
            return decodeStateErr(object_hash, IndexErrorKind.ChecksumMismatch, "Shared index checksum mismatch");
        }
    }

    const state = State{
        object_hash: object_hash,
        timestamp: timestamp,
        version: hdr.version,
        entries_list: entries,
        path_backing_buf: path_backing,
        is_sparse: chunk_res.is_sparse || ext_res.outcome.is_sparse,
        end_of_index_at_decode_time: ext_res.outcome.end_of_index,
        offset_table_at_decode_time: ext_res.outcome.offset_table,
        tree_ext: ext_res.outcome.tree,
        link_ext: ext_res.outcome.link,
        resolve_undo_ext: ext_res.outcome.resolve_undo,
        untracked_ext: ext_res.outcome.untracked,
        fs_monitor_ext: ext_res.outcome.fs_monitor,
    };

    return DecodeStateResult{
        ok: true,
        state: state,
        checksum: checksum,
        err: IndexError.ok(),
    };
}
