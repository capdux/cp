// Structural & content diffing between two TAR archives.
const std = @import("std");
import { OwnedBytes } from "cap:col";

import { EntryType } from "./entry_type.cp";
import { ArchiveIndex, IndexedEntry } from "./index_table.cp";

/// Category of difference detected between two TAR archives for a given path.
pub const ArchiveDiffKind = enum(u8) {
    Added = 0,
    Removed = 1,
    TypeChanged = 2,
    ContentChanged = 3,
    MetadataChanged = 4,

    pub fn label(): []const u8 {
        return switch (_) {
            .Added => "added",
            .Removed => "removed",
            .TypeChanged => "type_changed",
            .ContentChanged => "content_changed",
            .MetadataChanged => "metadata_changed",
        };
    }
};

/// Single difference record between archive A (base) and archive B (target).
pub const ArchiveDiffEntry = struct {
    path: []u8,
    kind: ArchiveDiffKind,
    old_size: u64,
    new_size: u64,
};

/// Full diff report comparing two TAR archives.
pub const ArchiveDiff = struct {
    allocator: std.mem.Allocator,
    changes: std.ArrayListUnmanaged(ArchiveDiffEntry),
    unchanged_count: usize,

    pub static fn init(allocator: std.mem.Allocator): ArchiveDiff {
        return ArchiveDiff {
            allocator: allocator,
            changes: std.ArrayListUnmanaged(ArchiveDiffEntry).empty,
            unchanged_count: 0,
        };
    }

    pub fn deinit(*_) {
        for (c in _.changes.items) {
            unsafe { _.allocator.free(c.path); }
        }
        _.changes.deinit(_.allocator);
    }

    pub fn isEqual(): bool {
        return _.changes.items.len == 0;
    }

    pub fn changeCount(): usize {
        return _.changes.items.len;
    }

    pub fn countByKind(kind: ArchiveDiffKind): usize {
        let n: usize = 0;
        for (c in _.changes.items) {
            if (c.kind == kind) n += 1;
        }
        return n;
    }

    pub fn addChange(*_, path: []const u8, kind: ArchiveDiffKind, old_size: u64, new_size: u64): !void {
        const dup = unsafe { _.allocator.dupe(u8, path) }?;
        errdefer { unsafe { _.allocator.free(dup); } }
        _.changes.append(_.allocator, ArchiveDiffEntry {
            path: dup,
            kind: kind,
            old_size: old_size,
            new_size: new_size,
        })?;
    }

    pub fn formatReport(allocator: std.mem.Allocator): ![]u8 {
        let out = OwnedBytes.init(allocator);
        let buf: [256]u8 = undefined;
        for (c in _.changes.items) {
            const line = std.fmt.bufPrint(
                &buf,
                "{s}: {s} ({d} -> {d})\n",
                .{ c.kind.label(), c.path, c.old_size, c.new_size },
            )?;
            out.appendSlice(line)?;
        }
        return out.toOwnedSlice();
    }
};

/// Computes a deterministic 64-bit Wyhash digest of an entry's payload bytes.
pub fn hashPayload(data: []const u8): u64 {
    return std.hash.Wyhash.hash(0, data);
}

/// Compares two TAR archives `tar_a` and `tar_b` entry-by-entry, returning an `ArchiveDiff`.
pub fn diffArchives(
    allocator: std.mem.Allocator,
    tar_a: []const u8,
    tar_b: []const u8,
    check_metadata: bool,
): !ArchiveDiff {
    let idx_a = ArchiveIndex.build(allocator, tar_a)?;
    defer idx_a.deinit();
    let idx_b = ArchiveIndex.build(allocator, tar_b)?;
    defer idx_b.deinit();

    let diff = ArchiveDiff.init(allocator);
    errdefer diff.deinit();

    // Check every entry in A against B
    for (ea in idx_a.entries.items) {
        if (eb := idx_b.findLast(ea.path)) {
            if (!ea.entry_type.eql(eb.entry_type)) {
                diff.addChange(ea.path, .TypeChanged, ea.size, eb.size)?;
            } else {
                const slice_a = idx_a.readPayloadSlice(tar_a, &ea)?;
                const slice_b = idx_b.readPayloadSlice(tar_b, eb)?;
                const link_same = blk: {
                    if (ea.link_target == null and eb.link_target == null) break :blk true;
                    if (ea.link_target == null or eb.link_target == null) break :blk false;
                    break :blk std.mem.eql(u8, ea.link_target.?, eb.link_target.?);
                };
                if (ea.size != eb.size or !std.mem.eql(u8, slice_a, slice_b) or !link_same) {
                    diff.addChange(ea.path, .ContentChanged, ea.size, eb.size)?;
                } else if (check_metadata and (ea.mode != eb.mode or ea.mtime != eb.mtime or ea.uid != eb.uid or ea.gid != eb.gid)) {
                    diff.addChange(ea.path, .MetadataChanged, ea.size, eb.size)?;
                } else {
                    diff.unchanged_count += 1;
                }
            }
        } else {
            diff.addChange(ea.path, .Removed, ea.size, 0)?;
        }
    }

    // Check entries added in B
    for (eb in idx_b.entries.items) {
        if (idx_a.findLast(eb.path) == null) {
            diff.addChange(eb.path, .Added, 0, eb.size)?;
        }
    }

    return diff;
}

/// Returns `true` if `tar_a` and `tar_b` have identical entries and payloads.
pub fn archivesContentEqual(allocator: std.mem.Allocator, tar_a: []const u8, tar_b: []const u8): !bool {
    let d = diffArchives(allocator, tar_a, tar_b, false)?;
    defer d.deinit();
    return d.isEqual();
}
