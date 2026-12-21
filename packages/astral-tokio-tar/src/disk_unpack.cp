// Hardened extraction planners: deferred directory mtime queue, path collision tracking,
// and real POSIX/Linux disk unpacking helpers.
const std = @import("std");
const builtin = @import("builtin");
import { sanitizeArchivePath, validateLinkTarget } from "./fs.cp";
import { Archive } from "./archive.cp";
import { Entry } from "./entry.cp";

/// Deferred directory mtime record so child file extraction does not overwrite parent timestamps.
pub const DeferredDirMtime = struct {
    path: []u8,
    mtime: u64,
};

/// LIFO queue of directory mtime updates applied in deepest-first order after unpacking completes.
pub const DirMtimeQueue = struct {
    allocator: std.mem.Allocator,
    entries: std.ArrayListUnmanaged(DeferredDirMtime),

    pub static fn init(allocator: std.mem.Allocator): DirMtimeQueue {
        return DirMtimeQueue {
            allocator: allocator,
            entries: std.ArrayListUnmanaged(DeferredDirMtime).empty,
        };
    }

    pub fn deinit(*_) {
        for (e in _.entries.items) {
            unsafe { _.allocator.free(e.path); }
        }
        _.entries.deinit(_.allocator);
    }

    pub fn push(*_, path: []const u8, mtime: u64): !void {
        const p = unsafe { _.allocator.dupe(u8, path) }?;
        errdefer { unsafe { _.allocator.free(p); } }
        _.entries.append(_.allocator, DeferredDirMtime { path: p, mtime: mtime })?;
    }

    pub fn len(): usize {
        return _.entries.items.len;
    }

    /// Pops the deepest/most-recently-added directory mtime entry.
    pub fn pop(*_): DeferredDirMtime? {
        if (_.entries.items.len == 0) return null;
        return _.entries.pop();
    }
};

/// Tracks previously unpacked paths to detect duplicate or conflicting archive entries.
pub const UnpackTracker = struct {
    allocator: std.mem.Allocator,
    paths: std.ArrayListUnmanaged([]u8),
    duplicates: usize,
    dirs_created: usize,
    files_written: usize,
    links_created: usize,

    pub static fn init(allocator: std.mem.Allocator): UnpackTracker {
        return UnpackTracker {
            allocator: allocator,
            paths: std.ArrayListUnmanaged([]u8).empty,
            duplicates: 0,
            dirs_created: 0,
            files_written: 0,
            links_created: 0,
        };
    }

    pub fn deinit(*_) {
        for (p in _.paths.items) {
            unsafe { _.allocator.free(p); }
        }
        _.paths.deinit(_.allocator);
    }

    pub fn hasSeen(clean_path: []const u8): bool {
        for (p in _.paths.items) {
            if (std.mem.eql(u8, p, clean_path)) return true;
        }
        return false;
    }

    pub fn recordPath(*_, clean_path: []const u8): !bool {
        if (_.hasSeen(clean_path)) {
            _.duplicates += 1;
            return false;
        }
        const dup = unsafe { _.allocator.dupe(u8, clean_path) }?;
        errdefer { unsafe { _.allocator.free(dup); } }
        _.paths.append(_.allocator, dup)?;
        return true;
    }
};

/// Joins `dest_root` and a validated relative `clean_path` into a full extraction path.
pub fn joinDestPath(
    allocator: std.mem.Allocator,
    dest_root: []const u8,
    clean_path: []const u8,
): ![]u8 {
    const trimmed_root = std.mem.trimEnd(u8, dest_root, "/");
    if (trimmed_root.len == 0) {
        return unsafe { allocator.dupe(u8, clean_path) };
    }
    if (clean_path.len == 0) {
        return unsafe { allocator.dupe(u8, trimmed_root) };
    }
    let out = unsafe { allocator.alloc(u8, trimmed_root.len + 1 + clean_path.len) }?;
    @memcpy(out[0..trimmed_root.len], trimmed_root);
    out[trimmed_root.len] = '/';
    @memcpy(out[trimmed_root.len + 1 ..], clean_path);
    return out;
}

/// Validates every entry in `archive` for path safety, checksum integrity, and link targets
/// without writing any files to disk (dry-run preflight check).
pub fn preflightUnpack(
    allocator: std.mem.Allocator,
    archive: *const Archive,
    allow_external_symlinks: bool,
): !UnpackTracker {
    let tracker = UnpackTracker.init(allocator);
    errdefer tracker.deinit();

    let it = archive.entries();
    defer it.deinit();

    while (entry_opt := it.next()?) {
        let entry = entry_opt;
        defer entry.deinit();

        const clean = sanitizeArchivePath(allocator, entry.path())?;
        defer { unsafe { allocator.free(clean); } }
        if (clean.len == 0) continue;

        * = tracker.recordPath(clean)?;
        const et = entry.entryType();
        if (et.isDir()) {
            tracker.dirs_created += 1;
        } else if (et.isFile() or et.isContiguous()) {
            tracker.files_written += 1;
        } else if (et.isSymlink() or et.isHardLink()) {
            const target = entry.linkName() orelse return error.InvalidHeader;
            validateLinkTarget(clean, target, allow_external_symlinks)?;
            tracker.links_created += 1;
        }
    }

    return tracker;
}
