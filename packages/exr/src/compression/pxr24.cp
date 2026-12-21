// Pixar PXR24 compression and decompression (lossless for F16/U32, 24-bit lossy for F32).
// Ported from crates.io/exr@1.74.3 `src/compression/pxr24.rs`.

const std = @import("std");
import { compressZlib, decompressZlib } from "cap:deflate";
import { ExrError, usizeToI32, checkedMulUsize } from "../error.cp";
import { modP } from "../math.cp";
import { ChannelList, IntegerBounds, SampleType } from "../meta/attribute.cp";

/// Convert a 32-bit IEEE 754 `f32` to a 24-bit floating-point bit pattern (Pixar PXR24).
/// Sign (1 bit) + Exponent (8 bits) + Significand (15 bits, rounded from 23 bits).
pub fn f32ToF24(float_val: f32): u32 {
    const bits: u32 = @bitCast(float_val);
    const sign: u32 = bits & 0x8000_0000;
    const exponent: u32 = bits & 0x7F80_0000;
    const mantissa: u32 = bits & 0x007F_FFFF;

    let result: u32 = 0;
    if (exponent == 0x7F80_0000) {
        if (mantissa != 0) {
            // Preserve NaN
            const m = mantissa >> 8;
            result = (exponent >> 8) | m | (if (m == 0) @as(u32, 1) else @as(u32, 0));
        } else {
            // Preserve Infinity
            result = exponent >> 8;
        }
    } else {
        // Finite: round to nearest even at bit 8
        const rounded: u32 = ((exponent | mantissa) + (mantissa & 0x0000_0080)) >> 8;
        if (rounded >= 0x007F_8000) {
            // Overflow to largest finite 24-bit float
            result = (exponent | mantissa) >> 8;
        } else {
            result = rounded;
        }
    }

    return (sign >> 8) | result;
}

/// Convert a 24-bit PXR24 float bit pattern back to IEEE 754 `f32` (zero-padding low 8 bits).
pub fn f24ToF32(bits24: u32): f32 {
    const bits32: u32 = bits24 << 8;
    return @bitCast(bits32);
}

/// Compute the byte size of the PXR24 pre-zlib transposed buffer for `channels` over `area`.
fn pxr24EncodedSize(channels: ChannelList, area: IntegerBounds): usize ! ExrError {
    const end_pt = area.end() catch |e| return e;
    let total: usize = 0;
    let y: i32 = area.position.y;
    while (y < end_pt.y) : (y += 1) {
        for (ch of channels.list) {
            const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const sub_x = ch.subsampledSize(area.size).x;
            const elem_bytes: usize = switch (ch.sample_type) {
                .f16 => 2,
                .f32 => 3,
                .u32 => 4,
            };
            total += checkedMulUsize(sub_x, elem_bytes) catch return ExrError.IntegerOverflow;
        }
    }
    return total;
}

/// Compress native-endian pixel bytes using Pixar PXR24 (delta + byte-plane transpose + zlib).
pub fn compress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    bytes_ne: []const u8,
    area: IntegerBounds,
): ([]u8) ! ExrError {
    if (bytes_ne.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    const encoded_len = pxr24EncodedSize(channels, area) catch |e| return e;
    let encoded = unsafe { allocator.alloc(u8, encoded_len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(encoded); } }

    const end_pt = area.end() catch |e| return e;
    let read_pos: usize = 0;
    let write_pos: usize = 0;

    let y: i32 = area.position.y;
    while (y < end_pt.y) : (y += 1) {
        for (ch of channels.list) {
            const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;

            const n = ch.subsampledSize(area.size).x;
            switch (ch.sample_type) {
                .f16 => {
                    if (read_pos + n * 2 > bytes_ne.len) return ExrError.Invalid;
                    let p0 = encoded[write_pos .. write_pos + n];
                    let p1 = encoded[write_pos + n .. write_pos + n * 2];
                    write_pos += n * 2;

                    let prev: u32 = 0;
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        const raw = std.mem.readInt(u16, bytes_ne[read_pos .. read_pos + 2][0..2], .little);
                        read_pos += 2;
                        const pixel: u32 = raw as u32;
                        const diff: u16 = (pixel -% prev) as u16;
                        p0[i] = ((diff >> 8) & 0xFF) as u8;
                        p1[i] = (diff & 0xFF) as u8;
                        prev = pixel;
                    }
                },
                .u32 => {
                    if (read_pos + n * 4 > bytes_ne.len) return ExrError.Invalid;
                    let p0 = encoded[write_pos .. write_pos + n];
                    let p1 = encoded[write_pos + n .. write_pos + n * 2];
                    let p2 = encoded[write_pos + n * 2 .. write_pos + n * 3];
                    let p3 = encoded[write_pos + n * 3 .. write_pos + n * 4];
                    write_pos += n * 4;

                    let prev: u32 = 0;
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        const pixel = std.mem.readInt(u32, bytes_ne[read_pos .. read_pos + 4][0..4], .little);
                        read_pos += 4;
                        const diff: u32 = pixel -% prev;
                        p0[i] = ((diff >> 24) & 0xFF) as u8;
                        p1[i] = ((diff >> 16) & 0xFF) as u8;
                        p2[i] = ((diff >> 8) & 0xFF) as u8;
                        p3[i] = (diff & 0xFF) as u8;
                        prev = pixel;
                    }
                },
                .f32 => {
                    if (read_pos + n * 4 > bytes_ne.len) return ExrError.Invalid;
                    let p0 = encoded[write_pos .. write_pos + n];
                    let p1 = encoded[write_pos + n .. write_pos + n * 2];
                    let p2 = encoded[write_pos + n * 2 .. write_pos + n * 3];
                    write_pos += n * 3;

                    let prev: u32 = 0;
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        const raw = std.mem.readInt(u32, bytes_ne[read_pos .. read_pos + 4][0..4], .little);
                        read_pos += 4;
                        const fval: f32 = @bitCast(raw);
                        const pixel: u32 = f32ToF24(fval);
                        const diff: u32 = pixel -% prev;
                        p0[i] = ((diff >> 16) & 0xFF) as u8;
                        p1[i] = ((diff >> 8) & 0xFF) as u8;
                        p2[i] = (diff & 0xFF) as u8;
                        prev = pixel;
                    }
                },
            }
        }
    }

    return compressZlib(allocator, encoded) catch return ExrError.CompressionFailed;
}

/// Decompress PXR24 compressed bytes back into native-endian pixel bytes.
pub fn decompress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    bytes_le: []const u8,
    area: IntegerBounds,
    expected_byte_size: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    if (expected_byte_size == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    const encoded = decompressZlib(allocator, bytes_le) catch return ExrError.CompressionFailed;
    defer { unsafe { allocator.free(encoded); } }

    let out = unsafe { allocator.alloc(u8, expected_byte_size) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }

    const end_pt = area.end() catch |e| return e;
    let read_pos: usize = 0;
    let write_pos: usize = 0;

    let y: i32 = area.position.y;
    while (y < end_pt.y) : (y += 1) {
        for (ch of channels.list) {
            const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;

            const n = ch.subsampledSize(area.size).x;
            switch (ch.sample_type) {
                .f16 => {
                    if (read_pos + n * 2 > encoded.len) return ExrError.CompressionFailed;
                    if (write_pos + n * 2 > out.len) return ExrError.DecompressedSizeMismatch;
                    const p0 = encoded[read_pos .. read_pos + n];
                    const p1 = encoded[read_pos + n .. read_pos + n * 2];
                    read_pos += n * 2;

                    let pixel: u32 = 0;
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        const diff: u32 = ((p0[i] as u32) << 8) | (p1[i] as u32);
                        pixel = pixel +% diff;
                        std.mem.writeInt(u16, out[write_pos .. write_pos + 2][0..2], (pixel & 0xFFFF) as u16, .little);
                        write_pos += 2;
                    }
                },
                .u32 => {
                    if (read_pos + n * 4 > encoded.len) return ExrError.CompressionFailed;
                    if (write_pos + n * 4 > out.len) return ExrError.DecompressedSizeMismatch;
                    const p0 = encoded[read_pos .. read_pos + n];
                    const p1 = encoded[read_pos + n .. read_pos + n * 2];
                    const p2 = encoded[read_pos + n * 2 .. read_pos + n * 3];
                    const p3 = encoded[read_pos + n * 3 .. read_pos + n * 4];
                    read_pos += n * 4;

                    let pixel: u32 = 0;
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        const diff: u32 = ((p0[i] as u32) << 24) |
                            ((p1[i] as u32) << 16) |
                            ((p2[i] as u32) << 8) |
                            (p3[i] as u32);
                        pixel = pixel +% diff;
                        std.mem.writeInt(u32, out[write_pos .. write_pos + 4][0..4], pixel, .little);
                        write_pos += 4;
                    }
                },
                .f32 => {
                    if (read_pos + n * 3 > encoded.len) return ExrError.CompressionFailed;
                    if (write_pos + n * 4 > out.len) return ExrError.DecompressedSizeMismatch;
                    const p0 = encoded[read_pos .. read_pos + n];
                    const p1 = encoded[read_pos + n .. read_pos + n * 2];
                    const p2 = encoded[read_pos + n * 2 .. read_pos + n * 3];
                    read_pos += n * 3;

                    let pixel: u32 = 0;
                    let i: usize = 0;
                    while (i < n) : (i += 1) {
                        const diff: u32 = ((p0[i] as u32) << 24) |
                            ((p1[i] as u32) << 16) |
                            ((p2[i] as u32) << 8);
                        pixel = pixel +% diff;
                        std.mem.writeInt(u32, out[write_pos .. write_pos + 4][0..4], pixel, .little);
                        write_pos += 4;
                    }
                },
            }
        }
    }

    if (pedantic && read_pos != encoded.len) return ExrError.CompressionFailed;
    if (write_pos != expected_byte_size) return ExrError.DecompressedSizeMismatch;
    return out;
}
