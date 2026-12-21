// packages/memfs/src/events.cp
// Filesystem change event types and ring/log bus backing FSWatcher & Superblock.changes
// Migrated from @jsonjoy.com/fs-core/lib/watch/FsEvent.js

const std = @import("std");

/// Type of filesystem mutation event emitted by Superblock
pub enum FsEventType {
    Create,
    Modify,
    Delete,
    Rename,
    Metadata,

    /// Map internal event type to Node.js `fs.watch` event string ("rename" or "change")
    pub fn toWatchEventName(): string {
        return switch (_) {
            .Create, .Delete, .Rename => "rename",
            .Modify, .Metadata => "change",
        };
    }

    /// Detailed event type name
    pub fn toDetailedName(): string {
        return switch (_) {
            .Create => "create",
            .Modify => "modify",
            .Delete => "delete",
            .Rename => "rename",
            .Metadata => "metadata",
        };
    }
}

/// Immutable record of a single filesystem change event
pub struct FsEventRecord {
    pub seq: u64,
    pub kind: FsEventType,
    pub path: []u8,
    pub filename: []u8,
    pub ino: u64,
    pub timestamp_ms: i64,

    pub static fn init(
        alloc: std.mem.Allocator,
        seq: u64,
        kind: FsEventType,
        full_path: []const u8,
        filename: []const u8,
        ino: u64,
        timestamp_ms: i64,
    ): FsEventRecord! {
        const owned_path = try unsafe { alloc.dupe(u8, full_path) };
        errdefer { unsafe { alloc.free(owned_path); } }
        const owned_name = try unsafe { alloc.dupe(u8, filename) };
        return FsEventRecord{
            .seq = seq,
            .kind = kind,
            .path = owned_path,
            .filename = owned_name,
            .ino = ino,
            .timestamp_ms = timestamp_ms,
        };
    }

    pub fn clone(alloc: std.mem.Allocator): FsEventRecord! {
        return FsEventRecord.init(alloc, _.seq, _.kind, _.path, _.filename, _.ino, _.timestamp_ms);
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.filename); }
        _.path = &.{};
        _.filename = &.{};
    }

    pub fn watchEventName(): string {
        return _.kind.toWatchEventName();
    }
}

/// Bounded append-only event log owned by Superblock for FSWatcher consumers
pub struct EventBus {
    pub records: std.ArrayListUnmanaged(FsEventRecord),
    pub next_seq: u64,
    pub max_retained: usize,
    pub enabled: bool,

    pub static fn init(max_retained: usize): EventBus {
        return EventBus{
            .records = std.ArrayListUnmanaged(FsEventRecord).empty,
            .next_seq = 1,
            .max_retained = if (max_retained == 0) 4096 else max_retained,
            .enabled = true,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.clear(alloc);
        _.records.deinit(alloc);
    }

    pub fn clear(*_, alloc: std.mem.Allocator) {
        for (i of 0.._.records.items.len) {
            _.records.items[i].deinit(alloc);
        }
        _.records.clearRetainingCapacity();
    }

    /// Record a new filesystem event
    pub fn emit(
        *_,
        alloc: std.mem.Allocator,
        kind: FsEventType,
        full_path: []const u8,
        filename: []const u8,
        ino: u64,
        timestamp_ms: i64,
    ): void! {
        if (!_.enabled) return;
        // Evict oldest half if capacity exceeded
        if (_.records.items.len >= _.max_retained) {
            const drop_count = _.max_retained / 2;
            for (i of 0..drop_count) {
                _.records.items[i].deinit(alloc);
            }
            const remaining = _.records.items.len - drop_count;
            let ri: usize = 0;
            while (ri < remaining) : (ri += 1) {
                _.records.items[ri] = _.records.items[ri + drop_count];
            }
            _.records.shrinkRetainingCapacity(remaining);
        }
        const seq = _.next_seq;
        _.next_seq += 1;
        const rec = try FsEventRecord.init(alloc, seq, kind, full_path, filename, ino, timestamp_ms);
        try _.records.append(alloc, rec);
    }

    /// Latest sequence number emitted (0 if none)
    pub fn latestSeq(): u64 {
        if (_.next_seq <= 1) return 0;
        return _.next_seq - 1;
    }

    /// Total currently retained events
    pub fn len(): usize {
        return _.records.items.len;
    }
}
