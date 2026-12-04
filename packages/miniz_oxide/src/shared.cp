// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Shared constants, checksum helpers, and public status/result types for `miniz_oxide`.
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/shared.rs` + `src/lib.rs`).

/// Compile-time feature flag mirroring Cargo's `with-alloc` feature (`#[cfg(feature = "with-alloc")]`).
pub const FEATURE_WITH_ALLOC: bool = true;

/// Compile-time feature flag mirroring Cargo's `std` feature (`#[cfg(feature = "std")]`).
pub const FEATURE_STD: bool = true;

/// Compile-time feature flag mirroring Cargo's `simd` feature (`#[cfg(feature = "simd")]`).
pub const FEATURE_SIMD: bool = false;

/// Compile-time feature flag mirroring Cargo's `serde` feature (`#[cfg(feature = "serde")]`).
pub const FEATURE_SERDE: bool = true;

/// Compile-time feature flag mirroring Cargo's `block-boundary` feature (`#[cfg(feature = "block-boundary")]`).
pub const FEATURE_BLOCK_BOUNDARY: bool = true;

/// Compile-time feature flag mirroring Cargo's `rustc-dep-of-std` feature.
pub const FEATURE_RUSTC_DEP_OF_STD: bool = false;

/// Initial value for an Adler-32 checksum (RFC 1950).
pub const MZ_ADLER32_INIT: u32 = 1;

/// Default window bits for zlib/DEFLATE streams (32 KiB sliding window).
pub const MZ_DEFAULT_WINDOW_BITS: i32 = 15;

/// Order of code length codes in the dynamic Huffman block header (RFC 1951 section 3.2.7).
pub const HUFFMAN_LENGTH_ORDER: [19]u8 = [
    16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15,
];

/// Largest prime smaller than 2^16, used as the Adler-32 modulus.
const ADLER32_MOD: u32 = 65521;

/// Maximum number of bytes processed before modulo reduction to prevent `u32` overflow.
const ADLER32_NMAX: usize = 5552;

/// Updates an Adler-32 checksum with the bytes in `data` (scalar path).
///
/// Mirrors `crate::shared::update_adler32` under `#[cfg(not(feature = "simd"))]`.
@cfg(!FEATURE_SIMD)
pub fn update_adler32(adler: u32, data: []const u8): u32 {
    let s1: u32 = adler & 0xFFFF;
    let s2: u32 = (adler >> 16) & 0xFFFF;
    let pos: usize = 0;

    while (pos < data.len) {
        let remaining = data.len - pos;
        let chunk_len = if (remaining < ADLER32_NMAX) { remaining } else { ADLER32_NMAX };
        let end = pos + chunk_len;
        while (pos < end) {
            s1 += data[pos] as u32;
            s2 += s1;
            pos += 1;
        }
        s1 %= ADLER32_MOD;
        s2 %= ADLER32_MOD;
    }

    return (s2 << 16) | s1;
}

/// Updates an Adler-32 checksum with the bytes in `data` (SIMD-accelerated path).
///
/// Mirrors `crate::shared::update_adler32` under `#[cfg(feature = "simd")]`.
@cfg(FEATURE_SIMD)
pub fn update_adler32(adler: u32, data: []const u8): u32 {
    let s1: u32 = adler & 0xFFFF;
    let s2: u32 = (adler >> 16) & 0xFFFF;
    let pos: usize = 0;

    while (pos < data.len) {
        let remaining = data.len - pos;
        let chunk_len = if (remaining < ADLER32_NMAX) { remaining } else { ADLER32_NMAX };
        let end = pos + chunk_len;
        while (pos + 4 <= end) {
            let b0 = data[pos] as u32;
            let b1 = data[pos + 1] as u32;
            let b2 = data[pos + 2] as u32;
            let b3 = data[pos + 3] as u32;
            s1 += b0;
            s2 += s1;
            s1 += b1;
            s2 += s1;
            s1 += b2;
            s2 += s1;
            s1 += b3;
            s2 += s1;
            pos += 4;
        }
        while (pos < end) {
            s1 += data[pos] as u32;
            s2 += s1;
            pos += 1;
        }
        s1 %= ADLER32_MOD;
        s2 %= ADLER32_MOD;
    }

    return (s2 << 16) | s1;
}

/// Alias matching `pub use crate::shared::update_adler32 as mz_adler32_oxide;`.
pub fn mz_adler32_oxide(adler: u32, data: []const u8): u32 {
    return update_adler32(adler, data);
}

/// A list of flush types.
///
/// See <http://www.bolet.org/~pornin/deflate-flush.html> for more in-depth info.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum MZFlush: i32 {
    /// Don't force any flushing.
    /// Used when more input data is expected.
    None = 0,
    /// Zlib partial flush.
    /// Currently treated as `Sync`.
    Partial = 1,
    /// Finish compressing the currently buffered data, and output an empty raw block.
    /// Has no use in decompression.
    Sync = 2,
    /// Same as `Sync`, but resets the compression dictionary so that further compressed
    /// data does not depend on data compressed before the flush.
    ///
    /// Has no use in decompression, and is an error to supply in that case.
    Full = 3,
    /// Attempt to flush the remaining data and end the stream.
    Finish = 4,
    /// Not implemented.
    Block = 5,
}

/// Create an `MZFlush` value from an integer value.
///
/// Returns `MZError.Param` on invalid values.
pub fn mz_flush_new(flush: i32): MZFlush? {
    return switch (flush) {
        0 => MZFlush.None,
        1, 2 => MZFlush.Sync,
        3 => MZFlush.Full,
        4 => MZFlush.Finish,
        else => null,
    };
}

/// A list of miniz successful status codes.
///
/// These are emitted as the `Ok` side of an `MZResult` in the `StreamResult` returned from
/// `deflate()` or `inflate()`.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum MZStatus: i32 {
    /// Operation succeeded.
    ///
    /// Some data was decompressed or compressed; see the byte counters in the `StreamResult` for
    /// details.
    Ok = 0,

    /// Operation succeeded and end of deflate stream was found.
    ///
    /// X-ref `TINFLStatus.Done` or `TDEFLStatus.Done` for `inflate` or `deflate` respectively.
    StreamEnd = 1,

    /// Unused
    NeedDict = 2,
}

/// A list of miniz failed status codes.
///
/// These are emitted as the `Err` side of an `MZResult` in the `StreamResult` returned from
/// `deflate()` or `inflate()`.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum MZError: i32 {
    /// Unused
    ErrNo = -1,

    /// General stream error.
    ///
    /// See `inflate()` docs for details of how it can occur there.
    ///
    /// See `deflate()` docs for how it can in principle occur there, though it's
    /// believed impossible in practice.
    Stream = -2,

    /// Error in inflation; see `inflate()` for details.
    ///
    /// Not returned from `deflate()`.
    Data = -3,

    /// Unused
    Mem = -4,

    /// Buffer-related error.
    ///
    /// See the docs of `deflate()` or `inflate()` for details
    /// of when it would trigger in the one you're using.
    Buf = -5,

    /// Unused
    Version = -6,

    /// Bad parameters.
    ///
    /// This can be returned from `deflate()` in the case of bad parameters. See
    /// `TDEFLStatus.BadParam`.
    Param = -10000,
}

/// How compressed data is wrapped.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub enum DataFormat {
    /// Wrapped using the zlib format (RFC 1950).
    Zlib,
    /// Zlib wrapped but ignore and don't compute the adler32 checksum.
    /// Currently only used for inflate, behaves the same as Zlib for compression.
    ZLibIgnoreChecksum,
    /// Raw DEFLATE (RFC 1951).
    Raw,
}

/// Convert a zlib-style `window_bits` parameter into a `DataFormat`.
@cfg(!FEATURE_RUSTC_DEP_OF_STD)
pub fn data_format_from_window_bits(window_bits: i32): DataFormat {
    if (window_bits > 0) {
        return DataFormat.Zlib;
    }
    return DataFormat.Raw;
}

/// Convert a `DataFormat` into a zlib-style `window_bits` parameter.
@cfg(!FEATURE_RUSTC_DEP_OF_STD)
pub fn data_format_to_window_bits(fmt: DataFormat): i32 {
    return switch (fmt) {
        .Zlib, .ZLibIgnoreChecksum => MZ_DEFAULT_WINDOW_BITS,
        .Raw => -MZ_DEFAULT_WINDOW_BITS,
    };
}

/// Result status union for all miniz status codes, both successful (`Ok`) and failed (`Err`).
///
/// Mirrors Rust `pub type MZResult = Result<MZStatus, MZError>;`.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub union MZResult {
    Ok: MZStatus,
    Err: MZError,

    /// Returns true if this result holds an `MZStatus`.
    pub fn is_ok(): bool {
        return switch (_) {
            .Ok => true,
            .Err => false,
        };
    }

    /// Returns true if this result holds an `MZError`.
    pub fn is_err(): bool {
        return switch (_) {
            .Ok => false,
            .Err => true,
        };
    }

    /// Returns the `MZStatus` if `Ok`, or `null` if `Err`.
    pub fn ok(): MZStatus? {
        return switch (_) {
            .Ok(s) => s,
            .Err => null,
        };
    }

    /// Returns the `MZError` if `Err`, or `null` if `Ok`.
    pub fn err(): MZError? {
        return switch (_) {
            .Ok => null,
            .Err(e) => e,
        };
    }
}

/// A structure containing the result of a call to the inflate or deflate streaming functions.
@cfg(!FEATURE_RUSTC_DEP_OF_STD)
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub struct StreamResult {
    /// The number of bytes consumed from the input slice.
    pub bytes_consumed: usize = 0;
    /// The number of bytes written to the output slice.
    pub bytes_written: usize = 0;
    /// The return status of the call.
    pub status: MZResult = MZResult{ Ok: MZStatus.Ok };

    /// Construct a `StreamResult` representing an immediate error with zero bytes processed.
    pub static fn from_error(err_val: MZError): StreamResult {
        return StreamResult{
            bytes_consumed: 0,
            bytes_written: 0,
            status: MZResult{ Err: err_val },
        };
    }

    /// Convert this `StreamResult` into its underlying `MZResult`.
    pub fn into_mz_result(): MZResult {
        return _.status;
    }
}
