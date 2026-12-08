// FsStats: filesystem space and allocation granularity statistics.
const std = @import("std");

/// `FsStats` contains common statistics about a mounted filesystem.
pub struct FsStats {
    free_space: u64,
    available_space: u64,
    total_space: u64,
    allocation_granularity: u64,

    /// Construct an `FsStats` value from raw byte counts.
    pub static fn init(
        free_bytes: u64,
        available_bytes: u64,
        total_bytes: u64,
        granularity_bytes: u64,
    ): FsStats {
        return FsStats {
            free_space: free_bytes,
            available_space: available_bytes,
            total_space: total_bytes,
            allocation_granularity: granularity_bytes,
        };
    }

    /// Construct a zeroed `FsStats`.
    pub static fn zero(): FsStats {
        return FsStats {
            free_space: 0,
            available_space: 0,
            total_space: 0,
            allocation_granularity: 0,
        };
    }

    /// Returns the number of free bytes in the file system containing the provided path.
    pub fn freeSpace(): u64 {
        return _.free_space;
    }

    /// Returns the available space in bytes to non-privileged users in the file system.
    pub fn availableSpace(): u64 {
        return _.available_space;
    }

    /// Returns the total space in bytes in the file system.
    pub fn totalSpace(): u64 {
        return _.total_space;
    }

    /// Returns the filesystem's disk space allocation granularity in bytes
    /// (block/fragment size on POSIX, cluster size on Windows).
    pub fn allocationGranularity(): u64 {
        return _.allocation_granularity;
    }

    /// Returns used bytes (`total_space - free_space`, saturating at 0).
    pub fn usedSpace(): u64 {
        return _.total_space -| _.free_space;
    }

    /// Returns reserved bytes for privileged users (`free_space - available_space`, saturating at 0).
    pub fn reservedSpace(): u64 {
        return _.free_space -| _.available_space;
    }

    /// Returns `true` if the filesystem has at least `needed_bytes` available to non-privileged users.
    pub fn hasAvailable(needed_bytes: u64): bool {
        return _.available_space >= needed_bytes;
    }

    /// Returns filesystem utilization percentage in `[0.0, 100.0]`.
    pub fn usagePercent(): f64 {
        if (_.total_space == 0) {
            return 0.0;
        }
        const used: f64 = @floatFromInt(_.usedSpace());
        const total: f64 = @floatFromInt(_.total_space);
        return (used / total) * 100.0;
    }

    /// Rounds `byte_len` up to the next multiple of `allocation_granularity`.
    /// Returns `byte_len` unchanged when `allocation_granularity == 0`.
    pub fn alignToGranularity(byte_len: u64): u64 {
        const g = _.allocation_granularity;
        if (g <= 1 || byte_len == 0) {
            return byte_len;
        }
        const rem = byte_len % g;
        if (rem == 0) {
            return byte_len;
        }
        return byte_len +| (g - rem);
    }

    /// Value equality matching Rust `#[derive(PartialEq, Eq)]`.
    pub fn eql(other: FsStats): bool {
        return _.free_space == other.free_space
            && _.available_space == other.available_space
            && _.total_space == other.total_space
            && _.allocation_granularity == other.allocation_granularity;
    }

    /// Stable 64-bit hash matching Rust `#[derive(Hash)]`.
    pub fn hash(): u64 {
        let h: u64 = 14695981039346656037;
        const fields: [4]u64 = [
            _.free_space,
            _.available_space,
            _.total_space,
            _.allocation_granularity,
        ];
        for (v of fields) {
            h ^= v;
            h *%= 1099511628211;
        }
        return h;
    }

    /// Clone this `FsStats`.
    pub fn clone(): FsStats {
        return FsStats {
            free_space: _.free_space,
            available_space: _.available_space,
            total_space: _.total_space,
            allocation_granularity: _.allocation_granularity,
        };
    }

    /// Format a debug string matching Rust `#[derive(Debug)]` (caller owns returned slice).
    pub fn formatDebug(alloc: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            alloc,
            "FsStats {{ free_space: {d}, available_space: {d}, total_space: {d}, allocation_granularity: {d} }}",
            .{ _.free_space, _.available_space, _.total_space, _.allocation_granularity },
        );
    }
}

/// Saturating multiplication helper matching Rust `u64::saturating_mul`.
pub fn saturatingMulU64(a: u64, b: u64): u64 {
    return a *| b;
}

/// Compute `FsStats` from POSIX `statvfs`/`statfs` fields (`f_frsize`, `f_blocks`, `f_bfree`, `f_bavail`).
pub fn statsFromBlocks(
    frsize: u64,
    blocks: u64,
    bfree: u64,
    bavail: u64,
): FsStats {
    return FsStats {
        free_space: saturatingMulU64(frsize, bfree),
        available_space: saturatingMulU64(frsize, bavail),
        total_space: saturatingMulU64(frsize, blocks),
        allocation_granularity: frsize,
    };
}
