// Source: crates.io/base64 (https://github.com/marshallpierce/rust-base64)
// Module: decode_slice.cp — Top-level slice/alloc encode & decode helpers, prelude presets,
// and full RFC 4648 / differential engine conformance suites mirroring decode.rs, encode.rs, and engine/tests.rs.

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
    allBuiltinAlphabets,
    verifyAlphabetSuite,
} from "./alphabet.cp";
import {
    Config,
    DecodeError,
    DecodeErrorKind,
    DecodeEstimate,
    DecodeMetadata,
    DecodeOutcome,
    DecodePaddingMode,
    DecodeSliceErrorKind,
    Engine,
    EngineDecodeErr,
    EngineEncodeErr,
    Naive,
    NaiveConfig,
    addPadding,
    engineEncodedLen,
} from "./engine.cp";
import {
    GeneralPurpose,
    GeneralPurposeConfig,
    GeneralPurposeEstimate,
    CONFIG_PAD,
    CONFIG_NO_PAD,
    ENGINE_STANDARD,
    ENGINE_STANDARD_NO_PAD,
    ENGINE_URL_SAFE,
    ENGINE_URL_SAFE_NO_PAD,
    verifyGeneralPurposeSuite,
} from "./general_purpose.cp";
import { verifyChunkedEncoderSuite } from "./chunked_encoder.cp";
import { verifyDisplaySuite } from "./display.cp";
import { verifyReadDecoderSuite } from "./read_decoder.cp";
import { verifyWriteEncoderSuite } from "./write_encoder.cp";

const FEATURE_STD: bool = true;
const FEATURE_ALLOC: bool = true;

/// Prelude alias for `ENGINE_STANDARD` mirroring `base64::prelude::BASE64_STANDARD`.
pub const BASE64_STANDARD: GeneralPurpose = ENGINE_STANDARD;

/// Prelude alias for `ENGINE_STANDARD_NO_PAD` mirroring `base64::prelude::BASE64_STANDARD_NO_PAD`.
pub const BASE64_STANDARD_NO_PAD: GeneralPurpose = ENGINE_STANDARD_NO_PAD;

/// Prelude alias for `ENGINE_URL_SAFE` mirroring `base64::prelude::BASE64_URL_SAFE`.
pub const BASE64_URL_SAFE: GeneralPurpose = ENGINE_URL_SAFE;

/// Prelude alias for `ENGINE_URL_SAFE_NO_PAD` mirroring `base64::prelude::BASE64_URL_SAFE_NO_PAD`.
pub const BASE64_URL_SAFE_NO_PAD: GeneralPurpose = ENGINE_URL_SAFE_NO_PAD;

/// Returns a conservative upper-bound estimate of the decoded byte length for `encoded_len`
/// Base64 symbols (rounded up to the next multiple of 3).
///
/// Mirrors `base64::decoded_len_estimate`.
pub fn engineDecodedLenEstimate(encoded_len: usize): usize {
    let est = GeneralPurposeEstimate.new(encoded_len);
    return est.decodedLenEstimate();
}

/// Encode `input` into `output` with optional padding using `engine`.
///
/// `output.len` must equal `expected_encoded_size`.
/// Mirrors `base64::encode::encode_with_padding`.
pub fn encodeWithPadding(
    input: []const u8,
    output: []u8,
    engine: GeneralPurpose,
    expected_encoded_size: usize,
): EngineEncodeErr!usize {
    if (output.len < expected_encoded_size) {
        return err.OutputSliceTooSmall;
    }
    let written = engine.internalEncode(input, output[0..expected_encoded_size]);
    let pad_bytes = if (engine.encodePadding()) addPadding(written, output[written..expected_encoded_size]) else 0;
    return written + pad_bytes;
}

/// Encode `input` into `output` using the specified `GeneralPurpose` engine.
///
/// Mirrors `base64::encode::encode_engine_slice`.
pub fn encodeEngineSlice(input: []const u8, output: []u8, engine: GeneralPurpose): EngineEncodeErr!usize {
    return engine.encodeSlice(input, output);
}

/// Encode `input` into `output` using `BASE64_STANDARD`.
pub fn encodeStandardSlice(input: []const u8, output: []u8): EngineEncodeErr!usize {
    return BASE64_STANDARD.encodeSlice(input, output);
}

/// Encode `input` into `output` using `BASE64_URL_SAFE_NO_PAD`.
pub fn encodeUrlSafeSlice(input: []const u8, output: []u8): EngineEncodeErr!usize {
    return BASE64_URL_SAFE_NO_PAD.encodeSlice(input, output);
}

/// Decode `input` into `output` using the specified `GeneralPurpose` engine.
///
/// Returns the exact number of decoded bytes written. Never writes past the decoded length.
/// Mirrors `base64::decode::decode_engine_slice`.
pub fn decodeEngineSlice(input: []const u8, output: []u8, engine: GeneralPurpose): EngineDecodeErr!usize {
    return engine.decodeSlice(input, output);
}

/// Decode `input` into `output` using `BASE64_STANDARD`.
pub fn decodeStandardSlice(input: []const u8, output: []u8): EngineDecodeErr!usize {
    return BASE64_STANDARD.decodeSlice(input, output);
}

/// Decode `input` into `output` using `BASE64_URL_SAFE_NO_PAD`.
pub fn decodeUrlSafeSlice(input: []const u8, output: []u8): EngineDecodeErr!usize {
    return BASE64_URL_SAFE_NO_PAD.decodeSlice(input, output);
}

/// Decode `input` into `output`, returning full `DecodeOutcome` metadata (including `padding_offset`
/// and exact `DecodeError` offset/byte details).
pub fn decodeEngineSliceDetailed(input: []const u8, output: []u8, engine: GeneralPurpose): DecodeOutcome {
    return engine.internalDecode(input, output);
}

/// Decode `input` into `output` assuming `output` is large enough; mirrors `Engine::decode_slice_unchecked`.
pub fn decodeEngineSliceUnchecked(input: []const u8, output: []u8, engine: GeneralPurpose): EngineDecodeErr!usize {
    return engine.decodeSlice(input, output);
}

/// Encode `input` into a newly allocated byte slice using `BASE64_STANDARD`.
///
/// Mirrors `base64::encode::encode`.
@cfg(FEATURE_ALLOC)
pub fn encodeStandardAlloc(alloc: std.mem.Allocator, input: []const u8): EngineEncodeErr![]u8 {
    return BASE64_STANDARD.encodeAlloc(alloc, input);
}

/// Encode `input` into a newly allocated byte slice using `engine`.
///
/// Mirrors `base64::encode::encode_engine`.
@cfg(FEATURE_ALLOC)
pub fn encodeEngineAlloc(alloc: std.mem.Allocator, input: []const u8, engine: GeneralPurpose): EngineEncodeErr![]u8 {
    return engine.encodeAlloc(alloc, input);
}

/// Append Base64-encoded `input` onto `output_buf` using `engine`.
///
/// Mirrors `base64::encode::encode_engine_string`.
@cfg(FEATURE_ALLOC)
pub fn encodeEngineString(
    alloc: std.mem.Allocator,
    input: []const u8,
    output_buf: *OwnedBytes,
    engine: GeneralPurpose,
): EngineEncodeErr!void {
    return engine.encodeString(alloc, input, output_buf);
}

/// Decode `input` into a newly allocated byte slice using `BASE64_STANDARD`.
///
/// Mirrors `base64::decode::decode`.
@cfg(FEATURE_ALLOC)
pub fn decodeStandardAlloc(alloc: std.mem.Allocator, input: []const u8): EngineDecodeErr![]u8 {
    return BASE64_STANDARD.decodeAlloc(alloc, input);
}

/// Decode `input` into a newly allocated byte slice using `engine`.
///
/// Mirrors `base64::decode::decode_engine`.
@cfg(FEATURE_ALLOC)
pub fn decodeEngineAlloc(alloc: std.mem.Allocator, input: []const u8, engine: GeneralPurpose): EngineDecodeErr![]u8 {
    return engine.decodeAlloc(alloc, input);
}

/// Decode `input` and append the decoded bytes onto `buffer` using `engine`.
///
/// Mirrors `base64::decode::decode_engine_vec`.
@cfg(FEATURE_ALLOC)
pub fn decodeEngineVec(
    alloc: std.mem.Allocator,
    input: []const u8,
    buffer: *OwnedBytes,
    engine: GeneralPurpose,
): EngineDecodeErr!void {
    return engine.decodeVec(alloc, input, buffer);
}

/// Returns `true` if `input` is syntactically valid Base64 under `engine` (valid symbols,
/// valid length, canonical trailing bits, and valid padding mode).
pub fn isValidBase64ForEngine(input: []const u8, engine: GeneralPurpose): bool {
    if (input.len == 0) {
        return true;
    }
    let scratch: [1024]u8 = [0; 1024];
    let est = engineDecodedLenEstimate(input.len);
    if (est <= 1024) {
        let outcome = engine.internalDecode(input, scratch[0..1024]);
        return outcome.ok;
    }
    // For inputs larger than 1024 decoded bytes, validate chunk-by-chunk on 4-byte boundaries.
    let rem = input.len % 4;
    let nonterminal_len = if (rem == 0) (if (input.len >= 4) input.len - 4 else 0) else (input.len - rem);
    let pos: usize = 0;
    while (pos < nonterminal_len) {
        let take = if (nonterminal_len - pos < 1024) (nonterminal_len - pos) else 1024;
        let out = engine.internalDecode(input[pos..pos + take], scratch[0..1024]);
        if (!out.ok) {
            return false;
        }
        pos += take;
    }
    let tail_out = engine.internalDecode(input[nonterminal_len..], scratch[0..1024]);
    return tail_out.ok;
}

/// Summary report returned by `verifyAllBase64Suites()`.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct EngineConformanceReport {
    /// Alphabet validation and preset table suite.
    pub alphabet_ok: bool,
    /// GeneralPurpose unrolled engine suite.
    pub general_purpose_ok: bool,
    /// ChunkedEncoder and Sink suite.
    pub chunked_encoder_ok: bool,
    /// Base64Display formatting suite.
    pub display_ok: bool,
    /// DecoderReader streaming read suite.
    pub read_decoder_ok: bool,
    /// EncoderWriter & EncoderStringWriter suite.
    pub write_encoder_ok: bool,
    /// RFC 4648 Section 10 test vectors suite.
    pub rfc4648_ok: bool,
    /// GeneralPurpose vs Naive differential suite.
    pub differential_ok: bool,
    /// Padding modes & trailing bits suite.
    pub padding_and_bits_ok: bool,
    /// Slice boundary & overflow guard suite.
    pub boundaries_ok: bool,

    /// Returns `true` if every conformance suite passed.
    pub fn allPassed(): bool {
        return _.alphabet_ok
            && _.general_purpose_ok
            && _.chunked_encoder_ok
            && _.display_ok
            && _.read_decoder_ok
            && _.write_encoder_ok
            && _.rfc4648_ok
            && _.differential_ok
            && _.padding_and_bits_ok
            && _.boundaries_ok;
    }
}

/// Deterministic xorshift64* PRNG for reproducible differential fuzzing without external crates.
fn nextXorshift64(state: *u64): u64 {
    let x = state.*;
    x = x ^ (x >> 12);
    x = x ^ (x << 25);
    x = x ^ (x >> 27);
    state.* = x;
    return x *% 2685821657736338717;
}

/// Verify RFC 4648 Section 10 canonical test vectors (padded and unpadded).
@cfg(FEATURE_STD)
pub fn verifyRfc4648TestVectors(): bool {
    let inputs: [7][]const u8 = ["", "f", "fo", "foo", "foob", "fooba", "foobar"];
    let padded: [7][]const u8 = ["", "Zg==", "Zm8=", "Zm9v", "Zm9vYg==", "Zm9vYmE=", "Zm9vYmFy"];
    let unpadded: [7][]const u8 = ["", "Zg", "Zm8", "Zm9v", "Zm9vYg", "Zm9vYmE", "Zm9vYmFy"];

    let enc_buf: [32]u8 = [0; 32];
    let dec_buf: [32]u8 = [0; 32];

    let i: usize = 0;
    while (i < 7) {
        let e1 = encodeStandardSlice(inputs[i], enc_buf[0..32]) catch return false;
        if (!std.mem.eql(u8, enc_buf[0..e1], padded[i])) return false;
        let d1 = decodeStandardSlice(padded[i], dec_buf[0..32]) catch return false;
        if (!std.mem.eql(u8, dec_buf[0..d1], inputs[i])) return false;

        let e2 = encodeEngineSlice(inputs[i], enc_buf[0..32], BASE64_STANDARD_NO_PAD) catch return false;
        if (!std.mem.eql(u8, enc_buf[0..e2], unpadded[i])) return false;
        let d2 = decodeEngineSlice(unpadded[i], dec_buf[0..32], BASE64_STANDARD_NO_PAD) catch return false;
        if (!std.mem.eql(u8, dec_buf[0..d2], inputs[i])) return false;
        i += 1;
    }

    // URL-safe differentiation for bytes 0xFB, 0xEF, 0xFF ("++//" vs "--__")
    let special: [3]u8 = [0xFB, 0xEF, 0xFF];
    let e_std = encodeStandardSlice(special[0..3], enc_buf[0..32]) catch return false;
    if (!std.mem.eql(u8, enc_buf[0..e_std], "++//")) return false;
    let e_url = encodeUrlSafeSlice(special[0..3], enc_buf[0..32]) catch return false;
    if (!std.mem.eql(u8, enc_buf[0..e_url], "--__")) return false;
    let d_url = decodeUrlSafeSlice("--__", dec_buf[0..32]) catch return false;
    if (d_url != 3 || dec_buf[0] != 0xFB || dec_buf[1] != 0xEF || dec_buf[2] != 0xFF) return false;

    return true;
}

/// Differential verification: `GeneralPurpose` must match `Naive` bit-for-bit across all
/// 6 built-in alphabets, padded/unpadded configs, and lengths 0..192.
@cfg(FEATURE_STD)
pub fn verifyDifferentialGeneralPurposeVsNaive(): bool {
    let presets = allBuiltinAlphabets();
    let seed: u64 = 0xCAFEBABE_12345678;
    let raw: [192]u8 = [0; 192];
    let gp_enc: [264]u8 = [0; 264];
    let nv_enc: [264]u8 = [0; 264];
    let gp_dec: [192]u8 = [0; 192];
    let nv_dec: [192]u8 = [0; 192];

    let a_idx: usize = 0;
    while (a_idx < 6) {
        let alpha = presets[a_idx];
        let pad_flag: usize = 0;
        while (pad_flag < 2) {
            let use_pad = pad_flag == 0;
            let mode = if (use_pad) DecodePaddingMode.RequireCanonical else DecodePaddingMode.RequireNone;
            let gp_cfg = GeneralPurposeConfig.new()
                .withEncodePadding(use_pad)
                .withDecodePaddingMode(mode);
            let nv_cfg = NaiveConfig {
                encode_padding: use_pad,
                decode_allow_trailing_bits: false,
                decode_padding_mode: mode,
            };
            let gp = GeneralPurpose.new(alpha, gp_cfg);
            let nv = Naive.new(alpha, nv_cfg);

            let len: usize = 0;
            while (len <= 192) {
                let k: usize = 0;
                while (k < len) {
                    raw[k] = (nextXorshift64(&seed) & 0xFF) as u8;
                    k += 1;
                }

                let gl = gp.encodeSlice(raw[0..len], gp_enc[0..264]) catch return false;
                let nl = nv.encodeSlice(raw[0..len], nv_enc[0..264]) catch return false;
                if (gl != nl || !std.mem.eql(u8, gp_enc[0..gl], nv_enc[0..nl])) {
                    return false;
                }

                let gd = gp.decodeSlice(gp_enc[0..gl], gp_dec[0..192]) catch return false;
                let nd = nv.decodeSlice(nv_enc[0..nl], nv_dec[0..192]) catch return false;
                if (gd != len || nd != len) {
                    return false;
                }
                if (!std.mem.eql(u8, gp_dec[0..gd], raw[0..len]) || !std.mem.eql(u8, nv_dec[0..nd], raw[0..len])) {
                    return false;
                }

                len += 13;
            }
            pad_flag += 1;
        }
        a_idx += 1;
    }

    return true;
}

/// Verify `DecodePaddingMode` (`RequireCanonical`, `RequireNone`, `Indifferent`) and
/// `decode_allow_trailing_bits` semantics mirroring `engine/tests.rs`.
@cfg(FEATURE_STD)
pub fn verifyPaddingModesAndTrailingBits(): bool {
    let out: [16]u8 = [0; 16];

    let eng_canon = GeneralPurpose.new(ALPHABET_STANDARD, CONFIG_PAD);
    let eng_none = GeneralPurpose.new(ALPHABET_STANDARD, CONFIG_NO_PAD);
    let eng_indiff = GeneralPurpose.new(
        ALPHABET_STANDARD,
        GeneralPurposeConfig.new().withDecodePaddingMode(DecodePaddingMode.Indifferent),
    );
    let eng_forgiving = GeneralPurpose.new(
        ALPHABET_STANDARD,
        GeneralPurposeConfig.new().withDecodeAllowTrailingBits(true),
    );

    // 1. Canonical padded "Zg==" accepted by canon & indiff, rejected by none with InvalidPadding
    let o1 = eng_canon.internalDecode("Zg==", out[0..16]);
    if (!o1.ok || o1.metadata.decoded_len != 1 || out[0] != 'f') return false;
    let o2 = eng_indiff.internalDecode("Zg==", out[0..16]);
    if (!o2.ok || o2.metadata.decoded_len != 1 || out[0] != 'f') return false;
    let o3 = eng_none.internalDecode("Zg==", out[0..16]);
    if (o3.ok || o3.error_info.decode_error.kind != DecodeErrorKind.InvalidPadding) return false;

    // 2. Unpadded "Zg" accepted by none & indiff, rejected by canon with InvalidPadding
    let o4 = eng_none.internalDecode("Zg", out[0..16]);
    if (!o4.ok || o4.metadata.decoded_len != 1 || out[0] != 'f') return false;
    let o5 = eng_indiff.internalDecode("Zg", out[0..16]);
    if (!o5.ok || o5.metadata.decoded_len != 1 || out[0] != 'f') return false;
    let o6 = eng_canon.internalDecode("Zg", out[0..16]);
    if (o6.ok || o6.error_info.decode_error.kind != DecodeErrorKind.InvalidPadding) return false;

    // 3. Partial padding "Zg=" accepted ONLY by Indifferent
    let o7 = eng_indiff.internalDecode("Zg=", out[0..16]);
    if (!o7.ok || o7.metadata.decoded_len != 1 || out[0] != 'f') return false;
    let o8 = eng_canon.internalDecode("Zg=", out[0..16]);
    if (o8.ok || o8.error_info.decode_error.kind != DecodeErrorKind.InvalidPadding) return false;

    // 4. Non-zero trailing bits ("Zh==" has bit 0 set in 'h' vs canonical 'g')
    let o9 = eng_canon.internalDecode("Zh==", out[0..16]);
    if (o9.ok || o9.error_info.decode_error.kind != DecodeErrorKind.InvalidLastSymbol || o9.error_info.decode_error.offset != 1 || o9.error_info.decode_error.byte != 'h') {
        return false;
    }
    let o10 = eng_forgiving.internalDecode("Zh==", out[0..16]);
    if (!o10.ok || o10.metadata.decoded_len != 1 || out[0] != 'f') return false;

    // 5. Invalid length (1 valid symbol "A")
    let o11 = eng_indiff.internalDecode("A", out[0..16]);
    if (o11.ok || o11.error_info.decode_error.kind != DecodeErrorKind.InvalidLength || o11.error_info.decode_error.offset != 1) {
        return false;
    }

    // 6. Interspersed padding "Zg=A" reports InvalidByte at offset 2 ('=')
    let o12 = eng_canon.internalDecode("Zg=A", out[0..16]);
    if (o12.ok || o12.error_info.decode_error.kind != DecodeErrorKind.InvalidByte || o12.error_info.decode_error.offset != 2 || o12.error_info.decode_error.byte != PAD_BYTE) {
        return false;
    }

    return true;
}

/// Verify slice capacity boundaries, sentinel preservation, and `engineEncodedLen` overflow checks.
@cfg(FEATURE_STD)
pub fn verifyBoundariesAndOverflow(): bool {
    // 1. Exact-fit decode buffer succeeds and never writes past decoded_len
    let sentinel_buf: [8]u8 = [0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA, 0xAA];
    let n = decodeStandardSlice("Zm9vYg==", sentinel_buf[0..4]) catch return false;
    if (n != 4) return false;
    if (sentinel_buf[0] != 'f' || sentinel_buf[1] != 'o' || sentinel_buf[2] != 'o' || sentinel_buf[3] != 'b') {
        return false;
    }
    if (sentinel_buf[4] != 0xAA || sentinel_buf[5] != 0xAA) return false;

    // 2. Output buffer 1 byte too small returns OutputSliceTooSmall
    let too_small = decodeEngineSliceDetailed("Zm9vYg==", sentinel_buf[0..3], BASE64_STANDARD);
    if (too_small.ok || too_small.error_info.kind != DecodeSliceErrorKind.OutputSliceTooSmall) {
        return false;
    }

    // 3. Encode buffer 1 byte too small returns OutputSliceTooSmall
    let small_enc: [7]u8 = [0; 7];
    let saw_enc_small = false;
    * = encodeStandardSlice("foob", small_enc[0..7]) catch {
        saw_enc_small = true;
    };
    if (!saw_enc_small) return false;

    // 4. engineEncodedLen overflow detection near usize::MAX
    let max_u: usize = ~(0 as usize);
    if (engineEncodedLen(max_u, true) != null) return false;
    if (engineEncodedLen(max_u, false) != null) return false;
    if (engineEncodedLen((max_u / 4) * 3, true) == null) return false;

    // 5. isValidBase64ForEngine sanity checks
    if (!isValidBase64ForEngine("Zm9vYmFy", BASE64_STANDARD)) return false;
    if (isValidBase64ForEngine("Zm9v!mFy", BASE64_STANDARD)) return false;
    if (isValidBase64ForEngine("Zh==", BASE64_STANDARD)) return false;

    return true;
}

/// Runs the complete `lib/base64/` conformance suite across all 8 Rust-mirrored submodules.
@cfg(FEATURE_STD)
pub fn verifyAllBase64Suites(): EngineConformanceReport {
    return EngineConformanceReport {
        alphabet_ok: verifyAlphabetSuite(),
        general_purpose_ok: verifyGeneralPurposeSuite(),
        chunked_encoder_ok: verifyChunkedEncoderSuite(),
        display_ok: verifyDisplaySuite(),
        read_decoder_ok: verifyReadDecoderSuite(),
        write_encoder_ok: verifyWriteEncoderSuite(),
        rfc4648_ok: verifyRfc4648TestVectors(),
        differential_ok: verifyDifferentialGeneralPurposeVsNaive(),
        padding_and_bits_ok: verifyPaddingModesAndTrailingBits(),
        boundaries_ok: verifyBoundariesAndOverflow(),
    };
}
