// Safe user-space address validation for stack unwinding.
// Mirrors crates.io/pprof src/addr_validate.rs.

const std = @import("std");

/// A mapped readable memory region [start, end).
pub struct MemoryRange {
    pub start: usize;
    pub end: usize;
    pub readable: bool;
    pub executable: bool;

    pub static fn init(start: usize, end: usize, readable: bool, executable: bool): MemoryRange {
        return MemoryRange{
            .start = start,
            .end = end,
            .readable = readable,
            .executable = executable,
        };
    }

    pub fn contains(addr: usize): bool {
        return addr >= _.start and addr < _.end;
    }

    pub fn size(): usize {
        if (_.end <= _.start) {
            return 0;
        }
        return _.end - _.start;
    }
}

/// Validates whether a raw address is plausibly readable before dereferencing during unwinding.
pub struct AddressValidator {
    allocator: std.mem.Allocator;
    ranges: std.ArrayListUnmanaged(MemoryRange);
    pub minValidAddr: usize;
    pub maxValidAddr: usize;

    pub static fn init(allocator: std.mem.Allocator): AddressValidator {
        return AddressValidator{
            .allocator = allocator,
            .ranges = std.ArrayListUnmanaged(MemoryRange).empty,
            .minValidAddr = 0x1000,
            .maxValidAddr = 0x0000_7FFF_FFFF_FFFF,
        };
    }

    pub fn deinit(*_) {
        _.ranges.deinit(_.allocator);
    }

    pub fn addRange(*_, range: MemoryRange): !void {
        try _.ranges.append(_.allocator, range);
    }

    pub fn clearRanges(*_) {
        _.ranges.clearRetainingCapacity();
    }

    pub fn rangeCount(): usize {
        return _.ranges.items.len;
    }

    /// Validates an address against canonical user-space bounds and registered ranges (if any).
    pub fn validate(addr: usize): bool {
        if (addr == 0 or addr < _.minValidAddr or addr > _.maxValidAddr) {
            return false;
        }
        if (_.ranges.items.len == 0) {
            return true;
        }
        let i: usize = 0;
        while (i < _.ranges.items.len) : (i += 1) {
            const r = _.ranges.items[i];
            if (r.readable and r.contains(addr)) {
                return true;
            }
        }
        return false;
    }

    /// Validates a frame-pointer aligned address (must be word-aligned and valid).
    pub fn validateAligned(addr: usize): bool {
        if ((addr & (@alignOf(usize) - 1)) != 0) {
            return false;
        }
        return _.validate(addr);
    }
}

/// Fast stateless canonical user-space address check (mirrors `pprof::validate`).
pub fn validateAddr(addr: usize): bool {
    return addr >= 0x1000 and addr <= 0x0000_7FFF_FFFF_FFFF;
}
