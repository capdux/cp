// Cache efficiency debug counters mirroring `crates.io/gix-features@0.50.0/src/cache.rs`.
// Reuses `gix-utils` (`CacheDebug`, `CacheDebugNoop`).

const std = @import("std");
import { CacheDebug, CacheDebugNoop } from "gix-utils";

export { CacheDebug, CacheDebugNoop } from "gix-utils";

/// Snapshot of cache hit/miss/put efficiency metrics.
pub struct CacheStats {
    pub owner: []const u8,
    pub hits: usize,
    pub misses: usize,
    pub puts: usize,

    pub fn totalLookups(): usize {
        return _.hits + _.misses;
    }

    pub fn hitRatioPercent(): f64 {
        const total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return (@as(f64, @floatFromInt(_.hits)) / @as(f64, @floatFromInt(total))) * 100.0;
    }

    pub fn hitToMissRatio(): f32 {
        if (_.misses == 0) {
            return if (_.hits == 0) 0.0 else 100.0;
        }
        return @as(f32, @floatFromInt(_.hits)) / @as(f32, @floatFromInt(_.misses));
    }
}

/// Active cache efficiency tracker (equivalent to `gix_features::cache::Debug` when enabled).
pub struct CacheEfficiencyTracker {
    pub owner: []const u8,
    pub hits: usize,
    pub puts: usize,
    pub misses: usize,

    pub static fn new(owner: []const u8): CacheEfficiencyTracker {
        return CacheEfficiencyTracker { owner: owner, hits: 0, puts: 0, misses: 0 };
    }

    pub fn put(*_) {
        _.puts += 1;
    }

    pub fn hit(*_) {
        _.hits += 1;
    }

    pub fn miss(*_) {
        _.misses += 1;
    }

    pub fn reset(*_) {
        _.hits = 0;
        _.puts = 0;
        _.misses = 0;
    }

    pub fn stats(): CacheStats {
        return CacheStats {
            owner: _.owner,
            hits: _.hits,
            misses: _.misses,
            puts: _.puts,
        };
    }

    pub fn formatSummary(alloc: std.mem.Allocator): ![]u8 {
        const ratio = _.stats().hitRatioPercent();
        return try std.fmt.allocPrint(
            alloc,
            "{s}: {d} / {d} (hits/misses) = {d:.2}%, puts = {d}",
            .{ _.owner, _.hits, _.misses, ratio, _.puts },
        );
    }
}
