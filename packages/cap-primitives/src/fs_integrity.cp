// Content fingerprinting (FNV-1a 64-bit & CRC32), capability directory tree snapshots,
// and deterministic directory diffing for integrity verification.
const std = @import("std");
import { ManagedVec } from "cap:col";

import { CapIoError } from "./errors.cp";
import { FileType, OpenOptions } from "./fs_types.cp";
import { CapDirHandle, openBeneath, readDirBeneath, statBeneath } from "./posix_backend.cp";

/// 64-bit FNV-1a offset basis and prime.
pub const FNV1A_64_OFFSET: u64 = 0xcbf29ce484222325;
pub const FNV1A_64_PRIME: u64 = 0x100000001b3;

/// Compute 64-bit FNV-1a hash of a byte slice.
pub fn fnv1a64(data: []const u8): u64 {
    let hash: u64 = FNV1A_64_OFFSET;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV1A_64_PRIME;
        i += 1;
    }
    return hash;
}

/// Compute standard IEEE CRC32 checksum of a byte slice.
pub fn crc32Ieee(data: []const u8): u32 {
    let crc: u32 = 0xFFFF_FFFF;
    let i: usize = 0;
    while (i < data.len) {
        crc ^= @as(u32, data[i]);
        let bit: u8 = 0;
        while (bit < 8) {
            if ((crc & 1) != 0) {
                crc = (crc >> 1) ^ 0xEDB8_8320;
            } else {
                crc = crc >> 1;
            }
            bit += 1;
        }
        i += 1;
    }
    return ~crc;
}

/// Single entry captured inside a `DirSnapshot`.
pub struct SnapshotEntry {
    rel_path: []u8;
    file_type: FileType;
    size: u64;
    content_hash: u64;
    mode: u32;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rel_path); }
    }
}

/// Immutable point-in-time snapshot of a capability directory tree.
pub struct DirSnapshot {
    allocator: std.mem.Allocator;
    entries: std.ArrayListUnmanaged(SnapshotEntry);

    pub static fn init(allocator: std.mem.Allocator): DirSnapshot {
        return .{
            .allocator = allocator,
            .entries = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            _.entries.items[i].deinit(_.allocator);
            i += 1;
        }
        _.entries.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    pub fn find(rel_path: []const u8): SnapshotEntry? {
        let i: usize = 0;
        while (i < _.entries.items.len) {
            if (std.mem.eql(u8, _.entries.items[i].rel_path, rel_path)) {
                return _.entries.items[i];
            }
            i += 1;
        }
        return null;
    }

    /// Capture a snapshot of all files and directories beneath `dir/rel_root`.
    pub static fn capture(
        allocator: std.mem.Allocator,
        dir: CapDirHandle,
        rel_root: []const u8,
        hash_files: bool,
    ): DirSnapshot! {
        let snap = DirSnapshot.init(allocator);
        errdefer snap.deinit();

        let stack = ManagedVec<[]u8>.init(allocator);
        defer {
            let i: usize = 0;
            while (i < stack.items.len) {
                unsafe { allocator.free(stack.items[i]); }
                i += 1;
            }
            stack.deinit();
        }

        try stack.push(try unsafe { allocator.dupe(u8, rel_root) });

        while (stack.items.len > 0) {
            const cur = stack.pop().?;
            defer { unsafe { allocator.free(cur); } }

            let rd = try readDirBeneath(allocator, dir, cur);
            defer rd.deinit();

            while (ent := rd.next()) {
                const child_rel = if (std.mem.eql(u8, cur, "."))
                    try unsafe { allocator.dupe(u8, ent.fileName()) }
                else
                    try std.fmt.allocPrint(allocator, "{s}/{s}", .{ cur, ent.fileName() });
                errdefer { unsafe { allocator.free(child_rel); } }

                const meta = try statBeneath(allocator, dir, child_rel, .no);
                let hash: u64 = 0;
                if (hash_files && meta.isFile()) {
                    let f = try openBeneath(allocator, dir, child_rel, OpenOptions.readOnly());
                    defer f.close();
                    const bytes = try f.readAll(allocator, 64 * 1024 * 1024);
                    defer { unsafe { allocator.free(bytes); } }
                    hash = fnv1a64(bytes);
                }

                try snap.entries.append(allocator, .{
                    .rel_path = child_rel,
                    .file_type = meta.fileType(),
                    .size = meta.size(),
                    .content_hash = hash,
                    .mode = meta.perms().unixMode(),
                });

                if (meta.isDir()) {
                    try stack.push(try unsafe { allocator.dupe(u8, child_rel) });
                }
            }
        }

        return snap;
    }
}

/// Kind of change detected between two directory snapshots.
pub const DirDiffKind = enum(u8) {
    added,
    removed,
    modified_content,
    modified_type,
    modified_mode,
};

/// Single difference record produced by `computeDirDiff`.
pub struct DirDiffItem {
    rel_path: []u8;
    kind: DirDiffKind;

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.rel_path); }
    }
}

/// Diff result list comparing `before` and `after` snapshots.
pub struct DirDiff {
    allocator: std.mem.Allocator;
    items: std.ArrayListUnmanaged(DirDiffItem);

    pub static fn init(allocator: std.mem.Allocator): DirDiff {
        return .{
            .allocator = allocator,
            .items = .empty,
        };
    }

    pub fn deinit(*_) {
        let i: usize = 0;
        while (i < _.items.items.len) {
            _.items.items[i].deinit(_.allocator);
            i += 1;
        }
        _.items.deinit(_.allocator);
    }

    pub fn len(): usize {
        return _.items.items.len;
    }

    pub fn isEmpty(): bool {
        return _.items.items.len == 0;
    }
}

/// Compute structural and content differences between two capability directory snapshots.
pub fn computeDirDiff(
    allocator: std.mem.Allocator,
    before: *const DirSnapshot,
    after: *const DirSnapshot,
): DirDiff! {
    let diff = DirDiff.init(allocator);
    errdefer diff.deinit();

    // Detect removed or modified entries.
    let i: usize = 0;
    while (i < before.entries.items.len) {
        const b = before.entries.items[i];
        if (a := after.find(b.rel_path)) {
            if (!b.file_type.eql(a.file_type)) {
                try diff.items.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, b.rel_path) },
                    .kind = .modified_type,
                });
            } else if (b.size != a.size || b.content_hash != a.content_hash) {
                try diff.items.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, b.rel_path) },
                    .kind = .modified_content,
                });
            } else if (b.mode != a.mode) {
                try diff.items.append(allocator, .{
                    .rel_path = try unsafe { allocator.dupe(u8, b.rel_path) },
                    .kind = .modified_mode,
                });
            }
        } else {
            try diff.items.append(allocator, .{
                .rel_path = try unsafe { allocator.dupe(u8, b.rel_path) },
                .kind = .removed,
            });
        }
        i += 1;
    }

    // Detect added entries.
    let j: usize = 0;
    while (j < after.entries.items.len) {
        const a = after.entries.items[j];
        if (before.find(a.rel_path) == null) {
            try diff.items.append(allocator, .{
                .rel_path = try unsafe { allocator.dupe(u8, a.rel_path) },
                .kind = .added,
            });
        }
        j += 1;
    }

    return diff;
}
