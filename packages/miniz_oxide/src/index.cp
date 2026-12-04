// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// Pure CP 1:1 port of `miniz_oxide` v0.8.9 — DEFLATE / zlib encoder & decoder.
///
/// Official Rust `miniz_oxide` API is the single source of truth:
/// - `shared.cp`: `MZFlush`, `MZStatus`, `MZError`, `DataFormat`, `MZResult`, `StreamResult`,
///   `MZ_ADLER32_INIT`, `MZ_DEFAULT_WINDOW_BITS`, `HUFFMAN_LENGTH_ORDER`, `update_adler32` / `mz_adler32_oxide`.
/// - `serde_big_array.cp`: `BigArray` trait & `big_array!` macro implementations (288, 512, 576, 1024).
/// - `deflate_buffer.cp` / `deflate_huff.cp` / `deflate_core.cp` / `deflate_stream.cp`:
///   `CompressionLevel`, `CompressionStrategy`, `TDEFLFlush`, `TDEFLStatus`, `CompressorOxide`,
///   `compress`, `compress_to_output`, `compress_to_vec`, `compress_to_vec_zlib`, `deflate`,
///   `create_comp_flags_from_zip_params`.
/// - `inflate_output_buffer.cp` / `inflate_tables.cp` / `inflate_core.cp` / `inflate_stream.cp`:
///   `TINFLStatus`, `DecompressError`, `BlockBoundaryState`, `DecompressorOxide`, `ResetPolicy`,
///   `MinReset`, `ZeroReset`, `FullReset`, `InflateState`, `decompress`, `decompress_to_vec`,
///   `decompress_to_vec_zlib`, `decompress_to_vec_with_limit`, `decompress_to_vec_zlib_with_limit`,
///   `decompress_slice_iter_to_slice`, `inflate`.

import { Vec } from "cap:collections";

// ============================================================================
// Official Rust `miniz_oxide` 1:1 Public Exports (Single Source of Truth)
// ============================================================================

export * from "./shared.cp";
export * from "./serde_big_array.cp";
export * from "./deflate_buffer.cp";
export * from "./deflate_huff.cp";
export * from "./deflate_core.cp";
export * from "./deflate_stream.cp";
export * from "./inflate_output_buffer.cp";
export * from "./inflate_tables.cp";
export * from "./inflate_core.cp";
export * from "./inflate_stream.cp";

import { update_adler32, MZ_ADLER32_INIT } from "./shared.cp";
import {
    TDEFLFlush,
    TDEFLStatus,
    create_comp_flags_from_zip_params,
} from "./deflate_buffer.cp";
import { CompressorOxide, compress } from "./deflate_core.cp";
import { compress_to_vec, compress_to_vec_zlib } from "./deflate_stream.cp";
import { TINFLStatus } from "./inflate_output_buffer.cp";
import {
    TINFL_FLAG_PARSE_ZLIB_HEADER,
    TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF,
    DecompressorOxide,
} from "./inflate_tables.cp";
import { decompress } from "./inflate_core.cp";
import {
    decompress_to_vec,
    decompress_to_vec_zlib,
    decompress_to_vec_with_limit,
    decompress_to_vec_zlib_with_limit,
} from "./inflate_stream.cp";

// ============================================================================
// Thin Legacy Compatibility Wrappers (delegating to the 1:1 CP Rust kernel)
// ============================================================================

/// Compression level constants matching `miniz_oxide::deflate::CompressionLevel`.
pub const COMPRESSION_NO_COMPRESSION: u8 = 0;
pub const COMPRESSION_BEST_SPEED: u8 = 1;
pub const COMPRESSION_DEFAULT_LEVEL: u8 = 6;
pub const COMPRESSION_DEFAULT_COMPRESSION: u8 = 6;
pub const COMPRESSION_BEST_COMPRESSION: u8 = 9;
pub const COMPRESSION_UBER_COMPRESSION: u8 = 10;

/// Legacy camelCase error set for thin compatibility wrappers.
@[Copy, Clone, PartialEq, Eq, Hash, Debug]
pub err MinizError {
    OutOfMemory,
    CompressFailed,
    DecompressFailed,
    BufferTooSmall,
    InvalidLevel,
    OutputLimitExceeded,
}

/// Returns the crate version string (`0.8.9`).
pub fn versionString(): string {
    return "0.8.9";
}

/// Returns a conservative upper bound on the compressed zlib size for `source_len` bytes.
pub fn compressBound(source_len: usize): usize {
    return source_len + ((source_len + 127) >> 7) + ((source_len + 16383) >> 14) + 18;
}

/// Computes RFC 1950 Adler-32 checksum over `data`.
pub fn adler32(data: []const u8): u32 {
    return update_adler32(MZ_ADLER32_INIT, data);
}

/// Updates an incremental Adler-32 checksum with `data`.
pub fn adler32Update(prev: u32, data: []const u8): u32 {
    return update_adler32(prev, data);
}

/// Thin wrapper delegating to `compress_to_vec`.
pub fn compressToVec(input: []const u8, level: u8): Vec<u8>!MinizError {
    if (level > COMPRESSION_UBER_COMPRESSION) {
        return MinizError.InvalidLevel;
    }
    return compress_to_vec(input, level);
}

/// Thin wrapper delegating to `compress_to_vec_zlib`.
pub fn compressToVecZlib(input: []const u8, level: u8): Vec<u8>!MinizError {
    if (level > COMPRESSION_UBER_COMPRESSION) {
        return MinizError.InvalidLevel;
    }
    return compress_to_vec_zlib(input, level);
}

/// Thin wrapper delegating to `decompress_to_vec`.
pub fn decompressToVec(input: []const u8): Vec<u8>!MinizError {
    return switch (decompress_to_vec(input)) {
        .Ok(v) => v,
        .Err => MinizError.DecompressFailed,
    };
}

/// Thin wrapper delegating to `decompress_to_vec_zlib`.
pub fn decompressToVecZlib(input: []const u8): Vec<u8>!MinizError {
    return switch (decompress_to_vec_zlib(input)) {
        .Ok(v) => v,
        .Err => MinizError.DecompressFailed,
    };
}

/// Thin wrapper delegating to `decompress_to_vec_with_limit`.
pub fn decompressToVecWithLimit(input: []const u8, max_size: usize): Vec<u8>!MinizError {
    return switch (decompress_to_vec_with_limit(input, max_size)) {
        .Ok(v) => v,
        .Err(e) => if (e.status == TINFLStatus.HasMoreOutput) { MinizError.OutputLimitExceeded } else { MinizError.DecompressFailed },
    };
}

/// Thin wrapper delegating to `decompress_to_vec_zlib_with_limit`.
pub fn decompressToVecZlibWithLimit(input: []const u8, max_size: usize): Vec<u8>!MinizError {
    return switch (decompress_to_vec_zlib_with_limit(input, max_size)) {
        .Ok(v) => v,
        .Err(e) => if (e.status == TINFLStatus.HasMoreOutput) { MinizError.OutputLimitExceeded } else { MinizError.DecompressFailed },
    };
}

/// Thin zero-heap wrapper delegating to `compress` for raw DEFLATE.
pub fn compressToSlice(input: []const u8, out: []u8, level: u8): usize!MinizError {
    if (level > COMPRESSION_UBER_COMPRESSION) { return MinizError.InvalidLevel; }
    let comp = CompressorOxide.new(create_comp_flags_from_zip_params(level as i32, 0, 0));
    const res = compress(&comp, input, out, TDEFLFlush.Finish);
    if (res.status != TDEFLStatus.Done) { return MinizError.BufferTooSmall; }
    return res.bytes_out;
}

/// Thin zero-heap wrapper delegating to `compress` for zlib-wrapped DEFLATE.
pub fn compressToSliceZlib(input: []const u8, out: []u8, level: u8): usize!MinizError {
    if (level > COMPRESSION_UBER_COMPRESSION) { return MinizError.InvalidLevel; }
    let comp = CompressorOxide.new(create_comp_flags_from_zip_params(level as i32, 15, 0));
    const res = compress(&comp, input, out, TDEFLFlush.Finish);
    if (res.status != TDEFLStatus.Done) { return MinizError.BufferTooSmall; }
    return res.bytes_out;
}

/// Thin zero-heap wrapper delegating to `decompress` for raw DEFLATE.
pub fn decompressToSlice(input: []const u8, out: []u8): usize!MinizError {
    let decomp = DecompressorOxide.new();
    const res = decompress(&decomp, input, out, 0, TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF);
    if (res.status != TINFLStatus.Done) { return MinizError.DecompressFailed; }
    return res.bytes_out;
}

/// Thin zero-heap wrapper delegating to `decompress` for zlib-wrapped DEFLATE.
pub fn decompressToSliceZlib(input: []const u8, out: []u8): usize!MinizError {
    let decomp = DecompressorOxide.new();
    const flags = TINFL_FLAG_PARSE_ZLIB_HEADER | TINFL_FLAG_USING_NON_WRAPPING_OUTPUT_BUF;
    const res = decompress(&decomp, input, out, 0, flags);
    if (res.status != TINFLStatus.Done) { return MinizError.DecompressFailed; }
    return res.bytes_out;
}
