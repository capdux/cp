// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: engine.cp — Engine, Config, DecodeEstimate traits, DecodeMetadata, DecodePaddingMode,
// structured DecodeError/DecodeSliceError/EncodeSliceError, padding helpers, and Naive reference engine.

const std = @import("std");
import { Alphabet, PAD_BYTE, INVALID_VALUE } from "./alphabet.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Controls how `'='` pad bytes are handled when decoding Base64 input.
///
/// Every `Engine` supports at least `RequireCanonical` and may also support
/// `Indifferent` and `RequireNone`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecodePaddingMode {
    /// Canonical padding is allowed, as well as fewer padding bytes (including none).
    Indifferent,
    /// Padding must be canonical: 0, 1, or 2 `'='` bytes to complete a 4-byte suffix.
    RequireCanonical,
    /// Padding must be completely absent; any `'='` byte triggers a padding error.
    RequireNone,
}

/// Classification of Base64 decoding failures, mirroring `base64::DecodeError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecodeErrorKind {
    /// An invalid byte was found in the input at `offset` with value `byte`.
    ///
    /// Padding characters (`'='`) interspersed before the final 0..2 suffix bytes also
    /// produce `InvalidByte` at the offset of the offending `'='`.
    InvalidByte,
    /// The input length (in valid Base64 symbols) is invalid (`len % 4 == 1`).
    InvalidLength,
    /// The last non-padding symbol has non-zero unused trailing bits (RFC 4648 Section 3.5).
    InvalidLastSymbol,
    /// Padding did not match the configured `DecodePaddingMode`.
    InvalidPadding,
}

/// Rich decoding error carrying exact offset, offending byte, and length diagnostics.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodeError {
    /// Specific variant of decode failure.
    pub kind: DecodeErrorKind,
    /// Byte offset in input (for `InvalidByte` / `InvalidLastSymbol`) or invalid length (for `InvalidLength`).
    pub offset: usize,
    /// Offending byte value (for `InvalidByte` / `InvalidLastSymbol`), or `0` otherwise.
    pub byte: u8,

    /// Construct `DecodeError::InvalidByte(offset, byte)`.
    pub static fn invalidByte(offset: usize, byte: u8): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.InvalidByte,
            offset: offset,
            byte: byte,
        };
    }

    /// Construct `DecodeError::InvalidLength(len)`.
    pub static fn invalidLength(len: usize): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.InvalidLength,
            offset: len,
            byte: 0,
        };
    }

    /// Construct `DecodeError::InvalidLastSymbol(offset, byte)`.
    pub static fn invalidLastSymbol(offset: usize, byte: u8): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.InvalidLastSymbol,
            offset: offset,
            byte: byte,
        };
    }

    /// Construct `DecodeError::InvalidPadding`.
    pub static fn invalidPadding(): DecodeError {
        return DecodeError {
            kind: DecodeErrorKind.InvalidPadding,
            offset: 0,
            byte: 0,
        };
    }

    /// Returns a static diagnostic summary for this error.
    pub fn message(): []const u8 {
        switch (_.kind) {
            .InvalidByte => return "Invalid symbol in base64 input",
            .InvalidLength => return "Invalid base64 input length",
            .InvalidLastSymbol => return "Invalid last base64 symbol (non-zero trailing bits)",
            .InvalidPadding => return "Invalid base64 padding",
        }
    }

    /// Formats a detailed Rust-compatible `Display` string into `dst`.
    pub fn formatInto(dst: []u8): []const u8 {
        switch (_.kind) {
            .InvalidByte => {
                let s = std.fmt.bufPrint(dst, "Invalid symbol {d}, offset {d}.", .{ _.byte, _.offset }) catch {
                    return _.message();
                };
                return s;
            },
            .InvalidLength => {
                let s = std.fmt.bufPrint(dst, "Invalid input length: {d}", .{ _.offset }) catch {
                    return _.message();
                };
                return s;
            },
            .InvalidLastSymbol => {
                let s = std.fmt.bufPrint(dst, "Invalid last symbol {d}, offset {d}.", .{ _.byte, _.offset }) catch {
                    return _.message();
                };
                return s;
            },
            .InvalidPadding => return "Invalid padding",
        }
    }
}

/// Classification of slice-decoding failures, mirroring `base64::DecodeSliceError`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum DecodeSliceErrorKind {
    /// A Base64 `DecodeError` occurred while decoding the input.
    DecodeError,
    /// The caller-provided output slice was too small to hold the decoded bytes.
    OutputSliceTooSmall,
}

/// Detailed error returned by slice-based decoding operations.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodeSliceError {
    /// Error classification.
    pub kind: DecodeSliceErrorKind,
    /// Underlying `DecodeError` when `kind == DecodeError`.
    pub decode_error: DecodeError,

    /// Wrap a `DecodeError` as a `DecodeSliceError`.
    pub static fn fromDecodeError(e: DecodeError): DecodeSliceError {
        return DecodeSliceError {
            kind: DecodeSliceErrorKind.DecodeError,
            decode_error: e,
        };
    }

    /// Construct `DecodeSliceError::OutputSliceTooSmall`.
    pub static fn outputSliceTooSmall(): DecodeSliceError {
        return DecodeSliceError {
            kind: DecodeSliceErrorKind.OutputSliceTooSmall,
            decode_error: DecodeError.invalidPadding(),
        };
    }

    /// Returns `true` if the error is `OutputSliceTooSmall`.
    pub fn isOutputTooSmall(): bool {
        return _.kind == DecodeSliceErrorKind.OutputSliceTooSmall;
    }

    /// Formats a human-readable diagnostic into `dst`.
    pub fn formatInto(dst: []u8): []const u8 {
        switch (_.kind) {
            .DecodeError => return _.decode_error.formatInto(dst),
            .OutputSliceTooSmall => return "Output slice too small",
        }
    }
}

/// Errors that can occur while encoding into a caller-supplied slice.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum EncodeSliceError {
    /// The provided output slice is too small for the encoded Base64 bytes.
    OutputSliceTooSmall,
}

/// CP error set for `Engine` slice encoding operations.
pub err EngineEncodeErr {
    /// The provided output slice is too small.
    OutputSliceTooSmall,
    /// Integer overflow when calculating encoded length.
    LengthOverflow,
    /// Heap allocation failed.
    OutOfMemory,
}

/// CP error set for `Engine` decoding operations.
pub err EngineDecodeErr {
    /// Encountered a byte outside the configured alphabet (or misplaced `'='`).
    InvalidByte,
    /// Input length is invalid (`len % 4 == 1`).
    InvalidLength,
    /// Trailing bits in the final non-padding symbol are non-zero.
    InvalidLastSymbol,
    /// Padding did not satisfy the configured `DecodePaddingMode`.
    InvalidPadding,
    /// Output slice is too small.
    OutputSliceTooSmall,
    /// Heap allocation failed.
    OutOfMemory,
}

/// Metadata about the result of a decode operation, mirroring `base64::engine::DecodeMetadata`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct DecodeMetadata {
    /// Number of decoded bytes written to the output buffer.
    pub decoded_len: usize,
    /// Offset of the first padding byte (`'='`) encountered in the input, if any.
    pub padding_offset: usize?,

    /// Construct a new `DecodeMetadata`.
    pub static fn new(decoded_bytes: usize, padding_index: usize?): DecodeMetadata {
        return DecodeMetadata {
            decoded_len: decoded_bytes,
            padding_offset: padding_index,
        };
    }
}

/// Structured outcome of `internalDecode`, carrying either `DecodeMetadata` or `DecodeSliceError`.
@[Copy, Clone, PartialEq, Eq, Debug]
pub struct DecodeOutcome {
    /// Whether decoding succeeded.
    pub ok: bool,
    /// Metadata on success.
    pub metadata: DecodeMetadata,
    /// Detailed error on failure.
    pub error_info: DecodeSliceError,

    /// Construct a successful `DecodeOutcome`.
    pub static fn success(meta: DecodeMetadata): DecodeOutcome {
        return DecodeOutcome {
            ok: true,
            metadata: meta,
            error_info: DecodeSliceError.outputSliceTooSmall(),
        };
    }

    /// Construct a failed `DecodeOutcome` from a `DecodeSliceError`.
    pub static fn failure(e: DecodeSliceError): DecodeOutcome {
        return DecodeOutcome {
            ok: false,
            metadata: DecodeMetadata.new(0, null),
            error_info: e,
        };
    }

    /// Construct a failed `DecodeOutcome` directly from a `DecodeError`.
    pub static fn failDecode(e: DecodeError): DecodeOutcome {
        return DecodeOutcome.failure(DecodeSliceError.fromDecodeError(e));
    }

    /// Returns `true` if decoding succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns `true` if decoding failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Converts this outcome into a CP error union returning `DecodeMetadata`.
    pub fn toResult(): EngineDecodeErr!DecodeMetadata {
        if (_.ok) {
            return _.metadata;
        }
        if (_.error_info.kind == DecodeSliceErrorKind.OutputSliceTooSmall) {
            return err.OutputSliceTooSmall;
        }
        switch (_.error_info.decode_error.kind) {
            .InvalidByte => return err.InvalidByte,
            .InvalidLength => return err.InvalidLength,
            .InvalidLastSymbol => return err.InvalidLastSymbol,
            .InvalidPadding => return err.InvalidPadding,
        }
    }
}

/// The minimal level of configuration that all Base64 engines must support.
///
/// Mirrors `base64::engine::Config`.
pub trait Config {
    /// Returns `true` if `'='` padding should be appended after encoded output.
    pub fn encodePadding(): bool;
}

/// Conservative decoded-length estimate produced before decoding begins.
///
/// Mirrors `base64::engine::DecodeEstimate`.
pub trait DecodeEstimate {
    /// Returns a conservative (upper-bound) estimate of decoded byte length,
    /// rounded up to the next complete 3-byte output triple.
    pub fn decodedLenEstimate(): usize;
}

/// Low-level Base64 encoding and decoding engine abstraction.
///
/// Mirrors `base64::engine::Engine`. Higher-level streaming, chunked, display,
/// reader, and writer APIs delegate to implementations of this trait.
pub trait Engine {
    /// Encode `input` bytes into `output` without writing trailing `'='` padding.
    ///
    /// Returns the number of encoded Base64 bytes written.
    pub fn internalEncode(input: []const u8, output: []u8): usize;

    /// Returns a conservative upper bound for the decoded length of `input_len` Base64 bytes.
    pub fn internalDecodedLenEstimate(input_len: usize): usize;

    /// Decode `input` Base64 bytes into `output`, returning `DecodeOutcome` with metadata or error.
    pub fn internalDecode(input: []const u8, output: []u8): DecodeOutcome;

    /// Returns `true` if this engine appends `'='` padding when encoding.
    pub fn encodePadding(): bool;

    /// Encode `input` into `output` including optional padding, returning bytes written.
    pub fn encodeSlice(input: []const u8, output: []u8): EngineEncodeErr!usize;

    /// Decode `input` into `output`, returning bytes written.
    pub fn decodeSlice(input: []const u8, output: []u8): EngineDecodeErr!usize;
}

/// Calculate the exact Base64 encoded length for `bytes_len` raw octets,
/// optionally including `'='` padding.
///
/// Returns `null` if the encoded length would overflow `usize`.
/// Mirrors `base64::encoded_len`.
pub fn engineEncodedLen(bytes_len: usize, padding: bool): usize? {
    let rem = bytes_len % 3;
    let complete_input_chunks = bytes_len / 3;
    let max_usize: usize = ~(0 as usize);
    if (complete_input_chunks > max_usize / 4) {
        return null;
    }
    let complete_chunk_output = complete_input_chunks * 4;
    if (rem > 0) {
        let extra: usize = if (padding) 4 else if (rem == 1) 2 else 3;
        if (complete_chunk_output > max_usize - extra) {
            return null;
        }
        return complete_chunk_output + extra;
    }
    return complete_chunk_output;
}

/// Write 0, 1, or 2 `'='` padding bytes into `output` to pad `unpadded_output_len`
/// up to a multiple of 4.
///
/// Returns the number of padding bytes written.
/// Mirrors `base64::encode::add_padding`.
pub fn addPadding(unpadded_output_len: usize, output: []u8): usize {
    let pad_bytes = (4 - (unpadded_output_len % 4)) % 4;
    let i: usize = 0;
    while (i < pad_bytes) {
        output[i] = PAD_BYTE;
        i += 1;
    }
    return pad_bytes;
}

/// Shared suffix decoder used by both `GeneralPurpose` and `Naive` engines.
///
/// Decodes the final 0..4 Base64 bytes starting at `input_index`, validating
/// padding rules (`DecodePaddingMode`) and RFC 4648 Section 3.5 trailing bits.
/// Mirrors `base64::engine::general_purpose::decode_suffix::decode_suffix`.
pub fn decodeSuffix(
    input: []const u8,
    input_index: usize,
    output: []u8,
    output_index_in: usize,
    decode_table: [256]u8,
    decode_allow_trailing_bits: bool,
    padding_mode: DecodePaddingMode,
): DecodeOutcome {
    let output_index = output_index_in;
    let morsels_in_leftover: usize = 0;
    let padding_bytes_count: usize = 0;
    let first_padding_offset: usize = 0;
    let last_symbol: u8 = 0;
    let morsels: [4]u8 = [0; 4];

    let leftover_index: usize = 0;
    let tail_len = input.len - input_index;
    while (leftover_index < tail_len) {
        let b = input[input_index + leftover_index];
        if (b == PAD_BYTE) {
            // Padding after 0 or 1 characters in the final quad is always InvalidByte.
            if (leftover_index < 2) {
                return DecodeOutcome.failDecode(DecodeError.invalidByte(input_index + leftover_index, b));
            }
            if (padding_bytes_count == 0) {
                first_padding_offset = leftover_index;
            }
            padding_bytes_count += 1;
            leftover_index += 1;
            continue;
        }

        // Non-padding symbol appearing after padding -> report first erroneous padding byte.
        if (padding_bytes_count > 0) {
            return DecodeOutcome.failDecode(DecodeError.invalidByte(input_index + first_padding_offset, PAD_BYTE));
        }

        last_symbol = b;
        let morsel = decode_table[b as usize];
        if (morsel == INVALID_VALUE) {
            return DecodeOutcome.failDecode(DecodeError.invalidByte(input_index + leftover_index, b));
        }
        morsels[morsels_in_leftover] = morsel;
        morsels_in_leftover += 1;
        leftover_index += 1;
    }

    // A non-empty input with only 1 valid trailing symbol has invalid length.
    if (input.len > 0 && morsels_in_leftover < 2) {
        return DecodeOutcome.failDecode(DecodeError.invalidLength(input_index + morsels_in_leftover));
    }

    switch (padding_mode) {
        .Indifferent => {},
        .RequireCanonical => {
            if ((padding_bytes_count + morsels_in_leftover) % 4 != 0) {
                return DecodeOutcome.failDecode(DecodeError.invalidPadding());
            }
        },
        .RequireNone => {
            if (padding_bytes_count > 0) {
                return DecodeOutcome.failDecode(DecodeError.invalidPadding());
            }
        },
    }

    let leftover_bytes_to_append = (morsels_in_leftover * 6) / 8;
    let leftover_num: u32 = ((morsels[0] as u32) << 26)
        | ((morsels[1] as u32) << 20)
        | ((morsels[2] as u32) << 14)
        | ((morsels[3] as u32) << 8);

    let shift_bits: u5 = (leftover_bytes_to_append * 8) as u5;
    let mask: u32 = if (leftover_bytes_to_append >= 4) 0 else (~(0 as u32)) >> shift_bits;
    if (!decode_allow_trailing_bits && (leftover_num & mask) != 0) {
        return DecodeOutcome.failDecode(DecodeError.invalidLastSymbol(
            input_index + morsels_in_leftover - 1,
            last_symbol,
        ));
    }

    let mut_num = leftover_num;
    let i: usize = 0;
    while (i < leftover_bytes_to_append) {
        let hi_byte = ((mut_num >> 24) & 0xFF) as u8;
        mut_num = mut_num << 8;
        if (output_index >= output.len) {
            return DecodeOutcome.failure(DecodeSliceError.outputSliceTooSmall());
        }
        output[output_index] = hi_byte;
        output_index += 1;
        i += 1;
    }

    let pad_off: usize? = if (padding_bytes_count > 0) (input_index + first_padding_offset) else null;
    return DecodeOutcome.success(DecodeMetadata.new(output_index, pad_off));
}

/// Computes the byte length of complete non-terminal 4-byte quads in `input`.
///
/// Leaves the final 1..4 bytes for `decodeSuffix` (so padding in the last quad is
/// handled uniformly). Returns an error if `output_len` is too small for the complete
/// quads or if `input_len_rem == 1` with a trailing invalid non-pad byte.
/// Mirrors `base64::engine::general_purpose::decode::complete_quads_len`.
pub fn completeQuadsLen(
    input: []const u8,
    input_len_rem: usize,
    output_len: usize,
    decode_table: [256]u8,
): DecodeOutcome {
    if (input_len_rem == 1) {
        let last_byte = input[input.len - 1];
        if (last_byte != PAD_BYTE && decode_table[last_byte as usize] == INVALID_VALUE) {
            return DecodeOutcome.failDecode(DecodeError.invalidByte(input.len - 1, last_byte));
        }
    }

    let sub_rem = if (input.len >= input_len_rem) input.len - input_len_rem else 0;
    let complete_len = if (input_len_rem == 0) (if (sub_rem >= 4) sub_rem - 4 else 0) else sub_rem;

    if (output_len < (complete_len / 4) * 3) {
        return DecodeOutcome.failure(DecodeSliceError.outputSliceTooSmall());
    }

    return DecodeOutcome.success(DecodeMetadata.new(complete_len, null));
}

/// Configuration for the `Naive` reference Base64 engine.
///
/// Mirrors `base64::engine::naive::NaiveConfig`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NaiveConfig {
    /// Whether to append `'='` padding when encoding.
    pub encode_padding: bool,
    /// Whether to ignore non-zero unused trailing bits when decoding.
    pub decode_allow_trailing_bits: bool,
    /// Padding validation mode when decoding.
    pub decode_padding_mode: DecodePaddingMode,

    /// Create a canonical RFC 4648 `NaiveConfig`.
    pub static fn canonical(): NaiveConfig {
        return NaiveConfig {
            encode_padding: true,
            decode_allow_trailing_bits: false,
            decode_padding_mode: DecodePaddingMode.RequireCanonical,
        };
    }

    /// Create an unpadded `NaiveConfig`.
    pub static fn noPad(): NaiveConfig {
        return NaiveConfig {
            encode_padding: false,
            decode_allow_trailing_bits: false,
            decode_padding_mode: DecodePaddingMode.RequireNone,
        };
    }
}

impl Config for NaiveConfig {
    pub fn encodePadding(): bool {
        return _.encode_padding;
    }
}

/// Decode-length estimate used by `Naive`, mirroring `base64::engine::naive::NaiveEstimate`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct NaiveEstimate {
    /// Remainder `input_len % 4`.
    pub rem: usize,
    /// Length of input in complete 4-byte chunks.
    pub complete_chunk_len: usize,

    /// Compute a `NaiveEstimate` for `input_len` Base64 bytes.
    pub static fn new(input_len: usize): NaiveEstimate {
        let rem = input_len % 4;
        return NaiveEstimate {
            rem: rem,
            complete_chunk_len: input_len - rem,
        };
    }
}

impl DecodeEstimate for NaiveEstimate {
    pub fn decodedLenEstimate(): usize {
        let extra: usize = if (_.rem > 0) 1 else 0;
        return ((_.complete_chunk_len / 4) + extra) * 3;
    }
}

/// Simple, scalar reference Base64 engine used for differential testing against
/// optimized engines such as `GeneralPurpose`.
///
/// Mirrors `base64::engine::naive::Naive`.
@[Copy, Clone, Debug]
pub struct Naive {
    encode_table: [64]u8,
    decode_table: [256]u8,
    config: NaiveConfig,

    /// Create a new `Naive` engine from an `Alphabet` and `NaiveConfig`.
    pub static fn new(alphabet: Alphabet, config: NaiveConfig): Naive {
        return Naive {
            encode_table: alphabet.buildEncodeTable(),
            decode_table: alphabet.buildDecodeTable(),
            config: config,
        };
    }

    /// Returns the engine configuration.
    pub fn getConfig(): NaiveConfig {
        return _.config;
    }

    /// Encode `input` into a newly allocated byte slice using `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn encodeAlloc(alloc: std.mem.Allocator, input: []const u8): EngineEncodeErr![]u8 {
        let maybe_len = engineEncodedLen(input.len, _.config.encode_padding);
        let encoded_size = maybe_len orelse return err.LengthOverflow;
        let buf = unsafe { alloc.alloc(u8, encoded_size) } catch return err.OutOfMemory;
        let written = _.internalEncode(input, buf);
        if (_.config.encode_padding) {
            * = addPadding(written, buf[written..]);
        }
        return buf;
    }

    /// Decode `input` into a newly allocated byte slice using `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn decodeAlloc(alloc: std.mem.Allocator, input: []const u8): EngineDecodeErr![]u8 {
        let est = NaiveEstimate.new(input.len);
        let cap = est.decodedLenEstimate();
        let buf = unsafe { alloc.alloc(u8, cap) } catch return err.OutOfMemory;
        let outcome = _.internalDecode(input, buf);
        if (!outcome.ok) {
            unsafe { alloc.free(buf); }
            * = outcome.toResult()?;
            return err.InvalidPadding;
        }
        let exact = outcome.metadata.decoded_len;
        if (exact == cap) {
            return buf;
        }
        let shrunk = unsafe { alloc.realloc(buf, exact) } catch {
            return buf[0..exact];
        };
        return shrunk;
    }
}

impl Engine for Naive {
    pub fn internalEncode(input: []const u8, output: []u8): usize {
        let rem = input.len % 3;
        let complete_chunk_len = input.len - rem;
        let in_idx: usize = 0;
        let out_idx: usize = 0;

        while (in_idx + 3 <= complete_chunk_len) {
            let chunk_int: u32 = ((input[in_idx] as u32) << 16)
                | ((input[in_idx + 1] as u32) << 8)
                | (input[in_idx + 2] as u32);
            output[out_idx] = _.encode_table[((chunk_int >> 18) & 0x3F) as usize];
            output[out_idx + 1] = _.encode_table[((chunk_int >> 12) & 0x3F) as usize];
            output[out_idx + 2] = _.encode_table[((chunk_int >> 6) & 0x3F) as usize];
            output[out_idx + 3] = _.encode_table[(chunk_int & 0x3F) as usize];
            in_idx += 3;
            out_idx += 4;
        }

        if (rem == 2) {
            let b0 = input[in_idx] as u32;
            let b1 = input[in_idx + 1] as u32;
            output[out_idx] = _.encode_table[((b0 >> 2) & 0x3F) as usize];
            output[out_idx + 1] = _.encode_table[(((b0 << 4) | (b1 >> 4)) & 0x3F) as usize];
            output[out_idx + 2] = _.encode_table[((b1 << 2) & 0x3F) as usize];
            out_idx += 3;
        } else if (rem == 1) {
            let b0 = input[in_idx] as u32;
            output[out_idx] = _.encode_table[((b0 >> 2) & 0x3F) as usize];
            output[out_idx + 1] = _.encode_table[((b0 << 4) & 0x3F) as usize];
            out_idx += 2;
        }

        return out_idx;
    }

    pub fn internalDecodedLenEstimate(input_len: usize): usize {
        let est = NaiveEstimate.new(input_len);
        return est.decodedLenEstimate();
    }

    pub fn internalDecode(input: []const u8, output: []u8): DecodeOutcome {
        let est = NaiveEstimate.new(input.len);
        let quads_res = completeQuadsLen(input, est.rem, output.len, _.decode_table);
        if (!quads_res.ok) {
            return quads_res;
        }
        let complete_len = quads_res.metadata.decoded_len;

        let in_idx: usize = 0;
        let out_idx: usize = 0;
        while (in_idx < complete_len) {
            let d0 = _.decode_table[input[in_idx] as usize];
            if (d0 == INVALID_VALUE) {
                return DecodeOutcome.failDecode(DecodeError.invalidByte(in_idx, input[in_idx]));
            }
            let d1 = _.decode_table[input[in_idx + 1] as usize];
            if (d1 == INVALID_VALUE) {
                return DecodeOutcome.failDecode(DecodeError.invalidByte(in_idx + 1, input[in_idx + 1]));
            }
            let d2 = _.decode_table[input[in_idx + 2] as usize];
            if (d2 == INVALID_VALUE) {
                return DecodeOutcome.failDecode(DecodeError.invalidByte(in_idx + 2, input[in_idx + 2]));
            }
            let d3 = _.decode_table[input[in_idx + 3] as usize];
            if (d3 == INVALID_VALUE) {
                return DecodeOutcome.failDecode(DecodeError.invalidByte(in_idx + 3, input[in_idx + 3]));
            }

            let decoded_int: u32 = ((d0 as u32) << 18)
                | ((d1 as u32) << 12)
                | ((d2 as u32) << 6)
                | (d3 as u32);
            output[out_idx] = ((decoded_int >> 16) & 0xFF) as u8;
            output[out_idx + 1] = ((decoded_int >> 8) & 0xFF) as u8;
            output[out_idx + 2] = (decoded_int & 0xFF) as u8;
            in_idx += 4;
            out_idx += 3;
        }

        return decodeSuffix(
            input,
            complete_len,
            output,
            out_idx,
            _.decode_table,
            _.config.decode_allow_trailing_bits,
            _.config.decode_padding_mode,
        );
    }

    pub fn encodePadding(): bool {
        return _.config.encode_padding;
    }

    pub fn encodeSlice(input: []const u8, output: []u8): EngineEncodeErr!usize {
        let maybe_len = engineEncodedLen(input.len, _.config.encode_padding);
        let encoded_size = maybe_len orelse return err.LengthOverflow;
        if (output.len < encoded_size) {
            return err.OutputSliceTooSmall;
        }
        let written = _.internalEncode(input, output[0..encoded_size]);
        let pad_bytes = if (_.config.encode_padding) addPadding(written, output[written..encoded_size]) else 0;
        return written + pad_bytes;
    }

    pub fn decodeSlice(input: []const u8, output: []u8): EngineDecodeErr!usize {
        let outcome = _.internalDecode(input, output);
        let meta = outcome.toResult()?;
        return meta.decoded_len;
    }
}
