//! Error handling for `lzma-rs`.

const std = @import("std");

/// Library error set mirroring upstream `lzma_rs::error::Error`.
pub const Error = error{
    /// Underlying I/O or unexpected end-of-stream error.
    IoError,
    /// Not enough bytes to complete the LZMA header.
    HeaderTooShort,
    /// Invalid or corrupt LZMA / LZMA2 stream data.
    LzmaError,
    /// Invalid or corrupt XZ container data or checksum mismatch.
    XzError,
    /// Memory allocation failure.
    OutOfMemory,
};

/// Detailed error category mirroring upstream `Error` variants.
pub enum ErrorKind {
    IoError,
    HeaderTooShort,
    LzmaError,
    XzError,
    OutOfMemory,

    pub static fn fromError(e: Error) -> ErrorKind {
        return switch (e) {
            error.IoError => ErrorKind.IoError,
            error.HeaderTooShort => ErrorKind.HeaderTooShort,
            error.LzmaError => ErrorKind.LzmaError,
            error.XzError => ErrorKind.XzError,
            error.OutOfMemory => ErrorKind.OutOfMemory,
        };
    }

    pub fn prefix() -> []const u8 {
        return switch (_.*) {
            .IoError => "io error",
            .HeaderTooShort => "header too short",
            .LzmaError => "lzma error",
            .XzError => "xz error",
            .OutOfMemory => "out of memory",
        };
    }
}

/// Returns a human-readable description for an `lzma-rs` error.
pub fn errorDescription(e: Error) -> []const u8 {
    return switch (e) {
        error.IoError => "io error: unexpected end of input or stream I/O failure",
        error.HeaderTooShort => "header too short: not enough bytes to complete header",
        error.LzmaError => "lzma error: invalid LZMA/LZMA2 stream or limit exceeded",
        error.XzError => "xz error: invalid XZ stream structure or checksum mismatch",
        error.OutOfMemory => "out of memory: allocator failed",
    };
}
