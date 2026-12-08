// OpenEXR scanline/line indexing, LineRef, LineRefMut, and per-line sample slice iteration.
// Ported from crates.io/exr@1.74.3 `src/block/lines.rs`.

const std = @import("std");
import { ExrError, usizeToI32 } from "../error.cp";
import { Vec2Usize, F16, modP } from "../math.cp";
import { ChannelList, IntegerBounds, SampleType } from "../meta/attribute.cp";
import {
    readSamplesIntoF16,
    readSamplesIntoF32,
    readSamplesIntoU32,
    writeF16SamplesAs,
    writeF32SamplesAs,
    writeU32SamplesAs,
} from "./samples.cp";

/// Coordinates of a single horizontal line of samples belonging to one channel inside a layer.
pub struct LineIndex {
    /// Zero-based index of the layer (part) in `MetaData.headers`.
    pub layer: usize,
    /// Zero-based index of the channel in `header.channels.list`.
    pub channel: usize,
    /// Resolution level `(level_x, level_y)` (`(0, 0)` for scanline or full-res tile).
    pub level: Vec2Usize,
    /// Top-left pixel coordinate `(x, y)` of this line relative to the level origin.
    pub position: Vec2Usize,
    /// Number of samples along X in this line segment.
    pub sample_count: usize,

    pub fn eql(other: LineIndex): bool {
        return _.layer == other.layer &&
            _.channel == other.channel &&
            _.level.eql(other.level) &&
            _.position.eql(other.position) &&
            _.sample_count == other.sample_count;
    }
}

/// Immutable view of a single horizontal line of raw little-endian sample bytes in a decompressed block.
pub struct LineRef {
    pub location: LineIndex,
    pub sample_type: SampleType,
    pub bytes: []const u8,

    /// Read all samples in this line into an `f32` destination slice.
    pub fn readIntoF32(dst: []f32): void ! ExrError {
        if (dst.len != _.location.sample_count) return ExrError.Invalid;
        return readSamplesIntoF32(_.bytes, _.sample_type, dst);
    }

    /// Read all samples in this line into an `F16` destination slice.
    pub fn readIntoF16(dst: []F16): void ! ExrError {
        if (dst.len != _.location.sample_count) return ExrError.Invalid;
        return readSamplesIntoF16(_.bytes, _.sample_type, dst);
    }

    /// Read all samples in this line into a `u32` destination slice.
    pub fn readIntoU32(dst: []u32): void ! ExrError {
        if (dst.len != _.location.sample_count) return ExrError.Invalid;
        return readSamplesIntoU32(_.bytes, _.sample_type, dst);
    }
}

/// Mutable view of a single horizontal line of raw little-endian sample bytes in a block being encoded.
pub struct LineRefMut {
    pub location: LineIndex,
    pub sample_type: SampleType,
    pub bytes: []u8,

    /// Write `f32` samples into this line buffer (converting to `_.sample_type`).
    pub fn writeFromF32(src: []const f32): void ! ExrError {
        if (src.len != _.location.sample_count) return ExrError.Invalid;
        return writeF32SamplesAs(src, _.sample_type, _.bytes);
    }

    /// Write `F16` samples into this line buffer (converting to `_.sample_type`).
    pub fn writeFromF16(src: []const F16): void ! ExrError {
        if (src.len != _.location.sample_count) return ExrError.Invalid;
        return writeF16SamplesAs(src, _.sample_type, _.bytes);
    }

    /// Write `u32` samples into this line buffer (converting to `_.sample_type`).
    pub fn writeFromU32(src: []const u32): void ! ExrError {
        if (src.len != _.location.sample_count) return ExrError.Invalid;
        return writeU32SamplesAs(src, _.sample_type, _.bytes);
    }
}

/// Descriptor of a line's byte range inside a flat uncompressed block buffer.
pub struct LineRange {
    pub location: LineIndex,
    pub sample_type: SampleType,
    pub byte_start: usize,
    pub byte_end: usize,
}

/// Compute all line byte ranges within an uncompressed block covering `pixel_position..pixel_position+pixel_size`.
pub fn enumerateBlockLines(
    allocator: std.mem.Allocator,
    layer_index: usize,
    level: Vec2Usize,
    channels: ChannelList,
    pixel_position: Vec2Usize,
    pixel_size: Vec2Usize,
    data_window_origin_y: i32,
): ([]LineRange) ! ExrError {
    let out = std.ArrayListUnmanaged(LineRange).empty;
    errdefer out.deinit(allocator);

    let byte_cursor: usize = 0;
    let dy: usize = 0;
    while (dy < pixel_size.y) : (dy += 1) {
        const abs_y: i32 = data_window_origin_y + ((pixel_position.y + dy) as i32);
        let ch_idx: usize = 0;
        while (ch_idx < channels.list.len) : (ch_idx += 1) {
            const ch = channels.list[ch_idx];
            const sy = usizeToI32(ch.sampling.y) catch return ExrError.IntegerOverflow;
            if (modP(abs_y, sy) != 0) continue;

            const sample_count = ch.subsampledSize(pixel_size).x;
            const byte_len = sample_count * ch.sample_type.bytesPerSample();
            out.append(allocator, LineRange {
                location: LineIndex {
                    layer: layer_index,
                    channel: ch_idx,
                    level: level,
                    position: Vec2Usize.new(pixel_position.x, pixel_position.y + dy),
                    sample_count: sample_count,
                },
                sample_type: ch.sample_type,
                byte_start: byte_cursor,
                byte_end: byte_cursor + byte_len,
            }) catch return ExrError.OutOfMemory;
            byte_cursor += byte_len;
        }
    }

    return out.toOwnedSlice(allocator) catch return ExrError.OutOfMemory;
}
