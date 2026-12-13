// tikv_jemalloc_ctl::arenas — Arena management, decay tuning, purge & creation (src/arenas.rs)
const std = @import("std");
import { JemallocError } from "./error.cp";
import { MallctlEngine } from "./raw.cp";
import { ArenaStats } from "./stats.cp";

/// Individual jemalloc arena record.
pub struct ArenaRecord {
    pub index: u32,
    pub dirty_decay_ms: isize,
    pub muzzy_decay_ms: isize,
    pub purge_count: u64 = 0,
    pub decay_count: u64 = 0,
    pub destroyed: bool = false,
    pub stats: ArenaStats,
}

/// Arena pool coordinator mirroring `arenas.*` and `arena.<i>.*` mallctl operations.
pub struct ArenaManager {
    pub arenas: std.ArrayList(ArenaRecord),
    pub default_dirty_decay_ms: isize = 10000,
    pub default_muzzy_decay_ms: isize = 10000,
    pub page_size: usize = 4096,

    pub static fn init(allocator: std.mem.Allocator, initial_count: u32): !ArenaManager {
        let mgr = ArenaManager{
            .arenas = .empty,
            .default_dirty_decay_ms = 10000,
            .default_muzzy_decay_ms = 10000,
            .page_size = 4096,
        };
        errdefer mgr.deinit(allocator);
        let i: u32 = 0;
        while (i < initial_count) : (i += 1) {
            try mgr.arenas.append(allocator, .{
                .index = i,
                .dirty_decay_ms = mgr.default_dirty_decay_ms,
                .muzzy_decay_ms = mgr.default_muzzy_decay_ms,
                .stats = .{ .arena_index = i },
            });
        }
        return mgr;
    }

    /// Create a new explicit arena (`arenas.create`) and return its index.
    pub fn createArena(*_, allocator: std.mem.Allocator): !u32 {
        const idx: u32 = @intCast(_.arenas.items.len);
        try _.arenas.append(allocator, .{
            .index = idx,
            .dirty_decay_ms = _.default_dirty_decay_ms,
            .muzzy_decay_ms = _.default_muzzy_decay_ms,
            .stats = .{ .arena_index = idx },
        });
        return idx;
    }

    /// Destroy an explicit arena (`arena.<i>.destroy`).
    pub fn destroyArena(*_, arena_idx: u32): !void {
        if (arena_idx >= _.arenas.items.len or _.arenas.items[arena_idx].destroyed) {
            return JemallocError.InvalidArgument;
        }
        _.arenas.items[arena_idx].destroyed = true;
    }

    /// Purge all unused dirty pages for `arena_idx` (`arena.<i>.purge`).
    pub fn purgeArena(*_, arena_idx: u32): !usize {
        if (arena_idx >= _.arenas.items.len or _.arenas.items[arena_idx].destroyed) {
            return JemallocError.InvalidArgument;
        }
        const freed_pages = _.arenas.items[arena_idx].stats.pdirty;
        _.arenas.items[arena_idx].stats.pdirty = 0;
        _.arenas.items[arena_idx].purge_count += 1;
        return freed_pages * _.page_size;
    }

    /// Trigger decay on `arena_idx` (`arena.<i>.decay`).
    pub fn decayArena(*_, arena_idx: u32): !void {
        if (arena_idx >= _.arenas.items.len or _.arenas.items[arena_idx].destroyed) {
            return JemallocError.InvalidArgument;
        }
        _.arenas.items[arena_idx].stats.pmuzzy = 0;
        _.arenas.items[arena_idx].decay_count += 1;
    }

    /// Update default dirty decay time across new arenas (`arenas.dirty_decay_ms`).
    pub fn setDirtyDecayMs(*_, ms: isize): !void {
        if (ms < -1) return JemallocError.InvalidArgument;
        _.default_dirty_decay_ms = ms;
    }

    /// Update default muzzy decay time across new arenas (`arenas.muzzy_decay_ms`).
    pub fn setMuzzyDecayMs(*_, ms: isize): !void {
        if (ms < -1) return JemallocError.InvalidArgument;
        _.default_muzzy_decay_ms = ms;
    }

    pub fn activeArenaCount(): usize {
        let count: usize = 0;
        for (a of _.arenas.items) {
            if (!a.destroyed) count += 1;
        }
        return count;
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.arenas.deinit(allocator);
    }
}

/// Typed `arenas.*` read helpers against `MallctlEngine`.
pub fn readNarenas(allocator: std.mem.Allocator, eng: *const MallctlEngine): !u32 {
    * = allocator;
    return try eng.readU32("arenas.narenas");
}

pub fn readPageSize(allocator: std.mem.Allocator, eng: *const MallctlEngine): !usize {
    * = allocator;
    return try eng.readUsize("arenas.page");
}

pub fn readQuantum(allocator: std.mem.Allocator, eng: *const MallctlEngine): !usize {
    * = allocator;
    return try eng.readUsize("arenas.quantum");
}

pub fn readTcacheMax(allocator: std.mem.Allocator, eng: *const MallctlEngine): !usize {
    * = allocator;
    return try eng.readUsize("arenas.tcache_max");
}

pub fn writeDirtyDecayMs(allocator: std.mem.Allocator, eng: *MallctlEngine, ms: isize): !void {
    if (ms < -1) return JemallocError.InvalidArgument;
    try eng.write(allocator, "arenas.dirty_decay_ms", .{ .isize_val = ms });
}

pub fn writeMuzzyDecayMs(allocator: std.mem.Allocator, eng: *MallctlEngine, ms: isize): !void {
    if (ms < -1) return JemallocError.InvalidArgument;
    try eng.write(allocator, "arenas.muzzy_decay_ms", .{ .isize_val = ms });
}
