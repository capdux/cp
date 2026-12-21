// Error type definitions and checked integer conversion utilities for OpenEXR.
// Ported from crates.io/exr@1.74.3 `src/error.rs`.

const std = @import("std");

/// Error set returned by OpenEXR parsing, validation, compression, and I/O operations.
pub err ExrError {
    /// Reading or writing the file was aborted by the caller (e.g. from a progress callback).
    Aborted,
    /// The contents of the file use a feature not supported by this implementation,
    /// even though the data may be valid OpenEXR.
    NotSupported,
    /// The contents of the image are contradicting, malformed, or insufficient.
    /// Also returned when encountering unexpected end-of-file.
    Invalid,
    /// The underlying byte stream could not be read or written due to an I/O error.
    Io,
    /// Memory allocation failed.
    OutOfMemory,
    /// Unexpected end of input stream while reading required bytes.
    UnexpectedEof,
    /// Integer conversion or arithmetic overflowed valid bounds.
    IntegerOverflow,
    /// Compression or decompression codec reported malformed data.
    CompressionFailed,
    /// Decompression produced a byte count different from the expected uncompressed size.
    DecompressedSizeMismatch,
    /// Invalid OpenEXR magic number or unsupported format version.
    InvalidMagicOrVersion,
    /// Header is missing a required attribute or contains conflicting attributes.
    InvalidHeader,
    /// Channel list is empty, unsorted, or contains duplicate channel names.
    InvalidChannelList,
    /// Data window or display window has invalid or negative dimensions.
    InvalidBounds,
    /// Tile description or mipmap/ripmap level index is invalid.
    InvalidTileDescription,
    /// Chunk coordinates, part index, or byte offset is out of range.
    InvalidChunk,
    /// Deep data is not supported by this operation or has malformed sample counts.
    InvalidDeepData,
    /// Huffman table or bitstream decoding failed in PIZ/DWA codec.
    InvalidHuffmanData,
    /// DWA/DWAA/DWAB section header or channel rule is invalid.
    InvalidDwaData,
}

/// High-level category of an OpenEXR error matching upstream `exr::error::Error`.
pub enum ErrorKind: u8 {
    aborted = 0,
    not_supported = 1,
    invalid = 2,
    io = 3,
}

/// Detailed diagnostic error carrying both the structured kind and a human-readable message.
pub struct ErrorDetail {
    pub kind: ErrorKind,
    pub code: ExrError,
    pub message: []const u8,

    /// Create an `Invalid` error detail with a static message.
    pub static fn invalid(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .invalid,
            code: ExrError.Invalid,
            message: message,
        };
    }

    /// Create a `NotSupported` error detail with a static message.
    pub static fn unsupported(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .not_supported,
            code: ExrError.NotSupported,
            message: message,
        };
    }

    /// Create an `Io` error detail with a static message.
    pub static fn io(message: []const u8): ErrorDetail {
        return ErrorDetail {
            kind: .io,
            code: ExrError.Io,
            message: message,
        };
    }

    /// Create an `Aborted` error detail.
    pub static fn aborted(): ErrorDetail {
        return ErrorDetail {
            kind: .aborted,
            code: ExrError.Aborted,
            message: "cancelled",
        };
    }

    /// Create an `ErrorDetail` from an `ExrError` code with a default description.
    pub static fn fromError(err: ExrError): ErrorDetail {
        switch (err) {
            .Aborted => return ErrorDetail.aborted(),
            .NotSupported => return ErrorDetail.unsupported("unsupported OpenEXR feature"),
            .Io => return ErrorDetail.io("I/O error"),
            .OutOfMemory => return ErrorDetail.io("out of memory"),
            .UnexpectedEof => return ErrorDetail.invalid("reference to missing bytes"),
            .IntegerOverflow => return ErrorDetail.invalid("integer conversion failed: value out of range"),
            .CompressionFailed => return ErrorDetail.invalid("compression or decompression failed"),
            .DecompressedSizeMismatch => return ErrorDetail.invalid("decompressed byte size mismatch"),
            .InvalidMagicOrVersion => return ErrorDetail.invalid("invalid OpenEXR magic number or version"),
            .InvalidHeader => return ErrorDetail.invalid("invalid OpenEXR header"),
            .InvalidChannelList => return ErrorDetail.invalid("invalid channel list"),
            .InvalidBounds => return ErrorDetail.invalid("invalid integer bounds"),
            .InvalidTileDescription => return ErrorDetail.invalid("invalid tile description"),
            .InvalidChunk => return ErrorDetail.invalid("invalid chunk data"),
            .InvalidDeepData => return ErrorDetail.invalid("invalid deep data"),
            .InvalidHuffmanData => return ErrorDetail.invalid("invalid Huffman coded data"),
            .InvalidDwaData => return ErrorDetail.invalid("invalid DWA compressed data"),
            .Invalid => return ErrorDetail.invalid("invalid OpenEXR data"),
        }
    }

    /// Format this error into an allocated message string.
    pub fn formatAlloc(allocator: std.mem.Allocator): ([]u8) ! ExrError {
        const prefix: []const u8 = switch (_.kind) {
            .aborted => "cancelled: ",
            .not_supported => "not supported: ",
            .invalid => "invalid: ",
            .io => "io error: ",
        };
        const out = unsafe { allocator.alloc(u8, prefix.len + _.message.len) } catch return ExrError.OutOfMemory;
        @memcpy(out[0..prefix.len], prefix);
        @memcpy(out[prefix.len..], _.message);
        return out;
    }
}

/// Optional diagnostic sink for callers that want detailed error messages in addition to `ExrError`.
pub struct ErrorContext {
    pub last_error: ErrorDetail?,

    pub static fn init(): ErrorContext {
        return ErrorContext { last_error: null };
    }

    pub fn setInvalid(*_, message: []const u8): ExrError {
        _.last_error = ErrorDetail.invalid(message);
        return ExrError.Invalid;
    }

    pub fn setUnsupported(*_, message: []const u8): ExrError {
        _.last_error = ErrorDetail.unsupported(message);
        return ExrError.NotSupported;
    }

    pub fn setIo(*_, message: []const u8): ExrError {
        _.last_error = ErrorDetail.io(message);
        return ExrError.Io;
    }

    pub fn clear(*_) {
        _.last_error = null;
    }
}

/// Map a Zig error (such as from `std.fs` or `std.mem.Allocator`) to `ExrError`.
pub fn mapIoError(is_eof: bool): ExrError {
    if (is_eof) return ExrError.UnexpectedEof;
    return ExrError.Io;
}

/// Typically used during decoding. Convert a non-negative `i32` to `usize`.
/// Returns `ExrError.Invalid` on negative values.
pub fn i32ToUsize(value: i32): usize ! ExrError {
    if (value < 0) return ExrError.Invalid;
    return value as usize;
}

/// Typically used during decoding with a custom diagnostic context.
pub fn i32ToUsizeCtx(value: i32, ctx: *ErrorContext?, msg: []const u8): usize ! ExrError {
    if (value < 0) {
        if (c := ctx) {
            return c.setInvalid(msg);
        }
        return ExrError.Invalid;
    }
    return value as usize;
}

/// Typically used during encoding. Convert `usize` to `u32`, returning error on overflow.
pub fn usizeToU32(value: usize): u32 ! ExrError {
    if (value > (std.math.maxInt(u32) as usize)) return ExrError.IntegerOverflow;
    return value as u32;
}

/// Typically used during encoding. Convert `usize` to `u16`, returning error on overflow.
pub fn usizeToU16(value: usize): u16 ! ExrError {
    if (value > (std.math.maxInt(u16) as usize)) return ExrError.IntegerOverflow;
    return value as u16;
}

/// Typically used during decoding. Convert `u64` to `usize`, returning error on overflow.
pub fn u64ToUsize(value: u64): usize ! ExrError {
    if (value > (std.math.maxInt(usize) as u64)) return ExrError.NotSupported;
    return value as usize;
}

/// Typically used during decoding. Convert `u32` to `usize`, returning error on overflow.
pub fn u32ToUsize(value: u32): usize ! ExrError {
    if ((value as u64) > (std.math.maxInt(usize) as u64)) return ExrError.NotSupported;
    return value as usize;
}

/// Typically used during encoding. Convert `usize` to `i32`, returning error on overflow.
pub fn usizeToI32(value: usize): i32 ! ExrError {
    if (value > (std.math.maxInt(i32) as usize)) return ExrError.IntegerOverflow;
    return value as i32;
}

/// Typically used during encoding. Convert `usize` to `u64`, returning error on overflow.
pub fn usizeToU64(value: usize): u64 ! ExrError {
    return value as u64;
}

/// Convert `i64` to `usize`, returning error on negative or overflow.
pub fn i64ToUsize(value: i64): usize ! ExrError {
    if (value < 0) return ExrError.Invalid;
    const u: u64 = value as u64;
    if (u > (std.math.maxInt(usize) as u64)) return ExrError.NotSupported;
    return u as usize;
}

/// Convert `usize` to `u8`, returning error on overflow.
pub fn usizeToU8(value: usize): u8 ! ExrError {
    if (value > 255) return ExrError.IntegerOverflow;
    return value as u8;
}

/// Checked addition of two `usize` values.
pub fn checkedAddUsize(a: usize, b: usize): usize ! ExrError {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Checked multiplication of two `usize` values.
pub fn checkedMulUsize(a: usize, b: usize): usize ! ExrError {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Checked subtraction of two `usize` values.
pub fn checkedSubUsize(a: usize, b: usize): usize ! ExrError {
    if (b > a) return ExrError.IntegerOverflow;
    return a - b;
}

/// Checked addition of two `i32` values.
pub fn checkedAddI32(a: i32, b: i32): i32 ! ExrError {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Checked subtraction of two `i32` values.
pub fn checkedSubI32(a: i32, b: i32): i32 ! ExrError {
    const res = @subWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Checked multiplication of two `i32` values.
pub fn checkedMulI32(a: i32, b: i32): i32 ! ExrError {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Checked addition of two `u64` values.
pub fn checkedAddU64(a: u64, b: u64): u64 ! ExrError {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Checked multiplication of two `u64` values.
pub fn checkedMulU64(a: u64, b: u64): u64 ! ExrError {
    const res = @mulWithOverflow(a, b);
    if (res[1] != 0) return ExrError.IntegerOverflow;
    return res[0];
}

/// Validate that `count * elem_size` does not exceed `max_bytes` (prevents OOM on malformed inputs).
pub fn validateAllocSize(count: usize, elem_size: usize, max_bytes: usize): usize ! ExrError {
    const total = checkedMulUsize(count, elem_size) catch return ExrError.Invalid;
    if (total > max_bytes) return ExrError.Invalid;
    return total;
}

/// Return a human-readable string description of an `ExrError`.
pub fn errorName(err: ExrError): []const u8 {
    return ErrorDetail.fromError(err).message;
}
