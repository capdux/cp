// cpu-features::cache_info — CPU cache hierarchy descriptors (ported from google/cpu_features)
const std = @import("std");

/// Cache classification matching `cpu_features::CacheType`.
pub enum CacheType {
    null_cache,
    data,
    instruction,
    unified,
    tlb,
    dtlb,
    stlb,
    prefetch,
}

/// Single cache level descriptor matching `cpu_features::CacheLevelInfo`.
pub struct CacheLevelInfo {
    pub level: i32,
    pub cache_type: CacheType,
    pub cache_size: i32,
    pub ways: i32,
    pub line_size: i32,
    pub tlb_entries: i32,
    pub partitioning: i32,

    pub static fn empty(): CacheLevelInfo {
        return CacheLevelInfo{
            level: -1,
            cache_type: .null_cache,
            cache_size: -1,
            ways: -1,
            line_size: -1,
            tlb_entries: -1,
            partitioning: -1,
        };
    }

    pub static fn dataCache(level: i32, size_bytes: i32, ways: i32, line_size: i32): CacheLevelInfo {
        return CacheLevelInfo{
            level: level,
            cache_type: .data,
            cache_size: size_bytes,
            ways: ways,
            line_size: line_size,
            tlb_entries: -1,
            partitioning: 0,
        };
    }

    pub static fn instructionCache(level: i32, size_bytes: i32, ways: i32, line_size: i32): CacheLevelInfo {
        return CacheLevelInfo{
            level: level,
            cache_type: .instruction,
            cache_size: size_bytes,
            ways: ways,
            line_size: line_size,
            tlb_entries: -1,
            partitioning: 0,
        };
    }

    pub static fn unifiedCache(level: i32, size_bytes: i32, ways: i32, line_size: i32): CacheLevelInfo {
        return CacheLevelInfo{
            level: level,
            cache_type: .unified,
            cache_size: size_bytes,
            ways: ways,
            line_size: line_size,
            tlb_entries: -1,
            partitioning: 0,
        };
    }

    pub static fn tlbCache(kind: CacheType, level: i32, entries: i32, ways: i32): CacheLevelInfo {
        return CacheLevelInfo{
            level: level,
            cache_type: kind,
            cache_size: -1,
            ways: ways,
            line_size: -1,
            tlb_entries: entries,
            partitioning: 0,
        };
    }

    pub fn isValid(): bool {
        return _.cache_type != .null_cache and _.level > 0;
    }

    pub fn numSets(): i32 {
        if (_.cache_size <= 0 or _.ways <= 0 or _.line_size <= 0) return 0;
        let denom = _.ways * _.line_size;
        if (denom <= 0) return 0;
        return @divTrunc(_.cache_size, denom);
    }

    pub fn cacheTypeName(): []const u8 {
        return switch (_.cache_type) {
            .null_cache => "null",
            .data => "data",
            .instruction => "instruction",
            .unified => "unified",
            .tlb => "tlb",
            .dtlb => "dtlb",
            .stlb => "stlb",
            .prefetch => "prefetch",
        };
    }
}

pub const CPU_FEATURES_MAX_CACHE_LEVEL: usize = 10;

/// Full CPU cache topology matching `cpu_features::CacheInfo`.
pub struct CacheInfo {
    pub size: usize,
    pub levels: [CPU_FEATURES_MAX_CACHE_LEVEL]CacheLevelInfo,

    pub static fn empty(): CacheInfo {
        let out = CacheInfo{
            size: 0,
            levels: std.mem.zeroes([CPU_FEATURES_MAX_CACHE_LEVEL]CacheLevelInfo),
        };
        let i: usize = 0;
        while (i < CPU_FEATURES_MAX_CACHE_LEVEL) : (i += 1) {
            out.levels[i] = CacheLevelInfo.empty();
        }
        return out;
    }

    pub fn push(*_, info: CacheLevelInfo): bool {
        if (_.size >= CPU_FEATURES_MAX_CACHE_LEVEL) return false;
        _.levels[_.size] = info;
        _.size += 1;
        return true;
    }

    pub fn get(idx: usize): CacheLevelInfo? {
        if (idx >= _.size) return null;
        return _.levels[idx];
    }

    pub fn findByLevelAndType(level: i32, kind: CacheType): CacheLevelInfo? {
        let i: usize = 0;
        while (i < _.size) : (i += 1) {
            if (_.levels[i].level == level and _.levels[i].cache_type == kind) {
                return _.levels[i];
            }
        }
        return null;
    }

    pub fn totalDataCacheBytes(): i64 {
        let total: i64 = 0;
        let i: usize = 0;
        while (i < _.size) : (i += 1) {
            let lv = _.levels[i];
            if ((lv.cache_type == .data or lv.cache_type == .unified) and lv.cache_size > 0) {
                total += @as(i64, lv.cache_size);
            }
        }
        return total;
    }

    pub fn maxLineSize(): i32 {
        let best: i32 = 0;
        let i: usize = 0;
        while (i < _.size) : (i += 1) {
            if (_.levels[i].line_size > best) best = _.levels[i].line_size;
        }
        return best;
    }
}

/// Decode Intel CPUID leaf 4 deterministic cache parameters (eax, ebx, ecx).
pub fn decodeIntelLeaf4Cache(eax: u32, ebx: u32, ecx: u32): CacheLevelInfo? {
    let raw_type = eax & 0x1F;
    if (raw_type == 0) return null;
    let kind: CacheType = switch (raw_type) {
        1 => .data,
        2 => .instruction,
        3 => .unified,
        else => .null_cache,
    };
    let level: i32 = @intCast((eax >> 5) & 0x7);
    let line_size: i32 = @intCast((ebx & 0xFFF) + 1);
    let partitions: i32 = @intCast(((ebx >> 12) & 0x3FF) + 1);
    let ways: i32 = @intCast(((ebx >> 22) & 0x3FF) + 1);
    let sets: i32 = @intCast(ecx + 1);
    let cache_size: i32 = ways * partitions * line_size * sets;
    return CacheLevelInfo{
        level: level,
        cache_type: kind,
        cache_size: cache_size,
        ways: ways,
        line_size: line_size,
        tlb_entries: -1,
        partitioning: partitions,
    };
}

/// Decode Intel legacy CPUID leaf 2 1-byte cache descriptor byte.
pub fn decodeIntelLeaf2Descriptor(byte: u8): CacheLevelInfo? {
    return switch (byte) {
        0x0A => CacheLevelInfo.dataCache(1, 8 * 1024, 2, 32),
        0x0C => CacheLevelInfo.dataCache(1, 16 * 1024, 4, 32),
        0x0D => CacheLevelInfo.dataCache(1, 16 * 1024, 4, 64),
        0x0E => CacheLevelInfo.dataCache(1, 24 * 1024, 6, 64),
        0x21 => CacheLevelInfo.unifiedCache(2, 256 * 1024, 8, 64),
        0x22 => CacheLevelInfo.unifiedCache(3, 512 * 1024, 4, 64),
        0x23 => CacheLevelInfo.unifiedCache(3, 1024 * 1024, 8, 64),
        0x25 => CacheLevelInfo.unifiedCache(3, 2 * 1024 * 1024, 8, 64),
        0x29 => CacheLevelInfo.unifiedCache(3, 4 * 1024 * 1024, 8, 64),
        0x2C => CacheLevelInfo.dataCache(1, 32 * 1024, 8, 64),
        0x30 => CacheLevelInfo.instructionCache(1, 32 * 1024, 8, 64),
        0x41 => CacheLevelInfo.unifiedCache(2, 128 * 1024, 4, 32),
        0x42 => CacheLevelInfo.unifiedCache(2, 256 * 1024, 4, 32),
        0x43 => CacheLevelInfo.unifiedCache(2, 512 * 1024, 4, 32),
        0x44 => CacheLevelInfo.unifiedCache(2, 1024 * 1024, 4, 32),
        0x45 => CacheLevelInfo.unifiedCache(2, 2 * 1024 * 1024, 4, 32),
        0x46 => CacheLevelInfo.unifiedCache(3, 4 * 1024 * 1024, 4, 64),
        0x47 => CacheLevelInfo.unifiedCache(3, 8 * 1024 * 1024, 8, 64),
        0x48 => CacheLevelInfo.unifiedCache(2, 3 * 1024 * 1024, 12, 64),
        0x49 => CacheLevelInfo.unifiedCache(2, 4 * 1024 * 1024, 16, 64),
        0x4A => CacheLevelInfo.unifiedCache(3, 6 * 1024 * 1024, 12, 64),
        0x4B => CacheLevelInfo.unifiedCache(3, 8 * 1024 * 1024, 16, 64),
        0x4C => CacheLevelInfo.unifiedCache(3, 12 * 1024 * 1024, 12, 64),
        0x4D => CacheLevelInfo.unifiedCache(3, 16 * 1024 * 1024, 16, 64),
        0x4E => CacheLevelInfo.unifiedCache(2, 6 * 1024 * 1024, 24, 64),
        0x60 => CacheLevelInfo.dataCache(1, 16 * 1024, 8, 64),
        0x66 => CacheLevelInfo.dataCache(1, 8 * 1024, 4, 64),
        0x67 => CacheLevelInfo.dataCache(1, 16 * 1024, 4, 64),
        0x68 => CacheLevelInfo.dataCache(1, 32 * 1024, 4, 64),
        0x78 => CacheLevelInfo.unifiedCache(2, 1024 * 1024, 4, 64),
        0x79 => CacheLevelInfo.unifiedCache(2, 128 * 1024, 8, 64),
        0x7A => CacheLevelInfo.unifiedCache(2, 256 * 1024, 8, 64),
        0x7B => CacheLevelInfo.unifiedCache(2, 512 * 1024, 8, 64),
        0x7C => CacheLevelInfo.unifiedCache(2, 1024 * 1024, 8, 64),
        0x7D => CacheLevelInfo.unifiedCache(2, 2 * 1024 * 1024, 8, 64),
        0x7F => CacheLevelInfo.unifiedCache(2, 512 * 1024, 2, 64),
        0x80 => CacheLevelInfo.unifiedCache(2, 512 * 1024, 8, 64),
        0x82 => CacheLevelInfo.unifiedCache(2, 256 * 1024, 8, 32),
        0x83 => CacheLevelInfo.unifiedCache(2, 512 * 1024, 8, 32),
        0x84 => CacheLevelInfo.unifiedCache(2, 1024 * 1024, 8, 32),
        0x85 => CacheLevelInfo.unifiedCache(2, 2 * 1024 * 1024, 8, 32),
        0x86 => CacheLevelInfo.unifiedCache(2, 512 * 1024, 4, 64),
        0x87 => CacheLevelInfo.unifiedCache(2, 1024 * 1024, 8, 64),
        0xD0 => CacheLevelInfo.unifiedCache(3, 512 * 1024, 4, 64),
        0xD1 => CacheLevelInfo.unifiedCache(3, 1024 * 1024, 4, 64),
        0xD2 => CacheLevelInfo.unifiedCache(3, 2 * 1024 * 1024, 4, 64),
        0xD6 => CacheLevelInfo.unifiedCache(3, 1024 * 1024, 8, 64),
        0xD7 => CacheLevelInfo.unifiedCache(3, 2 * 1024 * 1024, 8, 64),
        0xD8 => CacheLevelInfo.unifiedCache(3, 4 * 1024 * 1024, 8, 64),
        0xDC => CacheLevelInfo.unifiedCache(3, 1536 * 1024, 12, 64),
        0xDD => CacheLevelInfo.unifiedCache(3, 3 * 1024 * 1024, 12, 64),
        0xDE => CacheLevelInfo.unifiedCache(3, 6 * 1024 * 1024, 12, 64),
        0xE2 => CacheLevelInfo.unifiedCache(3, 2 * 1024 * 1024, 16, 64),
        0xE3 => CacheLevelInfo.unifiedCache(3, 4 * 1024 * 1024, 16, 64),
        0xE4 => CacheLevelInfo.unifiedCache(3, 8 * 1024 * 1024, 16, 64),
        0xEA => CacheLevelInfo.unifiedCache(3, 12 * 1024 * 1024, 24, 64),
        0xEB => CacheLevelInfo.unifiedCache(3, 18 * 1024 * 1024, 24, 64),
        0xEC => CacheLevelInfo.unifiedCache(3, 24 * 1024 * 1024, 24, 64),
        else => null,
    };
}

/// Format a `CacheInfo` summary into a human-readable string.
pub fn formatCacheInfo(allocator: std.mem.Allocator, info: CacheInfo): ![]u8 {
    let out: std.ArrayList(u8) = .empty;
    errdefer out.deinit(allocator);
    let i: usize = 0;
    while (i < info.size) : (i += 1) {
        if (i > 0) try out.appendSlice(allocator, ", ");
        let lv = info.levels[i];
        let buf: [96]u8 = std.mem.zeroes([96]u8);
        let piece = std.fmt.bufPrint(&buf, "L{d} {s} {d}KB ({d}-way, {d}B)", .{
            lv.level,
            lv.cacheTypeName(),
            @divTrunc(lv.cache_size, 1024),
            lv.ways,
            lv.line_size,
        }) catch continue;
        try out.appendSlice(allocator, piece);
    }
    return try out.toOwnedSlice(allocator);
}
