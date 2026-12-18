// Type definitions for CP

export fn idEquals(a: Id, b: Id): bool;
export class OffsetRange {
    start: Offset,
    end: Offset,
    fn len(): Offset;
    fn isEmpty(): bool;
    fn eql(other: OffsetRange): bool;
}

export class UsizeRange {
    start: usize,
    end: usize,
    fn len(): usize;
    fn isEmpty(): bool;
    fn eql(other: UsizeRange): bool;
}

export fn intoUsize(range: OffsetRange): UsizeRange?;
export fn intoUsizeOrPanic(range: OffsetRange): UsizeRange;
export enum ChunkError {
    EmptyIndex,
    TruncatedToc,
    UnexpectedSentinel,
    DuplicateChunk,
    OffsetOutOfBounds,
    NonIncrementingOffsets,
    MissingSentinel,
    ChunkNotFound,
    OffsetNotUsize,
    OutOfMemory
}

export class Entry {
    kind: Id,
    offset: OffsetRange,
}

export fn sizeForEntries(num_entries: usize): usize;
export union(enum) IndexResult {
    ok: Index,
    err: ChunkError,
}

export union(enum) OffsetRangeResult {
    ok: OffsetRange,
    err: ChunkError,
}

export union(enum) UsizeRangeResult {
    ok: UsizeRange,
    err: ChunkError,
}

export union(enum) DataSliceResult {
    ok: &[]u8,
    err: ChunkError,
}

export class ChunkWriter {
    chunks_to_write: std.ArrayList(Entry),
    queue_head: usize,
    inner: std.ArrayList(u8),
    current_chunk: Entry?,
    written_bytes: usize,
    fn new(out: std.ArrayList(u8), chunks: std.ArrayList(Entry)): ChunkWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn write(_: auto, alloc: std.mem.Allocator, buf: &[]u8): !usize;
    fn writeAll(_: auto, alloc: std.mem.Allocator, buf: &[]u8): !void;
    fn flush(_: auto);
    fn intoInner(_: auto, alloc: std.mem.Allocator): std.ArrayList(u8);
    fn nextChunk(_: auto): Id?;
}

export class Index {
    will_write: bool,
    chunks: std.ArrayList(Entry),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn forWriting(): Index;
    fn fromBytes(alloc: std.mem.Allocator, data: &[]u8, toc_offset: usize, num_chunks: u32): IndexResult;
    fn offsetById(kind: Id): OffsetRangeResult;
    fn usizeOffsetById(kind: Id): UsizeRangeResult;
    fn validatedUsizeOffsetById(comptime T: type, kind: Id, validate: (UsizeRange) => T): T?;
    fn dataById(data: &[]u8, kind: Id): DataSliceResult;
    fn highestOffset(): Offset;
    fn planChunk(_: auto, alloc: std.mem.Allocator, chunk: Id, exact_size_on_disk: u64): !void;
    fn plannedStorageSize(): u64;
    fn numChunks(): usize;
    fn intoWrite(_: auto, alloc: std.mem.Allocator, out_buf: std.ArrayList(u8), current_offset: usize): !ChunkWriter;
}

