// packages/no-std-io2/src/error.cp — ErrorKind, IoError, and typed I/O result wrappers (mirrors no_std_io2::io::error)
const std = @import("std");

/// A list specifying general categories of I/O error.
/// Matches `no_std_io2::io::ErrorKind` (and Rust `std::io::ErrorKind`).
pub enum ErrorKind {
    NotFound,
    PermissionDenied,
    ConnectionRefused,
    ConnectionReset,
    HostUnreachable,
    NetworkUnreachable,
    ConnectionAborted,
    NotConnected,
    AddrInUse,
    AddrNotAvailable,
    NetworkDown,
    BrokenPipe,
    AlreadyExists,
    WouldBlock,
    NotADirectory,
    IsADirectory,
    DirectoryNotEmpty,
    ReadOnlyFilesystem,
    FilesystemLoop,
    StaleNetworkFileHandle,
    InvalidInput,
    InvalidData,
    TimedOut,
    WriteZero,
    StorageFull,
    NotSeekable,
    FilesystemQuotaExceeded,
    FileTooLarge,
    ResourceBusy,
    ExecutableFileBusy,
    Deadlock,
    CrossesDevices,
    TooManyLinks,
    InvalidFilename,
    ArgumentListTooLong,
    Interrupted,
    Unsupported,
    UnexpectedEof,
    OutOfMemory,
    Other,

    /// Human-readable static description matching Rust `ErrorKind::as_str`.
    pub fn asStr(): []const u8 {
        return switch (_) {
            .NotFound => "entity not found",
            .PermissionDenied => "permission denied",
            .ConnectionRefused => "connection refused",
            .ConnectionReset => "connection reset",
            .HostUnreachable => "host unreachable",
            .NetworkUnreachable => "network unreachable",
            .ConnectionAborted => "connection aborted",
            .NotConnected => "not connected",
            .AddrInUse => "address in use",
            .AddrNotAvailable => "address not available",
            .NetworkDown => "network down",
            .BrokenPipe => "broken pipe",
            .AlreadyExists => "entity already exists",
            .WouldBlock => "operation would block",
            .NotADirectory => "not a directory",
            .IsADirectory => "is a directory",
            .DirectoryNotEmpty => "directory not empty",
            .ReadOnlyFilesystem => "read-only filesystem or storage medium",
            .FilesystemLoop => "filesystem loop or indirection limit",
            .StaleNetworkFileHandle => "stale network file handle",
            .InvalidInput => "invalid input parameter",
            .InvalidData => "invalid data",
            .TimedOut => "timed out",
            .WriteZero => "write zero",
            .StorageFull => "no storage space",
            .NotSeekable => "seek on unseekable file",
            .FilesystemQuotaExceeded => "filesystem quota exceeded",
            .FileTooLarge => "file too large",
            .ResourceBusy => "resource busy",
            .ExecutableFileBusy => "executable file busy",
            .Deadlock => "deadlock",
            .CrossesDevices => "cross-device link or rename",
            .TooManyLinks => "too many links",
            .InvalidFilename => "invalid filename",
            .ArgumentListTooLong => "argument list too long",
            .Interrupted => "operation interrupted",
            .Unsupported => "unsupported",
            .UnexpectedEof => "unexpected end of file",
            .OutOfMemory => "out of memory",
            .Other => "other error",
        };
    }

    pub fn isRetryable(): bool {
        return _ == .Interrupted or _ == .WouldBlock;
    }

    pub fn isEof(): bool {
        return _ == .UnexpectedEof;
    }
}

/// Representation of an I/O error payload (`Simple`, `SimpleMessage`, `OsCode`, `Custom`).
pub enum ErrorReprKind {
    Simple,
    SimpleMessage,
    Os,
    Custom,
}

/// The error type for I/O operations of `Read`, `Write`, `Seek`, and associated traits.
/// Mirrors `no_std_io2::io::IoError`.
pub struct IoError {
    pub repr: ErrorReprKind,
    pub errorKind: ErrorKind,
    pub msg: []const u8,
    pub osCode: i32,

    /// Create a new I/O error from a known kind and static message.
    pub static fn new(k: ErrorKind, detail: []const u8): IoError {
        return IoError {
            repr: .Custom,
            errorKind: k,
            msg: detail,
            osCode: 0,
        };
    }

    /// Create a simple error from an `ErrorKind` with its default description.
    pub static fn fromKind(k: ErrorKind): IoError {
        return IoError {
            repr: .Simple,
            errorKind: k,
            msg: k.asStr(),
            osCode: 0,
        };
    }

    /// Create a new error with `ErrorKind.Other` and a message.
    pub static fn other(detail: []const u8): IoError {
        return IoError.new(.Other, detail);
    }

    /// Create a new error from an OS error code and mapped `ErrorKind`.
    pub static fn fromRawOsError(code: i32, k: ErrorKind): IoError {
        return IoError {
            repr: .Os,
            errorKind: k,
            msg: k.asStr(),
            osCode: code,
        };
    }

    /// Return the corresponding `ErrorKind` for this error.
    pub fn kind(): ErrorKind {
        return _.errorKind;
    }

    /// Return the error message string.
    pub fn message(): []const u8 {
        return _.msg;
    }

    /// Return the raw OS error code if this error was created from an OS error.
    pub fn rawOsError(): i32? {
        if (_.repr == .Os) return _.osCode;
        return null;
    }

    /// Returns true if the error has kind `k`.
    pub fn isKind(k: ErrorKind): bool {
        return _.errorKind == k;
    }

    pub fn equals(rhs: IoError): bool {
        return _.errorKind == rhs.errorKind and _.osCode == rhs.osCode and std.mem.eql(u8, _.msg, rhs.msg);
    }
}

/// Result of an I/O operation returning `usize` (e.g., `read`, `write`, `copy`).
pub struct SizeResult {
    pub value: usize,
    pub err: IoError?,

    pub static fn ok(v: usize): SizeResult {
        return SizeResult { value: v, err: null };
    }

    pub static fn fail(e: IoError): SizeResult {
        return SizeResult { value: 0, err: e };
    }

    pub static fn failKind(k: ErrorKind): SizeResult {
        return SizeResult { value: 0, err: IoError.fromKind(k) };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn unwrap(): usize {
        return _.value;
    }

    pub fn unwrapOr(defaultVal: usize): usize {
        if (_.err != null) return defaultVal;
        return _.value;
    }
}

/// Result of an I/O operation returning `u64` (e.g., `seek`, `streamPosition`, `copy`).
pub struct U64Result {
    pub value: u64,
    pub err: IoError?,

    pub static fn ok(v: u64): U64Result {
        return U64Result { value: v, err: null };
    }

    pub static fn fail(e: IoError): U64Result {
        return U64Result { value: 0, err: e };
    }

    pub static fn failKind(k: ErrorKind): U64Result {
        return U64Result { value: 0, err: IoError.fromKind(k) };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }

    pub fn unwrap(): u64 {
        return _.value;
    }
}

/// Result of an I/O operation returning `void` (e.g., `readExact`, `writeAll`, `flush`).
pub struct UnitResult {
    pub err: IoError?,

    pub static fn ok(): UnitResult {
        return UnitResult { err: null };
    }

    pub static fn fail(e: IoError): UnitResult {
        return UnitResult { err: e };
    }

    pub static fn failKind(k: ErrorKind): UnitResult {
        return UnitResult { err: IoError.fromKind(k) };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

/// Result of an I/O operation returning a single byte (`u8?`) for `Bytes` iterator.
pub struct ByteResult {
    pub byte: u8?,
    pub err: IoError?,

    pub static fn some(b: u8): ByteResult {
        return ByteResult { byte: b, err: null };
    }

    pub static fn eof(): ByteResult {
        return ByteResult { byte: null, err: null };
    }

    pub static fn fail(e: IoError): ByteResult {
        return ByteResult { byte: null, err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isEof(): bool {
        return _.err == null and _.byte == null;
    }
}

/// Result of `fillBuf` returning a borrowed slice of buffered bytes.
pub struct SliceResult {
    pub slice: []const u8,
    pub err: IoError?,

    pub static fn ok(s: []const u8): SliceResult {
        return SliceResult { slice: s, err: null };
    }

    pub static fn fail(e: IoError): SliceResult {
        return SliceResult { slice: "", err: e };
    }

    pub fn isOk(): bool {
        return _.err == null;
    }

    pub fn isErr(): bool {
        return _.err != null;
    }
}

/// Enumeration of possible methods to seek within an I/O object.
/// Mirrors `no_std_io2::io::SeekFrom`.
pub enum SeekOrigin {
    Start,
    End,
    Current,
}

pub struct SeekFrom {
    pub origin: SeekOrigin,
    pub startPos: u64,
    pub delta: i64,

    pub static fn start(offset: u64): SeekFrom {
        return SeekFrom { origin: .Start, startPos: offset, delta: 0 };
    }

    pub static fn end(offset: i64): SeekFrom {
        return SeekFrom { origin: .End, startPos: 0, delta: offset };
    }

    pub static fn current(offset: i64): SeekFrom {
        return SeekFrom { origin: .Current, startPos: 0, delta: offset };
    }
}

/// Used to signal whether a buffer passed to `Read` has been initialized.
/// Mirrors `no_std_io2::io::Initializer`.
pub struct Initializer {
    isZeroing: bool,

    pub static fn zeroing(): Initializer {
        return Initializer { isZeroing: true };
    }

    pub static fn nop(): Initializer {
        return Initializer { isZeroing: false };
    }

    pub fn shouldInitialize(): bool {
        return _.isZeroing;
    }

    pub fn initialize(buf: []u8) {
        if (_.isZeroing and buf.len > 0) {
            @memset(buf, 0);
        }
    }
}
