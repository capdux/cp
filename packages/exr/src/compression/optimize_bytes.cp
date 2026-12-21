// Byte predictor, byte-plane separation/interleaving, and endianness conversion for OpenEXR codecs.
// Ported from crates.io/exr@1.74.3 `src/compression/mod.rs` (`optimize_bytes`).

const std = @import("std");
import { ExrError, usizeToI32 } from "../error.cp";
import { modP } from "../math.cp";
import { isNativeLittleEndian } from "../io.cp";
import { ChannelList, IntegerBounds, SampleType } from "../meta/attribute.cp";

/// Convert predictor-encoded differences back into original sample bytes in place.
/// Inverse of `samplesToDifferences`.
/// OpenEXR algorithm: `p[i] = (p[i - 1] + p[i] - 128) mod 256` for `i = 1..len`.
pub fn differencesToSamples(buffer: []u8) {
    if (buffer.len < 2) return;
    let i: usize = 1;
    while (i < buffer.len) : (i += 1) {
        const d: i32 = (buffer[i - 1] as i32) + (buffer[i] as i32) - 128;
        buffer[i] = (d & 0xFF) as u8;
    }
}

/// Convert sample bytes into predictor-encoded differences in place.
/// Inverse of `differencesToSamples`.
/// OpenEXR algorithm: iterate backwards from `len - 1` down to `1`:
/// `p[i] = (p[i] - p[i - 1] + 128) mod 256`.
pub fn samplesToDifferences(buffer: []u8) {
    if (buffer.len < 2) return;
    let i: usize = buffer.len - 1;
    while (i > 0) : (i -= 1) {
        const d: i32 = (buffer[i] as i32) - (buffer[i - 1] as i32) + 128;
        buffer[i] = (d & 0xFF) as u8;
    }
}

/// Interleave even and odd byte halves back into sequential byte order.
/// Inverse of `separateBytesFragments`.
/// OpenEXR stores `[b0, b2, b4, ..., b1, b3, b5, ...]` to improve RLE/ZIP compression.
pub fn interleaveByteBlocks(allocator: std.mem.Allocator, buffer: []u8): void ! ExrError {
    if (buffer.len <= 1) return;
    let temp = unsafe { allocator.alloc(u8, buffer.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(temp); } }

    const first_half_len = (buffer.len + 1) / 2;
    let t1: usize = 0;
    let t2: usize = first_half_len;
    let s: usize = 0;

    while (s < buffer.len) {
        temp[s] = buffer[t1];
        s += 1;
        t1 += 1;
        if (s < buffer.len) {
            temp[s] = buffer[t2];
            s += 1;
            t2 += 1;
        }
    }
    @memcpy(buffer, temp);
}

/// Separate sequential bytes into even-indexed first half and odd-indexed second half.
/// Inverse of `interleaveByteBlocks`.
pub fn separateBytesFragments(allocator: std.mem.Allocator, buffer: []u8): void ! ExrError {
    if (buffer.len <= 1) return;
    let temp = unsafe { allocator.alloc(u8, buffer.len) } catch return ExrError.OutOfMemory;
    defer { unsafe { allocator.free(temp); } }

    const first_half_len = (buffer.len + 1) / 2;
    let t1: usize = 0;
    let t2: usize = first_half_len;
    let s: usize = 0;

    while (s < buffer.len) {
        temp[t1] = buffer[s];
        t1 += 1;
        s += 1;
        if (s < buffer.len) {
            temp[t2] = buffer[s];
            t2 += 1;
            s += 1;
        }
    }
    @memcpy(buffer, temp);
}

/// Convert a channel-interleaved scanline block between little-endian and native endianness.
/// On little-endian hosts (x86_64, aarch64), this is a zero-cost no-op.
pub fn convertEndiannessByChannels(
    data: []u8,
    channels: ChannelList,
    rectangle: IntegerBounds,
): void ! ExrError {
    if (isNativeLittleEndian()) return;
    const end_pt = rectangle.end() catch |e| return e;
    let offset: usize = 0;

    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        for (ch of channels.list) {
            const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const sub_x = ch.subsampledSize(rectangle.size).x;
            const elem_size = ch.sample_type.bytesPerSample();
            const byte_count = sub_x * elem_size;
            if (offset + byte_count > data.len) return ExrError.Invalid;

            if (elem_size == 2) {
                let i: usize = 0;
                while (i < byte_count) : (i += 2) {
                    const tmp = data[offset + i];
                    data[offset + i] = data[offset + i + 1];
                    data[offset + i + 1] = tmp;
                }
            } else if (elem_size == 4) {
                let i: usize = 0;
                while (i < byte_count) : (i += 4) {
                    const b0 = data[offset + i];
                    const b1 = data[offset + i + 1];
                    data[offset + i] = data[offset + i + 3];
                    data[offset + i + 1] = data[offset + i + 2];
                    data[offset + i + 2] = b1;
                    data[offset + i + 3] = b0;
                }
            }
            offset += byte_count;
        }
    }
}

/// Compute exact uncompressed byte length for a scanline or tile block over `rectangle`.
pub fn expectedBlockByteSize(channels: ChannelList, rectangle: IntegerBounds): usize ! ExrError {
    const end_pt = rectangle.end() catch |e| return e;
    let total: usize = 0;
    let y: i32 = rectangle.position.y;
    while (y < end_pt.y) : (y += 1) {
        for (ch of channels.list) {
            const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
            if (modP(y, sy) != 0) continue;
            const sub_x = ch.subsampledSize(rectangle.size).x;
            total += sub_x * ch.sample_type.bytesPerSample();
        }
    }
    return total;
}
