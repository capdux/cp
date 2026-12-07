// FST error types and diagnostic formatting (mirroring fst/src/error.rs and raw/error.rs).
const std = @import("std");

pub error FstError {
    /// FST binary format version does not match supported `VERSION`.
    VersionMismatch,
    /// Input bytes are too short or structurally malformed.
    FormatInvalid,
    /// Duplicate key inserted into a Map/Builder where duplicates are disallowed.
    DuplicateKey,
    /// Key inserted out of lexicographical order.
    OutOfOrder,
    /// Input FST was built with an older format that lacks a checksum.
    ChecksumMissing,
    /// Stored CRC32C checksum does not match computed checksum.
    ChecksumMismatch,
    /// Memory allocation failed.
    OutOfMemory,
    /// Levenshtein automaton exceeded maximum DFA state limit.
    TooManyStates,
    /// Requested Levenshtein edit distance exceeds supported maximum (2).
    DistanceTooLarge,
}

/// Detailed diagnostic context for FST construction or verification errors.
pub struct ErrorDetail {
    pub kind: ErrorKind,
    pub expected_u64: u64,
    pub got_u64: u64,
    pub size: usize,

    pub static fn versionMismatch(expected: u64, got: u64): ErrorDetail {
        return ErrorDetail {
            kind: .VersionMismatch,
            expected_u64: expected,
            got_u64: got,
            size: 0,
        };
    }

    pub static fn formatInvalid(size: usize): ErrorDetail {
        return ErrorDetail {
            kind: .FormatInvalid,
            expected_u64: 0,
            got_u64: 0,
            size: size,
        };
    }

    pub static fn checksumMismatch(expected: u32, got: u32): ErrorDetail {
        return ErrorDetail {
            kind: .ChecksumMismatch,
            expected_u64: @as(u64, expected),
            got_u64: @as(u64, got),
            size: 0,
        };
    }

    pub fn description(): []const u8 {
        return switch (_.kind) {
            .VersionMismatch => "FST binary version mismatch",
            .FormatInvalid => "invalid or truncated FST binary format",
            .DuplicateKey => "duplicate key inserted into FST builder",
            .OutOfOrder => "key inserted out of lexicographical order",
            .ChecksumMissing => "FST does not contain a checksum",
            .ChecksumMismatch => "FST CRC32C checksum mismatch",
            .TooManyStates => "Levenshtein DFA exceeded maximum state count",
            .DistanceTooLarge => "Levenshtein edit distance exceeds maximum supported",
        };
    }
}

pub enum ErrorKind {
    VersionMismatch,
    FormatInvalid,
    DuplicateKey,
    OutOfOrder,
    ChecksumMissing,
    ChecksumMismatch,
    TooManyStates,
    DistanceTooLarge,
}
