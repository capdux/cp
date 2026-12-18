// packages/gix-lock/src/commit.cp — Atomic lockfile commit and error reporting
// Mirrors crates.io/gix-lock src/commit.rs.

const std = @import("std");
import { LockError } from "./acquire.cp";

/// Classification of failures that may occur while atomically persisting a lockfile.
pub enum CommitErrorKind {
    None,
    NotCreatedFromFile,
    AlreadyFinalized,
    PermissionDenied,
    NotFound,
    IsDirectory,
    CrossDevice,
    IoError,
}

/// Detailed error returned when committing a lockfile or marker fails.
pub struct CommitError {
    pub kind: CommitErrorKind = CommitErrorKind.None;
    pub lock_path: string = "";
    pub resource_path: string = "";

    pub fn isOk(): bool {
        return _.kind == CommitErrorKind.None;
    }

    pub fn message(): string {
        return switch (_.kind) {
            CommitErrorKind.None => "ok",
            CommitErrorKind.NotCreatedFromFile => "refusing to commit marker that was never opened",
            CommitErrorKind.AlreadyFinalized => "lockfile has already been committed or rolled back",
            CommitErrorKind.PermissionDenied => "permission denied while persisting lockfile",
            CommitErrorKind.NotFound => "lockfile or target directory not found during commit",
            CommitErrorKind.IsDirectory => "target resource path is a directory",
            CommitErrorKind.CrossDevice => "cannot atomically rename across filesystems",
            CommitErrorKind.IoError => "I/O error while persisting lockfile",
        };
    }

    pub fn toLockError(): LockError {
        return switch (_.kind) {
            CommitErrorKind.NotCreatedFromFile => LockError.NotCreatedFromFile,
            CommitErrorKind.AlreadyFinalized => LockError.AlreadyFinalized,
            CommitErrorKind.PermissionDenied => LockError.PermissionDenied,
            CommitErrorKind.NotFound => LockError.NotFound,
            else => LockError.IoError,
        };
    }
}

/// Atomically persist `lock_path` over `resource_path` via POSIX `rename(2)`.
pub fn persistLockFile(lock_path: string, resource_path: string): CommitError {
    if (lock_path.len >= 4095 or resource_path.len >= 4095) {
        return CommitError { kind: CommitErrorKind.IoError, lock_path: lock_path, resource_path: resource_path };
    }
    let zlock: [4096]u8 = undefined;
    @memcpy(zlock[0..lock_path.len], lock_path);
    zlock[lock_path.len] = 0;
    let zres: [4096]u8 = undefined;
    @memcpy(zres[0..resource_path.len], resource_path);
    zres[resource_path.len] = 0;

    const rc = std.c.rename(zlock[0..lock_path.len :0].ptr, zres[0..resource_path.len :0].ptr);
    if (rc != 0) {
        const e = std.posix.errno(rc);
        const k: CommitErrorKind = if (e == .ACCES or e == .PERM)
            CommitErrorKind.PermissionDenied
        else if (e == .NOENT or e == .NOTDIR)
            CommitErrorKind.NotFound
        else if (e == .ISDIR)
            CommitErrorKind.IsDirectory
        else if (e == .XDEV)
            CommitErrorKind.CrossDevice
        else
            CommitErrorKind.IoError;
        return CommitError {
            kind: k,
            lock_path: lock_path,
            resource_path: resource_path,
        };
    }
    return CommitError {
        kind: CommitErrorKind.None,
        lock_path: lock_path,
        resource_path: resource_path,
    };
}
