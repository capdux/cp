// Advisory byte-range file locking table and capability sandbox resource quota enforcement.
const std = @import("std");
import { CapIoError } from "./errors.cp";

/// Type of advisory lock on a file or byte range.
pub const FileLockKind = enum(u8) {
    shared,
    exclusive,
};

/// A single byte-range lock held by an owner descriptor (`owner_id`) on an `inode`.
/// `len == 0` represents locking to EOF (matching POSIX `fcntl(F_SETLK)` semantics).
pub struct ByteRangeLock {
    inode: u64;
    owner_id: u64;
    kind: FileLockKind;
    start: u64;
    len: u64;

    pub fn endOffset(): u64 {
        if (_.len == 0) {
            return std.math.maxInt(u64);
        }
        return _.start +| _.len;
    }

    pub fn overlaps(other: ByteRangeLock): bool {
        if (_.inode != other.inode) {
            return false;
        }
        const a_end = _.endOffset();
        const b_end = other.endOffset();
        return _.start < b_end && other.start < a_end;
    }

    pub fn conflictsWith(other: ByteRangeLock): bool {
        if (_.owner_id == other.owner_id) {
            return false;
        }
        if (!_.overlaps(other)) {
            return false;
        }
        return _.kind == .exclusive || other.kind == .exclusive;
    }
}

/// In-memory advisory POSIX byte-range lock table for capability handles.
pub struct FileLockTable {
    allocator: std.mem.Allocator;
    locks: std.ArrayListUnmanaged(ByteRangeLock);

    pub static fn init(allocator: std.mem.Allocator): FileLockTable {
        return .{
            .allocator = allocator,
            .locks = .empty,
        };
    }

    pub fn deinit(*_) {
        _.locks.deinit(_.allocator);
    }

    pub fn count(): usize {
        return _.locks.items.len;
    }

    /// Test whether `candidate` would conflict with any existing lock; returns the conflicting lock if any.
    pub fn findConflict(candidate: ByteRangeLock): ByteRangeLock? {
        let i: usize = 0;
        while (i < _.locks.items.len) {
            if (_.locks.items[i].conflictsWith(candidate)) {
                return _.locks.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Attempt a non-blocking advisory lock acquisition; returns `WouldBlock` on conflict.
    pub fn tryLock(*_, lock: ByteRangeLock): void! {
        if (_.findConflict(lock) != null) {
            return CapIoError.WouldBlock;
        }
        // Upgrade or replace identical range owned by the same owner.
        let i: usize = 0;
        while (i < _.locks.items.len) {
            if (_.locks.items[i].inode == lock.inode &&
                _.locks.items[i].owner_id == lock.owner_id &&
                _.locks.items[i].start == lock.start &&
                _.locks.items[i].len == lock.len)
            {
                _.locks.items[i].kind = lock.kind;
                return;
            }
            i += 1;
        }
        try _.locks.append(_.allocator, lock);
    }

    /// Release all locks held by `owner_id` on `inode` overlapping `[start, start+len)`.
    pub fn unlock(*_, inode: u64, owner_id: u64, start: u64, len: u64): usize {
        const probe = ByteRangeLock{
            .inode = inode,
            .owner_id = owner_id,
            .kind = .exclusive,
            .start = start,
            .len = len,
        };
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.locks.items.len) {
            const cur = _.locks.items[i];
            if (cur.inode == inode && cur.owner_id == owner_id && cur.overlaps(probe)) {
                * = _.locks.swapRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }

    /// Release every lock owned by `owner_id` (invoked when closing a descriptor).
    pub fn releaseAllForOwner(*_, owner_id: u64): usize {
        let removed: usize = 0;
        let i: usize = 0;
        while (i < _.locks.items.len) {
            if (_.locks.items[i].owner_id == owner_id) {
                * = _.locks.swapRemove(i);
                removed += 1;
            } else {
                i += 1;
            }
        }
        return removed;
    }
}

/// Resource limits for a capability-confined sandbox directory.
pub struct SandboxQuota {
    max_total_bytes: u64 = 0; // 0 = unlimited
    max_file_bytes: u64 = 0;  // 0 = unlimited
    max_entries: u64 = 0;     // 0 = unlimited
    max_path_depth: u32 = 64;
    max_open_fds: u32 = 256;

    pub static fn unlimited(): SandboxQuota {
        return .{};
    }

    pub static fn strict(max_total_bytes: u64, max_entries: u64): SandboxQuota {
        return .{
            .max_total_bytes = max_total_bytes,
            .max_file_bytes = max_total_bytes / 4,
            .max_entries = max_entries,
            .max_path_depth = 32,
            .max_open_fds = 64,
        };
    }
}

/// Live accounting tracker enforcing `SandboxQuota`.
pub struct QuotaTracker {
    quota: SandboxQuota;
    used_bytes: u64 = 0;
    entry_count: u64 = 0;
    open_fds: u32 = 0;

    pub static fn init(quota: SandboxQuota): QuotaTracker {
        return .{
            .quota = quota,
            .used_bytes = 0,
            .entry_count = 0,
            .open_fds = 0,
        };
    }

    pub fn checkPathDepth(depth: usize): void! {
        if (_.quota.max_path_depth > 0 && depth > @as(usize, _.quota.max_path_depth)) {
            return CapIoError.NameTooLong;
        }
    }

    pub fn checkAndReserveBytes(*_, delta_bytes: u64, resulting_file_size: u64): void! {
        if (_.quota.max_file_bytes > 0 && resulting_file_size > _.quota.max_file_bytes) {
            return CapIoError.PermissionDenied;
        }
        if (_.quota.max_total_bytes > 0 && _.used_bytes +| delta_bytes > _.quota.max_total_bytes) {
            return CapIoError.PermissionDenied;
        }
        _.used_bytes += delta_bytes;
    }

    pub fn releaseBytes(*_, freed: u64) {
        if (freed >= _.used_bytes) {
            _.used_bytes = 0;
        } else {
            _.used_bytes -= freed;
        }
    }

    pub fn checkAndReserveEntry(*_): void! {
        if (_.quota.max_entries > 0 && _.entry_count >= _.quota.max_entries) {
            return CapIoError.PermissionDenied;
        }
        _.entry_count += 1;
    }

    pub fn releaseEntry(*_) {
        if (_.entry_count > 0) {
            _.entry_count -= 1;
        }
    }

    pub fn checkAndReserveFd(*_): void! {
        if (_.quota.max_open_fds > 0 && _.open_fds >= _.quota.max_open_fds) {
            return CapIoError.TooManyLinks;
        }
        _.open_fds += 1;
    }

    pub fn releaseFd(*_) {
        if (_.open_fds > 0) {
            _.open_fds -= 1;
        }
    }

    pub fn remainingBytes(): u64? {
        if (_.quota.max_total_bytes == 0) return null;
        if (_.used_bytes >= _.quota.max_total_bytes) return 0;
        return _.quota.max_total_bytes - _.used_bytes;
    }
}
