// packages/memfs/src/errors.cp
// POSIX/libuv error codes, FsError error set, SystemErrorInfo, and error message formatting
// Migrated from @jsonjoy.com/fs-core/lib/errors.js, SystemError.js & @jsonjoy.com/fs-node-utils/lib/argErrors.js

const std = @import("std");

import { OwnedBytes } from "cap:col";

/// Unified CP error set for all memfs filesystem operations
pub const FsError = error{
    EPERM,
    ENOENT,
    EIO,
    EBADF,
    EAGAIN,
    EACCES,
    EBUSY,
    EEXIST,
    EXDEV,
    ENOTDIR,
    EISDIR,
    EINVAL,
    ENFILE,
    EMFILE,
    ETXTBSY,
    EFBIG,
    ENOSPC,
    ESPIPE,
    EROFS,
    EMLINK,
    ERANGE,
    ENAMETOOLONG,
    ENOSYS,
    ENOTEMPTY,
    ELOOP,
    EPROTO,
    EOVERFLOW,
    ENOTSUP,
    ERR_INVALID_ARG_TYPE,
    ERR_INVALID_ARG_VALUE,
    ERR_OUT_OF_RANGE,
    ERR_FS_EISDIR,
    ERR_FS_CP_DIR_TO_NON_DIR,
    ERR_FS_CP_NON_DIR_TO_DIR,
    ERR_FS_CP_EINVAL,
    ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY,
    ERR_FS_CP_EEXIST,
    InvalidJson,
    InvalidFlag,
    InvalidEncoding,
    StreamDestroyed,
    StreamClosed,
    OutOfMemory,
};

/// POSIX / libuv error code enum with Linux negated errno values and uv_strerror text
pub enum ErrorCode {
    EPERM,
    ENOENT,
    EIO,
    EBADF,
    EAGAIN,
    EACCES,
    EBUSY,
    EEXIST,
    EXDEV,
    ENOTDIR,
    EISDIR,
    EINVAL,
    ENFILE,
    EMFILE,
    ETXTBSY,
    EFBIG,
    ENOSPC,
    ESPIPE,
    EROFS,
    EMLINK,
    ERANGE,
    ENAMETOOLONG,
    ENOSYS,
    ENOTEMPTY,
    ELOOP,
    EPROTO,
    EOVERFLOW,
    ENOTSUP,
    ERR_INVALID_ARG_TYPE,
    ERR_INVALID_ARG_VALUE,
    ERR_OUT_OF_RANGE,
    ERR_FS_EISDIR,
    ERR_FS_CP_DIR_TO_NON_DIR,
    ERR_FS_CP_NON_DIR_TO_DIR,
    ERR_FS_CP_EINVAL,
    ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY,
    ERR_FS_CP_EEXIST,

    /// Negated Linux errno (matching libuv convention)
    pub fn errno(): i32 {
        return switch (_) {
            .EPERM => -1,
            .ENOENT => -2,
            .EIO => -5,
            .EBADF => -9,
            .EAGAIN => -11,
            .EACCES => -13,
            .EBUSY => -16,
            .EEXIST => -17,
            .EXDEV => -18,
            .ENOTDIR => -20,
            .EISDIR => -21,
            .EINVAL => -22,
            .ENFILE => -23,
            .EMFILE => -24,
            .ETXTBSY => -26,
            .EFBIG => -27,
            .ENOSPC => -28,
            .ESPIPE => -29,
            .EROFS => -30,
            .EMLINK => -31,
            .ERANGE => -34,
            .ENAMETOOLONG => -36,
            .ENOSYS => -38,
            .ENOTEMPTY => -39,
            .ELOOP => -40,
            .EPROTO => -71,
            .EOVERFLOW => -75,
            .ENOTSUP => -95,
            .ERR_FS_EISDIR => 21,
            .ERR_FS_CP_DIR_TO_NON_DIR => -20,
            .ERR_FS_CP_NON_DIR_TO_DIR => -21,
            .ERR_FS_CP_EINVAL => -22,
            .ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY => -22,
            .ERR_FS_CP_EEXIST => -17,
            else => -22,
        };
    }

    /// Standard POSIX code name string
    pub fn codeName(): string {
        return switch (_) {
            .EPERM => "EPERM",
            .ENOENT => "ENOENT",
            .EIO => "EIO",
            .EBADF => "EBADF",
            .EAGAIN => "EAGAIN",
            .EACCES => "EACCES",
            .EBUSY => "EBUSY",
            .EEXIST => "EEXIST",
            .EXDEV => "EXDEV",
            .ENOTDIR => "ENOTDIR",
            .EISDIR => "EISDIR",
            .EINVAL => "EINVAL",
            .ENFILE => "ENFILE",
            .EMFILE => "EMFILE",
            .ETXTBSY => "ETXTBSY",
            .EFBIG => "EFBIG",
            .ENOSPC => "ENOSPC",
            .ESPIPE => "ESPIPE",
            .EROFS => "EROFS",
            .EMLINK => "EMLINK",
            .ERANGE => "ERANGE",
            .ENAMETOOLONG => "ENAMETOOLONG",
            .ENOSYS => "ENOSYS",
            .ENOTEMPTY => "ENOTEMPTY",
            .ELOOP => "ELOOP",
            .EPROTO => "EPROTO",
            .EOVERFLOW => "EOVERFLOW",
            .ENOTSUP => "ENOTSUP",
            .ERR_INVALID_ARG_TYPE => "ERR_INVALID_ARG_TYPE",
            .ERR_INVALID_ARG_VALUE => "ERR_INVALID_ARG_VALUE",
            .ERR_OUT_OF_RANGE => "ERR_OUT_OF_RANGE",
            .ERR_FS_EISDIR => "ERR_FS_EISDIR",
            .ERR_FS_CP_DIR_TO_NON_DIR => "ERR_FS_CP_DIR_TO_NON_DIR",
            .ERR_FS_CP_NON_DIR_TO_DIR => "ERR_FS_CP_NON_DIR_TO_DIR",
            .ERR_FS_CP_EINVAL => "ERR_FS_CP_EINVAL",
            .ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY => "ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY",
            .ERR_FS_CP_EEXIST => "ERR_FS_CP_EEXIST",
        };
    }

    /// Human-readable libuv uv_strerror description
    pub fn description(): string {
        return switch (_) {
            .EPERM => "operation not permitted",
            .ENOENT => "no such file or directory",
            .EIO => "i/o error",
            .EBADF => "bad file descriptor",
            .EAGAIN => "resource temporarily unavailable",
            .EACCES => "permission denied",
            .EBUSY => "resource busy or locked",
            .EEXIST => "file already exists",
            .EXDEV => "cross-device link not permitted",
            .ENOTDIR => "not a directory",
            .EISDIR => "illegal operation on a directory",
            .EINVAL => "invalid argument",
            .ENFILE => "file table overflow",
            .EMFILE => "too many open files",
            .ETXTBSY => "text file is busy",
            .EFBIG => "file too large",
            .ENOSPC => "no space left on device",
            .ESPIPE => "invalid seek",
            .EROFS => "read-only file system",
            .EMLINK => "too many links",
            .ERANGE => "result too large",
            .ENAMETOOLONG => "name too long",
            .ENOSYS => "function not implemented",
            .ENOTEMPTY => "directory not empty",
            .ELOOP => "too many symbolic links encountered",
            .EPROTO => "protocol error",
            .EOVERFLOW => "value too large for defined data type",
            .ENOTSUP => "operation not supported on socket",
            .ERR_INVALID_ARG_TYPE => "invalid argument type",
            .ERR_INVALID_ARG_VALUE => "invalid argument value",
            .ERR_OUT_OF_RANGE => "value out of range",
            .ERR_FS_EISDIR => "Path is a directory",
            .ERR_FS_CP_DIR_TO_NON_DIR => "cannot overwrite non-directory with directory",
            .ERR_FS_CP_NON_DIR_TO_DIR => "cannot overwrite directory with non-directory",
            .ERR_FS_CP_EINVAL => "cannot copy to a subdirectory of self",
            .ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY => "cannot overwrite symlink in subdirectory of self",
            .ERR_FS_CP_EEXIST => "destination already exists",
        };
    }

    /// Convert ErrorCode to its matching FsError value
    pub fn toFsError(): FsError {
        return switch (_) {
            .EPERM => FsError.EPERM,
            .ENOENT => FsError.ENOENT,
            .EIO => FsError.EIO,
            .EBADF => FsError.EBADF,
            .EAGAIN => FsError.EAGAIN,
            .EACCES => FsError.EACCES,
            .EBUSY => FsError.EBUSY,
            .EEXIST => FsError.EEXIST,
            .EXDEV => FsError.EXDEV,
            .ENOTDIR => FsError.ENOTDIR,
            .EISDIR => FsError.EISDIR,
            .EINVAL => FsError.EINVAL,
            .ENFILE => FsError.ENFILE,
            .EMFILE => FsError.EMFILE,
            .ETXTBSY => FsError.ETXTBSY,
            .EFBIG => FsError.EFBIG,
            .ENOSPC => FsError.ENOSPC,
            .ESPIPE => FsError.ESPIPE,
            .EROFS => FsError.EROFS,
            .EMLINK => FsError.EMLINK,
            .ERANGE => FsError.ERANGE,
            .ENAMETOOLONG => FsError.ENAMETOOLONG,
            .ENOSYS => FsError.ENOSYS,
            .ENOTEMPTY => FsError.ENOTEMPTY,
            .ELOOP => FsError.ELOOP,
            .EPROTO => FsError.EPROTO,
            .EOVERFLOW => FsError.EOVERFLOW,
            .ENOTSUP => FsError.ENOTSUP,
            .ERR_INVALID_ARG_TYPE => FsError.ERR_INVALID_ARG_TYPE,
            .ERR_INVALID_ARG_VALUE => FsError.ERR_INVALID_ARG_VALUE,
            .ERR_OUT_OF_RANGE => FsError.ERR_OUT_OF_RANGE,
            .ERR_FS_EISDIR => FsError.ERR_FS_EISDIR,
            .ERR_FS_CP_DIR_TO_NON_DIR => FsError.ERR_FS_CP_DIR_TO_NON_DIR,
            .ERR_FS_CP_NON_DIR_TO_DIR => FsError.ERR_FS_CP_NON_DIR_TO_DIR,
            .ERR_FS_CP_EINVAL => FsError.ERR_FS_CP_EINVAL,
            .ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY => FsError.ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY,
            .ERR_FS_CP_EEXIST => FsError.ERR_FS_CP_EEXIST,
        };
    }
}

/// Structured diagnostic metadata for the most recent filesystem error
pub struct SystemErrorInfo {
    pub code: ErrorCode,
    pub errno: i32,
    pub syscall: []u8,
    pub path: []u8,
    pub dest: []u8,
    pub message: []u8,

    pub static fn init(
        alloc: std.mem.Allocator,
        code: ErrorCode,
        syscall: []const u8,
        path: []const u8,
        dest: []const u8,
    ): SystemErrorInfo! {
        const sc = try unsafe { alloc.dupe(u8, syscall) };
        errdefer { unsafe { alloc.free(sc); } }
        const p = try unsafe { alloc.dupe(u8, path) };
        errdefer { unsafe { alloc.free(p); } }
        const d = try unsafe { alloc.dupe(u8, dest) };
        errdefer { unsafe { alloc.free(d); } }
        const msg = try formatErrorMessage(alloc, code, syscall, path, dest);
        return SystemErrorInfo{
            .code = code,
            .errno = code.errno(),
            .syscall = sc,
            .path = p,
            .dest = d,
            .message = msg,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        unsafe { alloc.free(_.syscall); }
        unsafe { alloc.free(_.path); }
        unsafe { alloc.free(_.dest); }
        unsafe { alloc.free(_.message); }
        _.syscall = &.{};
        _.path = &.{};
        _.dest = &.{};
        _.message = &.{};
    }
}

/// Format libuv/Node.js style error message:
/// "ENOENT: no such file or directory, open '/foo/bar'"
/// "EEXIST: file already exists, link '/a' -> '/b'"
pub fn formatErrorMessage(
    alloc: std.mem.Allocator,
    code: ErrorCode,
    syscall: []const u8,
    path: []const u8,
    dest: []const u8,
): ([]u8)! {
    let out = OwnedBytes.init(alloc);

    try out.appendSlice(code.codeName());
    try out.appendSlice(": ");
    try out.appendSlice(code.description());
    if (syscall.len > 0) {
        try out.appendSlice(", ");
        try out.appendSlice(syscall);
    }
    if (path.len > 0) {
        try out.appendSlice(" '");
        try out.appendSlice(path);
        try out.appendByte('\'');
    }
    if (dest.len > 0) {
        try out.appendSlice(" -> '");
        try out.appendSlice(dest);
        try out.appendByte('\'');
    }
    return out.toOwnedSlice();
}

/// Create a watch error info structure (syscall = "watch")
pub fn createWatchErrorInfo(
    alloc: std.mem.Allocator,
    code: ErrorCode,
    filename: []const u8,
): SystemErrorInfo! {
    return SystemErrorInfo.init(alloc, code, "watch", filename, "");
}

/// Create a stat error info structure
pub fn createStatErrorInfo(
    alloc: std.mem.Allocator,
    code: ErrorCode,
    syscall: []const u8,
    path: []const u8,
): SystemErrorInfo! {
    return SystemErrorInfo.init(alloc, code, syscall, path, "");
}

/// Convert FsError back to ErrorCode (best-effort mapping)
pub fn fsErrorToErrorCode(err: FsError): ErrorCode {
    return switch (err) {
        FsError.EPERM => ErrorCode.EPERM,
        FsError.ENOENT => ErrorCode.ENOENT,
        FsError.EIO => ErrorCode.EIO,
        FsError.EBADF => ErrorCode.EBADF,
        FsError.EAGAIN => ErrorCode.EAGAIN,
        FsError.EACCES => ErrorCode.EACCES,
        FsError.EBUSY => ErrorCode.EBUSY,
        FsError.EEXIST => ErrorCode.EEXIST,
        FsError.EXDEV => ErrorCode.EXDEV,
        FsError.ENOTDIR => ErrorCode.ENOTDIR,
        FsError.EISDIR => ErrorCode.EISDIR,
        FsError.EINVAL => ErrorCode.EINVAL,
        FsError.ENFILE => ErrorCode.ENFILE,
        FsError.EMFILE => ErrorCode.EMFILE,
        FsError.ETXTBSY => ErrorCode.ETXTBSY,
        FsError.EFBIG => ErrorCode.EFBIG,
        FsError.ENOSPC => ErrorCode.ENOSPC,
        FsError.ESPIPE => ErrorCode.ESPIPE,
        FsError.EROFS => ErrorCode.EROFS,
        FsError.EMLINK => ErrorCode.EMLINK,
        FsError.ERANGE => ErrorCode.ERANGE,
        FsError.ENAMETOOLONG => ErrorCode.ENAMETOOLONG,
        FsError.ENOSYS => ErrorCode.ENOSYS,
        FsError.ENOTEMPTY => ErrorCode.ENOTEMPTY,
        FsError.ELOOP => ErrorCode.ELOOP,
        FsError.EPROTO => ErrorCode.EPROTO,
        FsError.EOVERFLOW => ErrorCode.EOVERFLOW,
        FsError.ENOTSUP => ErrorCode.ENOTSUP,
        FsError.ERR_INVALID_ARG_TYPE => ErrorCode.ERR_INVALID_ARG_TYPE,
        FsError.ERR_INVALID_ARG_VALUE => ErrorCode.ERR_INVALID_ARG_VALUE,
        FsError.ERR_OUT_OF_RANGE => ErrorCode.ERR_OUT_OF_RANGE,
        FsError.ERR_FS_EISDIR => ErrorCode.ERR_FS_EISDIR,
        FsError.ERR_FS_CP_DIR_TO_NON_DIR => ErrorCode.ERR_FS_CP_DIR_TO_NON_DIR,
        FsError.ERR_FS_CP_NON_DIR_TO_DIR => ErrorCode.ERR_FS_CP_NON_DIR_TO_DIR,
        FsError.ERR_FS_CP_EINVAL => ErrorCode.ERR_FS_CP_EINVAL,
        FsError.ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY => ErrorCode.ERR_FS_CP_SYMLINK_TO_SUBDIRECTORY,
        FsError.ERR_FS_CP_EEXIST => ErrorCode.ERR_FS_CP_EEXIST,
        else => ErrorCode.EINVAL,
    };
}
