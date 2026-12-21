// Capability-confined directory watcher based on DirSnapshot polling and event mask filtering.
const std = @import("std");
import { CapIoError } from "./errors.cp";
import { DirDiff, DirDiffKind, DirSnapshot, computeDirDiff } from "./fs_integrity.cp";
import { CapDirHandle } from "./posix_backend.cp";

/// Event types emitted by `CapDirWatcher`.
pub const WatchEventKind = enum(u8) {
    created,
    deleted,
    modified,
    metadata_changed,
    type_changed,

    pub static fn fromDiffKind(k: DirDiffKind): WatchEventKind {
        return switch (k) {
            .added => .created,
            .removed => .deleted,
            .modified_content => .modified,
            .modified_mode => .metadata_changed,
            .modified_type => .type_changed,
        };
    }

    pub fn bit(): u32 {
        return switch (_) {
            .created => 1 << 0,
            .deleted => 1 << 1,
            .modified => 1 << 2,
            .metadata_changed => 1 << 3,
            .type_changed => 1 << 4,
        };
    }
};

/// Bitmask selecting which watch events to emit.
pub struct WatchMask {
    bits: u32 = ALL;

    pub const CREATED: u32 = 1 << 0;
    pub const DELETED: u32 = 1 << 1;
    pub const MODIFIED: u32 = 1 << 2;
    pub const METADATA: u32 = 1 << 3;
    pub const TYPE_CHANGED: u32 = 1 << 4;
    pub const ALL: u32 = 0x1F;

    pub static fn all(): WatchMask {
        return .{ .bits = ALL };
    }

    pub static fn contentOnly(): WatchMask {
        return .{ .bits = CREATED | DELETED | MODIFIED };
    }

    pub fn matches(kind: WatchEventKind): bool {
        return (_.bits & kind.bit()) != 0;
    }
}

/// Single filesystem change event delivered by `CapDirWatcher`.
pub struct WatchEvent {
    rel_path: []u8;
    kind: WatchEventKind;
    sequence: u64;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rel_path); }
    }

    pub fn relPath(): []const u8 {
        return _.rel_path;
    }
}

/// Polling capability directory watcher that compares snapshots strictly inside a `CapDirHandle`.
pub struct CapDirWatcher {
    allocator: std.mem.Allocator;
    dir: CapDirHandle;
    rel_root: []u8;
    mask: WatchMask;
    hash_files: bool;
    baseline: DirSnapshot;
    queue: std.ArrayListUnmanaged(WatchEvent);
    head: usize;
    next_seq: u64;

    pub static fn init(
        allocator: std.mem.Allocator,
        dir: CapDirHandle,
        rel_root: []const u8,
        mask: WatchMask,
        hash_files: bool,
    ): CapDirWatcher! {
        const root_dup = try unsafe { allocator.dupe(u8, rel_root) };
        errdefer { unsafe { allocator.free(root_dup); } }

        let snap = try DirSnapshot.capture(allocator, dir, rel_root, hash_files);
        errdefer snap.deinit();

        return .{
            .allocator = allocator,
            .dir = dir,
            .rel_root = root_dup,
            .mask = mask,
            .hash_files = hash_files,
            .baseline = snap,
            .queue = .empty,
            .head = 0,
            .next_seq = 1,
        };
    }

    pub fn deinit(*_) {
        unsafe { _.allocator.free(_.rel_root); }
        _.baseline.deinit();
        let i: usize = _.head;
        while (i < _.queue.items.len) {
            _.queue.items[i].deinit(_.allocator);
            i += 1;
        }
        _.queue.deinit(_.allocator);
    }

    /// Re-scan the capability directory and enqueue any new events since the last poll.
    pub fn pollChanges(*_): usize! {
        let latest = try DirSnapshot.capture(_.allocator, _.dir, _.rel_root, _.hash_files);
        errdefer latest.deinit();

        let diff = try computeDirDiff(_.allocator, &_.baseline, &latest);
        defer diff.deinit();

        let emitted: usize = 0;
        let i: usize = 0;
        while (i < diff.items.items.len) {
            const d = diff.items.items[i];
            const kind = WatchEventKind.fromDiffKind(d.kind);
            if (_.mask.matches(kind)) {
                const path_dup = try unsafe { _.allocator.dupe(u8, d.rel_path) };
                try _.queue.append(_.allocator, .{
                    .rel_path = path_dup,
                    .kind = kind,
                    .sequence = _.next_seq,
                });
                _.next_seq += 1;
                emitted += 1;
            }
            i += 1;
        }

        _.baseline.deinit();
        _.baseline = latest;
        return emitted;
    }

    pub fn nextEvent(*_): WatchEvent? {
        if (_.head >= _.queue.items.len) {
            return null;
        }
        const ev = _.queue.items[_.head];
        _.head += 1;
        if (_.head == _.queue.items.len) {
            _.queue.clearRetainingCapacity();
            _.head = 0;
        }
        return ev;
    }

    pub fn pendingCount(): usize {
        return _.queue.items.len - _.head;
    }
}
