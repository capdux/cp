// Source: crates.io/miniz_oxide (https://github.com/Frommi/miniz_oxide)
/// High-level and streaming deflate compression APIs (`compress_to_vec`, `compress_to_vec_zlib`,
/// `deflate`).
///
/// 1:1 port of Rust `miniz_oxide` v0.8.9 (`src/deflate/mod.rs` + `src/deflate/stream.rs`).

import { Vec } from "cap:collections";
import {
    FEATURE_WITH_ALLOC,
    MZError,
    MZFlush,
    MZResult,
    MZStatus,
    StreamResult,
} from "./shared.cp";
import {
    TDEFLFlush,
    TDEFLStatus,
    tdefl_flush_from_mz,
    create_comp_flags_from_zip_params,
} from "./deflate_buffer.cp";
import {
    CompressorOxide,
    compress,
} from "./deflate_core.cp";

/// Compress the input data to a `Vec<u8>`, using the specified compression level (0-10).
///
/// Produces a raw DEFLATE stream (RFC 1951).
@cfg(FEATURE_WITH_ALLOC)
pub fn compress_to_vec(input: []const u8, level: u8): Vec<u8> {
    return compress_to_vec_inner(input, level, 0, 0);
}

/// Compress the input data to a `Vec<u8>`, using the specified compression level (0-10),
/// wrapped in a zlib header and Adler-32 trailer (RFC 1950).
@cfg(FEATURE_WITH_ALLOC)
pub fn compress_to_vec_zlib(input: []const u8, level: u8): Vec<u8> {
    return compress_to_vec_inner(input, level, 1, 0);
}

/// Internal helper shared by `compress_to_vec` and `compress_to_vec_zlib`.
@cfg(FEATURE_WITH_ALLOC)
pub fn compress_to_vec_inner(
    input_in: []const u8,
    level: u8,
    window_bits: i32,
    strategy: i32,
): Vec<u8> {
    const flags = create_comp_flags_from_zip_params(level as i32, window_bits, strategy);
    let compressor = CompressorOxide.new(flags);

    const half_len = input_in.len / 2;
    const init_cap: usize = if (half_len > 2) { half_len } else { 2 };
    let output = new Vec<u8>();
    output.resize(init_cap, 0);

    let input = input_in;
    let out_pos: usize = 0;

    while (true) {
        const res = compress(
            &compressor,
            input,
            output.asSliceMut()[out_pos..],
            TDEFLFlush.Finish,
        );
        out_pos += res.bytes_out;

        if (res.status == TDEFLStatus.Done) {
            output.truncate(out_pos);
            break;
        } else if (res.status == TDEFLStatus.Okay && res.bytes_in <= input.len) {
            input = input[res.bytes_in..];
            const remaining = if (output.len() > out_pos) { output.len() - out_pos } else { 0 };
            if (remaining < 30) {
                output.resize(output.len() * 2, 0);
            }
        } else {
            @panic("Bug! Unexpectedly failed to compress!");
        }
    }

    return output;
}

/// Try to compress from `input` to `output` with the given `CompressorOxide`.
///
/// # Errors
///
/// Returns `MZError.Buf` if the size of the `output` slice is empty or no progress was made due
/// to lack of expected input data, or if called without `MZFlush.Finish` after the compression
/// was already finished.
///
/// Returns `MZError.Param` if the compressor parameters are set wrong.
///
/// Returns `MZError.Stream` when lower-level compressor returns `TDEFLStatus.PutBufFailed`.
pub fn deflate(
    compressor: *CompressorOxide,
    input: []const u8,
    output: []u8,
    flush: MZFlush,
): StreamResult {
    if (output.len == 0) {
        return StreamResult.from_error(MZError.Buf);
    }

    if (compressor.prev_return_status() == TDEFLStatus.Done) {
        if (flush == MZFlush.Finish) {
            return StreamResult{
                bytes_written: 0,
                bytes_consumed: 0,
                status: MZResult{ Ok: MZStatus.StreamEnd },
            };
        }
        return StreamResult.from_error(MZError.Buf);
    }

    let bytes_written: usize = 0;
    let bytes_consumed: usize = 0;

    let next_in = input;
    let next_out = output;
    let status = MZResult{ Ok: MZStatus.Ok };

    while (true) {
        const res = compress(compressor, next_in, next_out, tdefl_flush_from_mz(flush));
        const in_bytes = res.bytes_in;
        const out_bytes = res.bytes_out;
        const defl_status = res.status;

        next_in = next_in[in_bytes..];
        next_out = next_out[out_bytes..];
        bytes_consumed += in_bytes;
        bytes_written += out_bytes;

        if (defl_status == TDEFLStatus.BadParam) {
            status = MZResult{ Err: MZError.Param };
            break;
        } else if (defl_status == TDEFLStatus.PutBufFailed) {
            status = MZResult{ Err: MZError.Stream };
            break;
        } else if (defl_status == TDEFLStatus.Done) {
            status = MZResult{ Ok: MZStatus.StreamEnd };
            break;
        }

        // All the output space was used, so wait for more.
        if (next_out.len == 0) {
            status = MZResult{ Ok: MZStatus.Ok };
            break;
        }

        if (next_in.len == 0 && flush != MZFlush.Finish) {
            const total_changed = (bytes_written > 0) || (bytes_consumed > 0);
            if (flush != MZFlush.None || total_changed) {
                status = MZResult{ Ok: MZStatus.Ok };
            } else {
                status = MZResult{ Err: MZError.Buf };
            }
            break;
        }
    }

    return StreamResult{
        bytes_consumed: bytes_consumed,
        bytes_written: bytes_written,
        status: status,
    };
}
