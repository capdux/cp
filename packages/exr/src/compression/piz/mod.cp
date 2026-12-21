// OpenEXR PIZ lossless compression (bitmap LUT compaction + 2D Haar wavelet + canonical Huffman).
// Ported from crates.io/exr@1.74.3 `src/compression/piz/mod.rs` (OpenEXR `ImfPizCompressor.cpp`).

const std = @import("std");
import { ExrError, usizeToI32, usizeToU16 } from "../../error.cp";
import { Vec2Usize, modP } from "../../math.cp";
import { SliceReader, BufferWriter } from "../../io.cp";
import { ChannelList, IntegerBounds, SampleType } from "../../meta/attribute.cp";
import { encode as waveletEncode, decode as waveletDecode } from "./wavelet.cp";
import { compress as huffmanCompress, decompress as huffmanDecompress } from "./huffman.cp";

pub const U16_RANGE: usize = 1 << 16; // 65536
pub const BITMAP_SIZE: usize = U16_RANGE >> 3; // 8192 bytes

struct PizChannelLayout {
    pub tmp_start: usize,
    pub tmp_cursor: usize,
    pub resolution: Vec2Usize,
    pub y_sampling: usize,
    pub u16s_per_pixel: usize,
}

/// Range of non-zero bytes in the 8192-byte PIZ symbol bitmap.
pub struct BitmapRange {
    pub min_non_zero: u16,
    pub max_non_zero: u16,
}

/// Build the 8192-byte presence bitmap for all 16-bit values occurring in `data`.
/// Byte 0 bit 0 (value `0`) is cleared per OpenEXR spec because `0` is always implicitly present.
pub fn bitmapFromData(data: []const u16, bitmap: []u8): BitmapRange {
    @memset(bitmap, 0);
    for (val of data) {
        bitmap[(val >> 3) as usize] |= (@as(u8, 1) << (@as(u3, @truncate(val & 7))));
    }
    bitmap[0] &= ~@as(u8, 1);

    let min_nz: usize = BITMAP_SIZE - 1;
    let max_nz: usize = 0;
    let i: usize = 0;
    while (i < BITMAP_SIZE) : (i += 1) {
        if (bitmap[i] != 0) {
            if (i < min_nz) min_nz = i;
            if (i > max_nz) max_nz = i;
        }
    }
    return BitmapRange {
        min_non_zero: min_nz as u16,
        max_non_zero: max_nz as u16,
    };
}

/// Result of constructing a forward or reverse 65536-entry LUT from a PIZ bitmap.
pub struct LookupTableResult {
    pub lut: []u16,
    pub max_value: u16,
}

/// Build forward LUT mapping original `u16` values into a dense contiguous range `0..=max_value`.
pub fn forwardLookupTableFromBitmap(
    allocator: std.mem.Allocator,
    bitmap: []const u8,
): LookupTableResult ! ExrError {
    let lut = unsafe { allocator.alloc(u16, U16_RANGE) } catch return ExrError.OutOfMemory;
    let k: u32 = 0;
    let i: usize = 0;
    while (i < U16_RANGE) : (i += 1) {
        if (i == 0 || (bitmap[i >> 3] & (@as(u8, 1) << (@as(u3, @truncate(i & 7))))) != 0) {
            lut[i] = k as u16;
            k += 1;
        } else {
            lut[i] = 0;
        }
    }
    const max_val: u16 = if (k > 0) (k - 1) as u16 else 0;
    return LookupTableResult { lut: lut, max_value: max_val };
}

/// Build reverse LUT mapping compacted `0..=max_value` indices back to original `u16` values.
pub fn reverseLookupTableFromBitmap(
    allocator: std.mem.Allocator,
    bitmap: []const u8,
): LookupTableResult ! ExrError {
    let lut = unsafe { allocator.alloc(u16, U16_RANGE) } catch return ExrError.OutOfMemory;
    @memset(lut, 0);
    let k: usize = 0;
    let i: usize = 0;
    while (i < U16_RANGE) : (i += 1) {
        if (i == 0 || (bitmap[i >> 3] & (@as(u8, 1) << (@as(u3, @truncate(i & 7))))) != 0) {
            lut[k] = i as u16;
            k += 1;
        }
    }
    const max_val: u16 = if (k > 0) (k - 1) as u16 else 0;
    return LookupTableResult { lut: lut, max_value: max_val };
}

/// Apply a 65536-entry `u16 -> u16` lookup table to `data` in place.
pub fn applyLookupTable(data: []u16, lut: []const u16) {
    let i: usize = 0;
    while (i < data.len) : (i += 1) {
        data[i] = lut[data[i] as usize];
    }
}

/// Build per-channel planar offsets inside the temporary `u16` PIZ buffer.
fn buildChannelLayouts(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    rectangle: IntegerBounds,
): ([]PizChannelLayout) ! ExrError {
    let layouts = unsafe { allocator.alloc(PizChannelLayout, channels.list.len) } catch return ExrError.OutOfMemory;
    let cursor: usize = 0;
    let i: usize = 0;
    while (i < channels.list.len) : (i += 1) {
        const ch = channels.list[i];
        const res = ch.subsampledSize(rectangle.size);
        const u16s_per_px = ch.sample_type.bytesPerSample() / 2;
        layouts[i] = PizChannelLayout {
            tmp_start: cursor,
            tmp_cursor: cursor,
            resolution: res,
            y_sampling: ch.sampling.y,
            u16s_per_pixel: u16s_per_px,
        };
        cursor += res.area() * u16s_per_px;
    }
    return layouts;
}

/// Compress native-endian pixel bytes using OpenEXR PIZ.
pub fn compress(
    allocator: std.mem.Allocator,
    channels: ChannelList,
    uncompressed_ne: []const u8,
    rectangle: IntegerBounds,
): ([]u8) ! ExrError {
    if (uncompressed_ne.len == 0) {
        return unsafe { allocator.alloc(u8, 0) } catch return ExrError.OutOfMemory;
    }
    if ((uncompressed_ne.len & 1) != 0) return ExrError.Invalid;

    const u16_count = uncompressed_ne.len / 2;
    let tmp_u16 = unsafe { allocator.alloc(u16, u16_count) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(tmp_u16); } }

    let layouts = buildChannelLayouts(allocator, channels, rectangle) catch |e| return e;
    defer { unsafe { allocator.free(layouts); } }

    // De-interleave scanlines into planar channel u16 slices
    const end_pt = rectangle.end() catch |e| return e;
    let read_pos: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        let ci: usize = 0;
        while (ci < layouts.len) : (ci += 1) {
            const sy = usizeToI32(layouts[ci].y_sampling) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;

            const line_u16s = layouts[ci].resolution.x * layouts[ci].u16s_per_pixel;
            const byte_len = line_u16s * 2;
            if (read_pos + byte_len > uncompressed_ne.len) return ExrError.Invalid;
            if (layouts[ci].tmp_cursor + line_u16s > tmp_u16.len) return ExrError.Invalid;

            let k: usize = 0;
            while (k < line_u16s) : (k += 1) {
                tmp_u16[layouts[ci].tmp_cursor + k] = std.mem.readInt(
                    u16,
                    uncompressed_ne[read_pos + k * 2 .. read_pos + k * 2 + 2][0..2],
                    .little,
                );
            }
            read_pos += byte_len;
            layouts[ci].tmp_cursor += line_u16s;
        }
    }

    // Build bitmap & compact symbol range
    let bitmap = unsafe { allocator.alloc(u8, BITMAP_SIZE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(bitmap); } }
    const bm_range = bitmapFromData(tmp_u16, bitmap);

    const fwd = forwardLookupTableFromBitmap(allocator, bitmap) catch |e| return e;
    defer { unsafe { allocator.free(fwd.lut); } }

    applyLookupTable(tmp_u16, fwd.lut);

    // Apply 2D Haar wavelet transform per channel (and per 16-bit lane for 32-bit channels)
    for (lay of layouts) {
        const ch_u16_count = lay.resolution.area() * lay.u16s_per_pixel;
        const ch_slice = tmp_u16[lay.tmp_start .. lay.tmp_start + ch_u16_count];
        let lane: usize = 0;
        while (lane < lay.u16s_per_pixel) : (lane += 1) {
            waveletEncode(
                ch_slice[lane..],
                lay.resolution,
                Vec2Usize.new(lay.u16s_per_pixel, lay.resolution.x * lay.u16s_per_pixel),
                fwd.max_value,
            ) catch |e| return e;
        }
    }

    // Huffman-compress the wavelet coefficients
    const huf_bytes = huffmanCompress(allocator, tmp_u16) catch |e| return e;
    defer { unsafe { allocator.free(huf_bytes); } }

    // Assemble PIZ payload: min_non_zero (u16), max_non_zero (u16), bitmap[min..=max], huf_len (i32), huf_bytes
    let writer = BufferWriter.init(allocator);
    errdefer writer.deinit();

    writer.writeU16Le(bm_range.min_non_zero) catch |e| return e;
    writer.writeU16Le(bm_range.max_non_zero) catch |e| return e;
    if (bm_range.min_non_zero <= bm_range.max_non_zero) {
        writer.writeSlice(bitmap[bm_range.min_non_zero as usize .. (bm_range.max_non_zero as usize) + 1]) catch |e| return e;
    }
    const huf_len_i32 = usizeToI32(huf_bytes.len) catch return ExrError.IntegerOverflow;
    writer.writeI32Le(huf_len_i32) catch |e| return e;
    writer.writeSlice(huf_bytes) catch |e| return e;

    return writer.toOwnedSlice();
}

/// Decompress OpenEXR PIZ compressed bytes back into native-endian pixel bytes.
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
    if ((expected_byte_size & 1) != 0) return ExrError.Invalid;

    const expected_u16_count = expected_byte_size / 2;
    let reader = SliceReader.init(compressed_le);

    const min_nz = (reader.readU16Le() catch return ExrError.CompressionFailed) as usize;
    const max_nz = (reader.readU16Le() catch return ExrError.CompressionFailed) as usize;
    if (min_nz >= BITMAP_SIZE || max_nz >= BITMAP_SIZE) return ExrError.CompressionFailed;

    let bitmap = unsafe { allocator.alloc(u8, BITMAP_SIZE) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(bitmap); } }
    @memset(bitmap, 0);

    if (min_nz <= max_nz) {
        const bm_len = max_nz - min_nz + 1;
        reader.readExact(bitmap[min_nz .. min_nz + bm_len]) catch return ExrError.CompressionFailed;
    }

    const rev = reverseLookupTableFromBitmap(allocator, bitmap) catch |e| return e;
    defer { unsafe { allocator.free(rev.lut); } }

    const huf_len = reader.readI32Le() catch return ExrError.CompressionFailed;
    if (huf_len < 0) return ExrError.CompressionFailed;
    const huf_slice = reader.remainingSlice();
    if (pedantic && (huf_len as usize) != huf_slice.len) {
        return ExrError.CompressionFailed;
    }

    const tmp_u16 = huffmanDecompress(allocator, huf_slice, expected_u16_count) catch |e| return e;
    defer { unsafe { allocator.free(tmp_u16); } }

    let layouts = buildChannelLayouts(allocator, channels, rectangle) catch |e| return e;
    defer { unsafe { allocator.free(layouts); } }

    // Inverse 2D Haar wavelet transform per channel
    for (lay of layouts) {
        const ch_u16_count = lay.resolution.area() * lay.u16s_per_pixel;
        if (lay.tmp_start + ch_u16_count > tmp_u16.len) return ExrError.CompressionFailed;
        const ch_slice = tmp_u16[lay.tmp_start .. lay.tmp_start + ch_u16_count];
        let lane: usize = 0;
        while (lane < lay.u16s_per_pixel) : (lane += 1) {
            waveletDecode(
                ch_slice[lane..],
                lay.resolution,
                Vec2Usize.new(lay.u16s_per_pixel, lay.resolution.x * lay.u16s_per_pixel),
                rev.max_value,
            ) catch |e| return e;
        }
    }

    // Expand compacted values back to original 16-bit range
    applyLookupTable(tmp_u16, rev.lut);

    // Re-interleave planar channels back into OpenEXR scanline order
    let out = unsafe { allocator.alloc(u8, expected_byte_size) } catch return ExrError.OutOfMemory;
    errdefer { unsafe { allocator.free(out); } }

    const end_pt = rectangle.end() catch |e| return e;
    let write_pos: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        let ci: usize = 0;
        while (ci < layouts.len) : (ci += 1) {
            const sy = usizeToI32(layouts[ci].y_sampling) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;

            const line_u16s = layouts[ci].resolution.x * layouts[ci].u16s_per_pixel;
            if (layouts[ci].tmp_cursor + line_u16s > tmp_u16.len) return ExrError.CompressionFailed;
            if (write_pos + line_u16s * 2 > out.len) return ExrError.DecompressedSizeMismatch;

            let k: usize = 0;
            while (k < line_u16s) : (k += 1) {
                std.mem.writeInt(
                    u16,
                    out[write_pos + k * 2 .. write_pos + k * 2 + 2][0..2],
                    tmp_u16[layouts[ci].tmp_cursor + k],
                    .little,
                );
            }
            write_pos += line_u16s * 2;
            layouts[ci].tmp_cursor += line_u16s;
        }
    }

    if (write_pos != expected_byte_size) return ExrError.DecompressedSizeMismatch;
    return out;
}
