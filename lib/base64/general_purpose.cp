// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: general_purpose.cp — Portable unrolled GeneralPurpose Base64 engine, config, estimate,
// 32-byte unrolled fast encode/decode loops, and standard RFC 4648 engine presets.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    Alphabet,
    ALPHABET_STANDARD,
    ALPHABET_URL_SAFE,
    ALPHABET_CRYPT,
    ALPHABET_BCRYPT,
    ALPHABET_IMAP_MUTF7,
    ALPHABET_BIN_HEX,
    PAD_BYTE,
    INVALID_VALUE,
} from "./alphabet.cp";
import {
    Config,
    DecodeEstimate,
    DecodeError,
    DecodeMetadata,
    DecodeOutcome,
    DecodePaddingMode,
    DecodeSliceError,
    Engine,
    EngineDecodeErr,
    EngineEncodeErr,
    addPadding,
    completeQuadsLen,
    decodeSuffix,
    engineEncodedLen,
} from "./engine.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Number of 6-byte input / 8-byte output blocks processed per fast encode iteration.
const BLOCKS_PER_FAST_LOOP: usize = 4;

/// Unrolled decode input chunk size (32 Base64 bytes -> 24 raw bytes).
const UNROLLED_INPUT_CHUNK_SIZE: usize = 32;

/// Unrolled decode output chunk size (24 raw bytes).
const UNROLLED_OUTPUT_CHUNK_SIZE: usize = 24;

/// Returns a 64-byte table mapping a 6-bit index to its ASCII symbol in `alphabet`.
pub fn encodeTable(alphabet: Alphabet): [64]u8 {
    return alphabet.buildEncodeTable();
}

/// Returns a 256-byte table mapping ASCII bytes to 6-bit values or `INVALID_VALUE`.
pub fn decodeTable(alphabet: Alphabet): [256]u8 {
    return alphabet.buildDecodeTable();
}

/// Reads 8 bytes from `s` starting at `offset` in big-endian byte order into a `u64`.
fn readU64Be(s: []const u8, offset: usize): u64 {
    return ((s[offset] as u64) << 56)
        | ((s[offset + 1] as u64) << 48)
        | ((s[offset + 2] as u64) << 40)
        | ((s[offset + 3] as u64) << 32)
        | ((s[offset + 4] as u64) << 24)
        | ((s[offset + 5] as u64) << 16)
        | ((s[offset + 6] as u64) << 8)
        | (s[offset + 7] as u64);
}

/// Conservative decoded-length estimate for `GeneralPurpose`.
///
/// Mirrors `base64::engine::general_purpose::GeneralPurposeEstimate`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GeneralPurposeEstimate {
    /// Remainder `encoded_len % 4`.
    pub rem: usize,
    /// Conservative decoded byte count: `((encoded_len / 4) + (rem > 0)) * 3`.
    pub conservative_decoded_len: usize,

    /// Create a new `GeneralPurposeEstimate` for `encoded_len` Base64 bytes.
    pub static fn new(encoded_len: usize): GeneralPurposeEstimate {
        let rem = encoded_len % 4;
        let extra: usize = if (rem > 0) 1 else 0;
        return GeneralPurposeEstimate {
            rem: rem,
            conservative_decoded_len: ((encoded_len / 4) + extra) * 3,
        };
    }
}

impl DecodeEstimate for GeneralPurposeEstimate {
    pub fn decodedLenEstimate(): usize {
        return _.conservative_decoded_len;
    }
}

/// Decode 8 bytes of Base64 input into 6 bytes of raw output.
///
/// Writes only 6 bytes into `output[out_offset .. out_offset + 6]`.
/// Mirrors `base64::engine::general_purpose::decode::decode_chunk_8`.
pub fn decodeChunk8(
    input: []const u8,
    in_offset: usize,
    index_at_start: usize,
    decode_table: [256]u8,
    output: []u8,
    out_offset: usize,
): DecodeOutcome {
    let m0 = decode_table[input[in_offset] as usize];
    if (m0 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start, input[in_offset]));
    }
    let accum: u64 = (m0 as u64) << 58;

    let m1 = decode_table[input[in_offset + 1] as usize];
    if (m1 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 1, input[in_offset + 1]));
    }
    accum = accum | ((m1 as u64) << 52);

    let m2 = decode_table[input[in_offset + 2] as usize];
    if (m2 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 2, input[in_offset + 2]));
    }
    accum = accum | ((m2 as u64) << 46);

    let m3 = decode_table[input[in_offset + 3] as usize];
    if (m3 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 3, input[in_offset + 3]));
    }
    accum = accum | ((m3 as u64) << 40);

    let m4 = decode_table[input[in_offset + 4] as usize];
    if (m4 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 4, input[in_offset + 4]));
    }
    accum = accum | ((m4 as u64) << 34);

    let m5 = decode_table[input[in_offset + 5] as usize];
    if (m5 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 5, input[in_offset + 5]));
    }
    accum = accum | ((m5 as u64) << 28);

    let m6 = decode_table[input[in_offset + 6] as usize];
    if (m6 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 6, input[in_offset + 6]));
    }
    accum = accum | ((m6 as u64) << 22);

    let m7 = decode_table[input[in_offset + 7] as usize];
    if (m7 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 7, input[in_offset + 7]));
    }
    accum = accum | ((m7 as u64) << 16);

    output[out_offset] = ((accum >> 56) & 0xFF) as u8;
    output[out_offset + 1] = ((accum >> 48) & 0xFF) as u8;
    output[out_offset + 2] = ((accum >> 40) & 0xFF) as u8;
    output[out_offset + 3] = ((accum >> 32) & 0xFF) as u8;
    output[out_offset + 4] = ((accum >> 24) & 0xFF) as u8;
    output[out_offset + 5] = ((accum >> 16) & 0xFF) as u8;

    return DecodeOutcome.success(DecodeMetadata.new(6, null));
}

/// Decode 4 bytes of Base64 input into 3 bytes of raw output.
///
/// Writes only 3 bytes into `output[out_offset .. out_offset + 3]`.
/// Mirrors `base64::engine::general_purpose::decode::decode_chunk_4`.
pub fn decodeChunk4(
    input: []const u8,
    in_offset: usize,
    index_at_start: usize,
    decode_table: [256]u8,
    output: []u8,
    out_offset: usize,
): DecodeOutcome {
    let m0 = decode_table[input[in_offset] as usize];
    if (m0 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start, input[in_offset]));
    }
    let accum: u32 = (m0 as u32) << 26;

    let m1 = decode_table[input[in_offset + 1] as usize];
    if (m1 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 1, input[in_offset + 1]));
    }
    accum = accum | ((m1 as u32) << 20);

    let m2 = decode_table[input[in_offset + 2] as usize];
    if (m2 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 2, input[in_offset + 2]));
    }
    accum = accum | ((m2 as u32) << 14);

    let m3 = decode_table[input[in_offset + 3] as usize];
    if (m3 == INVALID_VALUE) {
        return DecodeOutcome.failDecode(DecodeError.invalidByte(index_at_start + 3, input[in_offset + 3]));
    }
    accum = accum | ((m3 as u32) << 8);

    output[out_offset] = ((accum >> 24) & 0xFF) as u8;
    output[out_offset + 1] = ((accum >> 16) & 0xFF) as u8;
    output[out_offset + 2] = ((accum >> 8) & 0xFF) as u8;

    return DecodeOutcome.success(DecodeMetadata.new(3, null));
}

/// Unrolled portable decode helper mirroring `base64::engine::general_purpose::decode::decode_helper`.
///
/// Processes 32-byte Base64 blocks via 4x `decodeChunk8`, remaining complete non-terminal
/// 4-byte quads via `decodeChunk4`, and the terminal 0..4 byte suffix via `decodeSuffix`.
pub fn decodeHelper(
    input: []const u8,
    estimate: GeneralPurposeEstimate,
    output: []u8,
    decode_table: [256]u8,
    decode_allow_trailing_bits: bool,
    padding_mode: DecodePaddingMode,
): DecodeOutcome {
    let quads_res = completeQuadsLen(input, estimate.rem, output.len, decode_table);
    if (!quads_res.ok) {
        return quads_res;
    }
    let input_complete_nonterminal_quads_len = quads_res.metadata.decoded_len;

    let after_unrolled_len = input_complete_nonterminal_quads_len % UNROLLED_INPUT_CHUNK_SIZE;
    let input_unrolled_loop_len = input_complete_nonterminal_quads_len - after_unrolled_len;

    let in_idx: usize = 0;
    let out_idx: usize = 0;
    while (in_idx < input_unrolled_loop_len) {
        let r0 = decodeChunk8(input, in_idx, in_idx, decode_table, output, out_idx);
        if (!r0.ok) return r0;
        let r1 = decodeChunk8(input, in_idx + 8, in_idx + 8, decode_table, output, out_idx + 6);
        if (!r1.ok) return r1;
        let r2 = decodeChunk8(input, in_idx + 16, in_idx + 16, decode_table, output, out_idx + 12);
        if (!r2.ok) return r2;
        let r3 = decodeChunk8(input, in_idx + 24, in_idx + 24, decode_table, output, out_idx + 18);
        if (!r3.ok) return r3;
        in_idx += UNROLLED_INPUT_CHUNK_SIZE;
        out_idx += UNROLLED_OUTPUT_CHUNK_SIZE;
    }

    while (in_idx < input_complete_nonterminal_quads_len) {
        let r = decodeChunk4(input, in_idx, in_idx, decode_table, output, out_idx);
        if (!r.ok) return r;
        in_idx += 4;
        out_idx += 3;
    }

    return decodeSuffix(
        input,
        input_complete_nonterminal_quads_len,
        output,
        out_idx,
        decode_table,
        decode_allow_trailing_bits,
        padding_mode,
    );
}

/// Configuration parameters for `GeneralPurpose` encoding and decoding.
///
/// Mirrors `base64::engine::general_purpose::GeneralPurposeConfig`.
/// Use `CONFIG_PAD` and `CONFIG_NO_PAD` for common RFC 4648 settings, or customize
/// via `withEncodePadding`, `withDecodeAllowTrailingBits`, and `withDecodePaddingMode`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct GeneralPurposeConfig {
    /// Whether `'='` padding bytes are appended when encoding.
    pub encode_padding: bool,
    /// Whether non-zero trailing bits in the final symbol are accepted when decoding.
    pub decode_allow_trailing_bits: bool,
    /// Padding requirement when decoding.
    pub decode_padding_mode: DecodePaddingMode,

    /// Create a default RFC 4648 config: `encode_padding = true`,
    /// `decode_allow_trailing_bits = false`, `decode_padding_mode = RequireCanonical`.
    pub static fn new(): GeneralPurposeConfig {
        return GeneralPurposeConfig {
            encode_padding: true,
            decode_allow_trailing_bits: false,
            decode_padding_mode: DecodePaddingMode.RequireCanonical,
        };
    }

    /// Alias for `new()`, mirroring Rust `Default::default()`.
    pub static fn default(): GeneralPurposeConfig {
        return GeneralPurposeConfig.new();
    }

    /// Return a copy of this config with `encode_padding` set to `padding`.
    pub fn withEncodePadding(padding: bool): GeneralPurposeConfig {
        return GeneralPurposeConfig {
            encode_padding: padding,
            decode_allow_trailing_bits: _.decode_allow_trailing_bits,
            decode_padding_mode: _.decode_padding_mode,
        };
    }

    /// Return a copy of this config with `decode_allow_trailing_bits` set to `allow`.
    pub fn withDecodeAllowTrailingBits(allow: bool): GeneralPurposeConfig {
        return GeneralPurposeConfig {
            encode_padding: _.encode_padding,
            decode_allow_trailing_bits: allow,
            decode_padding_mode: _.decode_padding_mode,
        };
    }

    /// Return a copy of this config with `decode_padding_mode` set to `mode`.
    pub fn withDecodePaddingMode(mode: DecodePaddingMode): GeneralPurposeConfig {
        return GeneralPurposeConfig {
            encode_padding: _.encode_padding,
            decode_allow_trailing_bits: _.decode_allow_trailing_bits,
            decode_padding_mode: mode,
        };
    }
}

impl Config for GeneralPurposeConfig {
    pub fn encodePadding(): bool {
        return _.encode_padding;
    }
}

/// A portable, high-throughput Base64 engine mirroring `base64::engine::general_purpose::GeneralPurpose`.
///
/// - Uses portable 64-bit word reads (24 input bytes -> 32 Base64 bytes per iteration) with no
///   architecture-specific SIMD requirements.
/// - Supports arbitrary custom `Alphabet`s and `GeneralPurposeConfig` padding/trailing-bit policies.
@[Copy, Clone, Debug]
pub struct GeneralPurpose {
    /// 64-byte encode lookup table.
    pub encode_table: [64]u8,
    /// 256-byte O(1) decode lookup table.
    pub decode_table: [256]u8,
    /// Engine configuration.
    pub config: GeneralPurposeConfig,

    /// Create a `GeneralPurpose` engine from an `Alphabet` and `GeneralPurposeConfig`.
    pub static fn new(alphabet: Alphabet, config: GeneralPurposeConfig): GeneralPurpose {
        return GeneralPurpose {
            encode_table: encodeTable(alphabet),
            decode_table: decodeTable(alphabet),
            config: config,
        };
    }

    /// Returns the engine's configuration.
    pub fn getConfig(): GeneralPurposeConfig {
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

    /// Append encoded Base64 bytes for `input` onto `out`.
    @cfg(FEATURE_ALLOC)
    pub fn encodeString(alloc: std.mem.Allocator, input: []const u8, out: *OwnedBytes): EngineEncodeErr!void {
        * = alloc;
        let maybe_len = engineEncodedLen(input.len, _.config.encode_padding);
        let encoded_size = maybe_len orelse return err.LengthOverflow;
        if (encoded_size == 0) {
            return;
        }
        let start = out.len;
        out.reserve(encoded_size) catch return err.OutOfMemory;
        let written = _.internalEncode(input, out.buf[start..start + encoded_size]);
        if (_.config.encode_padding) {
            * = addPadding(written, out.buf[start + written..start + encoded_size]);
        }
        out.len = start + encoded_size;
        out.items = out.buf[0..out.len];
    }

    /// Decode `input` into a newly allocated byte slice using `alloc`.
    @cfg(FEATURE_ALLOC)
    pub fn decodeAlloc(alloc: std.mem.Allocator, input: []const u8): EngineDecodeErr![]u8 {
        let est = GeneralPurposeEstimate.new(input.len);
        let cap = est.decodedLenEstimate();
        let buf = unsafe { alloc.alloc(u8, cap) } catch return err.OutOfMemory;
        let outcome = decodeHelper(
            input,
            est,
            buf,
            _.decode_table,
            _.config.decode_allow_trailing_bits,
            _.config.decode_padding_mode,
        );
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

    /// Decode `input` and append the decoded bytes onto `buffer`.
    @cfg(FEATURE_ALLOC)
    pub fn decodeVec(alloc: std.mem.Allocator, input: []const u8, buffer: *OwnedBytes): EngineDecodeErr!void {
        * = alloc;
        let start_len = buffer.len;
        let est = GeneralPurposeEstimate.new(input.len);
        let est_len = est.decodedLenEstimate();
        if (est_len == 0) {
            let outcome = decodeHelper(
                input,
                est,
                buffer.items[start_len..start_len],
                _.decode_table,
                _.config.decode_allow_trailing_bits,
                _.config.decode_padding_mode,
            );
            * = outcome.toResult()?;
            return;
        }
        buffer.reserve(est_len) catch return err.OutOfMemory;
        let outcome = decodeHelper(
            input,
            est,
            buffer.buf[start_len..start_len + est_len],
            _.decode_table,
            _.config.decode_allow_trailing_bits,
            _.config.decode_padding_mode,
        );
        if (!outcome.ok) {
            buffer.len = start_len;
            buffer.items = if (start_len == 0) buffer.buf[0..0] else buffer.buf[0..start_len];
            * = outcome.toResult()?;
            return;
        }
        buffer.len = start_len + outcome.metadata.decoded_len;
        buffer.items = if (buffer.len == 0) buffer.buf[0..0] else buffer.buf[0..buffer.len];
    }
}

impl Engine for GeneralPurpose {
    pub fn internalEncode(input: []const u8, output: []u8): usize {
        let input_index: usize = 0;
        let output_index: usize = 0;
        const low_six: u64 = 0x3F;
        const fast_span: usize = BLOCKS_PER_FAST_LOOP * 6 + 2; // 26 bytes required per fast step

        if (input.len > fast_span) {
            let last_fast_index = input.len - fast_span;
            while (input_index <= last_fast_index) {
                let w0 = readU64Be(input, input_index);
                output[output_index] = _.encode_table[((w0 >> 58) & low_six) as usize];
                output[output_index + 1] = _.encode_table[((w0 >> 52) & low_six) as usize];
                output[output_index + 2] = _.encode_table[((w0 >> 46) & low_six) as usize];
                output[output_index + 3] = _.encode_table[((w0 >> 40) & low_six) as usize];
                output[output_index + 4] = _.encode_table[((w0 >> 34) & low_six) as usize];
                output[output_index + 5] = _.encode_table[((w0 >> 28) & low_six) as usize];
                output[output_index + 6] = _.encode_table[((w0 >> 22) & low_six) as usize];
                output[output_index + 7] = _.encode_table[((w0 >> 16) & low_six) as usize];

                let w1 = readU64Be(input, input_index + 6);
                output[output_index + 8] = _.encode_table[((w1 >> 58) & low_six) as usize];
                output[output_index + 9] = _.encode_table[((w1 >> 52) & low_six) as usize];
                output[output_index + 10] = _.encode_table[((w1 >> 46) & low_six) as usize];
                output[output_index + 11] = _.encode_table[((w1 >> 40) & low_six) as usize];
                output[output_index + 12] = _.encode_table[((w1 >> 34) & low_six) as usize];
                output[output_index + 13] = _.encode_table[((w1 >> 28) & low_six) as usize];
                output[output_index + 14] = _.encode_table[((w1 >> 22) & low_six) as usize];
                output[output_index + 15] = _.encode_table[((w1 >> 16) & low_six) as usize];

                let w2 = readU64Be(input, input_index + 12);
                output[output_index + 16] = _.encode_table[((w2 >> 58) & low_six) as usize];
                output[output_index + 17] = _.encode_table[((w2 >> 52) & low_six) as usize];
                output[output_index + 18] = _.encode_table[((w2 >> 46) & low_six) as usize];
                output[output_index + 19] = _.encode_table[((w2 >> 40) & low_six) as usize];
                output[output_index + 20] = _.encode_table[((w2 >> 34) & low_six) as usize];
                output[output_index + 21] = _.encode_table[((w2 >> 28) & low_six) as usize];
                output[output_index + 22] = _.encode_table[((w2 >> 22) & low_six) as usize];
                output[output_index + 23] = _.encode_table[((w2 >> 16) & low_six) as usize];

                let w3 = readU64Be(input, input_index + 18);
                output[output_index + 24] = _.encode_table[((w3 >> 58) & low_six) as usize];
                output[output_index + 25] = _.encode_table[((w3 >> 52) & low_six) as usize];
                output[output_index + 26] = _.encode_table[((w3 >> 46) & low_six) as usize];
                output[output_index + 27] = _.encode_table[((w3 >> 40) & low_six) as usize];
                output[output_index + 28] = _.encode_table[((w3 >> 34) & low_six) as usize];
                output[output_index + 29] = _.encode_table[((w3 >> 28) & low_six) as usize];
                output[output_index + 30] = _.encode_table[((w3 >> 22) & low_six) as usize];
                output[output_index + 31] = _.encode_table[((w3 >> 16) & low_six) as usize];

                output_index += BLOCKS_PER_FAST_LOOP * 8;
                input_index += BLOCKS_PER_FAST_LOOP * 6;
            }
        }

        const low_six_u8: u8 = 0x3F;
        let rem = input.len % 3;
        let start_of_rem = input.len - rem;

        while (input_index < start_of_rem) {
            let b0 = input[input_index];
            let b1 = input[input_index + 1];
            let b2 = input[input_index + 2];
            output[output_index] = _.encode_table[(b0 >> 2) as usize];
            output[output_index + 1] = _.encode_table[(((b0 << 4) | (b1 >> 4)) & low_six_u8) as usize];
            output[output_index + 2] = _.encode_table[(((b1 << 2) | (b2 >> 6)) & low_six_u8) as usize];
            output[output_index + 3] = _.encode_table[(b2 & low_six_u8) as usize];
            input_index += 3;
            output_index += 4;
        }

        if (rem == 2) {
            let b0 = input[start_of_rem];
            let b1 = input[start_of_rem + 1];
            output[output_index] = _.encode_table[(b0 >> 2) as usize];
            output[output_index + 1] = _.encode_table[(((b0 << 4) | (b1 >> 4)) & low_six_u8) as usize];
            output[output_index + 2] = _.encode_table[((b1 << 2) & low_six_u8) as usize];
            output_index += 3;
        } else if (rem == 1) {
            let b0 = input[start_of_rem];
            output[output_index] = _.encode_table[(b0 >> 2) as usize];
            output[output_index + 1] = _.encode_table[((b0 << 4) & low_six_u8) as usize];
            output_index += 2;
        }

        return output_index;
    }

    pub fn internalDecodedLenEstimate(input_len: usize): usize {
        let est = GeneralPurposeEstimate.new(input_len);
        return est.decodedLenEstimate();
    }

    pub fn internalDecode(input: []const u8, output: []u8): DecodeOutcome {
        let est = GeneralPurposeEstimate.new(input.len);
        return decodeHelper(
            input,
            est,
            output,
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

/// Include `'='` padding bytes when encoding, and require canonical padding when decoding.
///
/// Mirrors `base64::engine::general_purpose::PAD`.
pub const CONFIG_PAD: GeneralPurposeConfig = GeneralPurposeConfig.new();

/// Omit `'='` padding when encoding, and reject padding when decoding.
///
/// Mirrors `base64::engine::general_purpose::NO_PAD`.
pub const CONFIG_NO_PAD: GeneralPurposeConfig = GeneralPurposeConfig {
    encode_padding: false,
    decode_allow_trailing_bits: false,
    decode_padding_mode: DecodePaddingMode.RequireNone,
};

/// A `GeneralPurpose` engine using `ALPHABET_STANDARD` and `CONFIG_PAD`.
pub const ENGINE_STANDARD: GeneralPurpose = GeneralPurpose.new(ALPHABET_STANDARD, CONFIG_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_STANDARD` and `CONFIG_NO_PAD`.
pub const ENGINE_STANDARD_NO_PAD: GeneralPurpose = GeneralPurpose.new(ALPHABET_STANDARD, CONFIG_NO_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_URL_SAFE` and `CONFIG_PAD`.
pub const ENGINE_URL_SAFE: GeneralPurpose = GeneralPurpose.new(ALPHABET_URL_SAFE, CONFIG_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_URL_SAFE` and `CONFIG_NO_PAD`.
pub const ENGINE_URL_SAFE_NO_PAD: GeneralPurpose = GeneralPurpose.new(ALPHABET_URL_SAFE, CONFIG_NO_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_CRYPT` and `CONFIG_NO_PAD`.
pub const ENGINE_CRYPT: GeneralPurpose = GeneralPurpose.new(ALPHABET_CRYPT, CONFIG_NO_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_BCRYPT` and `CONFIG_NO_PAD`.
pub const ENGINE_BCRYPT: GeneralPurpose = GeneralPurpose.new(ALPHABET_BCRYPT, CONFIG_NO_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_IMAP_MUTF7` and `CONFIG_NO_PAD`.
pub const ENGINE_IMAP_MUTF7: GeneralPurpose = GeneralPurpose.new(ALPHABET_IMAP_MUTF7, CONFIG_NO_PAD);

/// A `GeneralPurpose` engine using `ALPHABET_BIN_HEX` and `CONFIG_NO_PAD`.
pub const ENGINE_BIN_HEX: GeneralPurpose = GeneralPurpose.new(ALPHABET_BIN_HEX, CONFIG_NO_PAD);

/// Self-verification suite mirroring `base64::engine::general_purpose::decode::tests`.
@cfg(FEATURE_STD)
pub fn verifyGeneralPurposeSuite(): bool {
    // 1. decodeChunk8 writes exactly 6 bytes and leaves trailing bytes untouched
    let in8 = "Zm9vYmFy";
    let out8: [8]u8 = [0, 1, 2, 3, 4, 5, 6, 7];
    let r8 = decodeChunk8(in8, 0, 0, ENGINE_STANDARD.decode_table, out8[0..8], 0);
    if (!r8.ok) return false;
    if (out8[0] != 'f' || out8[1] != 'o' || out8[2] != 'o' || out8[3] != 'b' || out8[4] != 'a' || out8[5] != 'r' || out8[6] != 6 || out8[7] != 7) {
        return false;
    }

    // 2. decodeChunk4 writes exactly 3 bytes and leaves trailing byte untouched
    let in4 = "Zm9v";
    let out4: [4]u8 = [0, 1, 2, 3];
    let r4 = decodeChunk4(in4, 0, 0, ENGINE_STANDARD.decode_table, out4[0..4], 0);
    if (!r4.ok) return false;
    if (out4[0] != 'f' || out4[1] != 'o' || out4[2] != 'o' || out4[3] != 3) {
        return false;
    }

    // 3. GeneralPurposeEstimate short length table
    let expected: [21]usize = [0, 3, 3, 3, 3, 6, 6, 6, 6, 9, 9, 9, 9, 12, 12, 12, 12, 15, 15, 15, 15];
    let idx: usize = 0;
    while (idx < 21) {
        let est = GeneralPurposeEstimate.new(idx);
        if (est.decodedLenEstimate() != expected[idx]) {
            return false;
        }
        idx += 1;
    }

    // 4. Unrolled fast encode + decode roundtrip across 0..128 bytes
    let raw: [128]u8 = [0; 128];
    let i: usize = 0;
    while (i < 128) {
        raw[i] = ((i * 73 + 19) & 0xFF) as u8;
        i += 1;
    }
    let enc_buf: [200]u8 = [0; 200];
    let dec_buf: [128]u8 = [0; 128];
    let len: usize = 0;
    while (len <= 128) {
        let enc_len = ENGINE_STANDARD.encodeSlice(raw[0..len], enc_buf[0..200]) catch return false;
        let dec_len = ENGINE_STANDARD.decodeSlice(enc_buf[0..enc_len], dec_buf[0..128]) catch return false;
        if (dec_len != len) return false;
        let k: usize = 0;
        while (k < len) {
            if (dec_buf[k] != raw[k]) return false;
            k += 1;
        }
        len += 1;
    }

    return true;
}
