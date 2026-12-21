// tikv_jemalloc_ctl::error — POSIX errno mapping & JemallocError diagnostics (src/error.rs)
const std = @import("std");

/// Standard POSIX errno values returned by `mallctl(3)`.
pub const ENOENT: i32 = 2;
pub const EAGAIN: i32 = 11;
pub const ENOMEM: i32 = 12;
pub const EFAULT: i32 = 14;
pub const EINVAL: i32 = 22;
pub const EPERM: i32 = 1;
pub const EOPNOTSUPP: i32 = 95;

/// Typed error set mirroring `tikv_jemalloc_ctl::Error`.
pub const JemallocError = error{
    /// `ENOENT`: Unknown mallctl key or MIB path.
    NoSuchKey,
    /// `EINVAL`: Invalid value, malformed key, or buffer size mismatch.
    InvalidArgument,
    /// `EFAULT`: Null or invalid pointer passed to mallctl.
    BadAddress,
    /// `ENOMEM`: Out of memory while servicing mallctl.
    OutOfMemory,
    /// `EPERM`: Attempt to read a write-only key or write a read-only key.
    PermissionDenied,
    /// `EAGAIN`: Transient resource contention (retryable).
    TryAgain,
    /// `EOPNOTSUPP`: Feature (e.g. `prof` or `background_thread`) not enabled in build.
    NotSupported,
    /// Trailing NUL byte missing or embedded NUL found in key name.
    InvalidKeyName,
    /// MIB depth exceeded maximum capacity.
    MibOverflow,
    /// Unknown OS errno.
    UnknownErrno,
};

/// Convert a POSIX `mallctl` return code into a `JemallocError` (or `null` for `0`).
pub fn errorFromErrno(code: i32): JemallocError? {
    return switch (code) {
        0 => null,
        ENOENT => JemallocError.NoSuchKey,
        EINVAL => JemallocError.InvalidArgument,
        EFAULT => JemallocError.BadAddress,
        ENOMEM => JemallocError.OutOfMemory,
        EPERM => JemallocError.PermissionDenied,
        EAGAIN => JemallocError.TryAgain,
        EOPNOTSUPP => JemallocError.NotSupported,
        else => JemallocError.UnknownErrno,
    };
}

/// Convert a `JemallocError` back to its POSIX errno integer.
pub fn errorToErrno(err_val: JemallocError): i32 {
    return switch (err_val) {
        JemallocError.NoSuchKey => ENOENT,
        JemallocError.InvalidArgument, JemallocError.InvalidKeyName, JemallocError.MibOverflow => EINVAL,
        JemallocError.BadAddress => EFAULT,
        JemallocError.OutOfMemory => ENOMEM,
        JemallocError.PermissionDenied => EPERM,
        JemallocError.TryAgain => EAGAIN,
        JemallocError.NotSupported => EOPNOTSUPP,
        JemallocError.UnknownErrno => -1,
    };
}

/// Human-readable description of a `JemallocError`.
pub fn describeError(err_val: JemallocError): []const u8 {
    return switch (err_val) {
        JemallocError.NoSuchKey => "ENOENT: mallctl key does not exist",
        JemallocError.InvalidArgument => "EINVAL: invalid argument or value size",
        JemallocError.BadAddress => "EFAULT: invalid memory address",
        JemallocError.OutOfMemory => "ENOMEM: memory allocation failed",
        JemallocError.PermissionDenied => "EPERM: key is read-only or write-only",
        JemallocError.TryAgain => "EAGAIN: resource temporarily unavailable",
        JemallocError.NotSupported => "EOPNOTSUPP: jemalloc feature not enabled",
        JemallocError.InvalidKeyName => "EINVAL: invalid mallctl key name",
        JemallocError.MibOverflow => "EINVAL: MIB path exceeds maximum depth",
        JemallocError.UnknownErrno => "unknown mallctl error",
    };
}

/// Check if an error is transient and safe to retry.
pub fn isRetryable(err_val: JemallocError): bool {
    return err_val == JemallocError.TryAgain;
}

/// Structured error report pairing a `JemallocError` with the offending key name.
pub struct MallctlErrorDetail {
    pub err_kind: JemallocError,
    pub key: []u8,

    pub static fn init(allocator: std.mem.Allocator, err_kind: JemallocError, key: []const u8): !MallctlErrorDetail {
        return .{
            .err_kind = err_kind,
            .key = try unsafe { allocator.dupe(u8, key) },
        };
    }

    pub fn format(allocator: std.mem.Allocator): ![]u8 {
        return try std.fmt.allocPrint(
            allocator,
            "mallctl(\"{s}\") failed ({d}): {s}",
            .{ _.key, errorToErrno(_.err_kind), describeError(_.err_kind) },
        );
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        unsafe { allocator.free(_.key); }
    }
}
