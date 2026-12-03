// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/staging.rs | Synced: 2026-12-03
// Tracked staging temporary files (.staging/<uuid>.tmp) and crash recovery (recoverOrigin):
//   - Cleans orphan staging files and stray .tmp files on origin startup
//   - Verifies catalog.meta entries against on-disk backing blobs
//   - Removes orphan backing blobs, repairs missing entries, syncs file sizes, and recalculates quota

import std from "std";
import { OpfsError, EntryKind, RecoveryReport } from "./types.cp";
import { Catalog, ROOT_ENTRY_ID, formatBackingPath, parseBackingFileName } from "./catalog.cp";

fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): []u8! {
    let out = alloc.alloc(u8, a.len + 1 + b.len) catch return OpfsError.OutOfMemory;
    std.mem.copyForwards(u8, out[0..a.len], a);
    out[a.len] = '/';
    std.mem.copyForwards(u8, out[a.len + 1 ..], b);
    return out;
}

fn formatUuidTmpName(alloc: std.mem.Allocator, seq: u64, salt: u64): []u8! {
    const hex_chars = "0123456789abcdef";
    // Mix seq & salt into two 64-bit halves to form a 36-char UUID-style name + ".tmp" (40 bytes).
    let hi: u64 = (seq ^ 0x9e3779b97f4a7c15) *% 0xbf58476d1ce4e5b9;
    hi ^= (hi >> 30);
    let lo: u64 = (salt ^ (seq *% 0x94d049bb133111eb)) *% 0x94d049bb133111eb;
    lo ^= (lo >> 27);

    // Format: 8-4-4-4-12.tmp = 40 bytes
    let out = alloc.alloc(u8, 40) catch return OpfsError.OutOfMemory;
    let hex32: [32]u8 = undefined;
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        const shift: u6 = @intCast((15 - i) * 4);
        const idx_hi: usize = @intCast((hi >> shift) & 0xF);
        const idx_lo: usize = @intCast((lo >> shift) & 0xF);
        hex32[i] = hex_chars[idx_hi];
        hex32[16 + i] = hex_chars[idx_lo];
    }

    std.mem.copyForwards(u8, out[0..8], hex32[0..8]);
    out[8] = '-';
    std.mem.copyForwards(u8, out[9..13], hex32[8..12]);
    out[13] = '-';
    std.mem.copyForwards(u8, out[14..18], hex32[12..16]);
    out[18] = '-';
    std.mem.copyForwards(u8, out[19..23], hex32[16..20]);
    out[23] = '-';
    std.mem.copyForwards(u8, out[24..36], hex32[20..32]);
    std.mem.copyForwards(u8, out[36..40], ".tmp");
    return out;
}

fn copyFileInto(src_path: []const u8, dst_file: *std.fs.File): u64! {
    let src = std.fs.openFileAbsolute(src_path, .{}) catch |e| {
        if (e == error.FileNotFound) return 0;
        return OpfsError.IoError;
    };
    defer src.close();

    let buf: [8192]u8 = undefined;
    let total: u64 = 0;
    while (true) {
        const n = src.read(buf[0..]) catch return OpfsError.IoError;
        if (n == 0) break;
        dst_file.writeAll(buf[0..n]) catch return OpfsError.IoError;
        total += @as(u64, @intCast(n));
    }
    return total;
}

/// Tracked writable staging file stored under `<origin_root>/.staging/<uuid>.tmp`.
pub struct StagingFile {
    pub path: []u8,
    pub file: std.fs.File,
    pub size: u64 = 0,
    pub active: bool = true,

    pub static fn create(
        alloc: std.mem.Allocator,
        staging_root: []const u8,
        seq: u64,
        salt: u64,
        source_backing_path: ([]const u8)?,
    ): StagingFile! {
        const fname = formatUuidTmpName(alloc, seq, salt)?;
        defer alloc.free(fname);
        const path = joinPath2(alloc, staging_root, fname)?;
        errdefer alloc.free(path);

        let file = std.fs.createFileAbsolute(path, .{ .read = true, .truncate = true }) catch return OpfsError.IoError;
        errdefer {
            file.close();
            std.fs.deleteFileAbsolute(path) catch {};
        }

        let initial_size: u64 = 0;
        if (src := source_backing_path) {
            initial_size = copyFileInto(src, &file)?;
            file.seekTo(0) catch return OpfsError.IoError;
        }

        return StagingFile {
            path: path,
            file: file,
            size: initial_size,
            active: true,
        };
    }

    pub fn writeAt(*_, offset: u64, data: []const u8): u64! {
        if (!_.active) return OpfsError.InvalidStateError;
        _.file.seekTo(offset) catch return OpfsError.IoError;
        if (data.len > 0) {
            _.file.writeAll(data) catch return OpfsError.IoError;
        }
        const end_pos = offset + @as(u64, @intCast(data.len));
        if (end_pos > _.size) _.size = end_pos;
        return _.size;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (!_.active) return OpfsError.InvalidStateError;
        _.file.setEndPos(new_size) catch return OpfsError.IoError;
        _.size = new_size;
    }

    /// Flush staging bytes to disk, close handle, and atomically rename to `dest_backing_path`.
    pub fn promote(*_, alloc: std.mem.Allocator, dest_backing_path: []const u8): void! {
        if (!_.active) return OpfsError.InvalidStateError;
        _.active = false;
        defer alloc.free(_.path);

        _.file.sync() catch {
            _.file.close();
            std.fs.deleteFileAbsolute(_.path) catch {};
            return OpfsError.IoError;
        };
        _.file.close();

        std.fs.renameAbsolute(_.path, dest_backing_path) catch {
            std.fs.deleteFileAbsolute(_.path) catch {};
            return OpfsError.IoError;
        };
    }

    /// Close and delete staging file without touching any committed backing file.
    pub fn discard(*_, alloc: std.mem.Allocator) {
        if (!_.active) return;
        _.active = false;
        _.file.close();
        std.fs.deleteFileAbsolute(_.path) catch {};
        alloc.free(_.path);
    }
}

/// Scan `<origin_root>/.staging`, `<origin_root>/*.tmp`, and `<origin_root>/blobs` to:
///   1. Remove all orphan staging files and stray `.tmp` files;
///   2. Repair catalog entries whose backing files are missing and reconcile on-disk file sizes;
///   3. Delete orphan backing blobs not referenced by any catalog entry;
///   4. Recalculate exact quota usage and atomically persist catalog.meta if modified.
pub fn recoverOrigin(
    alloc: std.mem.Allocator,
    origin_root: []const u8,
    blobs_root: []const u8,
    staging_root: []const u8,
    catalog: *Catalog,
): RecoveryReport! {
    let report = RecoveryReport {};
    let catalog_dirty = false;

    // 1. Clean all orphan files/subdirectories inside `.staging/`.
    {
        let maybe_dir = std.fs.openDirAbsolute(staging_root, .{ .iterate = true }) catch null;
        if (dir_val := maybe_dir) {
            let dir = dir_val;
            defer dir.close();
            let it = dir.iterate();
            while (true) {
                const maybe_entry = it.next() catch return OpfsError.IoError;
                if (maybe_entry == null) break;
                const entry = maybe_entry.?;
                const child_path = joinPath2(alloc, staging_root, entry.name)?;
                defer alloc.free(child_path);
                if (entry.kind == .directory) {
                    std.fs.deleteTreeAbsolute(child_path) catch return OpfsError.IoError;
                } else {
                    std.fs.deleteFileAbsolute(child_path) catch return OpfsError.IoError;
                }
                report.cleaned_staging_files += 1;
            }
        }
    }

    // 2. Clean stray `.tmp` files in `origin_root` (e.g. `.catalog.tmp` left by an interrupted save).
    {
        let maybe_dir = std.fs.openDirAbsolute(origin_root, .{ .iterate = true }) catch null;
        if (dir_val := maybe_dir) {
            let dir = dir_val;
            defer dir.close();
            let it = dir.iterate();
            while (true) {
                const maybe_entry = it.next() catch return OpfsError.IoError;
                if (maybe_entry == null) break;
                const entry = maybe_entry.?;
                if (entry.kind == .file && std.mem.endsWith(u8, entry.name, ".tmp")) {
                    const child_path = joinPath2(alloc, origin_root, entry.name)?;
                    defer alloc.free(child_path);
                    std.fs.deleteFileAbsolute(child_path) catch return OpfsError.IoError;
                    report.cleaned_staging_files += 1;
                }
            }
        }
    }

    // 3. Reconcile catalog file entries with on-disk backing blobs.
    {
        let missing_ids: std.ArrayList(u64) = .empty;
        defer missing_ids.deinit(alloc);

        let i: usize = 0;
        while (i < catalog.entries.items.len) : (i += 1) {
            let e = &catalog.entries.items[i];
            if (e.id == ROOT_ENTRY_ID || e.kind != EntryKind.File) continue;
            if (!e.has_backing) {
                missing_ids.append(alloc, e.id) catch return OpfsError.OutOfMemory;
                continue;
            }
            const blob_path = formatBackingPath(alloc, blobs_root, e.backing_id)?;
            defer alloc.free(blob_path);

            const st = std.fs.cwd().statFile(blob_path) catch |e_stat| {
                if (e_stat == error.FileNotFound) {
                    missing_ids.append(alloc, e.id) catch return OpfsError.OutOfMemory;
                    continue;
                }
                return OpfsError.IoError;
            };
            const disk_size: u64 = @intCast(st.size);
            if (disk_size != e.size) {
                e.size = disk_size;
                catalog_dirty = true;
            }
        }

        let m: usize = 0;
        while (m < missing_ids.items.len) : (m += 1) {
            if (catalog.removeEntryById(missing_ids.items[m])) {
                report.repaired_missing_entries += 1;
                catalog_dirty = true;
            }
        }
    }

    // 4. Clean orphan backing blobs (and stray .tmp files) inside `blobs/`.
    {
        let maybe_dir = std.fs.openDirAbsolute(blobs_root, .{ .iterate = true }) catch null;
        if (dir_val := maybe_dir) {
            let dir = dir_val;
            defer dir.close();
            let it = dir.iterate();
            while (true) {
                const maybe_entry = it.next() catch return OpfsError.IoError;
                if (maybe_entry == null) break;
                const entry = maybe_entry.?;
                const child_path = joinPath2(alloc, blobs_root, entry.name)?;
                defer alloc.free(child_path);

                if (entry.kind == .directory) {
                    std.fs.deleteTreeAbsolute(child_path) catch return OpfsError.IoError;
                    report.cleaned_orphan_blobs += 1;
                    continue;
                }

                if (std.mem.endsWith(u8, entry.name, ".tmp")) {
                    std.fs.deleteFileAbsolute(child_path) catch return OpfsError.IoError;
                    report.cleaned_staging_files += 1;
                    continue;
                }

                const parsed = parseBackingFileName(entry.name);
                if (parsed == null || !catalog.hasBackingId(parsed.?)) {
                    std.fs.deleteFileAbsolute(child_path) catch return OpfsError.IoError;
                    report.cleaned_orphan_blobs += 1;
                }
            }
        }
    }

    // 5. Recalculate exact quota usage and persist catalog if any repair/reconciliation occurred.
    const prev_used = catalog.used_bytes;
    const recalculated = catalog.recomputeUsage();
    report.recalculated_bytes = recalculated;
    if (catalog_dirty || recalculated != prev_used) {
        catalog.saveAtomic(origin_root)?;
    }

    return report;
}
