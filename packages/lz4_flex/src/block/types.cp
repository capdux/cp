// Source: crates.io/lz4_flex (https://github.com/PSeitz/lz4_flex)
/// Core LZ4 Block Format constants, error types, and size-header helpers
/// (1:1 port of Rust `lz4_flex::block` core definitions).
///
/// As defined in <https://github.com/lz4/lz4/blob/dev/doc/lz4_Block_format.md>.

import { readU32LE } from "cap:bin";

/// Maximum sliding-window lookback size (64 KiB).
pub const WINDOW_SIZE: usize = 64 * 1024;

/// End-of-block restriction: the last match must start at least 12 bytes before the end of block.
///
/// As a consequence, an independent block < 13 bytes cannot be compressed, because the match must
/// copy at least one prior byte.
pub const MFLIMIT: usize = 12;

/// The last 5 bytes of input are always literals.
pub const LAST_LITERALS: usize = 5;

/// Due to how the compression loop is arranged, we end matches 6 bytes before the end,
/// 1 more than required by the spec (`LAST_LITERALS + 1`).
pub const END_OFFSET: usize = LAST_LITERALS + 1;

/// Minimum length of a compressible block (`MFLIMIT + 1` for the token).
pub const LZ4_MIN_LENGTH: usize = MFLIMIT + 1;

/// Log2 of maximum match distance (16 bits -> 65535).
pub const MAXD_LOG: usize = 16;

/// Maximum addressable backward match distance (65535 bytes).
pub const MAX_DISTANCE: usize = 65535;

/// Lower 4-bit mask for the match length nibble inside a token byte (`0b1111` / `15`).
pub const MATCH_LENGTH_MASK: u32 = 15;

/// The minimum length of a duplicate match (4 bytes).
pub const MINMATCH: usize = 4;

/// Safe distance threshold for fast-loop decoding.
pub const FASTLOOP_SAFE_DISTANCE: usize = 64;

/// Switch threshold for choosing 16-bit vs 32-bit hash table entries (`64KB + MFLIMIT - 1`).
pub const LZ4_64KLIMIT: usize = (64 * 1024) + (MFLIMIT - 1);

/// Display trait for formatting error messages as human-readable strings.
pub trait Display {
    /// Returns a human-readable description of this value.
    fn description(): string;
}

/// Tag identifying the specific `DecompressError` variant.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecompressErrorKind {
    /// The provided output buffer is too small.
    OutputTooSmall,
    /// Literal slice is out of bounds of the compressed input.
    LiteralOutOfBounds,
    /// Expected another byte from the compressed stream, but none was found.
    ExpectedAnotherByte,
    /// Match offset is 0 (invalid in LZ4).
    OffsetZero,
    /// Deduplication offset is out of bounds (not contained in the output/dictionary buffer).
    OffsetOutOfBounds,
}

/// An error representing invalid compressed data or insufficient output capacity.
///
/// Mirrors `lz4_flex::block::DecompressError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecompressError {
    /// Specific error variant.
    pub kind: DecompressErrorKind,
    /// Minimum expected output size (populated when `kind == .OutputTooSmall`).
    pub expected: usize = 0,
    /// Actual output buffer capacity (populated when `kind == .OutputTooSmall`).
    pub actual: usize = 0,

    /// Constructs `DecompressError::OutputTooSmall { expected, actual }`.
    pub static fn outputTooSmall(expected: usize, actual: usize): DecompressError {
        return DecompressError{
            kind: .OutputTooSmall,
            expected: expected,
            actual: actual,
        };
    }

    /// Constructs `DecompressError::LiteralOutOfBounds`.
    pub static fn literalOutOfBounds(): DecompressError {
        return DecompressError{ kind: .LiteralOutOfBounds };
    }

    /// Constructs `DecompressError::ExpectedAnotherByte`.
    pub static fn expectedAnotherByte(): DecompressError {
        return DecompressError{ kind: .ExpectedAnotherByte };
    }

    /// Constructs `DecompressError::OffsetZero`.
    pub static fn offsetZero(): DecompressError {
        return DecompressError{ kind: .OffsetZero };
    }

    /// Constructs `DecompressError::OffsetOutOfBounds`.
    pub static fn offsetOutOfBounds(): DecompressError {
        return DecompressError{ kind: .OffsetOutOfBounds };
    }
}

impl Display for DecompressError {
    fn description(): string {
        match (_.kind) {
            .OutputTooSmall => return "provided output is too small for the decompressed data",
            .LiteralOutOfBounds => return "literal is out of bounds of the input",
            .ExpectedAnotherByte => return "expected another byte, found none",
            .OffsetZero => return "0 is not a valid match offset",
            .OffsetOutOfBounds => return "the offset to copy is not contained in the decompressed buffer",
        }
    }
}

/// Errors that can happen during block compression.
///
/// Mirrors `lz4_flex::block::CompressError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum CompressError {
    /// The provided output buffer is too small.
    OutputTooSmall,
}

impl Display for CompressError {
    fn description(): string {
        match (_) {
            .OutputTooSmall => return "output is too small for the compressed data, use getMaximumOutputSize to reserve enough space",
        }
    }
}

/// Result of a block compression operation returning written byte count or `CompressError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct CompressResult {
    /// True if compression succeeded.
    pub is_ok: bool,
    /// Number of compressed bytes written when `is_ok == true`.
    pub value: usize = 0,
    /// Error code when `is_ok == false`.
    pub err: CompressError = .OutputTooSmall,

    /// Creates a successful `CompressResult`.
    pub static fn ok(n: usize): CompressResult {
        return CompressResult{ is_ok: true, value: n };
    }

    /// Creates a failed `CompressResult`.
    pub static fn fail(e: CompressError): CompressResult {
        return CompressResult{ is_ok: false, err: e };
    }

    /// Unwraps the written byte count or panics on error.
    pub fn unwrap(): usize {
        if (!_.is_ok) {
            @panic("CompressResult.unwrap() called on error");
        }
        return _.value;
    }
}

/// Result of a block decompression operation returning written byte count or `DecompressError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecompressResult {
    /// True if decompression succeeded.
    pub is_ok: bool,
    /// Number of decompressed bytes written when `is_ok == true`.
    pub value: usize = 0,
    /// Error detail when `is_ok == false`.
    pub err: DecompressError = DecompressError.expectedAnotherByte(),

    /// Creates a successful `DecompressResult`.
    pub static fn ok(n: usize): DecompressResult {
        return DecompressResult{ is_ok: true, value: n };
    }

    /// Creates a failed `DecompressResult`.
    pub static fn fail(e: DecompressError): DecompressResult {
        return DecompressResult{ is_ok: false, err: e };
    }

    /// Unwraps the decompressed byte count or panics on error.
    pub fn unwrap(): usize {
        if (!_.is_ok) {
            @panic("DecompressResult.unwrap() called on error");
        }
        return _.value;
    }
}

/// Result of parsing a 4-byte little-endian uncompressed size prefix via `uncompressedSize`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct UncompressedSizeResult {
    /// True if the 4-byte header was present and parsed.
    pub is_ok: bool,
    /// Uncompressed length decoded from the first 4 little-endian bytes.
    pub size: usize = 0,
    /// Remaining compressed payload slice after the 4-byte prefix.
    pub rest: []const u8 = "",
    /// Error detail when `is_ok == false`.
    pub err: DecompressError = DecompressError.expectedAnotherByte(),

    /// Creates a successful `UncompressedSizeResult`.
    pub static fn ok(size: usize, rest: []const u8): UncompressedSizeResult {
        return UncompressedSizeResult{
            is_ok: true,
            size: size,
            rest: rest,
        };
    }

    /// Creates a failed `UncompressedSizeResult`.
    pub static fn fail(e: DecompressError): UncompressedSizeResult {
        return UncompressedSizeResult{
            is_ok: false,
            err: e,
        };
    }
}

/// Reads the first 4 bytes of `input` as a little-endian `u32` uncompressed length and returns
/// `(uncompressed_size, rest_of_input)`.
///
/// Mirrors `lz4_flex::block::uncompressed_size`.
/// Can be used in conjunction with `decompressSizePrepended`.
pub fn uncompressedSize(input: []const u8): UncompressedSizeResult {
    const size_opt = readU32LE(input, 0);
    if (size_opt == null) {
        return UncompressedSizeResult.fail(DecompressError.expectedAnotherByte());
    }
    const sz: usize = @as(usize, size_opt.?);
    return UncompressedSizeResult.ok(sz, input[4..input.len]);
}
