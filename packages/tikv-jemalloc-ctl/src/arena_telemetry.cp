// tikv_jemalloc_ctl::arena_telemetry — Standard jemalloc size classes, bin/extent/mutex stats & aggregation
const std = @import("std");
import { ArenaStats } from "./stats.cp";

/// Standard 36 jemalloc small-bin size classes on 64-bit platforms (8 B .. 14,336 B).
pub const SMALL_SIZE_CLASS_COUNT: usize = 36;

pub fn smallSizeClassAt(idx: usize): usize {
    return switch (idx) {
        0 => 8,
        1 => 16,
        2 => 32,
        3 => 48,
        4 => 64,
        5 => 80,
        6 => 96,
        7 => 112,
        8 => 128,
        9 => 160,
        10 => 192,
        11 => 224,
        12 => 256,
        13 => 320,
        14 => 384,
        15 => 448,
        16 => 512,
        17 => 640,
        18 => 768,
        19 => 896,
        20 => 1024,
        21 => 1280,
        22 => 1536,
        23 => 1792,
        24 => 2048,
        25 => 2560,
        26 => 3072,
        27 => 3584,
        28 => 4096,
        29 => 5120,
        30 => 6144,
        31 => 7168,
        32 => 8192,
        33 => 10240,
        34 => 12288,
        35 => 14336,
        else => 0,
    };
}

/// Map a requested allocation size to its jemalloc small size class (or `null` if large > 14336 B).
pub fn smallSizeClassFor(bytes: usize): usize? {
    if (bytes == 0) return smallSizeClassAt(0);
    let i: usize = 0;
    while (i < SMALL_SIZE_CLASS_COUNT) : (i += 1) {
        const sc = smallSizeClassAt(i);
        if (bytes <= sc) return sc;
    }
    return null;
}

/// Return the 0-based bin index for a small allocation size (or `null` if large).
pub fn smallBinIndexFor(bytes: usize): usize? {
    if (bytes == 0) return 0;
    let i: usize = 0;
    while (i < SMALL_SIZE_CLASS_COUNT) : (i += 1) {
        if (bytes <= smallSizeClassAt(i)) return i;
    }
    return null;
}

/// Per-bin allocation telemetry (`stats.arenas.<i>.bins.<j>.*`).
pub struct BinStats {
    pub bin_index: usize,
    pub region_size: usize,
    pub nmalloc: u64 = 0,
    pub ndalloc: u64 = 0,
    pub nrequests: u64 = 0,
    pub curregs: usize = 0,
    pub curslabs: usize = 0,
    pub nonfull_slabs: usize = 0,

    pub fn allocatedBytes(): usize {
        return _.curregs * _.region_size;
    }

    pub fn netAllocations(): u64 {
        return if (_.nmalloc >= _.ndalloc) _.nmalloc - _.ndalloc else 0;
    }
}

/// Per-large-extent telemetry (`stats.arenas.<i>.lextents.<j>.*`).
pub struct LargeExtentStats {
    pub extent_size: usize,
    pub nmalloc: u64 = 0,
    pub ndalloc: u64 = 0,
    pub curlextents: usize = 0,

    pub fn allocatedBytes(): usize {
        return _.curlextents * _.extent_size;
    }
}

/// Per-mutex contention telemetry (`stats.arenas.<i>.mutexes.<name>.*`).
pub struct MutexStats {
    pub name: []const u8,
    pub num_ops: u64 = 0,
    pub num_wait: u64 = 0,
    pub num_spin_acq: u64 = 0,
    pub num_owner_switch: u64 = 0,
    pub total_wait_time_ns: u64 = 0,
    pub max_wait_time_ns: u64 = 0,

    pub fn contentionRate(): f64 {
        if (_.num_ops == 0) return 0.0;
        return @as(f64, @floatFromInt(_.num_wait)) / @as(f64, @floatFromInt(_.num_ops));
    }

    pub fn avgWaitTimeNs(): u64 {
        if (_.num_wait == 0) return 0;
        return _.total_wait_time_ns / _.num_wait;
    }
}

/// Aggregated summary across multiple arenas (`stats.arenas.<MALLCTL_ARENAS_ALL>.*`).
pub struct AggregatedArenaStats {
    pub arena_count: usize = 0,
    pub total_pactive: usize = 0,
    pub total_pdirty: usize = 0,
    pub total_pmuzzy: usize = 0,
    pub total_small_allocated: usize = 0,
    pub total_large_allocated: usize = 0,
    pub total_nmalloc: u64 = 0,
    pub total_ndalloc: u64 = 0,

    pub static fn aggregate(arenas: []const ArenaStats): AggregatedArenaStats {
        let agg = AggregatedArenaStats{};
        for (a of arenas) {
            agg.arena_count += 1;
            agg.total_pactive += a.pactive;
            agg.total_pdirty += a.pdirty;
            agg.total_pmuzzy += a.pmuzzy;
            agg.total_small_allocated += a.small_allocated;
            agg.total_large_allocated += a.large_allocated;
            agg.total_nmalloc += a.nmalloc;
            agg.total_ndalloc += a.ndalloc;
        }
        return agg;
    }

    pub fn totalAllocated(): usize {
        return _.total_small_allocated + _.total_large_allocated;
    }

    pub fn totalDirtyBytes(page_size: usize): usize {
        return _.total_pdirty * page_size;
    }

    pub fn totalMuzzyBytes(page_size: usize): usize {
        return _.total_pmuzzy * page_size;
    }

    pub fn formatReport(allocator: std.mem.Allocator, page_size: usize): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "arenas={d} alloc={d}B (small={d}B, large={d}B) dirty={d}B muzzy={d}B ops=+{d}/-{d}",
            .{
                _.arena_count,
                _.totalAllocated(),
                _.total_small_allocated,
                _.total_large_allocated,
                _.totalDirtyBytes(page_size),
                _.totalMuzzyBytes(page_size),
                _.total_nmalloc,
                _.total_ndalloc,
            },
        );
    }
}

/// Compute internal fragmentation percentage for a single allocation rounded to its small size class.
pub fn smallAllocationWasteBytes(requested: usize): usize {
    if (sc := smallSizeClassFor(requested)) {
        return if (sc >= requested) sc - requested else 0;
    }
    // Large allocations are rounded up to 4 KiB page boundaries
    const rem = requested % 4096;
    return if (rem == 0) 0 else 4096 - rem;
}
