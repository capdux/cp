// lzma-rust2/src/error.cp
// Structured error types matching crates.io/lzma-rust2@0.26.0 (src/lib.rs & src/no_std.rs).

const std = @import("std");

/// Error categories produced by LZMA / LZMA2 / XZ / LZIP / Filter operations.
pub enum LzmaErrorKind: u8 {
    Ok = 0,
    InvalidInput = 1,
    InvalidData = 2,
    CorruptInput = 3,
    UnexpectedEof = 4,
    UnsupportedProperties = 5,
    UnsupportedFilter = 6,
    UnsupportedCheck = 7,
    ChecksumMismatch = 8,
    DictSizeTooSmall = 9,
    DictSizeTooLarge = 10,
    RangeCoderError = 11,
    InvalidHeader = 12,
    InvalidFooter = 13,
    InvalidIndex = 14,
    BufferTooSmall = 15,
    OutOfMemory = 16,
}

/// Zig error set for `lzma-rust2` operations.
pub const LzmaErrorSet = error {
    InvalidInput,
    InvalidData,
    CorruptInput,
    UnexpectedEof,
    UnsupportedProperties,
    UnsupportedFilter,
    UnsupportedCheck,
    ChecksumMismatch,
    DictSizeTooSmall,
    DictSizeTooLarge,
    RangeCoderError,
    InvalidHeader,
    InvalidFooter,
    InvalidIndex,
    BufferTooSmall,
    OutOfMemory,
};

/// Rich diagnostic error record.
pub struct LzmaError {
    pub kind: LzmaErrorKind,
    pub detail: []const u8,

    pub static fn ok(): LzmaError {
        return LzmaError { kind: LzmaErrorKind.Ok, detail: "" };
    }

    pub static fn init(kind: LzmaErrorKind, detail: []const u8): LzmaError {
        return LzmaError { kind: kind, detail: detail };
    }

    pub fn isOk(): bool {
        return _.kind == LzmaErrorKind.Ok;
    }

    pub fn message(): []const u8 {
        if (_.detail.len > 0) return _.detail;
        return switch (_.kind) {
            LzmaErrorKind.Ok => "ok",
            LzmaErrorKind.InvalidInput => "invalid input parameter",
            LzmaErrorKind.InvalidData => "invalid compressed data",
            LzmaErrorKind.CorruptInput => "corrupt LZMA stream",
            LzmaErrorKind.UnexpectedEof => "unexpected end of compressed stream",
            LzmaErrorKind.UnsupportedProperties => "unsupported LZMA properties (lc/lp/pb)",
            LzmaErrorKind.UnsupportedFilter => "unsupported XZ filter ID",
            LzmaErrorKind.UnsupportedCheck => "unsupported XZ integrity check type",
            LzmaErrorKind.ChecksumMismatch => "integrity checksum mismatch",
            LzmaErrorKind.DictSizeTooSmall => "dictionary size below minimum",
            LzmaErrorKind.DictSizeTooLarge => "dictionary size exceeds maximum",
            LzmaErrorKind.RangeCoderError => "range coder state invalid",
            LzmaErrorKind.InvalidHeader => "invalid container header",
            LzmaErrorKind.InvalidFooter => "invalid container footer",
            LzmaErrorKind.InvalidIndex => "invalid XZ index",
            LzmaErrorKind.BufferTooSmall => "output buffer too small",
            LzmaErrorKind.OutOfMemory => "out of memory",
        };
    }

    pub fn toErrorSet(): LzmaErrorSet {
        return switch (_.kind) {
            LzmaErrorKind.Ok => LzmaErrorSet.InvalidData,
            LzmaErrorKind.InvalidInput => LzmaErrorSet.InvalidInput,
            LzmaErrorKind.InvalidData => LzmaErrorSet.InvalidData,
            LzmaErrorKind.CorruptInput => LzmaErrorSet.CorruptInput,
            LzmaErrorKind.UnexpectedEof => LzmaErrorSet.UnexpectedEof,
            LzmaErrorKind.UnsupportedProperties => LzmaErrorSet.UnsupportedProperties,
            LzmaErrorKind.UnsupportedFilter => LzmaErrorSet.UnsupportedFilter,
            LzmaErrorKind.UnsupportedCheck => LzmaErrorSet.UnsupportedCheck,
            LzmaErrorKind.ChecksumMismatch => LzmaErrorSet.ChecksumMismatch,
            LzmaErrorKind.DictSizeTooSmall => LzmaErrorSet.DictSizeTooSmall,
            LzmaErrorKind.DictSizeTooLarge => LzmaErrorSet.DictSizeTooLarge,
            LzmaErrorKind.RangeCoderError => LzmaErrorSet.RangeCoderError,
            LzmaErrorKind.InvalidHeader => LzmaErrorSet.InvalidHeader,
            LzmaErrorKind.InvalidFooter => LzmaErrorSet.InvalidFooter,
            LzmaErrorKind.InvalidIndex => LzmaErrorSet.InvalidIndex,
            LzmaErrorKind.BufferTooSmall => LzmaErrorSet.BufferTooSmall,
            LzmaErrorKind.OutOfMemory => LzmaErrorSet.OutOfMemory,
        };
    }
}

export {
    LzmaErrorKind,
    LzmaErrorSet,
    LzmaError,
};
