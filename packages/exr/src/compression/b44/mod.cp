// OpenEXR B44 and B44A lossy 4x4 half-float block compression and decompression.
// Ported from crates.io/exr@1.74.3 `src/compression/b44/mod.rs` (OpenEXR `ImfB44Compressor.cpp`).

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { ExrError, usizeToI32 } from "../../error.cp";
import { Vec2Usize, modP, minUsize } from "../../math.cp";
import { ChannelList, IntegerBounds, SampleType } from "../../meta/attribute.cp";
import { convertToLog, convertFromLog } from "./table.cp";

const BLOCK_SAMPLE_COUNT: usize = 4;
const SIX_BITS: u32 = 0x3F;
const BIAS: i32 = 0x20;

/// Rounding right-shift used by B44 difference quantization.
pub fn shiftAndRound(x_in: i32, shift_in: i32): i32 {
    const x: i32 = x_in << 1;
    const s1: u5 = shift_in as u5;
    const a: i32 = (@as(i32, 1) << s1) - 1;
    const s2: u5 = (shift_in + 1) as u5;
    const b: i32 = (x >> s2) & 1;
    return (x + a + b) >> s2;
}

/// Pack a 4x4 block of 16-bit half-float bit patterns (`s`) into either 14 bytes (B44)
/// or 3 bytes (B44A flat-field optimization when `optimize_flat_fields == true`).
/// Returns the number of bytes written to `b` (`3` or `14`).
pub fn packBlock(
    s: [16]u16,
    b: []u8,
    optimize_flat_fields: bool,
    exact_max: bool,
): usize {
    let t: [16]u16 = [0; 16];
    let t_max: u16 = 0;

    let i: usize = 0;
    while (i < 16) : (i += 1) {
        if ((s[i] & 0x7C00) == 0x7C00) {
            t[i] = 0x8000;
        } else if ((s[i] & 0x8000) != 0) {
            t[i] = ~s[i];
        } else {
            t[i] = s[i] | 0x8000;
        }
        if (t[i] > t_max) t_max = t[i];
    }

    let shift: i32 = -1;
    let d: [16]i32 = [0; 16];
    let r: [15]i32 = [0; 15];
    let r_min: i32 = 0;
    let r_max: i32 = 0;

    while (true) {
        shift += 1;

        i = 0;
        while (i < 16) : (i += 1) {
            d[i] = shiftAndRound((t_max as i32) - (t[i] as i32), shift);
        }

        // Convert absolute differences into running differences
        r[0] = d[0] - d[4] + BIAS;
        r[1] = d[4] - d[8] + BIAS;
        r[2] = d[8] - d[12] + BIAS;

        r[3] = d[0] - d[1] + BIAS;
        r[4] = d[4] - d[5] + BIAS;
        r[5] = d[8] - d[9] + BIAS;
        r[6] = d[12] - d[13] + BIAS;

        r[7] = d[1] - d[2] + BIAS;
        r[8] = d[5] - d[6] + BIAS;
        r[9] = d[9] - d[10] + BIAS;
        r[10] = d[13] - d[14] + BIAS;

        r[11] = d[2] - d[3] + BIAS;
        r[12] = d[6] - d[7] + BIAS;
        r[13] = d[10] - d[11] + BIAS;
        r[14] = d[14] - d[15] + BIAS;

        r_min = r[0];
        r_max = r[0];
        let k: usize = 1;
        while (k < 15) : (k += 1) {
            if (r[k] < r_min) r_min = r[k];
            if (r[k] > r_max) r_max = r[k];
        }

        if (r_min >= 0 && r_max <= 0x3F) break;
    }

    if (r_min == BIAS && r_max == BIAS && optimize_flat_fields) {
        // Flat block: encode in 3 bytes with sentinel 0xFC
        b[0] = ((t[0] >> 8) & 0xFF) as u8;
        b[1] = (t[0] & 0xFF) as u8;
        b[2] = 0xFC;
        return 3;
    }

    if (exact_max) {
        const s_shift: u5 = shift as u5;
        t[0] = t_max -% ((d[0] << s_shift) as u16);
    }

    b[0] = ((t[0] >> 8) & 0xFF) as u8;
    b[1] = (t[0] & 0xFF) as u8;

    b[2] = (((shift << 2) | (r[0] >> 4)) & 0xFF) as u8;
    b[3] = (((r[0] << 4) | (r[1] >> 2)) & 0xFF) as u8;
    b[4] = (((r[1] << 6) | r[2]) & 0xFF) as u8;

    b[5] = (((r[3] << 2) | (r[4] >> 4)) & 0xFF) as u8;
    b[6] = (((r[4] << 4) | (r[5] >> 2)) & 0xFF) as u8;
    b[7] = (((r[5] << 6) | r[6]) & 0xFF) as u8;

    b[8] = (((r[7] << 2) | (r[8] >> 4)) & 0xFF) as u8;
    b[9] = (((r[8] << 4) | (r[9] >> 2)) & 0xFF) as u8;
    b[10] = (((r[9] << 6) | r[10]) & 0xFF) as u8;

    b[11] = (((r[11] << 2) | (r[12] >> 4)) & 0xFF) as u8;
    b[12] = (((r[12] << 4) | (r[13] >> 2)) & 0xFF) as u8;
    b[13] = (((r[13] << 6) | r[14]) & 0xFF) as u8;

    return 14;
}

/// Unpack a 14-byte B44 block into 16 half-float bit patterns.
pub fn unpack14(b: []const u8, s: *[16]u16) {
    const b0: u32 = b[0] as u32;
    const b1: u32 = b[1] as u32;
    const b2: u32 = b[2] as u32;
    const b3: u32 = b[3] as u32;
    const b4: u32 = b[4] as u32;
    const b5: u32 = b[5] as u32;
    const b6: u32 = b[6] as u32;
    const b7: u32 = b[7] as u32;
    const b8: u32 = b[8] as u32;
    const b9: u32 = b[9] as u32;
    const b10: u32 = b[10] as u32;
    const b11: u32 = b[11] as u32;
    const b12: u32 = b[12] as u32;
    const b13: u32 = b[13] as u32;

    const shift: u5 = @truncate(b2 >> 2);
    const bias: u32 = @as(u32, 0x20) << shift;

    s[0] = ((b0 << 8) | b1) as u16;
    s[4] = ((s[0] as u32) +% ((((b2 << 4) | (b3 >> 4)) & SIX_BITS) << shift) -% bias) as u16;
    s[8] = ((s[4] as u32) +% ((((b3 << 2) | (b4 >> 6)) & SIX_BITS) << shift) -% bias) as u16;
    s[12] = ((s[8] as u32) +% ((b4 & SIX_BITS) << shift) -% bias) as u16;

    s[1] = ((s[0] as u32) +% (((b5 >> 2) & SIX_BITS) << shift) -% bias) as u16;
    s[5] = ((s[4] as u32) +% ((((b5 << 4) | (b6 >> 4)) & SIX_BITS) << shift) -% bias) as u16;
    s[9] = ((s[8] as u32) +% ((((b6 << 2) | (b7 >> 6)) & SIX_BITS) << shift) -% bias) as u16;
    s[13] = ((s[12] as u32) +% ((b7 & SIX_BITS) << shift) -% bias) as u16;

    s[2] = ((s[1] as u32) +% (((b8 >> 2) & SIX_BITS) << shift) -% bias) as u16;
    s[6] = ((s[5] as u32) +% ((((b8 << 4) | (b9 >> 4)) & SIX_BITS) << shift) -% bias) as u16;
    s[10] = ((s[9] as u32) +% ((((b9 << 2) | (b10 >> 6)) & SIX_BITS) << shift) -% bias) as u16;
    s[14] = ((s[13] as u32) +% ((b10 & SIX_BITS) << shift) -% bias) as u16;

    s[3] = ((s[2] as u32) +% (((b11 >> 2) & SIX_BITS) << shift) -% bias) as u16;
    s[7] = ((s[6] as u32) +% ((((b11 << 4) | (b12 >> 4)) & SIX_BITS) << shift) -% bias) as u16;
    s[11] = ((s[10] as u32) +% ((((b12 << 2) | (b13 >> 6)) & SIX_BITS) << shift) -% bias) as u16;
    s[15] = ((s[14] as u32) +% ((b13 & SIX_BITS) << shift) -% bias) as u16;

    let i: usize = 0;
    while (i < 16) : (i += 1) {
        if ((s[i] & 0x8000) != 0) {
            s[i] &= 0x7FFF;
        } else {
            s[i] = ~s[i];
        }
    }
}

/// Unpack a 3-byte B44A flat-field block into 16 identical half-float bit patterns.
pub fn unpack3(b: []const u8, s: *[16]u16) {
    let val: u16 = (((b[0] as u16) << 8) | (b[1] as u16));
    if ((val & 0x8000) != 0) {
        val &= 0x7FFF;
    } else {
        val = ~val;
    }
    let i: usize = 0;
    while (i < 16) : (i += 1) {
        s[i] = val;
    }
}

struct B44ChannelInfo {
    pub sample_type: SampleType,
    pub quantize_linearly: bool,
    pub resolution: Vec2Usize,
    pub y_sampling: usize,
    pub start_byte: usize,
    pub cursor_byte: usize,
}

/// Compress native-endian pixel bytes using OpenEXR B44 (`optimize_flat_fields == false`)
/// or B44A (`optimize_flat_fields == true`).
/// Non-F16 channels (F32, U32) are stored uncompressed verbatim per OpenEXR spec.
pub fn compress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    uncompressed_ne: []const u8,
    rectangle: IntegerBounds,
    optimize_flat_fields: bool,
): ([]u8) ! ExrError {
    if (uncompressed_ne.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    // Separate interleaved scanline data into per-channel planar byte buffers
    let infos = unsafe { allocator.alloc(B44ChannelInfo, channels.list.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(infos); } }

    let total_planar_bytes: usize = 0;
    let ci: usize = 0;
    while (ci < channels.list.len) : (ci += 1) {
        const ch = channels.list[ci];
        const res = ch.subsampledSize(rectangle.size);
        const ch_bytes = res.area() * ch.sample_type.bytesPerSample();
        infos[ci] = B44ChannelInfo {
            sample_type: ch.sample_type,
            quantize_linearly: ch.quantize_linearly,
            resolution: res,
            y_sampling: ch.sampling.y,
            start_byte: total_planar_bytes,
            cursor_byte: total_planar_bytes,
        };
        total_planar_bytes += ch_bytes;
    }

    let planar = unsafe { allocator.alloc(u8, total_planar_bytes) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(planar); } }

    const end_pt = rectangle.end() catch |e| return e;
    let read_pos: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        ci = 0;
        while (ci < infos.len) : (ci += 1) {
            const sy = usizeToI32(infos[ci].y_sampling) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const row_bytes = infos[ci].resolution.x * infos[ci].sample_type.bytesPerSample();
            if (read_pos + row_bytes > uncompressed_ne.len) return ExrError.Invalid;
            @memcpy(planar[infos[ci].cursor_byte .. infos[ci].cursor_byte + row_bytes], uncompressed_ne[read_pos .. read_pos + row_bytes]);
            read_pos += row_bytes;
            infos[ci].cursor_byte += row_bytes;
        }
    }

    let out = OwnedBytes.init(allocator);
    out.reserve(uncompressed_ne.len) catch return ExrError.OutOfMemory;

    for (info of infos) {
        const ch_len = info.resolution.area() * info.sample_type.bytesPerSample();
        const ch_bytes = planar[info.start_byte .. info.start_byte + ch_len];

        if (info.sample_type != .f16) {
            // F32 and U32 channels are stored verbatim in little-endian
            out.appendSlice(ch_bytes) catch return ExrError.OutOfMemory;
            continue;
        }

        const w = info.resolution.x;
        const h = info.resolution.y;
        let by: usize = 0;
        while (by < h) : (by += BLOCK_SAMPLE_COUNT) {
            let bx: usize = 0;
            while (bx < w) : (bx += BLOCK_SAMPLE_COUNT) {
                let s: [16]u16 = [0; 16];
                let dy: usize = 0;
                while (dy < BLOCK_SAMPLE_COUNT) : (dy += 1) {
                    const src_y = minUsize(by + dy, h - 1);
                    let dx: usize = 0;
                    while (dx < BLOCK_SAMPLE_COUNT) : (dx += 1) {
                        const src_x = minUsize(bx + dx, w - 1);
                        const idx = (src_y * w + src_x) * 2;
                        s[dy * 4 + dx] = std.mem.readInt(u16, ch_bytes[idx .. idx + 2][0..2], .little);
                    }
                }

                if (info.quantize_linearly) {
                    convertToLog(&s);
                }

                let packed_buf: [14]u8 = [0; 14];
                const packed_len = packBlock(s, &packed_buf, optimize_flat_fields, !info.quantize_linearly);
                out.appendSlice(packed_buf[0..packed_len]) catch return ExrError.OutOfMemory;
            }
        }
    }

    return out.toOwnedSlice() catch return ExrError.OutOfMemory;
}

/// Decompress OpenEXR B44 / B44A bytes back into native-endian pixel bytes.
pub fn decompress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    compressed_le: []const u8,
    rectangle: IntegerBounds,
    expected_byte_size: usize,
    pedantic: bool,
): ([]u8) ! ExrError {
    if (expected_byte_size == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }

    let infos = unsafe { allocator.alloc(B44ChannelInfo, channels.list.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(infos); } }

    let total_planar_bytes: usize = 0;
    let ci: usize = 0;
    while (ci < channels.list.len) : (ci += 1) {
        const ch = channels.list[ci];
        const res = ch.subsampledSize(rectangle.size);
        const ch_bytes = res.area() * ch.sample_type.bytesPerSample();
        infos[ci] = B44ChannelInfo {
            sample_type: ch.sample_type,
            quantize_linearly: ch.quantize_linearly,
            resolution: res,
            y_sampling: ch.sampling.y,
            start_byte: total_planar_bytes,
            cursor_byte: total_planar_bytes,
        };
        total_planar_bytes += ch_bytes;
    }

    let planar = unsafe { allocator.alloc(u8, total_planar_bytes) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(planar); } }

    let in_pos: usize = 0;
    for (info of infos) {
        const ch_len = info.resolution.area() * info.sample_type.bytesPerSample();
        let ch_dst = planar[info.start_byte .. info.start_byte + ch_len];

        if (info.sample_type != .f16) {
            if (in_pos + ch_len > compressed_le.len) return ExrError.CompressionFailed;
            @memcpy(ch_dst, compressed_le[in_pos .. in_pos + ch_len]);
            in_pos += ch_len;
            continue;
        }

        const w = info.resolution.x;
        const h = info.resolution.y;
        let by: usize = 0;
        while (by < h) : (by += BLOCK_SAMPLE_COUNT) {
            let bx: usize = 0;
            while (bx < w) : (bx += BLOCK_SAMPLE_COUNT) {
                if (in_pos + 3 > compressed_le.len) return ExrError.CompressionFailed;
                let s: [16]u16 = [0; 16];
                if (compressed_le[in_pos + 2] == 0xFC) {
                    unpack3(compressed_le[in_pos .. in_pos + 3], &s);
                    in_pos += 3;
                } else {
                    if (in_pos + 14 > compressed_le.len) return ExrError.CompressionFailed;
                    unpack14(compressed_le[in_pos .. in_pos + 14], &s);
                    in_pos += 14;
                }

                if (info.quantize_linearly) {
                    convertFromLog(&s);
                }

                const max_dy = minUsize(BLOCK_SAMPLE_COUNT, h - by);
                const max_dx = minUsize(BLOCK_SAMPLE_COUNT, w - bx);
                let dy: usize = 0;
                while (dy < max_dy) : (dy += 1) {
                    let dx: usize = 0;
                    while (dx < max_dx) : (dx += 1) {
                        const idx = ((by + dy) * w + (bx + dx)) * 2;
                        std.mem.writeInt(u16, ch_dst[idx .. idx + 2][0..2], s[dy * 4 + dx], .little);
                    }
                }
            }
        }
    }

    if (pedantic && in_pos != compressed_le.len) return ExrError.CompressionFailed;

    // Re-interleave planar channels into scanline order
    let out = unsafe { allocator.alloc(u8, expected_byte_size) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }

    const end_pt = rectangle.end() catch |e| return e;
    let write_pos: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        ci = 0;
        while (ci < infos.len) : (ci += 1) {
            const sy = usizeToI32(infos[ci].y_sampling) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const row_bytes = infos[ci].resolution.x * infos[ci].sample_type.bytesPerSample();
            if (write_pos + row_bytes > out.len) return ExrError.DecompressedSizeMismatch;
            @memcpy(out[write_pos .. write_pos + row_bytes], planar[infos[ci].cursor_byte .. infos[ci].cursor_byte + row_bytes]);
            write_pos += row_bytes;
            infos[ci].cursor_byte += row_bytes;
        }
    }

    if (write_pos != expected_byte_size) return ExrError.DecompressedSizeMismatch;
    return out;
}
