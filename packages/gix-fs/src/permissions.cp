// packages/gix-fs/src/permissions.cp — SharedPermissions, IO error classification, and POSIX helpers

const std = @import("std");
const builtin = @import("builtin");

/// Classified filesystem error kinds used across `gix-fs`.
pub enum FsErrorKind {
    None,
    NotFound,
    AlreadyExists,
    NotADirectory,
    IsADirectory,
    PermissionDenied,
    InvalidInput,
    Validation,
    Interrupted,
    DirectoryNotEmpty,
    SymlinkLoop,
    Unsupported,
    Other,
}

/// Return `true` if `err` indicates that the entry does not exist on disk (`gix_fs::io_err::is_not_found`).
pub fn ioErrIsNotFound(kind: FsErrorKind): bool {
    return kind == FsErrorKind.NotFound or kind == FsErrorKind.NotADirectory;
}

/// Git's `core.sharedRepository` policy for permissions on newly created repository data.
pub enum SharedPermissionsKind {
    Umask,
    Group,
    Everybody,
    Explicit,
}

/// Shared-repository permission policy (`gix_fs::SharedPermissions`).
pub struct SharedPermissions {
    pub kind: SharedPermissionsKind = SharedPermissionsKind.Umask;
    pub explicit_mode: u32 = 0;

    pub static fn umask(): SharedPermissions {
        return SharedPermissions { kind: SharedPermissionsKind.Umask };
    }

    pub static fn group(): SharedPermissions {
        return SharedPermissions { kind: SharedPermissionsKind.Group };
    }

    pub static fn everybody(): SharedPermissions {
        return SharedPermissions { kind: SharedPermissionsKind.Everybody };
    }

    pub static fn explicit(mode: u32): SharedPermissions {
        return SharedPermissions { kind: SharedPermissionsKind.Explicit, explicit_mode: mode };
    }

    pub fn eql(other: SharedPermissions): bool {
        return _.kind == other.kind and _.explicit_mode == other.explicit_mode;
    }
}

/// Adjust a Unix `mode` (including file-type bits such as `0o040000` for directories)
/// according to Git's `calc_shared_perm()` / `adjust_shared_perm()` rules.
pub fn adjustSharedRepositoryPermissions(mode: u32, policy: SharedPermissions): u32 {
    if (builtin.os.tag == .windows) return mode;
    let tweak: u32 = switch (policy.kind) {
        .Umask => return mode,
        .Group => 0o660,
        .Everybody => 0o664,
        .Explicit => policy.explicit_mode & 0o777,
    };

    // Follow Git's calc_shared_perm() in path.c
    if ((mode & 0o200) == 0) {
        tweak &= ~@as(u32, 0o222);
    }
    if ((mode & 0o100) != 0) {
        tweak |= (tweak & 0o444) >> 2;
    }

    let adjusted: u32 = if (policy.kind == SharedPermissionsKind.Explicit)
        (mode & ~@as(u32, 0o777)) | tweak
    else
        mode | tweak;

    // Directory handling follows Git's adjust_shared_perm()
    if ((mode & 0o170000) == 0o040000) {
        adjusted |= (adjusted & 0o444) >> 2;
        if (builtin.os.tag != .freebsd and builtin.os.tag != .openbsd and (adjusted & 0o060) != 0) {
            adjusted |= 0o2000;
        }
    }
    return adjusted;
}

/// Apply `policy` to an existing entry at `path` (following symlinks).
pub fn setSharedRepositoryPermissions(alloc: std.mem.Allocator, path: string, policy: SharedPermissions): FsErrorKind {
    if (policy.kind == SharedPermissionsKind.Umask or builtin.os.tag == .windows) {
        return FsErrorKind.None;
    }
    const zpath = alloc.dupeZ(u8, path) catch return FsErrorKind.Other;
    defer alloc.free(zpath);

    let st: std.posix.Stat = undefined;
    const rc = std.posix.system.stat(zpath.ptr, &st);
    if (rc != 0) {
        return mapErrno(std.posix.errno(rc));
    }
    const cur_mode: u32 = @intCast(st.mode);
    const adjusted = adjustSharedRepositoryPermissions(cur_mode, policy);
    if (adjusted != cur_mode) {
        const crc = std.posix.system.chmod(zpath.ptr, @intCast(adjusted & 0o7777));
        if (crc != 0) {
            return mapErrno(std.posix.errno(crc));
        }
    }
    return FsErrorKind.None;
}

/// Returns whether a Unix permission mode has any executable bit (`0o111`) set.
pub fn isExecutableMode(mode: u32): bool {
    if (builtin.os.tag == .windows) return false;
    return (mode & 0o111) != 0;
}

/// Returns whether the file at `path` has any executable bit set.
pub fn isExecutablePath(alloc: std.mem.Allocator, path: string): bool {
    if (builtin.os.tag == .windows) return false;
    const zpath = alloc.dupeZ(u8, path) catch return false;
    defer alloc.free(zpath);
    let st: std.posix.Stat = undefined;
    if (std.posix.system.stat(zpath.ptr, &st) != 0) return false;
    return isExecutableMode(@intCast(st.mode));
}

/// Map a POSIX errno to `FsErrorKind`.
pub fn mapErrno(e: std.posix.E): FsErrorKind {
    return switch (e) {
        .SUCCESS => FsErrorKind.None,
        .NOENT => FsErrorKind.NotFound,
        .EXIST => FsErrorKind.AlreadyExists,
        .NOTDIR => FsErrorKind.NotADirectory,
        .ISDIR => FsErrorKind.IsADirectory,
        .ACCES, .PERM => FsErrorKind.PermissionDenied,
        .INVAL => FsErrorKind.InvalidInput,
        .INTR => FsErrorKind.Interrupted,
        .NOTEMPTY => FsErrorKind.DirectoryNotEmpty,
        .LOOP => FsErrorKind.SymlinkLoop,
        .NOSYS, .OPNOTSUPP => FsErrorKind.Unsupported,
        else => FsErrorKind.Other,
    };
}

/// Join `dir` and `child` with `/` (normalizing trailing slash on `dir`).
pub fn joinPath(alloc: std.mem.Allocator, dir: string, child: string): string {
    if (dir.len == 0) return alloc.dupe(u8, child) catch "";
    if (child.len == 0) return alloc.dupe(u8, dir) catch "";
    if (dir[dir.len - 1] == '/') {
        return std.fmt.allocPrint(alloc, "{s}{s}", .{ dir, child }) catch "";
    }
    return std.fmt.allocPrint(alloc, "{s}/{s}", .{ dir, child }) catch "";
}

/// Return the parent directory slice of `path`, or `null` if at root / no separator.
pub fn parentPath(path: string): ([]const u8)? {
    if (path.len == 0) return null;
    let end = path.len;
    while (end > 1 and path[end - 1] == '/') end -= 1;
    if (end == 1 and path[0] == '/') return null;
    let idx = end;
    while (idx > 0) {
        idx -= 1;
        if (path[idx] == '/') {
            return if (idx == 0) "/" else path[0..idx];
        }
    }
    return null;
}
