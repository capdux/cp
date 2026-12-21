// Capability-based I/O error classification and OS errno mapping (mirrors fs/errors.rs).
const std = @import("std");

/// Zig error set returned by cap-primitives operations.
pub const CapIoError = error{
    NotFound,
    PermissionDenied,
    AlreadyExists,
    InvalidInput,
    InvalidData,
    IsADirectory,
    NotADirectory,
    DirectoryNotEmpty,
    ReadOnlyFilesystem,
    CrossesDevices,
    TooManyLinks,
    SymlinkLoop,
    NameTooLong,
    EscapeAttempt,
    AbsolutePathNotAllowed,
    ReservedDeviceName,
    NullByteInPath,
    BrokenPipe,
    WouldBlock,
    Interrupted,
    TimedOut,
    Unsupported,
    OutOfMemory,
    UnexpectedEof,
    AddrDenied,
    PortDenied,
    IoFailure,
};

/// Semantic error category matching Rust `std::io::ErrorKind` + cap-primitives extensions.
pub const CapErrorKind = enum(u8) {
    not_found,
    permission_denied,
    connection_refused,
    connection_reset,
    connection_aborted,
    not_connected,
    addr_in_use,
    addr_not_available,
    broken_pipe,
    already_exists,
    would_block,
    invalid_input,
    invalid_data,
    timed_out,
    write_zero,
    interrupted,
    unsupported,
    unexpected_eof,
    out_of_memory,
    not_a_directory,
    is_a_directory,
    directory_not_empty,
    read_only_filesystem,
    filesystem_loop,
    crosses_devices,
    invalid_filename,
    too_many_links,
    file_too_large,
    resource_busy,
    executable_file_busy,
    deadlock,
    storage_full,
    other,

    pub fn label(): []const u8 {
        return switch (_) {
            .not_found => "entity not found",
            .permission_denied => "permission denied",
            .connection_refused => "connection refused",
            .connection_reset => "connection reset",
            .connection_aborted => "connection aborted",
            .not_connected => "not connected",
            .addr_in_use => "address in use",
            .addr_not_available => "address not available",
            .broken_pipe => "broken pipe",
            .already_exists => "entity already exists",
            .would_block => "operation would block",
            .invalid_input => "invalid input parameter",
            .invalid_data => "invalid data",
            .timed_out => "timed out",
            .write_zero => "write zero",
            .interrupted => "operation interrupted",
            .unsupported => "unsupported",
            .unexpected_eof => "unexpected end of file",
            .out_of_memory => "out of memory",
            .not_a_directory => "not a directory",
            .is_a_directory => "is a directory",
            .directory_not_empty => "directory not empty",
            .read_only_filesystem => "read-only filesystem or storage medium",
            .filesystem_loop => "filesystem loop or indirection limit",
            .crosses_devices => "cross-device link or rename",
            .invalid_filename => "invalid filename",
            .too_many_links => "too many links",
            .file_too_large => "file too large",
            .resource_busy => "resource busy",
            .executable_file_busy => "executable file busy",
            .deadlock => "deadlock",
            .storage_full => "no storage space",
            .other => "other error",
        };
    }

    pub fn isRetryable(): bool {
        return _ == .interrupted || _ == .would_block;
    }

    pub fn isSandboxRejection(): bool {
        return _ == .permission_denied || _ == .invalid_input || _ == .filesystem_loop || _ == .invalid_filename;
    }
};

/// POSIX errno constants commonly encountered in filesystem capability checks.
pub const PosixErrno = struct {
    pub const EPERM: i32 = 1;
    pub const ENOENT: i32 = 2;
    pub const EINTR: i32 = 4;
    pub const EIO: i32 = 5;
    pub const EBADF: i32 = 9;
    pub const EAGAIN: i32 = 11;
    pub const ENOMEM: i32 = 12;
    pub const EACCES: i32 = 13;
    pub const EBUSY: i32 = 16;
    pub const EEXIST: i32 = 17;
    pub const EXDEV: i32 = 18;
    pub const ENOTDIR: i32 = 20;
    pub const EISDIR: i32 = 21;
    pub const EINVAL: i32 = 22;
    pub const ENFILE: i32 = 23;
    pub const EMFILE: i32 = 24;
    pub const ETXTBSY: i32 = 26;
    pub const EFBIG: i32 = 27;
    pub const ENOSPC: i32 = 28;
    pub const EROFS: i32 = 30;
    pub const EMLINK: i32 = 31;
    pub const EPIPE: i32 = 32;
    pub const EDEADLK: i32 = 35;
    pub const ENAMETOOLONG: i32 = 36;
    pub const ENOSYS: i32 = 38;
    pub const ENOTEMPTY: i32 = 39;
    pub const ELOOP: i32 = 40;
    pub const EOPNOTSUPP: i32 = 95;
    pub const EADDRINUSE: i32 = 98;
    pub const EADDRNOTAVAIL: i32 = 99;
    pub const ECONNABORTED: i32 = 103;
    pub const ECONNRESET: i32 = 104;
    pub const ENOTCONN: i32 = 107;
    pub const ETIMEDOUT: i32 = 110;
    pub const ECONNREFUSED: i32 = 111;
};

/// Map a POSIX errno value to a semantic `CapErrorKind`.
pub fn errnoToKind(code: i32): CapErrorKind {
    return switch (code) {
        PosixErrno.ENOENT => .not_found,
        PosixErrno.EPERM, PosixErrno.EACCES => .permission_denied,
        PosixErrno.EEXIST => .already_exists,
        PosixErrno.EINVAL, PosixErrno.EBADF => .invalid_input,
        PosixErrno.EISDIR => .is_a_directory,
        PosixErrno.ENOTDIR => .not_a_directory,
        PosixErrno.ENOTEMPTY => .directory_not_empty,
        PosixErrno.EROFS => .read_only_filesystem,
        PosixErrno.EXDEV => .crosses_devices,
        PosixErrno.ELOOP => .filesystem_loop,
        PosixErrno.ENAMETOOLONG => .invalid_filename,
        PosixErrno.EMLINK => .too_many_links,
        PosixErrno.EFBIG => .file_too_large,
        PosixErrno.EBUSY => .resource_busy,
        PosixErrno.ETXTBSY => .executable_file_busy,
        PosixErrno.EDEADLK => .deadlock,
        PosixErrno.ENOSPC => .storage_full,
        PosixErrno.EINTR => .interrupted,
        PosixErrno.EAGAIN => .would_block,
        PosixErrno.ENOMEM => .out_of_memory,
        PosixErrno.EPIPE => .broken_pipe,
        PosixErrno.ENOSYS, PosixErrno.EOPNOTSUPP => .unsupported,
        PosixErrno.EADDRINUSE => .addr_in_use,
        PosixErrno.EADDRNOTAVAIL => .addr_not_available,
        PosixErrno.ECONNABORTED => .connection_aborted,
        PosixErrno.ECONNRESET => .connection_reset,
        PosixErrno.ENOTCONN => .not_connected,
        PosixErrno.ETIMEDOUT => .timed_out,
        PosixErrno.ECONNREFUSED => .connection_refused,
        else => .other,
    };
}

/// Map a `CapErrorKind` to a `CapIoError`.
pub fn kindToIoError(kind: CapErrorKind): CapIoError {
    return switch (kind) {
        .not_found => CapIoError.NotFound,
        .permission_denied => CapIoError.PermissionDenied,
        .already_exists => CapIoError.AlreadyExists,
        .invalid_input => CapIoError.InvalidInput,
        .invalid_data => CapIoError.InvalidData,
        .is_a_directory => CapIoError.IsADirectory,
        .not_a_directory => CapIoError.NotADirectory,
        .directory_not_empty => CapIoError.DirectoryNotEmpty,
        .read_only_filesystem => CapIoError.ReadOnlyFilesystem,
        .crosses_devices => CapIoError.CrossesDevices,
        .too_many_links => CapIoError.TooManyLinks,
        .filesystem_loop => CapIoError.SymlinkLoop,
        .invalid_filename => CapIoError.NameTooLong,
        .broken_pipe => CapIoError.BrokenPipe,
        .would_block => CapIoError.WouldBlock,
        .interrupted => CapIoError.Interrupted,
        .timed_out => CapIoError.TimedOut,
        .unsupported => CapIoError.Unsupported,
        .out_of_memory => CapIoError.OutOfMemory,
        .unexpected_eof => CapIoError.UnexpectedEof,
        else => CapIoError.IoFailure,
    };
}

/// Rich diagnostic error object returned when detailed context is needed.
pub struct CapError {
    kind: CapErrorKind = .other;
    os_errno: i32? = null;
    message: []const u8 = "";

    pub static fn init(kind: CapErrorKind, message: []const u8): CapError {
        return .{
            .kind = kind,
            .os_errno = null,
            .message = message,
        };
    }

    pub static fn fromOsError(code: i32): CapError {
        const k = errnoToKind(code);
        return .{
            .kind = k,
            .os_errno = code,
            .message = k.label(),
        };
    }

    /// Standard cap-primitives error for a path attempting to escape a capability directory.
    pub static fn escapeAttempt(): CapError {
        return .{
            .kind = .permission_denied,
            .os_errno = PosixErrno.EXDEV,
            .message = "a path led outside of the filesystem capability",
        };
    }

    /// Standard cap-primitives error for too many symlink indirections.
    pub static fn tooManySymlinks(): CapError {
        return .{
            .kind = .filesystem_loop,
            .os_errno = PosixErrno.ELOOP,
            .message = "too many levels of symbolic links",
        };
    }

    /// Standard cap-primitives error when `open_unchecked` encounters a symlink or invalid flags.
    pub static fn invalidFlags(): CapError {
        return .{
            .kind = .invalid_input,
            .os_errno = PosixErrno.EINVAL,
            .message = "invalid flags passed to capability open",
        };
    }

    /// Standard cap-primitives error for no-such-file.
    pub static fn notFound(): CapError {
        return .{
            .kind = .not_found,
            .os_errno = PosixErrno.ENOENT,
            .message = "no such file or directory",
        };
    }

    /// Standard cap-primitives error when a directory was expected.
    pub static fn notADirectory(): CapError {
        return .{
            .kind = .not_a_directory,
            .os_errno = PosixErrno.ENOTDIR,
            .message = "not a directory",
        };
    }

    /// Standard cap-primitives error when a non-directory was expected.
    pub static fn isADirectory(): CapError {
        return .{
            .kind = .is_a_directory,
            .os_errno = PosixErrno.EISDIR,
            .message = "is a directory",
        };
    }

    /// Standard cap-primitives error for an absolute path in a relative-only context.
    pub static fn absolutePath(): CapError {
        return .{
            .kind = .permission_denied,
            .os_errno = PosixErrno.EACCES,
            .message = "absolute paths are not permitted within a capability directory",
        };
    }

    /// Standard cap-primitives error for network pool denials.
    pub static fn networkDenied(): CapError {
        return .{
            .kind = .permission_denied,
            .os_errno = PosixErrno.EACCES,
            .message = "network address is not permitted by capability pool",
        };
    }

    pub fn rawOsError(): i32? {
        return _.os_errno;
    }

    pub fn errorKind(): CapErrorKind {
        return _.kind;
    }

    pub fn detail(): []const u8 {
        if (_.message.len > 0) {
            return _.message;
        }
        return _.kind.label();
    }

    pub fn toIoError(): CapIoError {
        return kindToIoError(_.kind);
    }

    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8)! {
        if (code := _.os_errno) {
            return std.fmt.allocPrint(allocator, "{s} (os error {d})", .{ _.detail(), code });
        }
        return unsafe { allocator.dupe(u8, _.detail()) };
    }
}
