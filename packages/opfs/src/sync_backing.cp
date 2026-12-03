// Source: Absorbed from /data/dev/capsurf/_ref/moli/moli-opfs/src/sync_backing.rs | Synced: 2026-12-03
// Direct backing file I/O for FileSystemSyncAccessHandle:
//   - Random offset read/write, truncate, flush, getSize
//   - Enforces read-only vs read-write mode at the backing layer

import std from "std";
import { OpfsError } from "./types.cp";

pub struct SyncBacking {
    pub entry_id: u64 = 0,
    pub backing_id: u64 = 0,
    pub writable: bool = true,
    pub dirty: bool = false,
    file: std.fs.File,
    closed: bool = false,

    pub static fn open(
        backing_path: []const u8,
        entry_id: u64,
        backing_id: u64,
        writable: bool,
    ): SyncBacking! {
        const open_mode: std.fs.File.OpenMode = if (writable) .read_write else .read_only;
        const file = std.fs.openFileAbsolute(backing_path, .{ .mode = open_mode }) catch |e| {
            if (e == error.FileNotFound) return OpfsError.NotFoundError;
            return OpfsError.IoError;
        };
        return SyncBacking {
            entry_id: entry_id,
            backing_id: backing_id,
            writable: writable,
            dirty: false,
            file: file,
            closed: false,
        };
    }

    pub fn getSize(): u64! {
        if (_.closed) return OpfsError.InvalidStateError;
        const st = _.file.stat() catch return OpfsError.IoError;
        return @intCast(st.size);
    }

    pub fn read(*_, buf: []u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        const file_size = _.getSize()?;
        if (offset >= file_size || buf.len == 0) return 0;
        _.file.seekTo(offset) catch return OpfsError.IoError;
        return _.file.read(buf) catch return OpfsError.IoError;
    }

    pub fn write(*_, data: []const u8, offset: u64): usize! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (!_.writable) return OpfsError.NoModificationAllowedError;
        _.file.seekTo(offset) catch return OpfsError.IoError;
        if (data.len > 0) {
            _.file.writeAll(data) catch return OpfsError.IoError;
            _.dirty = true;
        }
        return data.len;
    }

    pub fn truncate(*_, new_size: u64): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        if (!_.writable) return OpfsError.NoModificationAllowedError;
        _.file.setEndPos(new_size) catch return OpfsError.IoError;
        _.dirty = true;
    }

    pub fn flush(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.file.sync() catch return OpfsError.IoError;
    }

    pub fn close(*_): void! {
        if (_.closed) return OpfsError.InvalidStateError;
        _.closed = true;
        _.file.close();
    }
}
