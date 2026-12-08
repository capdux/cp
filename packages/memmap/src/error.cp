// Error types, protection flags, and page-alignment utilities for memmap.
const std = @import("std");

/// Error set for memory-mapping operations.
pub const MmapError = error{
    ZeroLength,
    LengthOverflow,
    OffsetExceedsFileSize,
    OutOfBounds,
    PermissionDenied,
    InvalidInput,
    OutOfMemory,
    OpenFailed,
    StatFailed,
    MmapFailed,
    MunmapFailed,
    MprotectFailed,
    MsyncFailed,
    Unsupported,
};

/// Memory page protection flags.
pub const Protection = struct {
    read: bool,
    write: bool,
    exec: bool,

    pub const NONE = Protection { read: false, write: false, exec: false };
    pub const READ = Protection { read: true, write: false, exec: false };
    pub const READ_WRITE = Protection { read: true, write: true, exec: false };
    pub const READ_EXEC = Protection { read: true, write: false, exec: true };
    pub const READ_WRITE_EXEC = Protection { read: true, write: true, exec: true };

    pub fn toPosixBits(): u32 {
        let bits: u32 = 0;
        if (_.read) bits |= 0x1;
        if (_.write) bits |= 0x2;
        if (_.exec) bits |= 0x4;
        return bits;
    }

    pub fn toLinuxProt(): std.os.linux.PROT {
        let p: std.os.linux.PROT = std.mem.zeroes(std.os.linux.PROT);
        p.READ = _.read;
        p.WRITE = _.write;
        p.EXEC = _.exec;
        return p;
    }

    pub fn eql(other: Protection): bool {
        return _.read == other.read and _.write == other.write and _.exec == other.exec;
    }
};

/// Mapping visibility & backing mode.
pub const MapMode = enum {
    Shared,
    Private,
    Anonymous,
};

/// Advisory hints compatible with `madvise(2)`.
pub const Advice = enum(u32) {
    Normal = 0,
    Random = 1,
    Sequential = 2,
    WillNeed = 3,
    DontNeed = 4,
};

/// Returns the host virtual memory page size in bytes.
pub fn pageSize(): usize {
    return std.heap.page_size_min;
}

/// Computes the byte offset within a page for `addr`.
pub fn pageOffset(addr: usize): usize {
    return addr % pageSize();
}

/// Aligns `addr` down to the nearest page boundary.
pub fn alignDownToPage(addr: usize): usize {
    return addr - pageOffset(addr);
}

/// Aligns `size` up to the nearest page boundary.
pub fn alignUpToPage(size: usize): usize {
    const ps = pageSize();
    const rem = size % ps;
    if (rem == 0) return size;
    return size + (ps - rem);
}

/// Validates that `[offset, offset + len)` fits within `total_len`.
pub fn validateRange(total_len: usize, offset: usize, len: usize): !void {
    if (offset > total_len) return error.OutOfBounds;
    if (len > total_len - offset) return error.OutOfBounds;
}
