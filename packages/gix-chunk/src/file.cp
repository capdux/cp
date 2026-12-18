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

pub struct Entry {
    pub kind: Id,
    pub offset: OffsetRange,
}

pub const ENTRY_SIZE: usize = @sizeOf(u32) + @sizeOf(u64);
pub const EMPTY_SIZE: usize = ENTRY_SIZE;

pub fn sizeForEntries(num_entries: usize): usize {
    return ENTRY_SIZE * (num_entries + 1);
}

fn toKind(data: []const u8): Id {
    return [data[0], data[1], data[2], data[3]];
}

fn readBeU64(data: []const u8): u64 {
    return std.mem.readInt(u64, data[0..8], .big);
}

fn writeBeU32(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u32): !void {
    let buf: [4]u8 = undefined;
    std.mem.writeInt(u32, &buf, value, .big);
    try out.appendSlice(alloc, &buf);
}

fn writeBeU64(out: *std.ArrayList(u8), alloc: std.mem.Allocator, value: u64): !void {
    let buf: [8]u8 = undefined;
    std.mem.writeInt(u64, &buf, value, .big);
    try out.appendSlice(alloc, &buf);
}

pub union(enum) IndexResult {
    ok: Index,
    err: ChunkError,
}

pub union(enum) OffsetRangeResult {
    ok: OffsetRange,
    err: ChunkError,
}

pub union(enum) UsizeRangeResult {
    ok: UsizeRange,
    err: ChunkError,
}

pub union(enum) DataSliceResult {
    ok: []const u8,
    err: ChunkError,
}

pub struct ChunkWriter {
    pub chunks_to_write: std.ArrayList(Entry),
    pub queue_head: usize,
    pub inner: std.ArrayList(u8),
    pub current_chunk: Entry?,
    pub written_bytes: usize,

    pub static fn new(out: std.ArrayList(u8), chunks: std.ArrayList(Entry)): ChunkWriter {
        return ChunkWriter {
            chunks_to_write: chunks,
            queue_head: 0,
            inner: out,
            current_chunk: null,
            written_bytes: 0,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.chunks_to_write.deinit(alloc);
        _.inner.deinit(alloc);
    }

    pub fn write(*_, alloc: std.mem.Allocator, buf: []const u8): !usize {
        try _.inner.appendSlice(alloc, buf);
        _.written_bytes += buf.len;
        return buf.len;
    }

    pub fn writeAll(*_, alloc: std.mem.Allocator, buf: []const u8): !void {
        try _.inner.appendSlice(alloc, buf);
        _.written_bytes += buf.len;
    }

    pub fn flush(*_) {}

    pub fn intoInner(*_, alloc: std.mem.Allocator): std.ArrayList(u8) {
        _.chunks_to_write.deinit(alloc);
        _.chunks_to_write = .empty;
        const result = _.inner;
        _.inner = .empty;
        return result;
    }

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

pub struct Index {
    pub will_write: bool,
    pub chunks: std.ArrayList(Entry),

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.chunks.deinit(alloc);
    }

    pub static fn forWriting(): Index {
        return Index {
            will_write: true,
            chunks: .empty,
        };
    }

    pub static fn fromBytes(
        alloc: std.mem.Allocator,
        data: []const u8,
        toc_offset: usize,
        num_chunks: u32,
    ): IndexResult {
        if (num_chunks == 0) return IndexResult { err: ChunkError.EmptyIndex };
        if (toc_offset > data.len) return IndexResult { err: ChunkError.TruncatedToc };

        const data_len: u64 = @as(u64, @intCast(data.len));
        const num_chunks_usize: usize = @as(usize, @intCast(num_chunks));
        let toc_entry = data[toc_offset..];
        if (toc_entry.len < (num_chunks_usize + 1) * ENTRY_SIZE) {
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
                offset: OffsetRange { start: start_off, end: next_off },
            });
            chunk_idx += 1;
        }

        if (!idEquals(toKind(toc_entry[0..4]), SENTINEL)) {
            entries.deinit(alloc);
            return IndexResult { err: ChunkError.MissingSentinel };
        }
        return IndexResult {
            ok: Index { will_write: false, chunks: entries },
        };
    }

    pub fn offsetById(kind: Id): OffsetRangeResult {
        for (c of _.chunks.items) {
            if (idEquals(c.kind, kind)) return OffsetRangeResult { ok: c.offset };
        }
        return OffsetRangeResult { err: ChunkError.ChunkNotFound };
    }

    pub fn usizeOffsetById(kind: Id): UsizeRangeResult {
        for (c of _.chunks.items) {
            if (idEquals(c.kind, kind)) return UsizeRangeResult { ok: intoUsizeOrPanic(c.offset) };
        }
        return UsizeRangeResult { err: ChunkError.ChunkNotFound };
    }

    pub fn validatedUsizeOffsetById(comptime T: type, kind: Id, validate: fn (UsizeRange): T): T? {
        for (c of _.chunks.items) {
            if (idEquals(c.kind, kind)) return validate(intoUsizeOrPanic(c.offset));
        }
        return null;
    }

    pub fn dataById(data: []const u8, kind: Id): DataSliceResult {
        switch (_.offsetById(kind)) {
            .ok => |off| {
                const ur = intoUsize(off) orelse return DataSliceResult { err: ChunkError.OffsetNotUsize };
                return DataSliceResult { ok: data[ur.start..ur.end] };
            },
            .err => |e| return DataSliceResult { err: e },
        }
    }

    pub fn highestOffset(): Offset {
        if (_.chunks.items.len == 0) @panic("at least one chunk");
        return _.chunks.items[_.chunks.items.len - 1].offset.end;
    }

    pub fn planChunk(*_, alloc: std.mem.Allocator, chunk: Id, exact_size_on_disk: u64): !void {
        if (!_.will_write) @panic("BUG: create the index with `forWriting()`");
        for (existing of _.chunks.items) {
            if (idEquals(existing.kind, chunk)) @panic("BUG: must not add chunk of same kind twice");
        }
        try _.chunks.append(alloc, Entry {
            kind: chunk,
            offset: OffsetRange { start: 0, end: exact_size_on_disk },
        });
    }

    pub fn plannedStorageSize(): u64 {
        if (!_.will_write) @panic("BUG: create the index with `forWriting()`");
        let total: u64 = 0;
        for (e of _.chunks.items) {
            total += e.offset.end;
        }
        return total;
    }

    pub fn numChunks(): usize {
        return _.chunks.items.len;
    }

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
        try writeBeU32(&out, alloc, 0);
        try writeBeU64(&out, alloc, cur_off);

        const moved_chunks = _.chunks;
        _.chunks = .empty;
        return ChunkWriter.new(out, moved_chunks);
    }
}
