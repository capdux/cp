// TryLockError and I/O error classification for fs4.
const std = @import("std");

/// Coarse-grained I/O error kind mirroring `std::io::ErrorKind`.
pub enum IoErrorKind {
    not_found,
    permission_denied,
    already_exists,
    would_block,
    invalid_input,
    interrupted,
    unsupported,
    out_of_memory,
    no_space,
    bad_fd,
    broken_pipe,
    other,
}

/// Unified Zig/CP error set returned by fs4 operations.
pub const Fs4Error = error {
    WouldBlock,
    NotFound,
    PermissionDenied,
    AlreadyExists,
    InvalidInput,
    Interrupted,
    Unsupported,
    OutOfMemory,
    NoSpace,
    BadFd,
    NameTooLong,
    IoFailure,
};

/// Map a Linux errno integer to `IoErrorKind`.
pub fn errnoToKind(code: i32): IoErrorKind {
    const e: std.os.linux.E = @enumFromInt(@as(u16, @intCast(if (code < 0) -code else code)));
    if (e == .AGAIN) {
        return IoErrorKind.would_block;
    }
    if (e == .NOENT) {
        return IoErrorKind.not_found;
    }
    if (e == .ACCES || e == .PERM) {
        return IoErrorKind.permission_denied;
    }
    if (e == .EXIST) {
        return IoErrorKind.already_exists;
    }
    if (e == .INVAL) {
        return IoErrorKind.invalid_input;
    }
    if (e == .INTR) {
        return IoErrorKind.interrupted;
    }
    if (e == .OPNOTSUPP || e == .NOSYS) {
        return IoErrorKind.unsupported;
    }
    if (e == .NOMEM) {
        return IoErrorKind.out_of_memory;
    }
    if (e == .NOSPC) {
        return IoErrorKind.no_space;
    }
    if (e == .BADF) {
        return IoErrorKind.bad_fd;
    }
    if (e == .PIPE) {
        return IoErrorKind.broken_pipe;
    }
    return IoErrorKind.other;
}

/// Map a Linux `std.os.linux.E` to `Fs4Error`.
pub fn linuxErrnoToFs4Error(e: std.os.linux.E): Fs4Error {
    if (e == .AGAIN) {
        return Fs4Error.WouldBlock;
    }
    if (e == .NOENT) {
        return Fs4Error.NotFound;
    }
    if (e == .ACCES || e == .PERM) {
        return Fs4Error.PermissionDenied;
    }
    if (e == .EXIST) {
        return Fs4Error.AlreadyExists;
    }
    if (e == .INVAL) {
        return Fs4Error.InvalidInput;
    }
    if (e == .INTR) {
        return Fs4Error.Interrupted;
    }
    if (e == .OPNOTSUPP || e == .NOSYS) {
        return Fs4Error.Unsupported;
    }
    if (e == .NOMEM) {
        return Fs4Error.OutOfMemory;
    }
    if (e == .NOSPC) {
        return Fs4Error.NoSpace;
    }
    if (e == .BADF) {
        return Fs4Error.BadFd;
    }
    if (e == .NAMETOOLONG) {
        return Fs4Error.NameTooLong;
    }
    return Fs4Error.IoFailure;
}

/// Structured I/O error carrying both `IoErrorKind` and optional raw OS errno.
pub struct IoError {
    kind: IoErrorKind,
    raw_os_error: i32?,
    detail: []const u8,

    pub static fn fromKind(kind: IoErrorKind): IoError {
        return IoError {
            kind: kind,
            raw_os_error: null,
            detail: kindDescription(kind),
        };
    }

    pub static fn fromRawOsError(code: i32): IoError {
        const k = errnoToKind(code);
        return IoError {
            kind: k,
            raw_os_error: code,
            detail: kindDescription(k),
        };
    }

    pub static fn withMessage(kind: IoErrorKind, msg: []const u8): IoError {
        return IoError {
            kind: kind,
            raw_os_error: null,
            detail: msg,
        };
    }

    pub fn isWouldBlock(): bool {
        return _.kind == IoErrorKind.would_block;
    }

    pub fn message(): []const u8 {
        return _.detail;
    }

    pub fn eql(other: IoError): bool {
        return _.kind == other.kind && _.raw_os_error == other.raw_os_error;
    }
}

/// Returns a human-readable description for an `IoErrorKind`.
pub fn kindDescription(kind: IoErrorKind): []const u8 {
    if (kind == IoErrorKind.not_found) { return "entity not found"; }
    if (kind == IoErrorKind.permission_denied) { return "permission denied"; }
    if (kind == IoErrorKind.already_exists) { return "entity already exists"; }
    if (kind == IoErrorKind.would_block) { return "operation would block"; }
    if (kind == IoErrorKind.invalid_input) { return "invalid input parameter"; }
    if (kind == IoErrorKind.interrupted) { return "operation interrupted"; }
    if (kind == IoErrorKind.unsupported) { return "operation not supported"; }
    if (kind == IoErrorKind.out_of_memory) { return "out of memory"; }
    if (kind == IoErrorKind.no_space) { return "no space left on device"; }
    if (kind == IoErrorKind.bad_fd) { return "bad file descriptor"; }
    if (kind == IoErrorKind.broken_pipe) { return "broken pipe"; }
    return "i/o error";
}

/// Tag distinguishing `TryLockError::WouldBlock` from `TryLockError::Error(io::Error)`.
pub enum TryLockErrorTag {
    would_block,
    io_error,
}

/// The error returned from `tryLock` and `tryLockShared` (mirrors `std::fs::TryLockError`).
pub struct TryLockError {
    tag: TryLockErrorTag,
    io_err: IoError?,

    /// Construct a `TryLockError::WouldBlock`.
    pub static fn wouldBlock(): TryLockError {
        return TryLockError {
            tag: TryLockErrorTag.would_block,
            io_err: null,
        };
    }

    /// Construct a `TryLockError` from an `IoError`.
    /// Collapses `IoErrorKind.would_block` into `TryLockError.wouldBlock()`, matching upstream.
    pub static fn fromIoError(err: IoError): TryLockError {
        if (err.kind == IoErrorKind.would_block) {
            return TryLockError.wouldBlock();
        }
        return TryLockError {
            tag: TryLockErrorTag.io_error,
            io_err: err,
        };
    }

    /// Construct a `TryLockError` from a raw OS errno.
    pub static fn fromRawOsError(code: i32): TryLockError {
        return TryLockError.fromIoError(IoError.fromRawOsError(code));
    }

    /// Returns `true` if the lock was contended (`WouldBlock`).
    pub fn isWouldBlock(): bool {
        return _.tag == TryLockErrorTag.would_block;
    }

    /// Returns `true` if this error wraps an underlying I/O failure.
    pub fn isIoError(): bool {
        return _.tag == TryLockErrorTag.io_error;
    }

    /// Convert back into an `IoError` (mirrors `impl From<TryLockError> for io::Error`).
    pub fn intoIoError(): IoError {
        if (_.tag == TryLockErrorTag.would_block) {
            return IoError.fromKind(IoErrorKind.would_block);
        }
        return _.io_err orelse IoError.fromKind(IoErrorKind.other);
    }

    /// Display string matching upstream `fmt::Display for TryLockError`.
    pub fn display(): []const u8 {
        if (_.tag == TryLockErrorTag.would_block) {
            return "try_lock failed because the operation would block";
        }
        if (ie := _.io_err) {
            return ie.message();
        }
        return "i/o error";
    }
}

/// Result of a non-blocking `tryLock` / `tryLockShared` call.
pub struct TryLockResult {
    acquired: bool,
    err: TryLockError?,

    pub static fn ok(): TryLockResult {
        return TryLockResult { acquired: true, err: null };
    }

    pub static fn fail(e: TryLockError): TryLockResult {
        return TryLockResult { acquired: false, err: e };
    }

    pub fn isOk(): bool {
        return _.acquired;
    }

    pub fn isWouldBlock(): bool {
        if (e := _.err) {
            return e.isWouldBlock();
        }
        return false;
    }

    pub fn unwrapOrError(): !void {
        if (_.acquired) {
            return;
        }
        if (e := _.err) {
            if (e.isWouldBlock()) {
                return Fs4Error.WouldBlock;
            }
        }
        return Fs4Error.IoFailure;
    }
}

/// Returns the canonical `IoError` representing a contended file lock (matching `fs4::lock_contended_error`).
pub fn lockContendedError(): IoError {
    return IoError.fromKind(IoErrorKind.would_block);
}
