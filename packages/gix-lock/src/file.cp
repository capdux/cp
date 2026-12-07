// packages/gix-lock/src/file.cp — Writable lock File and closed Marker handles

const std = @import("std");
import { SharedPermissions } from "gix-fs";
import { Fail, LockError, ResolveResourceFn, acquireRaw, cleanupLockPath } from "./acquire.cp";
import { persistLockFile } from "./commit.cp";

pub enum SeekFrom { Start, Current, End }

/// Locks a resource without keeping a file descriptor open.
/// Cannot be committed unless created via `File.close()`.
pub struct Marker {
    alloc: std.mem.Allocator;
    lock_path_buf: []u8;
    resource_path_buf: []u8;
    boundary_dir: ([]u8)?;
    created_from_file: bool;
    active: bool;

    pub static fn acquireToHoldResource(
        alloc: std.mem.Allocator,
        at_path: string,
        mode: Fail,
        boundary_directory: ([]const u8)?,
        shared_perms: SharedPermissions,
    ): Marker ! LockError {
        const raw = acquireRaw(alloc, at_path, mode, boundary_directory, shared_perms, null, false)?;
        return Marker {
            alloc: alloc,
            lock_path_buf: raw.lock_path,
            resource_path_buf: raw.resource_path,
            boundary_dir: raw.boundary_dir,
            created_from_file: false,
            active: true,
        };
    }

    pub fn lockPath(): string { return _.lock_path_buf; }
    pub fn resourcePath(): string { return _.resource_path_buf; }
    pub fn isActive(): bool { return _.active; }
    pub fn isCreatedFromFile(): bool { return _.created_from_file; }

    pub fn commit(*_): ([]u8) ! LockError {
        if (!_.active) return LockError.AlreadyFinalized;
        if (!_.created_from_file) return LockError.NotCreatedFromFile;
        const cerr = persistLockFile(_.lock_path_buf, _.resource_path_buf);
        if (!cerr.isOk()) return cerr.toLockError();
        _.active = false;
        const out = _.alloc.dupe(u8, _.resource_path_buf) catch return LockError.OutOfMemory;
        _.freeOwnedPaths();
        return out;
    }

    pub fn rollback(*_) {
        if (_.active) {
            cleanupLockPath(_.alloc, _.lock_path_buf, _.boundary_dir);
            _.active = false;
        }
        _.freeOwnedPaths();
    }

    pub fn deinit(*_) { _.rollback(); }

    fn freeOwnedPaths(*_) {
        if (_.lock_path_buf.len > 0) {
            _.alloc.free(_.lock_path_buf);
            _.lock_path_buf = _.lock_path_buf[0..0];
        }
        if (_.resource_path_buf.len > 0) {
            _.alloc.free(_.resource_path_buf);
            _.resource_path_buf = _.resource_path_buf[0..0];
        }
        if (b := _.boundary_dir) {
            _.alloc.free(b);
            _.boundary_dir = null;
        }
    }
}

/// Locks a resource to eventually be overwritten atomically with written content.
pub struct File {
    alloc: std.mem.Allocator;
    fd: std.posix.fd_t;
    lock_path_buf: []u8;
    resource_path_buf: []u8;
    boundary_dir: ([]u8)?;
    active: bool;

    pub static fn acquire(
        alloc: std.mem.Allocator,
        at_path: string,
        mode: Fail,
        boundary_directory: ([]const u8)?,
        shared_perms: SharedPermissions,
        resolve_resource: ResolveResourceFn?,
    ): File ! LockError {
        const raw = acquireRaw(alloc, at_path, mode, boundary_directory, shared_perms, resolve_resource, true)?;
        return File {
            alloc: alloc,
            fd: raw.fd,
            lock_path_buf: raw.lock_path,
            resource_path_buf: raw.resource_path,
            boundary_dir: raw.boundary_dir,
            active: true,
        };
    }

    pub static fn acquireToUpdateResource(
        alloc: std.mem.Allocator,
        at_path: string,
        mode: Fail,
        boundary_directory: ([]const u8)?,
        shared_perms: SharedPermissions,
    ): File ! LockError {
        return File.acquire(alloc, at_path, mode, boundary_directory, shared_perms, null);
    }

    pub fn lockPath(): string { return _.lock_path_buf; }
    pub fn resourcePath(): string { return _.resource_path_buf; }
    pub fn isActive(): bool { return _.active; }

    pub fn write(*_, buf: []const u8): usize ! LockError {
        if (!_.active or _.fd < 0) return LockError.AlreadyFinalized;
        return std.posix.write(_.fd, buf) catch LockError.IoError;
    }

    pub fn writeAll(*_, buf: []const u8): !LockError {
        let offset: usize = 0;
        while (offset < buf.len) {
            const n = _.write(buf[offset..])?;
            if (n == 0) return LockError.IoError;
            offset += n;
        }
    }

    pub fn read(*_, buf: []u8): usize ! LockError {
        if (!_.active or _.fd < 0) return LockError.AlreadyFinalized;
        return std.posix.read(_.fd, buf) catch LockError.IoError;
    }

    pub fn seek(*_, origin: SeekFrom, offset: i64): !LockError {
        if (!_.active or _.fd < 0) return LockError.AlreadyFinalized;
        switch (origin) {
            SeekFrom.Start => {
                if (offset < 0) return LockError.IoError;
                std.posix.lseek_SET(_.fd, @intCast(offset)) catch return LockError.IoError;
            },
            SeekFrom.Current => {
                std.posix.lseek_CUR(_.fd, offset) catch return LockError.IoError;
            },
            SeekFrom.End => {
                std.posix.lseek_END(_.fd, offset) catch return LockError.IoError;
            },
        }
    }

    pub fn flush(*_): !LockError {
        if (!_.active or _.fd < 0) return LockError.AlreadyFinalized;
        std.posix.fsync(_.fd) catch return LockError.IoError;
    }

    pub fn close(*_): Marker ! LockError {
        if (!_.active) return LockError.AlreadyFinalized;
        if (_.fd >= 0) {
            std.posix.close(_.fd);
            _.fd = -1;
        }
        const m = Marker {
            alloc: _.alloc,
            lock_path_buf: _.lock_path_buf,
            resource_path_buf: _.resource_path_buf,
            boundary_dir: _.boundary_dir,
            created_from_file: true,
            active: true,
        };
        _.lock_path_buf = _.lock_path_buf[0..0];
        _.resource_path_buf = _.resource_path_buf[0..0];
        _.boundary_dir = null;
        _.active = false;
        return m;
    }

    pub fn commit(*_): ([]u8) ! LockError {
        if (!_.active) return LockError.AlreadyFinalized;
        if (_.fd >= 0) {
            std.posix.close(_.fd);
            _.fd = -1;
        }
        const cerr = persistLockFile(_.lock_path_buf, _.resource_path_buf);
        if (!cerr.isOk()) return cerr.toLockError();
        _.active = false;
        const out = _.alloc.dupe(u8, _.resource_path_buf) catch return LockError.OutOfMemory;
        _.freeOwnedPaths();
        return out;
    }

    pub fn rollback(*_) {
        if (_.fd >= 0) {
            std.posix.close(_.fd);
            _.fd = -1;
        }
        if (_.active) {
            cleanupLockPath(_.alloc, _.lock_path_buf, _.boundary_dir);
            _.active = false;
        }
        _.freeOwnedPaths();
    }

    pub fn deinit(*_) { _.rollback(); }

    fn freeOwnedPaths(*_) {
        if (_.lock_path_buf.len > 0) {
            _.alloc.free(_.lock_path_buf);
            _.lock_path_buf = _.lock_path_buf[0..0];
        }
        if (_.resource_path_buf.len > 0) {
            _.alloc.free(_.resource_path_buf);
            _.resource_path_buf = _.resource_path_buf[0..0];
        }
        if (b := _.boundary_dir) {
            _.alloc.free(b);
            _.boundary_dir = null;
        }
    }
}
