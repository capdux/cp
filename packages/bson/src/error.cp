// BSON error definitions mirroring upstream `src/error.ts`.
const std = @import("std");

/// Unified error set for all BSON parsing, serialization, type conversion, and EJSON operations.
pub const BSONError = error {
    /// Input buffer is shorter than required for a BSON document or element.
    BufferTooShort,
    /// Document size header is invalid (< 5 bytes or exceeds buffer length).
    InvalidDocumentSize,
    /// Document or CString is missing its required trailing NUL (0x00) byte.
    MissingNullTerminator,
    /// Unknown or unsupported BSON element type byte encountered.
    UnsupportedType,
    /// Invalid UTF-8 byte sequence in string, key, or symbol.
    InvalidUtf8,
    /// Invalid boolean byte (must be 0x00 or 0x01).
    InvalidBoolean,
    /// Invalid string length (negative, zero, or exceeds document bounds).
    InvalidStringLength,
    /// Invalid binary length or malformed subtype-2 inner length.
    InvalidBinaryLength,
    /// Invalid ObjectId hex string or byte length (must be 24 hex chars or 12 bytes).
    InvalidObjectId,
    /// Invalid UUID string or byte length (must be 16 bytes or 32/36 hex chars).
    InvalidUUID,
    /// Invalid Decimal128 string representation or overflow/underflow.
    InvalidDecimal128,
    /// Invalid Long string representation or radix out of range (2..36).
    InvalidLong,
    /// Division or modulo by zero in 64-bit Long arithmetic.
    DivisionByZero,
    /// Invalid RegExp options or NUL byte inside pattern/options.
    InvalidRegExp,
    /// Invalid BSON key (contains NUL byte, starts with `$`, or contains `.` when `check_keys` enabled).
    InvalidKey,
    /// Invalid BSON Binary Vector header, data type, or padding bits.
    InvalidVector,
    /// Invalid or malformed Extended JSON (EJSON) document.
    InvalidEJSON,
    /// Buffer offset out of bounds during read/write.
    OffsetOutOfBounds,
    /// Document exceeds maximum allowed BSON size (16 MiB) or nesting depth.
    SizeExceeded,
    /// Extra trailing bytes after document when `allow_object_smaller_than_buffer_size` is false.
    TrailingBytes,
    /// Memory allocation failure.
    OutOfMemory,
};

/// Human-readable error description for diagnostics and logging.
pub fn errorDescription(err: BSONError): []const u8 {
    return switch (err) {
        BSONError.BufferTooShort => "BSON buffer is shorter than expected",
        BSONError.InvalidDocumentSize => "BSON document size header is out of range",
        BSONError.MissingNullTerminator => "BSON document or CString missing trailing NUL byte",
        BSONError.UnsupportedType => "Unsupported BSON element type byte",
        BSONError.InvalidUtf8 => "Invalid UTF-8 byte sequence in BSON string",
        BSONError.InvalidBoolean => "Invalid BSON boolean byte (expected 0 or 1)",
        BSONError.InvalidStringLength => "Invalid BSON string length",
        BSONError.InvalidBinaryLength => "Invalid BSON binary payload length",
        BSONError.InvalidObjectId => "ObjectId must be a 12-byte buffer or 24-character hex string",
        BSONError.InvalidUUID => "UUID must be a 16-byte buffer or 32/36-character hex string",
        BSONError.InvalidDecimal128 => "Invalid Decimal128 string representation",
        BSONError.InvalidLong => "Invalid 64-bit Long string or radix",
        BSONError.DivisionByZero => "Division by zero in Long arithmetic",
        BSONError.InvalidRegExp => "Invalid BSONRegExp pattern or options",
        BSONError.InvalidKey => "Invalid BSON document key",
        BSONError.InvalidVector => "Invalid BSON Binary Vector encoding",
        BSONError.InvalidEJSON => "Invalid MongoDB Extended JSON (EJSON)",
        BSONError.OffsetOutOfBounds => "BSON buffer offset out of bounds",
        BSONError.SizeExceeded => "BSON document exceeds maximum size or nesting limit",
        BSONError.TrailingBytes => "Unexpected trailing bytes after BSON document",
        BSONError.OutOfMemory => "Out of memory",
    };
}
