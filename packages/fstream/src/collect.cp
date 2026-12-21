import { AbstractStream, EntryRecord, EntryType } from "./types.cp";
const std = @import("std");

/// Stream event collector that buffers data chunks, entries, and end signals
/// until drained or piped (port of fstream/lib/collect.js).
pub struct StreamCollector {
    allocator: std.mem.Allocator,
    pub base: AbstractStream,
    data_chunks: std.ArrayList([]u8) = std.ArrayList([]u8).empty,
    entries: std.ArrayList(EntryRecord) = std.ArrayList(EntryRecord).empty,
    pub total_bytes: usize = 0,
    pub end_buffered: bool = false,
    pub drained: bool = false,

    pub static fn init(allocator: std.mem.Allocator, path: []const u8, entry_type: EntryType): StreamCollector {
        let base = AbstractStream.init(path, entry_type, "Collector");
        base.collected = true;
        base.pause();
        return StreamCollector {
            allocator: allocator,
            base: base,
        };
    }

    pub fn deinit(*_) {
        for (chunk of _.data_chunks.items) {
            unsafe { _.allocator.free(chunk); }
        }
        _.data_chunks.deinit(_.allocator);
        _.clearEntries();
        _.entries.deinit(_.allocator);
    }

    fn clearEntries(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.clearRetainingCapacity();
    }

    pub fn pushData(*_, chunk: []const u8): !void {
        if (chunk.len == 0) return;
        const owned = try unsafe { _.allocator.dupe(u8, chunk) };
        try _.data_chunks.append(_.allocator, owned);
        _.total_bytes += owned.len;
    }

    pub fn pushEntry(*_, entry: *const EntryRecord): !void {
        const cloned = try entry.clone(_.allocator);
        try _.entries.append(_.allocator, cloned);
    }

    pub fn markEnd(*_) {
        _.end_buffered = true;
    }

    pub fn chunkCount(): usize {
        return _.data_chunks.items.len;
    }

    pub fn entryCount(): usize {
        return _.entries.items.len;
    }

    /// Concatenates and drains all buffered data chunks into a single slice.
    pub fn drainAllData(*_, out_alloc: std.mem.Allocator): ![]u8 {
        let out = try out_alloc.alloc(u8, _.total_bytes);
        let offset: usize = 0;
        for (chunk of _.data_chunks.items) {
            @memcpy(out[offset..offset + chunk.len], chunk);
            offset += chunk.len;
            unsafe { _.allocator.free(chunk); }
        }
        _.data_chunks.clearRetainingCapacity();
        _.total_bytes = 0;
        _.drained = true;
        _.base.resumeStream();
        if (_.end_buffered) _.base.markEnded();
        return out;
    }

    /// Pops the next buffered entry in FIFO order.
    pub fn popEntry(*_): EntryRecord? {
        if (_.entries.items.len == 0) {
            _.base.resumeStream();
            if (_.end_buffered) _.base.markEnded();
            return null;
        }
        return _.entries.orderedRemove(0);
    }

    /// Drains all buffered entries into an owned slice.
    pub fn drainEntries(*_, out_alloc: std.mem.Allocator): ![]EntryRecord {
        let list = std.ArrayList(EntryRecord).empty;
        errdefer {
            let j: usize = 0;
            while (j < list.items.len) {
                list.items[j].deinit(out_alloc);
                j += 1;
            }
            list.deinit(out_alloc);
        }
        let i: usize = 0;
        while (i < _.entries.items.len) {
            const c = try _.entries.items[i].clone(out_alloc);
            try list.append(out_alloc, c);
            i += 1;
        }
        _.clearEntries();
        _.drained = true;
        _.base.resumeStream();
        if (_.end_buffered) _.base.markEnded();
        return try list.toOwnedSlice(out_alloc);
    }
}
