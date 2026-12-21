// Capability-confined exclusive lockfile & lease coordination backed by `O_CREAT | O_EXCL`.
const std = @import("std");
import { CapIoError, OpenOptions, SystemTime } from "cap-primitives";
import { Dir } from "./fs_dir.cp";
import { File } from "./fs_file.cp";

/// Metadata stored inside a lockfile to identify its holder and creation timestamp.
pub struct LockOwnerInfo {
    owner_tag: []u8;
    acquired_at_secs: i64;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.owner_tag); }
    }
}

/// Exclusive lockfile strictly confined within a capability `Dir`.
/// Uses `O_CREAT | O_EXCL` so only one acquirer can create the lockfile at a time.
pub struct DirLockFile {
    allocator: std.mem.Allocator;
    dir: Dir;
    rel_path: []u8;
    held: bool;

    /// Attempt to acquire an exclusive lockfile at `rel_path` inside `dir`.
    /// Returns `AlreadyExists` if another holder currently owns the lockfile.
    pub static fn tryAcquire(
        allocator: std.mem.Allocator,
        dir: Dir,
        rel_path: []const u8,
        owner_tag: []const u8,
        now: SystemTime,
    ): DirLockFile! {
        let opts = OpenOptions.init();
        * = opts.setWrite(true).setCreateNew(true).setMode(0o600);

        let file = try dir.openWith(rel_path, opts);
        defer file.close();

        const payload = try std.fmt.allocPrint(allocator, "{d} {s}\n", .{ now.secs_since_epoch, owner_tag });
        defer { unsafe { allocator.free(payload); } }
        try file.writeAll(payload);
        try file.syncAll();

        return .{
            .allocator = allocator,
            .dir = dir,
            .rel_path = try unsafe { allocator.dupe(u8, rel_path) },
            .held = true,
        };
    }

    /// Inspect the current holder of an existing lockfile without acquiring it.
    pub static fn inspectOwner(allocator: std.mem.Allocator, dir: Dir, rel_path: []const u8): LockOwnerInfo! {
        const raw = try dir.readToString(rel_path);
        defer { unsafe { allocator.free(raw); } }

        const trimmed = std.mem.trim(u8, raw, " \r\n\t");
        const sp = std.mem.indexOfScalar(u8, trimmed, ' ') orelse return CapIoError.InvalidData;
        const secs = std.fmt.parseInt(i64, trimmed[0..sp], 10) catch return CapIoError.InvalidData;
        const tag = try unsafe { allocator.dupe(u8, trimmed[sp + 1..]) };
        return .{
            .owner_tag = tag,
            .acquired_at_secs = secs,
        };
    }

    /// Check if an existing lockfile is older than `max_age_secs` relative to `now`.
    pub static fn isStale(allocator: std.mem.Allocator, dir: Dir, rel_path: []const u8, now: SystemTime, max_age_secs: i64): bool! {
        let info = try DirLockFile.inspectOwner(allocator, dir, rel_path);
        defer info.deinit(allocator);
        return (now.secs_since_epoch - info.acquired_at_secs) >= max_age_secs;
    }

    pub fn isHeld(): bool {
        return _.held;
    }

    pub fn path(): []const u8 {
        return _.rel_path;
    }

    /// Release the lockfile by unlinking it from `dir`.
    pub fn release(*_): void! {
        if (!_.held) {
            return;
        }
        _.held = false;
        try _.dir.removeFile(_.rel_path);
    }

    pub fn deinit(*_) {
        if (_.held) {
            _.dir.removeFile(_.rel_path) catch {};
            _.held = false;
        }
        unsafe { _.allocator.free(_.rel_path); }
    }
}

/// Simple counter-based lease table tracking active scoped locks inside a `Dir`.
pub struct DirLeaseRegistry {
    allocator: std.mem.Allocator;
    active_paths: std.ArrayListUnmanaged([]u8);

    pub static fn init(allocator: std.mem.Allocator): DirLeaseRegistry {
        return .{
            .allocator = allocator,
            .active_paths = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.active_paths.items.len) {
            unsafe { _.allocator.free(_.active_paths.items[i]); }
            i += 1;
        }
        _.active_paths.deinit(_.allocator);
    }

    pub fn register(*_, rel_path: []const u8): void! {
        if (_.contains(rel_path)) {
            return CapIoError.AlreadyExists;
        }
        try _.active_paths.append(_.allocator, try unsafe { _.allocator.dupe(u8, rel_path) });
    }

    pub fn contains(rel_path: []const u8): bool {
        let i: usize = 0;
        while (i < _.active_paths.items.len) {
            if (std.mem.eql(u8, _.active_paths.items[i], rel_path)) return true;
            i += 1;
        }
        return false;
    }

    pub fn unregister(*_, rel_path: []const u8): bool {
        let i: usize = 0;
        while (i < _.active_paths.items.len) {
            if (std.mem.eql(u8, _.active_paths.items[i], rel_path)) {
                const removed = _.active_paths.swapRemove(i);
                unsafe { _.allocator.free(removed); }
                return true;
            }
            i += 1;
        }
        return false;
    }

    pub fn activeCount(): usize {
        return _.active_paths.items.len;
    }
}
