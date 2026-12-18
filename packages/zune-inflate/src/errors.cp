// Errors possible when decoding deflate/zlib/gzip streams.
// 1:1 port of `zune-inflate/src/errors.rs`.

import { CpVec } from "cap:col";

/// Categorized status code for decompression failures.
/// Mirrors Rust `zune_inflate::errors::DecodeErrorStatus`.
pub enum DecodeErrorKind {
    /// Input data is not enough to construct a full output.
    InsufficientData,
    /// Generic error with a descriptive message.
    Generic,
    /// Input data was malformed.
    CorruptData,
    /// Output limit set by the user was exceeded by decompressed output.
    OutputLimitExceeded,
    /// Output CRC-32 does not match stored CRC-32 (gzip).
    MismatchedCRC,
    /// Output Adler-32 does not match stored Adler-32 (zlib).
    MismatchedAdler,
}

/// Detailed status payload for a decompression failure.
/// Mirrors Rust `zune_inflate::errors::DecodeErrorStatus` (including associated values).
pub struct DecodeErrorStatus {
    pub kind: DecodeErrorKind = DecodeErrorKind.CorruptData;
    pub message: string = "";
    pub expected_u32: u32 = 0;
    pub found_u32: u32 = 0;
    pub limit_size: usize = 0;
    pub current_size: usize = 0;

    /// Constructs `InsufficientData`.
    pub static fn insufficientData(): DecodeErrorStatus {
        return DecodeErrorStatus {
            kind: DecodeErrorKind.InsufficientData,
            message: "Insufficient data",
            expected_u32: 0,
            found_u32: 0,
            limit_size: 0,
            current_size: 0,
        };
    }

    /// Constructs `CorruptData`.
    pub static fn corruptData(): DecodeErrorStatus {
        return DecodeErrorStatus {
            kind: DecodeErrorKind.CorruptData,
            message: "Corrupt data",
            expected_u32: 0,
            found_u32: 0,
            limit_size: 0,
            current_size: 0,
        };
    }

    /// Constructs `Generic(reason)`.
    pub static fn generic(reason: string): DecodeErrorStatus {
        return DecodeErrorStatus {
            kind: DecodeErrorKind.Generic,
            message: reason,
            expected_u32: 0,
            found_u32: 0,
            limit_size: 0,
            current_size: 0,
        };
    }

    /// Constructs `OutputLimitExceeded(limit, current)`.
    pub static fn outputLimitExceeded(limit: usize, current: usize): DecodeErrorStatus {
        return DecodeErrorStatus {
            kind: DecodeErrorKind.OutputLimitExceeded,
            message: "Output limit exceeded",
            expected_u32: 0,
            found_u32: 0,
            limit_size: limit,
            current_size: current,
        };
    }

    /// Constructs `MismatchedCRC(expected, found)`.
    pub static fn mismatchedCrc(expected: u32, found: u32): DecodeErrorStatus {
        return DecodeErrorStatus {
            kind: DecodeErrorKind.MismatchedCRC,
            message: "Mismatched CRC",
            expected_u32: expected,
            found_u32: found,
            limit_size: 0,
            current_size: 0,
        };
    }

    /// Constructs `MismatchedAdler(expected, found)`.
    pub static fn mismatchedAdler(expected: u32, found: u32): DecodeErrorStatus {
        return DecodeErrorStatus {
            kind: DecodeErrorKind.MismatchedAdler,
            message: "Mismatched Adler",
            expected_u32: expected,
            found_u32: found,
            limit_size: 0,
            current_size: 0,
        };
    }

    /// Returns a human-readable diagnostic summary.
    pub fn description(): string {
        if (_.message.len > 0) {
            return _.message;
        }
        return switch (_.kind) {
            DecodeErrorKind.InsufficientData => "Insufficient data",
            DecodeErrorKind.Generic => "Generic inflate error",
            DecodeErrorKind.CorruptData => "Corrupt data",
            DecodeErrorKind.OutputLimitExceeded => "Output limit exceeded",
            DecodeErrorKind.MismatchedCRC => "Mismatched CRC",
            DecodeErrorKind.MismatchedAdler => "Mismatched Adler",
        };
    }
}

/// A struct returned when decompression fails.
///
/// Mirrors Rust `zune_inflate::errors::InflateDecodeErrors`:
/// - `status`: tells you the error that actually occurred.
/// - `data`: gives you decoded data up until the point when the error was encountered.
///
/// One can recover partial data up to the error if desired.
pub struct InflateDecodeErrors {
    /// Reason why decompression failed.
    pub status: DecodeErrorStatus;
    /// Decoded bytes recovered up until the decompression error.
    pub data: CpVec<u8>;

    /// Create a new decode error wrapper preserving partially decoded `data`.
    pub static fn init(status: DecodeErrorStatus, data: CpVec<u8>): InflateDecodeErrors {
        return InflateDecodeErrors {
            status: status,
            data: data,
        };
    }

    /// Create a new decode error wrapper with an empty partial data vector.
    pub static fn newWithError(status: DecodeErrorStatus): InflateDecodeErrors {
        return InflateDecodeErrors {
            status: status,
            data: CpVec<u8>.new(),
        };
    }

    /// Releases the partially decoded buffer.
    pub fn deinit(*_) {
        _.data.deinit();
    }
}

/// Result container returned by `DeflateDecoder.decodeDeflate`, `decodeZlib`, and `decodeGzip`.
///
/// Holds either the decompressed `CpVec<u8>` on success (`ok == true`), or
/// `err_info` (`InflateDecodeErrors` containing both `status` and any partial `data`)
/// on failure (`ok == false`).
pub struct InflateResult {
    pub ok: bool;
    pub data: CpVec<u8>;
    pub status: DecodeErrorStatus;

    /// Constructs a successful `InflateResult`.
    pub static fn fromOk(data: CpVec<u8>): InflateResult {
        return InflateResult {
            ok: true,
            data: data,
            status: DecodeErrorStatus.generic(""),
        };
    }

    /// Constructs a failed `InflateResult` carrying partial decoded bytes.
    pub static fn fromErr(status: DecodeErrorStatus, partial: CpVec<u8>): InflateResult {
        return InflateResult {
            ok: false,
            data: partial,
            status: status,
        };
    }

    /// Constructs a failed `InflateResult` with empty partial data.
    pub static fn fromErrEmpty(status: DecodeErrorStatus): InflateResult {
        return InflateResult {
            ok: false,
            data: CpVec<u8>.new(),
            status: status,
        };
    }

    /// Returns true if decompression succeeded.
    pub fn isOk(): bool {
        return _.ok;
    }

    /// Returns true if decompression failed.
    pub fn isErr(): bool {
        return !_.ok;
    }

    /// Releases the underlying output/partial buffer.
    pub fn deinit(*_) {
        _.data.deinit();
    }
}
