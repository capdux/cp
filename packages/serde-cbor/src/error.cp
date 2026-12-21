// Port of `serde_cbor/src/error.rs` — Error categories, codes, and rich
// diagnostic metadata with byte offsets for CBOR serialization/deserialization.

const std = @import("std");

/// Zig/CP error set representing all CBOR failure modes.
export const CborError = error {
    Io,
    ScratchTooSmall,
    EofWhileParsingValue,
    EofWhileParsingArray,
    EofWhileParsingMap,
    LengthOutOfRange,
    InvalidUtf8,
    UnassignedCode,
    UnexpectedCode,
    TrailingData,
    ArrayTooShort,
    ArrayTooLong,
    RecursionLimitExceeded,
    WrongEnumFormat,
    WrongStructFormat,
    IntegerOverflow,
    TypeMismatch,
    MissingField,
    DuplicateKey,
    Message,
    OutOfMemory,
};

/// High-level classification of a CBOR error (mirrors `serde_cbor::error::Category`).
export enum Category {
    /// Failure to read or write bytes on an I/O stream or scratch buffer.
    Io,
    /// Input was not syntactically valid CBOR.
    Syntax,
    /// Input data was semantically incorrect for the target type.
    Data,
    /// Prematurely reached the end of the input data.
    Eof,
}

/// Detailed error code enum mirroring `serde_cbor::error::ErrorCode`.
export enum ErrorCode {
    Message,
    Io,
    ScratchTooSmall,
    EofWhileParsingValue,
    EofWhileParsingArray,
    EofWhileParsingMap,
    LengthOutOfRange,
    InvalidUtf8,
    UnassignedCode,
    UnexpectedCode,
    TrailingData,
    ArrayTooShort,
    ArrayTooLong,
    RecursionLimitExceeded,
    WrongEnumFormat,
    WrongStructFormat,
    IntegerOverflow,
    TypeMismatch,
    MissingField,
    DuplicateKey,
    OutOfMemory,

    /// Converts a `CborError` into its corresponding `ErrorCode`.
    pub static fn fromError(err: CborError) -> ErrorCode {
        return switch (err) {
            CborError.Io => ErrorCode.Io,
            CborError.ScratchTooSmall => ErrorCode.ScratchTooSmall,
            CborError.EofWhileParsingValue => ErrorCode.EofWhileParsingValue,
            CborError.EofWhileParsingArray => ErrorCode.EofWhileParsingArray,
            CborError.EofWhileParsingMap => ErrorCode.EofWhileParsingMap,
            CborError.LengthOutOfRange => ErrorCode.LengthOutOfRange,
            CborError.InvalidUtf8 => ErrorCode.InvalidUtf8,
            CborError.UnassignedCode => ErrorCode.UnassignedCode,
            CborError.UnexpectedCode => ErrorCode.UnexpectedCode,
            CborError.TrailingData => ErrorCode.TrailingData,
            CborError.ArrayTooShort => ErrorCode.ArrayTooShort,
            CborError.ArrayTooLong => ErrorCode.ArrayTooLong,
            CborError.RecursionLimitExceeded => ErrorCode.RecursionLimitExceeded,
            CborError.WrongEnumFormat => ErrorCode.WrongEnumFormat,
            CborError.WrongStructFormat => ErrorCode.WrongStructFormat,
            CborError.IntegerOverflow => ErrorCode.IntegerOverflow,
            CborError.TypeMismatch => ErrorCode.TypeMismatch,
            CborError.MissingField => ErrorCode.MissingField,
            CborError.DuplicateKey => ErrorCode.DuplicateKey,
            CborError.Message => ErrorCode.Message,
            CborError.OutOfMemory => ErrorCode.OutOfMemory,
        };
    }

    /// Converts this `ErrorCode` back into a `CborError`.
    pub fn toError() -> CborError {
        return switch (_) {
            .Io => CborError.Io,
            .ScratchTooSmall => CborError.ScratchTooSmall,
            .EofWhileParsingValue => CborError.EofWhileParsingValue,
            .EofWhileParsingArray => CborError.EofWhileParsingArray,
            .EofWhileParsingMap => CborError.EofWhileParsingMap,
            .LengthOutOfRange => CborError.LengthOutOfRange,
            .InvalidUtf8 => CborError.InvalidUtf8,
            .UnassignedCode => CborError.UnassignedCode,
            .UnexpectedCode => CborError.UnexpectedCode,
            .TrailingData => CborError.TrailingData,
            .ArrayTooShort => CborError.ArrayTooShort,
            .ArrayTooLong => CborError.ArrayTooLong,
            .RecursionLimitExceeded => CborError.RecursionLimitExceeded,
            .WrongEnumFormat => CborError.WrongEnumFormat,
            .WrongStructFormat => CborError.WrongStructFormat,
            .IntegerOverflow => CborError.IntegerOverflow,
            .TypeMismatch => CborError.TypeMismatch,
            .MissingField => CborError.MissingField,
            .DuplicateKey => CborError.DuplicateKey,
            .Message => CborError.Message,
            .OutOfMemory => CborError.OutOfMemory,
        };
    }

    /// Classifies this error code into `Category`.
    pub fn classify() -> Category {
        return switch (_) {
            .Message, .IntegerOverflow, .TypeMismatch, .MissingField, .DuplicateKey => Category.Data,
            .Io, .ScratchTooSmall, .OutOfMemory => Category.Io,
            .EofWhileParsingValue, .EofWhileParsingArray, .EofWhileParsingMap => Category.Eof,
            .LengthOutOfRange,
            .InvalidUtf8,
            .UnassignedCode,
            .UnexpectedCode,
            .TrailingData,
            .ArrayTooShort,
            .ArrayTooLong,
            .RecursionLimitExceeded,
            .WrongEnumFormat,
            .WrongStructFormat => Category.Syntax,
        };
    }

    /// Returns the human-readable description matching upstream `Display for ErrorCode`.
    pub fn description() -> []const u8 {
        return switch (_) {
            .Message => "Unknown error",
            .Io => "Unknown I/O error",
            .ScratchTooSmall => "Scratch buffer too small",
            .EofWhileParsingValue => "EOF while parsing a value",
            .EofWhileParsingArray => "EOF while parsing an array",
            .EofWhileParsingMap => "EOF while parsing a map",
            .LengthOutOfRange => "length out of range",
            .InvalidUtf8 => "invalid UTF-8",
            .UnassignedCode => "unassigned type",
            .UnexpectedCode => "unexpected code",
            .TrailingData => "trailing data",
            .ArrayTooShort => "array too short",
            .ArrayTooLong => "array too long",
            .RecursionLimitExceeded => "recursion limit exceeded",
            .WrongEnumFormat => "wrong enum format",
            .WrongStructFormat => "wrong struct format",
            .IntegerOverflow => "integer overflow",
            .TypeMismatch => "type mismatch",
            .MissingField => "missing required struct field",
            .DuplicateKey => "duplicate map key",
            .OutOfMemory => "out of memory",
        };
    }
}

/// Rich error record carrying `ErrorCode`, byte `offset`, and optional static message.
/// Mirrors `serde_cbor::Error`.
export struct ErrorDetail {
    code: ErrorCode,
    offset: u64,
    msg: ([]const u8)?,

    pub static fn syntax(code: ErrorCode, offset: u64) -> ErrorDetail {
        return ErrorDetail { code: code, offset: offset, msg: null };
    }

    pub static fn io() -> ErrorDetail {
        return ErrorDetail { code: ErrorCode.Io, offset: 0, msg: null };
    }

    pub static fn scratchTooSmall(offset: u64) -> ErrorDetail {
        return ErrorDetail { code: ErrorCode.ScratchTooSmall, offset: offset, msg: null };
    }

    pub static fn eof(offset: u64) -> ErrorDetail {
        return ErrorDetail { code: ErrorCode.EofWhileParsingValue, offset: offset, msg: null };
    }

    pub static fn message(msg: []const u8) -> ErrorDetail {
        return ErrorDetail { code: ErrorCode.Message, offset: 0, msg: msg };
    }

    pub static fn fromError(err: CborError, offset: u64) -> ErrorDetail {
        return ErrorDetail {
            code: ErrorCode.fromError(err),
            offset: offset,
            msg: null,
        };
    }

    /// Byte offset in the input stream where the error occurred.
    pub fn byteOffset() -> u64 {
        return _.offset;
    }

    /// Categorizes the cause of this error.
    pub fn classify() -> Category {
        return _.code.classify();
    }

    pub fn isIo() -> bool {
        return _.classify() == Category.Io;
    }

    pub fn isSyntax() -> bool {
        return _.classify() == Category.Syntax;
    }

    pub fn isData() -> bool {
        return _.classify() == Category.Data;
    }

    pub fn isEof() -> bool {
        return _.classify() == Category.Eof;
    }

    pub fn isScratchTooSmall() -> bool {
        return _.code == ErrorCode.ScratchTooSmall;
    }

    /// Formats the error description into a newly allocated UTF-8 string.
    pub fn formatAlloc(alloc: std.mem.Allocator) -> ![]u8 {
        const text = _.msg orelse _.code.description();
        if (_.offset == 0) {
            return try unsafe { alloc.dupe(u8, text) };
        }
        return try std.fmt.allocPrint(alloc, "{s} at offset {d}", .{ text, _.offset });
    }
}

/// Convenience helper: classifies a `CborError` directly.
export fn classifyError(err: CborError) -> Category {
    return ErrorCode.fromError(err).classify();
}
