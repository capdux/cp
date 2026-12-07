// packages/gix-utils/src/cache.cp — Cache efficiency diagnostics (mirrors gix_utils::cache)

const std = @import("std");

/// Helper to collect cache hit/miss/put efficiency statistics (`gix_utils::cache::Debug`).
pub struct CacheDebug {
    pub owner: string = "";
    pub hits: usize = 0;
    pub puts: usize = 0;
    pub misses: usize = 0;

    pub static fn new(owner: string): CacheDebug {
        return CacheDebug { owner: owner, hits: 0, puts: 0, misses: 0 };
    }

    pub fn put(*_) { _.puts += 1; }
    pub fn hit(*_) { _.hits += 1; }
    pub fn miss(*_) { _.misses += 1; }

    /// Return hit ratio `hits / (hits + misses)` in `[0.0, 1.0]`, or `0.0` if no lookups.
    pub fn hitRatio(): f32 {
        const total = _.hits + _.misses;
        if (total == 0) return 0.0;
        return @as(f32, @floatFromInt(_.hits)) / @as(f32, @floatFromInt(total));
    }

    /// Format a summary line matching upstream `gix_utils::cache::Debug::drop`.
    pub fn formatReport(alloc: std.mem.Allocator): string {
        const denom: f32 = if (_.misses == 0) 1.0 else @as(f32, @floatFromInt(_.misses));
        const ratio: f32 = (@as(f32, @floatFromInt(_.hits)) / denom) * 100.0;
        return std.fmt.allocPrint(
            alloc,
            "{s}: {d} / {d} (hits/misses) = {d:.2}%, puts = {d}",
            .{ _.owner, _.hits, _.misses, ratio, _.puts },
        ) catch "";
    }
}

/// Zero-overhead disabled equivalent of `CacheDebug`.
pub struct CacheDebugNoop {
    pub static fn new(_owner: string): CacheDebugNoop { return CacheDebugNoop {}; }
    pub fn put(*_) {}
    pub fn hit(*_) {}
    pub fn miss(*_) {}
}
