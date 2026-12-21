// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/staging.rs | Synced: 2026-12-03
// Tracked staging temporary files (.staging/<uuid>.tmp) and crash recovery (recoverOrigin):
//   - Cleans orphan staging files and stray .tmp files on origin startup
//   - Verifies catalog.meta entries against on-disk backing blobs
//   - Removes orphan backing blobs, repairs missing entries, syncs file sizes, and recalculates quota

import std from "std";
import { OwnedBytes, ManagedVec } from "cap:col";
import { exists, isDirectory, remove, rmdir, rename } from "cap:fs";
import { OpfsError, EntryKind, RecoveryReport } from "./types.cp";
import { Catalog, ROOT_ENTRY_ID, formatBackingPath, parseBackingFileName } from "./catalog.cp";

const SEEK_SET: i32 = 0;
const SEEK_END: i32 = 2;

fn joinPath2(alloc: std.mem.Allocator, a: []const u8, b: []const u8): []u8! {
    let out = OwnedBytes.init(alloc);
    out.reserve(a.len + 1 + b.len) catch return OpfsError.OutOfMemory;
    out.appendSlice(a) catch return OpfsError.OutOfMemory;
    out.appendByte('/') catch return OpfsError.OutOfMemory;
    out.appendSlice(b) catch return OpfsError.OutOfMemory;
    return out.toOwnedSlice() catch return OpfsError.OutOfMemory;
}

fn copyPathZ(path: []const u8, buf: []u8): ([*:0]const u8)! {
    if (path.len == 0 || path.len >= buf.len) {
        return OpfsError.IoError;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return buf[0..path.len :0].ptr;
}

fn writeAllFd(fd: i32, data: []const u8): void! {
    let written: usize = 0;
    while (written < data.len) {
        const rc = std.c.write(fd, data[written..data.len].ptr, data.len - written);
        if (rc > 0) {
            written += @as(usize, @intCast(rc));
            continue;
        }
        if (rc < 0 && std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
        return OpfsError.IoError;
    }
}

fn fileSizeU64(path: []const u8): (u64?)! {
    let path_buf: [4096]u8 = undefined;
    const path_z = copyPathZ(path, &path_buf)?;

    let z_flags = std.c.O{
        .CLOEXEC = true,
    };
    z_flags.ACCMODE = .RDONLY;

    let fd: i32 = -1;
    while (true) {
        fd = std.c.open(path_z, z_flags, @as(std.c.mode_t, 0));
        if (fd >= 0) break;
        const err_code = std.c._errno().*;
        if (err_code == @intFromEnum(std.c.E.INTR)) continue;
        if (err_code == @intFromEnum(std.c.E.NOENT)) return null;
        return OpfsError.IoError;
    }
    defer * = std.c.close(fd);

    const end_pos = std.c.lseek(fd, 0, SEEK_END);
    if (end_pos < 0) return OpfsError.IoError;
    return @intCast(end_pos);
}

fn removeTree(alloc: std.mem.Allocator, dir_path: []const u8): void! {
    let dir_buf: [4096]u8 = undefined;
    const dir_z = copyPathZ(dir_path, &dir_buf)?;
    const dir = std.c.opendir(dir_z);
    if (dir != null) {
        defer * = std.c.closedir(dir.?);
        while (entry := std.c.readdir(dir.?)) {
            let name_len: usize = 0;
            while (name_len < 256 && entry.name[name_len] != 0) {
                name_len += 1;
            }
            if (name_len == 0) continue;
            const name = entry.name[0..name_len];
            if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

            const child_path = joinPath2(alloc, dir_path, name)?;
            defer {
                unsafe {
                    alloc.free(child_path);
                }
            }

            let is_dir = entry.type == 4;
            if (entry.type == 0) {
                is_dir = isDirectory(child_path);
            }
            if (is_dir) {
                removeTree(alloc, child_path)?;
            } else {
                if (exists(child_path)) remove(child_path);
            }
        }
    }
    if (exists(dir_path)) rmdir(dir_path);
}

fn formatUuidTmpName(alloc: std.mem.Allocator, seq: u64, salt: u64): []u8! {
    const hex_chars = "0123456789abcdef";
    // Mix seq & salt into two 64-bit halves to form a 36-char UUID-style name + ".tmp" (40 bytes).
    let hi: u64 = (seq ^ 0x9e3779b97f4a7c15) *% 0xbf58476d1ce4e5b9;
    hi ^= (hi >> 30);
    let lo: u64 = (salt ^ (seq *% 0x94d049bb133111eb)) *% 0x94d049bb133111eb;
    lo ^= (lo >> 27);

    // Format: 8-4-4-4-12.tmp = 40 bytes
    let out = unsafe { alloc.alloc(u8, 40) } catch return OpfsError.OutOfMemory;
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

fn copyFileInto(src_path: []const u8, dst_fd: i32): u64! {
    let path_buf: [4096]u8 = undefined;
    const src_z = copyPathZ(src_path, &path_buf)?;

    let z_flags = std.c.O{
        .CLOEXEC = true,
    };
    z_flags.ACCMODE = .RDONLY;

    let src_fd: i32 = -1;
    while (true) {
        src_fd = std.c.open(src_z, z_flags, @as(std.c.mode_t, 0));
        if (src_fd >= 0) break;
        const err_code = std.c._errno().*;
        if (err_code == @intFromEnum(std.c.E.INTR)) continue;
        if (err_code == @intFromEnum(std.c.E.NOENT)) return 0;
        return OpfsError.IoError;
    }
    defer * = std.c.close(src_fd);

    let buf: [8192]u8 = undefined;
    let total: u64 = 0;
    while (true) {
        const rc = std.c.read(src_fd, &buf, buf.len);
        if (rc == 0) break;
        if (rc < 0) {
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }
        const n: usize = @intCast(rc);
        writeAllFd(dst_fd, buf[0..n])?;
        total += @as(u64, @intCast(n));
    }
    return total;
}

/// Tracked writable staging file stored under `<origin_root>/.staging/<uuid>.tmp`.
pub struct StagingFile {
    pub path: []u8,
    pub fd: i32 = -1,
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
        defer {
            unsafe {
                alloc.free(fname);
            }
        }
        const path = joinPath2(alloc, staging_root, fname)?;
        errdefer {
            unsafe {
                alloc.free(path);
            }
        }

        let path_buf: [4096]u8 = undefined;
        const path_z = copyPathZ(path, &path_buf)?;

        let z_flags = std.c.O{
            .CREAT = true,
            .TRUNC = true,
            .CLOEXEC = true,
        };
        z_flags.ACCMODE = .RDWR;

        let fd: i32 = -1;
        while (true) {
            fd = std.c.open(path_z, z_flags, @as(std.c.mode_t, 0o644));
            if (fd >= 0) break;
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }
        errdefer {
            * = std.c.close(fd);
            if (exists(path)) remove(path);
        }

        let initial_size: u64 = 0;
        if (src := source_backing_path) {
            initial_size = copyFileInto(src, fd)?;
            const seek_rc = std.c.lseek(fd, 0, SEEK_SET);
            if (seek_rc < 0) return OpfsError.IoError;
        }

        return StagingFile {
            path: path,
            fd: fd,
            size: initial_size,
            active: true,
        };
    }

    pub fn writeAt(*_, offset: u64, data: []const u8): u64! {
        if (!_.active) return OpfsError.InvalidStateError;
        const seek_rc = std.c.lseek(_.fd, @intCast(offset), SEEK_SET);
        if (seek_rc < 0) return OpfsError.IoError;
        if (data.len > 0) {
            writeAllFd(_.fd, data)?;
        }
        const end_pos = offset + @as(u64, @intCast(data.len));
        if (end_pos > _.size) _.size = end_pos;
        return _.size;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (!_.active) return OpfsError.InvalidStateError;
        while (true) {
            const rc = std.c.ftruncate(_.fd, @intCast(new_size));
            if (rc == 0) break;
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }
        _.size = new_size;
    }

    /// Flush staging bytes to disk, close handle, and atomically rename to `dest_backing_path`.
    pub fn promote(*_, alloc: std.mem.Allocator, dest_backing_path: []const u8): void! {
        if (!_.active) return OpfsError.InvalidStateError;
        _.active = false;
        defer {
            unsafe {
                alloc.free(_.path);
            }
        }

        let sync_ok = true;
        while (true) {
            const rc = std.c.fsync(_.fd);
            if (rc == 0) break;
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            sync_ok = false;
            break;
        }
        * = std.c.close(_.fd);
        _.fd = -1;
        if (!sync_ok) {
            if (exists(_.path)) remove(_.path);
            return OpfsError.IoError;
        }

        rename(_.path, dest_backing_path);
    }

    /// Close and delete staging file without touching any committed backing file.
    pub fn discard(*_, alloc: std.mem.Allocator) {
        if (!_.active) return;
        _.active = false;
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
        if (exists(_.path)) remove(_.path);
        unsafe {
            alloc.free(_.path);
        }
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
        let dir_buf: [4096]u8 = undefined;
        const dir_z = copyPathZ(staging_root, &dir_buf)?;
        const maybe_dir = std.c.opendir(dir_z);
        if (maybe_dir != null) {
            defer * = std.c.closedir(maybe_dir.?);
            while (entry := std.c.readdir(maybe_dir.?)) {
                let name_len: usize = 0;
                while (name_len < 256 && entry.name[name_len] != 0) {
                    name_len += 1;
                }
                if (name_len == 0) continue;
                const name = entry.name[0..name_len];
                if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

                const child_path = joinPath2(alloc, staging_root, name)?;
                defer {
                    unsafe {
                        alloc.free(child_path);
                    }
                }

                let is_dir = entry.type == 4;
                if (entry.type == 0) {
                    is_dir = isDirectory(child_path);
                }
                if (is_dir) {
                    removeTree(alloc, child_path)?;
                } else {
                    if (exists(child_path)) remove(child_path);
                }
                report.cleaned_staging_files += 1;
            }
        }
    }

    // 2. Clean stray `.tmp` files in `origin_root` (e.g. `.catalog.tmp` left by an interrupted save).
    {
        let dir_buf: [4096]u8 = undefined;
        const dir_z = copyPathZ(origin_root, &dir_buf)?;
        const maybe_dir = std.c.opendir(dir_z);
        if (maybe_dir != null) {
            defer * = std.c.closedir(maybe_dir.?);
            while (entry := std.c.readdir(maybe_dir.?)) {
                let name_len: usize = 0;
                while (name_len < 256 && entry.name[name_len] != 0) {
                    name_len += 1;
                }
                if (name_len == 0) continue;
                const name = entry.name[0..name_len];
                if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

                if (std.mem.endsWith(u8, name, ".tmp")) {
                    const child_path = joinPath2(alloc, origin_root, name)?;
                    defer {
                        unsafe {
                            alloc.free(child_path);
                        }
                    }

                    let is_file = entry.type == 8;
                    if (entry.type == 0) {
                        is_file = !isDirectory(child_path);
                    }
                    if (is_file) {
                        if (exists(child_path)) remove(child_path);
                        report.cleaned_staging_files += 1;
                    }
                }
            }
        }
    }

    // 3. Reconcile catalog file entries with on-disk backing blobs.
    {
        let missing_ids = ManagedVec<u64>.init(alloc);
        defer missing_ids.deinit();

        let i: usize = 0;
        while (i < catalog.entries.items.len) : (i += 1) {
            let e = &catalog.entries.items[i];
            if (e.id == ROOT_ENTRY_ID || e.kind != EntryKind.File) continue;
            if (!e.has_backing) {
                missing_ids.push(e.id) catch return OpfsError.OutOfMemory;
                continue;
            }
            const blob_path = formatBackingPath(alloc, blobs_root, e.backing_id)?;
            defer {
                unsafe {
                    alloc.free(blob_path);
                }
            }

            const maybe_size = fileSizeU64(blob_path)?;
            if (maybe_size == null) {
                missing_ids.push(e.id) catch return OpfsError.OutOfMemory;
                continue;
            }
            const disk_size = maybe_size.?;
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
        let dir_buf: [4096]u8 = undefined;
        const dir_z = copyPathZ(blobs_root, &dir_buf)?;
        const maybe_dir = std.c.opendir(dir_z);
        if (maybe_dir != null) {
            defer * = std.c.closedir(maybe_dir.?);
            while (entry := std.c.readdir(maybe_dir.?)) {
                let name_len: usize = 0;
                while (name_len < 256 && entry.name[name_len] != 0) {
                    name_len += 1;
                }
                if (name_len == 0) continue;
                const name = entry.name[0..name_len];
                if (std.mem.eql(u8, name, ".") || std.mem.eql(u8, name, "..")) continue;

                const child_path = joinPath2(alloc, blobs_root, name)?;
                defer {
                    unsafe {
                        alloc.free(child_path);
                    }
                }

                let is_dir = entry.type == 4;
                if (entry.type == 0) {
                    is_dir = isDirectory(child_path);
                }
                if (is_dir) {
                    removeTree(alloc, child_path)?;
                    report.cleaned_orphan_blobs += 1;
                    continue;
                }

                if (std.mem.endsWith(u8, name, ".tmp")) {
                    if (exists(child_path)) remove(child_path);
                    report.cleaned_staging_files += 1;
                    continue;
                }

                const parsed = parseBackingFileName(name);
                if (parsed == null || !catalog.hasBackingId(parsed.?)) {
                    if (exists(child_path)) remove(child_path);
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
