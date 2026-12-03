// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/sync_backing.rs | Synced: 2026-12-03
// Direct backing file I/O for FileSystemSyncAccessHandle:
//   - Random offset read/write, truncate, flush, getSize
//   - Enforces read-only vs read-write mode at the backing layer

import std from "std";
import { OpfsError } from "./types.cp";

const SEEK_SET: i32 = 0;
const SEEK_END: i32 = 2;

fn copyPathZ(path: []const u8, buf: []u8): ([*:0]const u8)! {
    if (path.len == 0 || path.len >= buf.len) {
        return OpfsError.IoError;
    }
    @memcpy(buf[0..path.len], path);
    buf[path.len] = 0;
    return buf[0..path.len :0].ptr;
}

pub struct SyncBacking {
    pub entry_id: u64 = 0,
    pub backing_id: u64 = 0,
    pub writable: bool = true,
    pub dirty: bool = false,
    fd: i32 = -1,
    closed: bool = false,

    pub static fn open(
        backing_path: []const u8,
        entry_id: u64,
        backing_id: u64,
        writable: bool,
    ): SyncBacking! {
        let path_buf: [4096]u8 = undefined;
        const path_z = copyPathZ(backing_path, &path_buf)?;

        let z_flags = std.c.O{
            .CLOEXEC = true,
        };
        z_flags.ACCMODE = if (writable) .RDWR else .RDONLY;

        let fd: i32 = -1;
        while (true) {
            fd = std.c.open(path_z, z_flags, @as(std.c.mode_t, 0));
            if (fd >= 0) break;
            const err_code = std.c._errno().*;
            if (err_code == @intFromEnum(std.c.E.INTR)) continue;
            if (err_code == @intFromEnum(std.c.E.NOENT)) return OpfsError.NotFoundError;
            return OpfsError.IoError;
        }

        return SyncBacking {
            entry_id: entry_id,
            backing_id: backing_id,
            writable: writable,
            dirty: false,
            fd: fd,
            closed: false,
        };
    }

    pub fn getSize(): u64! {
        if (_.closed) return OpfsError.InvalidStateError;
        const end_pos = std.c.lseek(_.fd, 0, SEEK_END);
        if (end_pos < 0) return OpfsError.IoError;
        return @intCast(end_pos);
    }

    pub fn read(*_, buf: []u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        const file_size = _.getSize()?;
        if (offset >= file_size || buf.len == 0) return 0;
        const seek_rc = std.c.lseek(_.fd, @intCast(offset), SEEK_SET);
        if (seek_rc < 0) return OpfsError.IoError;
        while (true) {
            const rc = std.c.read(_.fd, buf.ptr, buf.len);
            if (rc >= 0) return @intCast(rc);
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }
    }

    pub fn write(*_, data: []const u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (!_.writable) return OpfsError.NoModificationAllowedError;
        const seek_rc = std.c.lseek(_.fd, @intCast(offset), SEEK_SET);
        if (seek_rc < 0) return OpfsError.IoError;
        if (data.len > 0) {
            let written: usize = 0;
            while (written < data.len) {
                const rc = std.c.write(_.fd, data[written..data.len].ptr, data.len - written);
                if (rc > 0) {
                    written += @as(usize, @intCast(rc));
                    continue;
                }
                if (rc < 0 && std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
                return OpfsError.IoError;
            }
            _.dirty = true;
        }
        return data.len;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (!_.writable) return OpfsError.NoModificationAllowedError;
        while (true) {
            const rc = std.c.ftruncate(_.fd, @intCast(new_size));
            if (rc == 0) break;
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }
        _.dirty = true;
    }

    pub fn flush(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        while (true) {
            const rc = std.c.fsync(_.fd);
            if (rc == 0) return;
            if (std.c._errno().* == @intFromEnum(std.c.E.INTR)) continue;
            return OpfsError.IoError;
        }
    }

    pub fn close(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        if (_.fd >= 0) {
            * = std.c.close(_.fd);
            _.fd = -1;
        }
    }
}
