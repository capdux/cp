// Operations on a single git commit-graph file: constants, File struct, and binary parsing.
// Ported 1:1 from `gix-commitgraph/src/file/mod.rs` and `gix-commitgraph/src/file/init.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import {
    Id as ChunkId,
    UsizeRange,
    Index as ChunkIndex,
    sizeForEntries,
} from "gix-chunk";
import {
    Kind as HashKind,
    Oid,
    ObjectId,
    SIZE_OF_SHA1_DIGEST,
} from "gix-hash";

/// The number of generations that are considered 'infinite' commit history.
export const GENERATION_NUMBER_INFINITY: u32 = 0xffff_ffff;

/// The largest valid generation number.
/// If a commit's real generation number is larger than this, the commit graph caps it here.
export const GENERATION_NUMBER_MAX: u32 = 0x3fff_ffff;

/// The maximum number of commits that can be stored in a commit graph.
export const MAX_COMMITS: u32 = (1 << 30) + (1 << 29) + (1 << 28) - 1;

/// Commit data entry size excluding the root tree hash digest.
export const COMMIT_DATA_ENTRY_SIZE_SANS_HASH: usize = 16;

/// Number of entries in the OIDF fanout table.
export const FAN_LEN: usize = 256;

/// Length of the commit-graph binary file header in bytes.
export const HEADER_LEN: usize = 8;

/// Expected 4-byte file header magic signature.
export const SIGNATURE: [4]u8 = ['C', 'G', 'P', 'H'];

/// Chunk IDs defined by the git commit-graph format.
export const BASE_GRAPHS_LIST_CHUNK_ID: [4]u8 = ['B', 'A', 'S', 'E'];
export const COMMIT_DATA_CHUNK_ID: [4]u8 = ['C', 'D', 'A', 'T'];
export const EXTENDED_EDGES_LIST_CHUNK_ID: [4]u8 = ['E', 'D', 'G', 'E'];
export const GENERATION_DATA_CHUNK_ID: [4]u8 = ['G', 'D', 'A', '2'];
export const GENERATION_OVERFLOW_CHUNK_ID: [4]u8 = ['G', 'D', 'O', '2'];
export const OID_FAN_CHUNK_ID: [4]u8 = ['O', 'I', 'D', 'F'];
export const OID_LOOKUP_CHUNK_ID: [4]u8 = ['O', 'I', 'D', 'L'];

/// Sentinel value indicating no parent commit in an inline CDAT parent slot.
export const NO_PARENT: u32 = 0x7000_0000;

/// Bit mask in parent2 indicating an index into the EDGE chunk.
export const EXTENDED_EDGES_MASK: u32 = 0x8000_0000;

/// Bit mask in an EDGE entry indicating the final parent in the extra-edges list.
export const LAST_EXTENDED_EDGE_MASK: u32 = 0x8000_0000;

/// Minimum valid size of an empty commit-graph file.
export const MIN_FILE_SIZE: usize = HEADER_LEN
    + sizeForEntries(3)
    + FAN_LEN * 4
    + SIZE_OF_SHA1_DIGEST;

/// Error classification for commit-graph parsing, lookup, and verification.
export enum CommitGraphError {
    None,
    IoError,
    NotFound,
    FileTooSmall,
    InvalidSignature,
    UnsupportedVersion,
    UnsupportedHashVersion,
    CorruptChunkIndex,
    MissingRequiredChunk,
    InvalidChunkSize,
    BaseGraphCountMismatch,
    MissingBaseGraphsChunk,
    InvalidTrailerLength,
    NonMonotonicFanout,
    CommitCountMismatch,
    TooManyCommits,
    TooManyFiles,
    EmptyGraph,
    HashMismatch,
    InvalidChainEntry,
    AllocationLimitExceeded,
    CorruptCommit,
    CorruptParentEdge,
    ParentOutOfRange,
    MissingGenerationOverflow,
    GenerationOverflowOutOfBounds,
    CorrectedDateOverflow,
    CorrectedDateZero,
    ChecksumMismatch,
    FilenameChecksumMismatch,
    OutOfOrderCommit,
    NullCommitId,
    NullRootTreeId,
    InvalidGeneration,
    UncomputedGeneration,
    GenerationMismatch,
    ProcessorFailed,
    OutOfMemory,
}

/// A generalized position for use in `Graph` (unique across all split files).
export struct Position {
    pub value: u32,
    pub static fn new(v: u32): Position { return Position { value: v }; }
    pub fn eql(other: Position): bool { return _.value == other.value; }
    pub fn lt(other: Position): bool { return _.value < other.value; }
}

/// The lexicographical position of a commit within a single `File`, starting at 0.
export struct FilePosition {
    pub value: u32,
    pub static fn new(v: u32): FilePosition { return FilePosition { value: v }; }
    pub fn eql(other: FilePosition): bool { return _.value == other.value; }
    pub fn lt(other: FilePosition): bool { return _.value < other.value; }
}

/// Owned parent commit information collected during traversal.
export struct Parent {
    pub commit_id: ObjectId,
    pub generation: u32,
    pub commit_time: i64,
}

/// Result of parsing or opening a single `File`.
export union(enum) FileResult {
    ok: File,
    err: CommitGraphError,
}

/// Result of checking a commit count against `MAX_COMMITS`.
export union(enum) CommitCountResult {
    ok: u32,
    err: CommitGraphError,
}

/// Validate that a chunk's commit count does not exceed `MAX_COMMITS`.
export fn commitCount(count: usize): CommitCountResult {
    if (count > @as(usize, @intCast(MAX_COMMITS))) {
        return CommitCountResult { err: CommitGraphError.TooManyCommits };
    }
    return CommitCountResult { ok: @as(u32, @intCast(count)) };
}

/// Decode the 256-entry big-endian OIDF fanout table from `d`.
export fn readFan(d: []const u8): [FAN_LEN]u32 {
    if (d.len < FAN_LEN * 4) {
        @panic("gix-commitgraph: fanout buffer shorter than 1024 bytes");
    }
    let fan: [FAN_LEN]u32 = [0; FAN_LEN];
    for (i of 0..FAN_LEN) {
        const off = i * 4;
        fan[i] = std.mem.readInt(u32, d[off..(off + 4)][0..4], std.builtin.Endian.big);
    }
    return fan;
}

/// Map a commit-graph header hash version byte (1 = SHA-1, 2 = SHA-256) to `HashKind`.
pub fn hashKindFromByte(b: u8): HashKind? {
    if (b == 1) return HashKind.Sha1;
    if (b == 2) return HashKind.Sha256;
    return null;
}

/// Return byte length of digest for `HashKind`.
pub fn hashLenBytes(kind: HashKind): usize {
    return switch (kind) {
        HashKind.Sha1 => 20,
        HashKind.Sha256 => 32,
    };
}

/// Return hex length of digest for `HashKind`.
pub fn hashLenHex(kind: HashKind): usize {
    return switch (kind) {
        HashKind.Sha1 => 40,
        HashKind.Sha256 => 64,
    };
}

/// A single commit-graph file.
export struct File {
    pub base_graph_count: u8,
    pub base_graphs_list_offset: usize?,
    pub commit_data_offset: usize,
    pub generation_data_offset: usize?,
    pub generation_overflow_range: UsizeRange?,
    pub data: []const u8,
    pub owns_data: bool,
    pub extra_edges_list_range: UsizeRange?,
    pub fan: [FAN_LEN]u32,
    pub oid_lookup_offset: usize,
    pub path_str: []const u8,
    pub owns_path: bool,
    pub hash_len: usize,
    pub object_hash: HashKind,
    pub parent_position_limit: u32,

    /// Release owned heap buffers if this `File` owns its data or path.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.owns_data) {
            unsafe { alloc.free(_.data); }
            _.owns_data = false;
        }
        if (_.owns_path) {
            unsafe { alloc.free(_.path_str); }
            _.owns_path = false;
        }
    }

    /// Construct a `File` directly from raw bytes `data` and an associated `path_str`.
    /// When `owns_data` / `owns_path` are true, `deinit(alloc)` will free them.
    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        data: []const u8,
        path_str: []const u8,
        owns_data: bool,
        owns_path: bool,
    ): FileResult {
        if (data.len < MIN_FILE_SIZE) return FileResult { err: CommitGraphError.FileTooSmall };

        let ofs: usize = 0;
        if (!std.mem.eql(u8, data[0..4], &SIGNATURE)) return FileResult { err: CommitGraphError.InvalidSignature };
        ofs += 4;
        if (data[ofs] != 1) return FileResult { err: CommitGraphError.UnsupportedVersion };
        ofs += 1;
        const object_hash = hashKindFromByte(data[ofs]) orelse return FileResult { err: CommitGraphError.UnsupportedHashVersion };
        const hlen = hashLenBytes(object_hash);
        ofs += 1;
        const chunk_count = data[ofs];
        ofs += 1;
        const base_graph_count = data[ofs];
        ofs += 1;

        let chunks = switch (ChunkIndex.fromBytes(alloc, data, ofs, @as(u32, @intCast(chunk_count)))) {
            .ok => |idx| idx,
            .err => return FileResult { err: CommitGraphError.CorruptChunkIndex },
        };
        defer chunks.deinit(alloc);

        // Optional BASE chunk
        let base_graphs_list_offset: usize? = null;
        switch (chunks.usizeOffsetById(BASE_GRAPHS_LIST_CHUNK_ID)) {
            .ok => |r| {
                const chunk_size = r.end - r.start;
                if (chunk_size % hlen != 0) return FileResult { err: CommitGraphError.InvalidChunkSize };
                if (chunk_size / hlen != @as(usize, @intCast(base_graph_count))) return FileResult { err: CommitGraphError.BaseGraphCountMismatch };
                base_graphs_list_offset = r.start;
            },
            .err => {},
        }

        // Required CDAT chunk
        let commit_data_offset: usize = 0;
        let commit_data_count: u32 = 0;
        switch (chunks.usizeOffsetById(COMMIT_DATA_CHUNK_ID)) {
            .ok => |r| {
                const chunk_size = r.end - r.start;
                const entry_size = hlen + COMMIT_DATA_ENTRY_SIZE_SANS_HASH;
                if (chunk_size % entry_size != 0) return FileResult { err: CommitGraphError.InvalidChunkSize };
                switch (commitCount(chunk_size / entry_size)) {
                    .ok => |cnt| { commit_data_offset = r.start; commit_data_count = cnt; },
                    .err => |e| return FileResult { err: e },
                }
            },
            .err => return FileResult { err: CommitGraphError.MissingRequiredChunk },
        }

        // Required OIDF chunk
        let fan_offset: usize = 0;
        switch (chunks.usizeOffsetById(OID_FAN_CHUNK_ID)) {
            .ok => |r| {
                if (r.end - r.start != 4 * FAN_LEN) return FileResult { err: CommitGraphError.InvalidChunkSize };
                fan_offset = r.start;
            },
            .err => return FileResult { err: CommitGraphError.MissingRequiredChunk },
        }

        // Required OIDL chunk
        let oid_lookup_offset: usize = 0;
        let oid_lookup_count: u32 = 0;
        switch (chunks.usizeOffsetById(OID_LOOKUP_CHUNK_ID)) {
            .ok => |r| {
                const chunk_size = r.end - r.start;
                if (chunk_size % hlen != 0) return FileResult { err: CommitGraphError.InvalidChunkSize };
                switch (commitCount(chunk_size / hlen)) {
                    .ok => |cnt| { oid_lookup_offset = r.start; oid_lookup_count = cnt; },
                    .err => |e| return FileResult { err: e },
                }
            },
            .err => return FileResult { err: CommitGraphError.MissingRequiredChunk },
        }

        // Optional EDGE, GDA2, GDO2 chunks
        let extra_edges_list_range: UsizeRange? = null;
        switch (chunks.usizeOffsetById(EXTENDED_EDGES_LIST_CHUNK_ID)) {
            .ok => |r| {
                if ((r.end - r.start) % 4 != 0) return FileResult { err: CommitGraphError.InvalidChunkSize };
                extra_edges_list_range = r;
            },
            .err => {},
        }
        let generation_data_offset: usize? = null;
        switch (chunks.usizeOffsetById(GENERATION_DATA_CHUNK_ID)) {
            .ok => |r| {
                const len = r.end - r.start;
                if (len % 4 != 0 || len / 4 != @as(usize, @intCast(commit_data_count))) return FileResult { err: CommitGraphError.InvalidChunkSize };
                generation_data_offset = r.start;
            },
            .err => {},
        }
        let generation_overflow_range: UsizeRange? = null;
        switch (chunks.usizeOffsetById(GENERATION_OVERFLOW_CHUNK_ID)) {
            .ok => |r| {
                if ((r.end - r.start) % 8 != 0) return FileResult { err: CommitGraphError.InvalidChunkSize };
                generation_overflow_range = r;
            },
            .err => {},
        }

        const highest: usize = @as(usize, @intCast(chunks.highestOffset()));
        if (highest > data.len || data.len - highest != hlen) return FileResult { err: CommitGraphError.InvalidTrailerLength };
        if (base_graph_count > 0 && base_graphs_list_offset == null) return FileResult { err: CommitGraphError.MissingBaseGraphsChunk };

        const fan = readFan(data[fan_offset..]);
        for (i of 0..(FAN_LEN - 1)) {
            if (fan[i] > fan[i + 1]) return FileResult { err: CommitGraphError.NonMonotonicFanout };
        }
        if (oid_lookup_count != fan[255] || commit_data_count != fan[255]) return FileResult { err: CommitGraphError.CommitCountMismatch };

        const parent_limit: u32 = if (base_graph_count == 0) fan[255] else MAX_COMMITS;

        return FileResult {
            ok: File {
                base_graph_count: base_graph_count,
                base_graphs_list_offset: base_graphs_list_offset,
                commit_data_offset: commit_data_offset,
                generation_data_offset: generation_data_offset,
                generation_overflow_range: generation_overflow_range,
                data: data,
                owns_data: owns_data,
                extra_edges_list_range: extra_edges_list_range,
                fan: fan,
                oid_lookup_offset: oid_lookup_offset,
                path_str: path_str,
                owns_path: owns_path,
                hash_len: hlen,
                object_hash: object_hash,
                parent_position_limit: parent_limit,
            },
        };
    }

    /// Open and parse a commit-graph file from disk at `path_str`.
    pub static fn at(alloc: std.mem.Allocator, path_str: []const u8): FileResult {
        const bytes = readFileBytes(alloc, path_str) orelse {
            return FileResult { err: CommitGraphError.NotFound };
        };
        const path_dup = unsafe { alloc.dupe(u8, path_str) } catch {
            unsafe { alloc.free(bytes); }
            return FileResult { err: CommitGraphError.OutOfMemory };
        };
        const res = File.fromBytes(alloc, bytes, path_dup, true, true);
        switch (res) {
            .ok => return res,
            .err => {
                unsafe { alloc.free(bytes); }
                unsafe { alloc.free(path_dup); }
                return res;
            },
        }
    }
}

/// Read an entire file into a newly allocated buffer using POSIX open/read/close.
pub fn readFileBytes(alloc: std.mem.Allocator, path_str: []const u8): ([]u8)? {
    const fd = std.posix.open(path_str, .{ .ACCMODE = .RDONLY }, 0) catch return null;
    defer std.posix.close(fd);

    let out = OwnedBytes.init(alloc);

    let buf: [8192]u8 = undefined;
    while (true) {
        const n = std.posix.read(fd, &buf) catch return null;
        if (n == 0) break;
        out.appendSlice(buf[0..n]) catch return null;
    }
    return out.toOwnedSlice() catch null;
}
