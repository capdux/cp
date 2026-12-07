// Error types and structured error diagnostics for MaxMind DB operations,
// ported from maxminddb-rust (src/error.rs).

const std = @import("std");

/// Error set returned by MaxMind DB reader, decoder, and verification APIs.
pub const MaxMindDbError = error {
    /// The database file is structurally invalid, truncated, or corrupted.
    InvalidDatabase,
    /// Metadata marker could not be located in the last 128 KiB of the file.
    MetadataNotFound,
    /// Unsupported binary format major version (expected 2) or record size.
    UnsupportedFormat,
    /// An I/O error occurred while reading a `.mmdb` file from disk.
    IoError,
    /// Error decoding a value from the data section (type mismatch, bad UTF-8, etc.).
    DecodingError,
    /// Pointer cycle, excessive pointer indirection depth, or verification work limit.
    ResourceLimitExceeded,
    /// The provided CIDR network or IP address string is invalid.
    InvalidNetwork,
    /// The provided input argument is invalid for the operation (e.g. IPv6 lookup in IPv4-only DB).
    InvalidInput,
    /// Memory allocation failed.
    OutOfMemory,
};

/// Detailed error category mirroring upstream `MaxMindDbError` enum variants.
pub enum ErrorKind {
    invalid_database,
    io,
    decoding,
    resource_limit,
    invalid_network,
    invalid_input,
}

/// Optional contextual diagnostic payload describing an error's offset and path.
pub struct ErrorDetail {
    pub kind: ErrorKind,
    pub message: []const u8,
    pub offset: usize?,
    pub path: ([]const u8)?,

    pub static fn invalidDatabase(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .invalid_database,
            message: message,
            offset: null,
            path: null,
        };
    }

    pub static fn invalidDatabaseAt(message: []const u8, offset: usize): ErrorDetail {
        return ErrorDetail {
            kind: .invalid_database,
            message: message,
            offset: offset,
            path: null,
        };
    }

    pub static fn decoding(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .decoding,
            message: message,
            offset: null,
            path: null,
        };
    }

    pub static fn decodingAt(message: []const u8, offset: usize): ErrorDetail {
        return ErrorDetail {
            kind: .decoding,
            message: message,
            offset: offset,
            path: null,
        };
    }

    pub static fn decodingAtPath(message: []const u8, offset: usize, path: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .decoding,
            message: message,
            offset: offset,
            path: path,
        };
    }

    pub static fn resourceLimitAt(message: []const u8, offset: usize): ErrorDetail {
        return ErrorDetail {
            kind: .resource_limit,
            message: message,
            offset: offset,
            path: null,
        };
    }

    pub static fn invalidNetwork(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .invalid_network,
            message: message,
            offset: null,
            path: null,
        };
    }

    pub static fn invalidInput(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .invalid_input,
            message: message,
            offset: null,
            path: null,
        };
    }

    /// Translate a section-relative `invalid_database` offset into a file-absolute offset.
    pub fn withOffsetBase(base: usize): ErrorDetail {
        if (_.kind == .invalid_database) {
            if (off := _.offset) {
                return ErrorDetail {
                    kind: _.kind,
                    message: _.message,
                    offset: off + base,
                    path: _.path,
                };
            }
        }
        return _.*;
    }

    /// Format a human-readable error description into an owned string.
    pub fn formatAlloc(alloc: std.mem.Allocator): ![]u8 {
        const prefix: []const u8 = switch (_.kind) {
            .invalid_database => "invalid database",
            .io => "i/o error",
            .decoding => "decoding error",
            .resource_limit => "resource limit exceeded",
            .invalid_network => "invalid network",
            .invalid_input => "invalid input",
        };
        if (off := _.offset) {
            if (p := _.path) {
                return try std.fmt.allocPrint(alloc, "{s} at offset {d} (path: {s}): {s}", .{ prefix, off, p, _.message });
            }
            return try std.fmt.allocPrint(alloc, "{s} at offset {d}: {s}", .{ prefix, off, _.message });
        }
        if (p := _.path) {
            return try std.fmt.allocPrint(alloc, "{s} (path: {s}): {s}", .{ prefix, p, _.message });
        }
        return try std.fmt.allocPrint(alloc, "{s}: {s}", .{ prefix, _.message });
    }
}

/// Human-readable short description for a `MaxMindDbError`.
pub fn errorDescription(err: MaxMindDbError): []const u8 {
    return switch (err) {
        MaxMindDbError.InvalidDatabase => "invalid or corrupted MaxMind DB file",
        MaxMindDbError.MetadataNotFound => "MaxMind DB metadata marker not found",
        MaxMindDbError.UnsupportedFormat => "unsupported MaxMind DB format version or record size",
        MaxMindDbError.IoError => "I/O error reading MaxMind DB file",
        MaxMindDbError.DecodingError => "error decoding MaxMind DB data section",
        MaxMindDbError.ResourceLimitExceeded => "resource or recursion limit exceeded",
        MaxMindDbError.InvalidNetwork => "invalid IP address or CIDR network",
        MaxMindDbError.InvalidInput => "invalid input for MaxMind DB operation",
        MaxMindDbError.OutOfMemory => "out of memory",
    };
}
