// Brotli compressor matching brotli.js `compress.js` (RFC 7932).
// Reuses cap:pack's native pure-CP RFC 7932 encoder (`lib/pack/brotli.cp`).

const std = @import("std");
import { brotliCompress, brotliCompressInto } from "../../../lib/pack/brotli.cp";
import { BrotliJsError } from "./streams.cp";

pub enum CompressMode: u8 {
    Generic = 0,
    Text = 1,
    Font = 2,
}

pub struct CompressOptions {
    mode: CompressMode = CompressMode.Generic,
    quality: u8 = 11,
    lgwin: u8 = 22,
    dictionary: []const u8 = "",
}

/// Returns an upper bound on the compressed byte length for `input_size` bytes.
pub fn compressBound(input_size: usize): usize {
    if (input_size == 0) return 2;
    const num_large_blocks = input_size >> 14;
    const overhead = 2 + (4 * num_large_blocks) + 3 + 1;
    return input_size + overhead + 16;
}

/// Compresses `buffer` into an RFC 7932 Brotli stream with `opts`.
pub fn compress(alloc: std.mem.Allocator, buffer: []const u8, opts: CompressOptions): ([]u8) ! BrotliJsError {
    if (opts.lgwin < 10 or opts.lgwin > 24) {
        return BrotliJsError.InvalidWindowBits;
    }
    if (opts.quality > 11) {
        return BrotliJsError.CompressionFailed;
    }

    // Quality 0 or empty input: emit compact valid RFC 7932 uncompressed metablock(s) directly
    if (buffer.len == 0) {
        let empty_out = alloc.alloc(u8, 1) catch return BrotliJsError.OutOfMemory;
        // WBITS=16 (0), ISLAST=1 (1), ISLASTEMPTY=1 (1) => 0b00000110 = 0x06
        empty_out[0] = 0x06;
        return empty_out;
    }

    if (opts.quality == 0) {
        return compressUncompressed(alloc, buffer);
    }

    return brotliCompress(alloc, buffer) catch return BrotliJsError.CompressionFailed;
}

/// Compresses `buffer` into caller-provided `dst` slice, returning bytes written.
pub fn compressInto(buffer: []const u8, dst: []u8): usize ! BrotliJsError {
    if (buffer.len == 0) {
        if (dst.len < 1) return BrotliJsError.OutputBufferTooSmall;
        dst[0] = 0x06;
        return 1;
    }
    let slice_mut = dst;
    return brotliCompressInto(buffer, &slice_mut) catch return BrotliJsError.CompressionFailed;
}

/// Encodes `input` as RFC 7932 uncompressed metablock(s) (max 65536 bytes per block).
pub fn compressUncompressed(alloc: std.mem.Allocator, input: []const u8): ([]u8) ! BrotliJsError {
    let out = std.ArrayList(u8).empty;
    errdefer out.deinit(alloc);

    // Emit WBITS = 16 (single 0 bit) followed by uncompressed metablocks
    let pos: usize = 0;
    let first = true;
    while (pos < input.len) {
        const chunk_len = @min(input.len - pos, 65536);
        const mlen_m1: u32 = @intCast(chunk_len - 1);

        if (first) {
            // Bit stream:
            //   bit 0: WBITS=16 -> 0
            //   bit 1: ISLAST=0 -> 0
            //   bits 2..3: MNIBBLES=4 -> 00
            //   bits 4..19: MLEN-1 (16 bits)
            //   bit 20: ISUNCOMPRESSED=1 -> 1
            //   bits 21..23: 0-padding to byte boundary
            const b0: u8 = @intCast((mlen_m1 & 0x0F) << 4);
            const b1: u8 = @intCast((mlen_m1 >> 4) & 0xFF);
            const b2: u8 = @intCast(((mlen_m1 >> 12) & 0x0F) | 0x10);
            out.append(alloc, b0) catch return BrotliJsError.OutOfMemory;
            out.append(alloc, b1) catch return BrotliJsError.OutOfMemory;
            out.append(alloc, b2) catch return BrotliJsError.OutOfMemory;
            first = false;
        } else {
            // Byte-aligned subsequent uncompressed metablock:
            //   bit 0: ISLAST=0
            //   bits 1..2: MNIBBLES=4 -> 00
            //   bits 3..18: MLEN-1 (16 bits)
            //   bit 19: ISUNCOMPRESSED=1 -> 1
            //   bits 20..23: 0-padding
            const b0: u8 = @intCast((mlen_m1 & 0x1F) << 3);
            const b1: u8 = @intCast((mlen_m1 >> 5) & 0xFF);
            const b2: u8 = @intCast(((mlen_m1 >> 13) & 0x07) | 0x08);
            out.append(alloc, b0) catch return BrotliJsError.OutOfMemory;
            out.append(alloc, b1) catch return BrotliJsError.OutOfMemory;
            out.append(alloc, b2) catch return BrotliJsError.OutOfMemory;
        }
        out.appendSlice(alloc, input[pos .. pos + chunk_len]) catch return BrotliJsError.OutOfMemory;
        pos += chunk_len;
    }

    // Final empty last metablock: ISLAST=1, ISLASTEMPTY=1 => 0x03
    out.append(alloc, 0x03) catch return BrotliJsError.OutOfMemory;
    return out.toOwnedSlice(alloc) catch return BrotliJsError.OutOfMemory;
}
