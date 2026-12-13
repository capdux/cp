// tikv_jemalloc_ctl::stats — Global & per-arena jemalloc memory statistics (src/stats.rs)
const std = @import("std");
import { MallctlEngine } from "./raw.cp";

/// Global jemalloc memory statistics snapshot (`stats.{allocated,active,metadata,resident,mapped,retained}`).
pub struct StatsSnapshot {
    pub epoch: u64,
    pub allocated: usize,
    pub active: usize,
    pub metadata: usize,
    pub resident: usize,
    pub mapped: usize,
    pub retained: usize,

    /// Advance the jemalloc epoch and read all 6 core `stats.*` counters atomically.
    pub static fn readFresh(allocator: std.mem.Allocator, eng: *MallctlEngine): !StatsSnapshot {
        const ep = try eng.advanceEpoch(allocator);
        return try StatsSnapshot.readCached(allocator, eng, ep);
    }

    /// Read all 6 core `stats.*` counters at the current epoch without advancing it.
    pub static fn readCached(allocator: std.mem.Allocator, eng: *const MallctlEngine, ep: u64): !StatsSnapshot {
        * = allocator;
        return .{
            .epoch = ep,
            .allocated = try eng.readUsize("stats.allocated"),
            .active = try eng.readUsize("stats.active"),
            .metadata = try eng.readUsize("stats.metadata"),
            .resident = try eng.readUsize("stats.resident"),
            .mapped = try eng.readUsize("stats.mapped"),
            .retained = try eng.readUsize("stats.retained"),
        };
    }

    /// Internal fragmentation ratio: `(active - allocated) / active`.
    pub fn internalFragmentation(): f64 {
        if (_.active == 0 or _.active < _.allocated) return 0.0;
        const diff = @as(f64, @floatFromInt(_.active - _.allocated));
        return diff / @as(f64, @floatFromInt(_.active));
    }

    /// Resident-to-allocated overhead ratio (`resident / allocated`).
    pub fn residentOverheadRatio(): f64 {
        if (_.allocated == 0) return 0.0;
        return @as(f64, @floatFromInt(_.resident)) / @as(f64, @floatFromInt(_.allocated));
    }

    /// Format a compact single-line summary of the memory stats.
    pub fn formatSummary(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "epoch={d} allocated={d} active={d} metadata={d} resident={d} mapped={d} retained={d}",
            .{ _.epoch, _.allocated, _.active, _.metadata, _.resident, _.mapped, _.retained },
        );
    }
}

/// Signed delta between two `StatsSnapshot` observations.
pub struct StatsDelta {
    pub allocated_delta: i64,
    pub active_delta: i64,
    pub resident_delta: i64,
    pub mapped_delta: i64,
    pub retained_delta: i64,

    pub static fn compute(before: StatsSnapshot, after: StatsSnapshot): StatsDelta {
        return .{
            .allocated_delta = @as(i64, @intCast(after.allocated)) - @as(i64, @intCast(before.allocated)),
            .active_delta = @as(i64, @intCast(after.active)) - @as(i64, @intCast(before.active)),
            .resident_delta = @as(i64, @intCast(after.resident)) - @as(i64, @intCast(before.resident)),
            .mapped_delta = @as(i64, @intCast(after.mapped)) - @as(i64, @intCast(before.mapped)),
            .retained_delta = @as(i64, @intCast(after.retained)) - @as(i64, @intCast(before.retained)),
        };
    }

    pub fn hasMemoryGrowth(): bool {
        return _.allocated_delta > 0 or _.resident_delta > 0;
    }
}

/// Per-arena statistics (`stats.arenas.<i>.*`).
pub struct ArenaStats {
    pub arena_index: u32,
    pub pactive: usize = 0,
    pub pdirty: usize = 0,
    pub pmuzzy: usize = 0,
    pub small_allocated: usize = 0,
    pub large_allocated: usize = 0,
    pub nmalloc: u64 = 0,
    pub ndalloc: u64 = 0,
    pub nrequests: u64 = 0,

    pub fn totalAllocated(): usize {
        return _.small_allocated + _.large_allocated;
    }

    pub fn liveAllocations(): u64 {
        return if (_.nmalloc >= _.ndalloc) _.nmalloc - _.ndalloc else 0;
    }

    pub fn dirtyBytes(page_size: usize): usize {
        return _.pdirty * page_size;
    }

    pub fn muzzyBytes(page_size: usize): usize {
        return _.pmuzzy * page_size;
    }
}
