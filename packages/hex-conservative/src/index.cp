// Source: crates.io/hex-conservative@1.3.0 (https://github.com/rust-bitcoin/hex-conservative, CC0-1.0) | Upstream LOC: 2058 -> CP LOC: 1708 (83.0%)
// packages/hex-conservative/src/index.cp
// 1:1 port of hex-conservative 1.3.0 (`src/lib.rs`)

const std = @import("std");

export {
    InvalidCharError,
    OddLengthStringError,
    InvalidLengthError,
    DecodeVariableLengthErrorKind,
    DecodeVariableLengthBytesError,
    DecodeFixedLengthErrorKind,
    DecodeFixedLengthBytesError,
} from "./error.cp";

export {
    Case,
    defaultCase,
    HexChar,
    Char,
    LOWER_TABLE_BYTES,
    UPPER_TABLE_BYTES,
    Table,
    caseTable,
} from "./table.cp";

export {
    MAX_BUF_ENCODER_CAP,
    BufEncoder,
} from "./buf_encoder.cp";

export {
    HexPairDecodeResult,
    hexCharsToByte,
    ByteDecodeItem,
    HexIterCreateResult,
    DrainSliceResult,
    DrainVecResult,
    HexReadResult,
    HexDigitsIter,
    HexToBytesIter,
    HexSliceIterCreateResult,
    HexSliceToBytesIter,
    BytesToHexIter,
} from "./iter.cp";

export {
    Alignment,
    HexFormatOptions,
    formatHexInto,
    DisplayByteSlice,
    asHex,
    toLowerHexString,
    toUpperHexString,
    toHexString,
    appendHexToString,
    fmtHexMax,
    fmtHexExact,
    fmtHexLower,
    fmtHexUpper,
    HexWriter,
} from "./display.cp";

import {
    DecodeVariableLengthBytesError,
    DecodeFixedLengthBytesError,
    InvalidLengthError,
} from "./error.cp";
import { HexToBytesIter } from "./iter.cp";

/// Result of `decodeToVec`.
pub struct DecodeVecResult {
    /// Owned decoded byte slice when `is_ok == true`. Caller must free via `alloc.free(data)`.
    pub data: []u8,
    /// Structured decode error when `is_ok == false`.
    pub decode_err: DecodeVariableLengthBytesError,
    /// True on success.
    pub is_ok: bool,
}

/// Result of `decodeToSlice` (fixed-length decode into caller-supplied buffer).
pub struct DecodeFixedSliceResult {
    /// Structured fixed-length decode error when `is_ok == false`.
    pub decode_err: DecodeFixedLengthBytesError,
    /// True on success.
    pub is_ok: bool,
}

/// Generic result of `decodeToArray` for fixed-size arrays `[N]u8`.
pub struct DecodeArrayResult<T> {
    pub value: T,
    pub decode_err: DecodeFixedLengthBytesError,
    pub is_ok: bool,
}

/// Decodes a hex string with variable length into a newly allocated byte slice.
///
/// The length of the returned slice is `hex.len / 2`. Returns `DecodeVariableLengthBytesError`
/// if `hex` contains invalid characters or has odd length.
pub fn decodeToVec(alloc: std.mem.Allocator, hex: []const u8): !DecodeVecResult {
    const created = HexToBytesIter.init(hex);
    if (!created.is_ok) {
        return DecodeVecResult {
            data: "",
            decode_err: DecodeVariableLengthBytesError.fromOddLength(created.odd_err),
            is_ok: false,
        };
    }
    let iter = created.iter;
    const drained = try iter.drainToVec(alloc);
    if (!drained.is_ok) {
        return DecodeVecResult {
            data: "",
            decode_err: DecodeVariableLengthBytesError.fromInvalidChar(drained.invalid_err),
            is_ok: false,
        };
    }
    return DecodeVecResult {
        data: drained.data,
        decode_err: DecodeVariableLengthBytesError.fromOddLength(created.odd_err),
        is_ok: true,
    };
}

/// Decodes a hex string into an exact-length destination slice `dest`.
///
/// Returns `InvalidLengthError` if `hex.len != dest.len * 2`, or `InvalidCharError` if an
/// invalid hex digit is encountered.
pub fn decodeToSlice(hex: []const u8, dest: []u8): DecodeFixedSliceResult {
    const expected = dest.len * 2;
    if (hex.len != expected) {
        return DecodeFixedSliceResult {
            decode_err: DecodeFixedLengthBytesError.fromInvalidLength(
                InvalidLengthError.init(expected, hex.len),
            ),
            is_ok: false,
        };
    }
    let iter = HexToBytesIter.initUnchecked(hex);
    const res = iter.drainToSlice(dest);
    if (!res.is_ok) {
        return DecodeFixedSliceResult {
            decode_err: DecodeFixedLengthBytesError.fromInvalidChar(res.invalid_err),
            is_ok: false,
        };
    }
    return DecodeFixedSliceResult {
        decode_err: DecodeFixedLengthBytesError.fromInvalidLength(InvalidLengthError.init(0, 0)),
        is_ok: true,
    };
}

/// Decodes a hex string into a fixed-size `[4]u8` array.
pub fn decodeToArray4(hex: []const u8): DecodeArrayResult<[4]u8> {
    let out: [4]u8 = [0; 4];
    const res = decodeToSlice(hex, out[0..]);
    return DecodeArrayResult<[4]u8> {
        value: out,
        decode_err: res.decode_err,
        is_ok: res.is_ok,
    };
}

/// Decodes a hex string into a fixed-size `[16]u8` array.
pub fn decodeToArray16(hex: []const u8): DecodeArrayResult<[16]u8> {
    let out: [16]u8 = [0; 16];
    const res = decodeToSlice(hex, out[0..]);
    return DecodeArrayResult<[16]u8> {
        value: out,
        decode_err: res.decode_err,
        is_ok: res.is_ok,
    };
}

/// Decodes a hex string into a fixed-size `[20]u8` array (e.g. RIPEMD-160 / Hash160).
pub fn decodeToArray20(hex: []const u8): DecodeArrayResult<[20]u8> {
    let out: [20]u8 = [0; 20];
    const res = decodeToSlice(hex, out[0..]);
    return DecodeArrayResult<[20]u8> {
        value: out,
        decode_err: res.decode_err,
        is_ok: res.is_ok,
    };
}

/// Decodes a hex string into a fixed-size `[32]u8` array (e.g. SHA-256 / BLAKE2s).
pub fn decodeToArray32(hex: []const u8): DecodeArrayResult<[32]u8> {
    let out: [32]u8 = [0; 32];
    const res = decodeToSlice(hex, out[0..]);
    return DecodeArrayResult<[32]u8> {
        value: out,
        decode_err: res.decode_err,
        is_ok: res.is_ok,
    };
}

/// Decodes a hex string into a fixed-size `[64]u8` array (e.g. SHA-512 / BLAKE2b).
pub fn decodeToArray64(hex: []const u8): DecodeArrayResult<[64]u8> {
    let out: [64]u8 = [0; 64];
    const res = decodeToSlice(hex, out[0..]);
    return DecodeArrayResult<[64]u8> {
        value: out,
        decode_err: res.decode_err,
        is_ok: res.is_ok,
    };
}
