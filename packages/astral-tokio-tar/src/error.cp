// Structured error types for astral-tokio-tar archive parsing, building, and unpacking.
const std = @import("std");

/// Error set for fallible TAR operations.
pub const TarErr = error{
    UnexpectedEof,
    InvalidHeader,
    InvalidChecksum,
    InvalidOctal,
    InvalidNumericField,
    InvalidPaxExtension,
    InvalidPaxDecimal,
    InvalidUtf8,
    PathTooLong,
    PathContainsNul,
    PathTraversal,
    AbsolutePathRejected,
    ExternalSymlinkRejected,
    UnsupportedEntryType,
    SparseMapMalformed,
    AlreadyFinished,
    EntryNotFound,
    AlreadyExists,
    NotADirectory,
    OutOfBounds,
    OutOfMemory,
    IoError,
};

/// High-level category for `TarError` diagnostics.
pub const TarErrorKind = enum(u8) {
    Header = 0,
    Checksum = 1,
    Pax = 2,
    PathSecurity = 3,
    Sparse = 4,
    Builder = 5,
    Unpack = 6,
    Io = 7,

    pub fn label(): []const u8 {
        return switch (_) {
            .Header => "header",
            .Checksum => "checksum",
            .Pax => "pax",
            .PathSecurity => "path_security",
            .Sparse => "sparse",
            .Builder => "builder",
            .Unpack => "unpack",
            .Io => "io",
        };
    }
};

/// Rich error context pairing a description with an error category and optional archive offset.
pub const TarError = struct {
    kind: TarErrorKind,
    desc: []const u8,
    offset: u64?,

    pub static fn new(kind: TarErrorKind, desc: []const u8): TarError {
        return TarError {
            kind: kind,
            desc: desc,
            offset: null,
        };
    }

    pub static fn atOffset(kind: TarErrorKind, desc: []const u8, offset: u64): TarError {
        return TarError {
            kind: kind,
            desc: desc,
            offset: offset,
        };
    }

    pub static fn other(desc: []const u8): TarError {
        return TarError.new(.Io, desc);
    }

    pub fn format(buf: []u8): ![]const u8 {
        if (off := _.offset) {
            return std.fmt.bufPrint(buf, "tar [{s}] at offset {d}: {s}", .{ _.kind.label(), off, _.desc });
        }
        return std.fmt.bufPrint(buf, "tar [{s}]: {s}", .{ _.kind.label(), _.desc });
    }
};

/// Maps a `TarErr` error value to a human-readable diagnostic string.
pub fn describeTarErr(e: TarErr): []const u8 {
    return switch (e) {
        error.UnexpectedEof => "unexpected end of TAR archive",
        error.InvalidHeader => "invalid 512-byte TAR header",
        error.InvalidChecksum => "TAR header checksum mismatch",
        error.InvalidOctal => "invalid octal numeric field in TAR header",
        error.InvalidNumericField => "invalid binary or numeric field in TAR header",
        error.InvalidPaxExtension => "malformed PAX extended header record",
        error.InvalidPaxDecimal => "invalid decimal value in PAX extension",
        error.InvalidUtf8 => "invalid UTF-8 string in TAR header or PAX record",
        error.PathTooLong => "path exceeds TAR header field capacity",
        error.PathContainsNul => "path contains embedded NUL byte",
        error.PathTraversal => "path traversal ('..') rejected during unpack",
        error.AbsolutePathRejected => "absolute path rejected during unpack",
        error.ExternalSymlinkRejected => "symlink target escapes extraction root",
        error.UnsupportedEntryType => "unsupported TAR entry type",
        error.SparseMapMalformed => "malformed GNU/PAX sparse map",
        error.AlreadyFinished => "TAR builder has already been finished",
        error.EntryNotFound => "entry not found in TAR archive",
        error.AlreadyExists => "target file already exists and overwrite is disabled",
        error.NotADirectory => "parent path component is not a directory",
        error.OutOfBounds => "read or seek offset out of bounds",
        error.OutOfMemory => "out of memory",
        error.IoError => "I/O error",
    };
}
