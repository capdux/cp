// Chunk file index decoding, lookup, and writing.
// Ported 1:1 from Rust `gix-chunk` 0.10.2 (`src/file/*.rs`).
const std = @import("std");
import {
    Id,
    Offset,
    SENTINEL,
    idEquals,
    OffsetRange,
    UsizeRange,
    intoUsize,
    intoUsizeOrPanic,
} from "./range.cp";

/// Error kinds produced while decoding or querying a chunk file index.
pub enum ChunkError {
    EmptyIndex,
    TruncatedToc,
    UnexpectedSentinel,
    DuplicateChunk,
    OffsetOutOfBounds,
    NonIncrementingOffsets,
    MissingSentinel,
    ChunkNotFound,
    OffsetNotUsize,
    OutOfMemory,
}

/// An entry of a chunk file index.
pub struct Entry {
    /// The kind of the chunk file.
    pub kind: Id,
    /// The offset, relative to the beginning of the file, at which to find the chunk and its end.
    pub offset: OffsetRange,
}

/// Size of a single index entry in bytes (`u32` ID + `u64` offset = 12 bytes).
pub const ENTRY_SIZE: usize = @sizeOf(u32) + @sizeOf(u64);

/// The smallest possible size of an index, consisting only of the sentinel value pointing past itself.
pub const EMPTY_SIZE: usize = ENTRY_SIZE;

/// Returns the size in bytes an index with `num_entries` would take.
pub fn sizeForEntries(num_entries: usize): usize {
    return ENTRY_SIZE * (num_entries + 1);
}

fn toKind(data: []const u8): Id {
    return [data[0], data[1], data[2], data[3]];
}

fn readBeU64(data: []const u8): u64 {
    let val: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        val = (val << 8) | @as(u64, data[i]);
        i += 1;
    }
    return val;
}

fn writeBeU32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u32): !void {
    const buf: [4]u8 = [
        @as(u8, @intCast((value >> 24) & 0xFF)),
        @as(u8, @intCast((value >> 16) & 0xFF)),
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    try out.appendSlice(alloc, &buf);
}

fn writeBeU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void {
    const buf: [8]u8 = [
        @as(u8, @intCast((value >> 56) & 0xFF)),
        @as(u8, @intCast((value >> 48) & 0xFF)),
        @as(u8, @intCast((value >> 40) & 0xFF)),
        @as(u8, @intCast((value >> 32) & 0xFF)),
        @as(u8, @intCast((value >> 24) & 0xFF)),
        @as(u8, @intCast((value >> 16) & 0xFF)),
        @as(u8, @intCast((value >> 8) & 0xFF)),
        @as(u8, @intCast(value & 0xFF)),
    ];
    try out.appendSlice(alloc, &buf);
}

/// Outcome of `Index.fromBytes`.
pub union IndexResult {
    ok: Index,
    err: ChunkError,
}

/// Outcome of `Index.offsetById`.
pub union OffsetRangeResult {
    ok: OffsetRange,
    err: ChunkError,
}

/// Outcome of `Index.usizeOffsetById`.
pub union UsizeRangeResult {
    ok: UsizeRange,
    err: ChunkError,
}

/// Outcome of `Index.dataById`.
pub union DataSliceResult {
    ok: []const u8,
    err: ChunkError,
}

/// A writer that validates chunk sizes while allowing the user to know which chunk is to be written next.
pub struct ChunkWriter {
    pub chunks_to_write: std.ArrayList(Entry),
    pub queue_head: usize,
    pub inner: std.ArrayList(u8),
    pub current_chunk: Entry?,
    pub written_bytes: usize,

    /// Create a new `ChunkWriter` from an output buffer and planned chunk entries.
    pub static fn new(out: std.ArrayList(u8), chunks: std.ArrayList(Entry)): ChunkWriter {
        return ChunkWriter {
            chunks_to_write: chunks,
            queue_head: 0,
            inner: out,
            current_chunk: null,
            written_bytes: 0,
        };
    }

    /// Release any remaining chunk queue memory (does not free `inner` if moved out via `intoInner`).
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.chunks_to_write.deinit(alloc);
        _.inner.deinit(alloc);
    }

    /// Write bytes into the current chunk and record the byte count.
    pub fn write(*_, alloc: std.mem.Allocator, buf: []const u8): !usize {
        try _.inner.appendSlice(alloc, buf);
        _.written_bytes += buf.len;
        return buf.len;
    }

    /// Write all bytes of `buf` into the current chunk.
    pub fn writeAll(*_, alloc: std.mem.Allocator, buf: []const u8): !void {
        try _.inner.appendSlice(alloc, buf);
        _.written_bytes += buf.len;
    }

    /// Flush the underlying buffer (no-op for in-memory buffer).
    pub fn flush(*_) {}

    /// Return the inner byte buffer and release the chunk queue.
    /// Should only be called once there is no more chunk to write.
    pub fn intoInner(*_, alloc: std.mem.Allocator): std.ArrayList(u8) {
        _.chunks_to_write.deinit(alloc);
        _.chunks_to_write = .empty;
        const result = _.inner;
        _.inner = .empty;
        return result;
    }

    /// Return the next chunk-id to write, if there is one.
    /// Asserts that the previous chunk wrote the exact planned number of bytes.
    pub fn nextChunk(*_): Id? {
        if (_.current_chunk != null) {
            const prev = _.current_chunk.?;
            if (prev.offset.end != @as(u64, @intCast(_.written_bytes))) {
                @panic("BUG: written byte count did not match planned chunk size");
            }
            _.current_chunk = null;
        }
        _.written_bytes = 0;
        if (_.queue_head < _.chunks_to_write.items.len) {
            const entry = _.chunks_to_write.items[_.queue_head];
            _.queue_head += 1;
            _.current_chunk = entry;
            return entry.kind;
        }
        return null;
    }
}

/// A chunk file providing a table into the parent data.
pub struct Index {
    /// If true, we use `chunks` in a way that facilitates writing them.
    pub will_write: bool,
    /// Validated chunks as defined by their index entries.
    /// Note that this list cannot be empty when decoded.
    pub chunks: std.ArrayList(Entry),

    /// Release memory held by the chunk index.
    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.chunks.deinit(alloc);
    }

    /// Create a new index whose sole purpose is to receive planned chunks using `planChunk()`
    /// and to be written to an output using `intoWrite()`.
    pub static fn forWriting(): Index {
        return Index {
            will_write: true,
            chunks: .empty,
        };
    }

    /// Provided a mapped file at the beginning via `data`, starting at `toc_offset` decode all chunk
    /// information to return an index with `num_chunks` chunks.
    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        data: []const u8,
        toc_offset: usize,
        num_chunks: u32,
    ): IndexResult {
        if (num_chunks == 0) {
            return IndexResult { err: ChunkError.EmptyIndex };
        }
        if (toc_offset > data.len) {
            return IndexResult { err: ChunkError.TruncatedToc };
        }

        const data_len: u64 = @as(u64, @intCast(data.len));
        const num_chunks_usize: usize = @as(usize, @intCast(num_chunks));
        let toc_entry = data[toc_offset..];
        const expected_min_size: usize = (num_chunks_usize + 1) * ENTRY_SIZE;
        if (toc_entry.len < expected_min_size) {
            return IndexResult { err: ChunkError.TruncatedToc };
        }

        let entries: std.ArrayList(Entry) = .empty;
        entries.ensureTotalCapacity(alloc, num_chunks_usize) catch return IndexResult { err: ChunkError.OutOfMemory };

        let chunk_idx: u32 = 0;
        while (chunk_idx < num_chunks) {
            const kind = toKind(toc_entry[0..4]);
            if (idEquals(kind, SENTINEL)) {
                entries.deinit(alloc);
                return IndexResult { err: ChunkError.UnexpectedSentinel };
            }
            for (existing of entries.items) {
                if (idEquals(existing.kind, kind)) {
                    entries.deinit(alloc);
                    return IndexResult { err: ChunkError.DuplicateChunk };
                }
            }

            const start_off = readBeU64(toc_entry[4..12]);
            if (start_off > data_len) {
                entries.deinit(alloc);
                return IndexResult { err: ChunkError.OffsetOutOfBounds };
            }
            toc_entry = toc_entry[ENTRY_SIZE..];
            const next_off = readBeU64(toc_entry[4..12]);
            if (next_off > data_len) {
                entries.deinit(alloc);
                return IndexResult { err: ChunkError.OffsetOutOfBounds };
            }
            if (next_off <= start_off) {
                entries.deinit(alloc);
                return IndexResult { err: ChunkError.NonIncrementingOffsets };
            }

            entries.appendAssumeCapacity(Entry {
                kind: kind,
                offset: OffsetRange {
                    start: start_off,
                    end: next_off,
                },
            });
            chunk_idx += 1;
        }

        const sentinel = toKind(toc_entry[0..4]);
        if (!idEquals(sentinel, SENTINEL)) {
            entries.deinit(alloc);
            return IndexResult { err: ChunkError.MissingSentinel };
        }

        return IndexResult {
            ok: Index {
                will_write: false,
                chunks: entries,
            },
        };
    }

    /// Find a chunk of `kind` and return its offset into the data if found.
    pub fn offsetById(kind: Id): OffsetRangeResult {
        for (c of _.chunks.items) {
            if (idEquals(c.kind, kind)) {
                return OffsetRangeResult { ok: c.offset };
            }
        }
        return OffsetRangeResult { err: ChunkError.ChunkNotFound };
    }

    /// Find a chunk of `kind` and return its offset as `UsizeRange` into the data if found.
    pub fn usizeOffsetById(kind: Id): UsizeRangeResult {
        for (c of _.chunks.items) {
            if (idEquals(c.kind, kind)) {
                return UsizeRangeResult { ok: intoUsizeOrPanic(c.offset) };
            }
        }
        return UsizeRangeResult { err: ChunkError.ChunkNotFound };
    }

    /// Like `usizeOffsetById()` but with support for validation and transformation using a callback.
    pub fn validatedUsizeOffsetById(
        comptime T: type,
        kind: Id,
        validate: fn (UsizeRange): T,
    ): T? {
        for (c of _.chunks.items) {
            if (idEquals(c.kind, kind)) {
                return validate(intoUsizeOrPanic(c.offset));
            }
        }
        return null;
    }

    /// Find a chunk of `kind` and return its data slice based on its offset.
    pub fn dataById(data: []const u8, kind: Id): DataSliceResult {
        const off_res = _.offsetById(kind);
        switch (off_res) {
            .ok => |off| {
                const ur_opt = intoUsize(off);
                if (ur_opt == null) {
                    return DataSliceResult { err: ChunkError.OffsetNotUsize };
                }
                const ur = ur_opt.?;
                return DataSliceResult { ok: data[ur.start..ur.end] };
            },
            .err => |e| return DataSliceResult { err: e },
        }
    }

    /// Return the end offset of the last chunk, which is the highest offset as well.
    /// Panics if there are no chunks.
    pub fn highestOffset(): Offset {
        if (_.chunks.items.len == 0) {
            @panic("at least one chunk");
        }
        return _.chunks.items[_.chunks.items.len - 1].offset.end;
    }

    /// Plan to write a new chunk as part of the index when `intoWrite()` is called.
    pub fn planChunk(*_, alloc: std.mem.Allocator, chunk: Id, exact_size_on_disk: u64): !void {
        if (!_.will_write) {
            @panic("BUG: create the index with `forWriting()`");
        }
        for (existing of _.chunks.items) {
            if (idEquals(existing.kind, chunk)) {
                @panic("BUG: must not add chunk of same kind twice");
            }
        }
        try _.chunks.append(alloc, Entry {
            kind: chunk,
            offset: OffsetRange {
                start: 0,
                end: exact_size_on_disk,
            },
        });
    }

    /// Return the total size of all planned chunks thus far.
    pub fn plannedStorageSize(): u64 {
        if (!_.will_write) {
            @panic("BUG: create the index with `forWriting()`");
        }
        let total: u64 = 0;
        for (e of _.chunks.items) {
            total += e.offset.end;
        }
        return total;
    }

    /// Return the amount of chunks we currently know.
    pub fn numChunks(): usize {
        return _.chunks.items.len;
    }

    /// After planning all chunks, call this method with the destination buffer to write the table
    /// of contents and obtain a `ChunkWriter` to write each chunk in order.
    /// `current_offset` is the byte position at which `out` will continue writing.
    pub fn intoWrite(
        *_,
        alloc: std.mem.Allocator,
        out_buf: std.ArrayList(u8),
        current_offset: usize,
    ): !ChunkWriter {
        if (!_.will_write) {
            @panic("BUG: create the index with `forWriting()`, cannot write decoded indices");
        }
        let out = out_buf;
        errdefer out.deinit(alloc);

        let cur_off: u64 = @as(u64, @intCast(current_offset + sizeForEntries(_.numChunks())));
        for (entry of _.chunks.items) {
            try out.appendSlice(alloc, &entry.kind);
            try writeBeU64(&out, alloc, cur_off);
            cur_off += entry.offset.end;
        }

        // Sentinel to mark end of chunks
        try writeBeU32(&out, alloc, 0);
        try writeBeU64(&out, alloc, cur_off);

        const moved_chunks = _.chunks;
        _.chunks = .empty;
        return ChunkWriter.new(out, moved_chunks);
    }
}
