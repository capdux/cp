// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Output/input slice wrappers (`OutputBuffer`, `InputWrapper`), `TINFLStatus`, and
/// `DecompressError` for the inflate decompressor.
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/inflate/output_buffer.rs` + status/error
/// definitions from `src/inflate/mod.rs`).

import { Vec } from "cap:collections";
import {
    FEATURE_WITH_ALLOC,
    FEATURE_BLOCK_BOUNDARY,
    FEATURE_RUSTC_DEP_OF_STD,
} from "./shared.cp";

pub const TINFL_STATUS_FAILED_CANNOT_MAKE_PROGRESS: i32 = -4;
pub const TINFL_STATUS_BAD_PARAM: i32 = -3;
pub const TINFL_STATUS_ADLER32_MISMATCH: i32 = -2;
pub const TINFL_STATUS_FAILED: i32 = -1;
pub const TINFL_STATUS_DONE: i32 = 0;
pub const TINFL_STATUS_NEEDS_MORE_INPUT: i32 = 1;
pub const TINFL_STATUS_HAS_MORE_OUTPUT: i32 = 2;
@cfg(FEATURE_BLOCK_BOUNDARY)
pub const TINFL_STATUS_BLOCK_BOUNDARY: i32 = 3;

/// Return status codes from the inflate decompressor.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum TINFLStatus: i8 {
    /// More input data was expected, but the caller indicated that there was no more data, so the
    /// input stream is likely truncated.
    FailedCannotMakeProgress = -4,

    /// The output buffer is an invalid size; consider the `flags` parameter.
    BadParam = -3,

    /// The decompression went fine, but the Adler-32 checksum did not match the one
    /// provided in the header.
    Adler32Mismatch = -2,

    /// Failed to decompress due to invalid data.
    Failed = -1,

    /// Finished decompression without issues.
    /// Indicates the end of the compressed stream has been reached.
    Done = 0,

    /// The decompressor needs more input data to continue decompressing.
    NeedsMoreInput = 1,

    /// There is still pending data that didn't fit in the output buffer.
    HasMoreOutput = 2,

    /// Reached the end of a deflate block, and the start of the next block.
    /// Only returned when `TINFL_FLAG_STOP_ON_BLOCK_BOUNDARY` is set.
    @cfg(FEATURE_BLOCK_BOUNDARY)
    BlockBoundary = 3,
}

/// Convert a raw `i32` status code into a `TINFLStatus`, returning `null` if unknown.
pub fn tinfl_status_from_i32(value: i32): TINFLStatus? {
    return switch (value) {
        TINFL_STATUS_FAILED_CANNOT_MAKE_PROGRESS => TINFLStatus.FailedCannotMakeProgress,
        TINFL_STATUS_BAD_PARAM => TINFLStatus.BadParam,
        TINFL_STATUS_ADLER32_MISMATCH => TINFLStatus.Adler32Mismatch,
        TINFL_STATUS_FAILED => TINFLStatus.Failed,
        TINFL_STATUS_DONE => TINFLStatus.Done,
        TINFL_STATUS_NEEDS_MORE_INPUT => TINFLStatus.NeedsMoreInput,
        TINFL_STATUS_HAS_MORE_OUTPUT => TINFLStatus.HasMoreOutput,
        3 => TINFLStatus.BlockBoundary,
        else => null,
    };
}

/// Human-readable description of a `TINFLStatus` (mirrors `Display for DecompressError`).
pub fn tinfl_status_description(status: TINFLStatus): string {
    return switch (status) {
        .FailedCannotMakeProgress => "Truncated input stream",
        .BadParam => "Invalid output buffer size",
        .Adler32Mismatch => "Adler32 checksum mismatch",
        .Failed => "Invalid input data",
        .Done => "",
        .NeedsMoreInput => "Truncated input stream",
        .HasMoreOutput => "Output size exceeded the specified limit",
        .BlockBoundary => "Reached end of a deflate block",
    };
}

/// Struct returned when `decompress_to_vec*` functions fail.
///
/// Mirrors `crate::inflate::DecompressError`.
@cfg(FEATURE_WITH_ALLOC)
pub struct DecompressError {
    /// Decompressor status on failure. See `TINFLStatus` for details.
    pub status: TINFLStatus = TINFLStatus.Failed;
    /// The partially decompressed data if any.
    pub output: Vec<u8>;

    /// Human-readable error message matching `Display for DecompressError`.
    pub fn message(): string {
        return tinfl_status_description(_.status);
    }
}

/// Result union returned by `decompress_to_vec*` functions.
@cfg(FEATURE_WITH_ALLOC)
pub union DecompressVecResult {
    Ok: Vec<u8>,
    Err: DecompressError,

    /// Returns `true` if decompression succeeded.
    pub fn is_ok(): bool {
        return switch (_) {
            .Ok => true,
            .Err => false,
        };
    }

    /// Returns `true` if decompression failed.
    pub fn is_err(): bool {
        return switch (_) {
            .Ok => false,
            .Err => true,
        };
    }
}

/// A wrapper for the output slice used when decompressing.
///
/// Using this rather than a generic cursor lets us implement the writing methods directly on
/// the buffer and use a `usize` position.
pub struct OutputBuffer {
    slice: []u8;
    pos: usize = 0;

    /// Create an `OutputBuffer` wrapping `slice` starting at `initial_pos`.
    pub static fn from_slice_and_pos(slice: []u8, initial_pos: usize): OutputBuffer {
        return OutputBuffer{
            slice: slice,
            pos: initial_pos,
        };
    }

    /// Return the current write cursor position.
    pub fn position(): usize {
        return _.pos;
    }

    /// Set the current write cursor position.
    pub fn set_position(*_, new_pos: usize) {
        _.pos = new_pos;
    }

    /// Write a single byte at the current position and increment the cursor.
    /// Assumes there is space available.
    pub fn write_byte(*_, byte: u8) {
        _.slice[_.pos] = byte;
        _.pos += 1;
    }

    /// Copy `data` to the current position and advance the cursor.
    /// Assumes there is space available.
    pub fn write_slice(*_, data: []const u8) {
        const len = data.len;
        let i: usize = 0;
        while (i < len) {
            _.slice[_.pos + i] = data[i];
            i += 1;
        }
        _.pos += len;
    }

    /// Return the number of bytes remaining in the output slice.
    pub fn bytes_left(): usize {
        return _.slice.len - _.pos;
    }

    /// Return a read-only view of the underlying output slice.
    pub fn get_ref(): []const u8 {
        return _.slice;
    }

    /// Return a mutable view of the underlying output slice.
    pub fn get_mut(*_): []u8 {
        return _.slice;
    }
}

/// A lightweight wrapper for the input slice used when decompressing.
@[Copy, Clone]
pub struct InputWrapper {
    slice: []const u8;

    /// Return the remaining unread input bytes.
    pub fn as_slice(): []const u8 {
        return _.slice;
    }

    /// Construct an `InputWrapper` over `slice`.
    pub static fn from_slice(slice: []const u8): InputWrapper {
        return InputWrapper{ slice: slice };
    }

    /// Advance the input slice forward by `steps` bytes.
    pub fn advance(*_, steps: usize) {
        _.slice = _.slice[steps..];
    }

    /// Read and consume the next byte, or return `null` if empty.
    pub fn read_byte(*_): u8? {
        if (_.slice.len == 0) {
            return null;
        }
        const b = _.slice[0];
        _.slice = _.slice[1..];
        return b;
    }

    /// Read and consume 4 little-endian bytes as a `u32`.
    pub fn read_u32_le(*_): u32 {
        let ret: u32 = 0;
        if (_.slice.len >= 4) {
            const b0 = _.slice[0] as u32;
            const b1 = _.slice[1] as u32;
            const b2 = _.slice[2] as u32;
            const b3 = _.slice[3] as u32;
            ret = b0 | (b1 << 8) | (b2 << 16) | (b3 << 24);
        }
        _.slice = _.slice[4..];
        return ret;
    }

    /// Return the number of unread bytes remaining.
    pub fn bytes_left(): usize {
        return _.slice.len;
    }
}
