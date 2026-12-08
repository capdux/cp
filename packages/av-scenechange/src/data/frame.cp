// Video metadata, Sequence descriptors, and synthetic Frame helpers built on `v-frame`.
const std = @import("std");
import {
    ChromaSubsampling,
    Frame,
    FrameBuilder,
    Plane,
    PlaneGeometry,
    assertPixelType,
    bitDepthMidpoint,
} from "v-frame";
import { Rational32 } from "../math.cp";

/// Video stream properties corresponding to `av_decoders::VideoDetails`.
pub const VideoDetails = struct {
    width: usize,
    height: usize,
    bit_depth: u8,
    chroma_sampling: ChromaSubsampling,
    frame_rate: Rational32,
    total_frames: usize?,

    pub static fn new(
        width: usize,
        height: usize,
        bit_depth: u8,
        chroma_sampling: ChromaSubsampling,
        frame_rate: Rational32,
    ): VideoDetails {
        return VideoDetails {
            width: width,
            height: height,
            bit_depth: bit_depth,
            chroma_sampling: chroma_sampling,
            frame_rate: frame_rate,
            total_frames: null,
        };
    }

    pub fn timeBase(): Rational32 {
        return _.frame_rate.recip();
    }

    pub fn pixelCount(): usize {
        return _.width * _.height;
    }
};

/// Minimal sequence configuration matching rav1e's `Sequence` used in inter estimation.
pub const Sequence = struct {
    width: usize,
    height: usize,
    bit_depth: usize,
    chroma_sampling: ChromaSubsampling,
    time_base: Rational32,
    sb_size_log2: usize,

    pub static fn new(
        width: usize,
        height: usize,
        bit_depth: usize,
        chroma_sampling: ChromaSubsampling,
        time_base: Rational32,
    ): Sequence {
        return Sequence {
            width: width,
            height: height,
            bit_depth: bit_depth,
            chroma_sampling: chroma_sampling,
            time_base: time_base,
            sb_size_log2: 6,
        };
    }

    pub fn sbSize(): usize {
        return @as(usize, 1) << @as(u6, @intCast(_.sb_size_log2));
    }
};

/// Per-frame invariants passed through motion estimation and cost scoring.
pub const FrameInvariants = struct {
    width: usize,
    height: usize,
    sb_width: usize,
    sb_height: usize,
    w_in_b: usize,
    h_in_b: usize,
    bit_depth: usize,
    frame_rate: Rational32,

    pub static fn new(
        width: usize,
        height: usize,
        bit_depth: usize,
        frame_rate: Rational32,
    ): FrameInvariants {
        const w_in_b = 2 * ((width + 7) >> 3);
        const h_in_b = 2 * ((height + 7) >> 3);
        return FrameInvariants {
            width: width,
            height: height,
            sb_width: (width + 63) >> 6,
            sb_height: (height + 63) >> 6,
            w_in_b: w_in_b,
            h_in_b: h_in_b,
            bit_depth: bit_depth,
            frame_rate: frame_rate,
        };
    }
};

/// Helper: builds a solid-color `v-frame` `Frame(T)` with luma value `luma_val`.
pub fn createSolidFrame(
    comptime T: type,
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    subsampling: ChromaSubsampling,
    bit_depth: u8,
    luma_val: T,
): !Frame(T) {
    assertPixelType(T);
    const builder = FrameBuilder.new(width, height, subsampling, bit_depth);
    let frame = builder.build(T, allocator)?;
    errdefer frame.deinit();

    const s = frame.y_plane.geometry().stride();
    const o = frame.y_plane.geometry().dataOrigin();
    let d = frame.y_plane.dataMut();
    let y: usize = 0;
    while (y < height) {
        @memset(d[o + y * s .. o + y * s + width], luma_val);
        y += 1;
    }

    const mid: T = @intCast(bitDepthMidpoint(bit_depth)?);
    if (frame.u_plane != null) {
        let u = &frame.u_plane.?;
        @memset(u.dataMut(), mid);
    }
    if (frame.v_plane != null) {
        let v = &frame.v_plane.?;
        @memset(v.dataMut(), mid);
    }
    return frame;
}

/// Helper: builds a horizontal/vertical gradient `v-frame` `Frame(T)` shifted by `phase`.
pub fn createGradientFrame(
    comptime T: type,
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    subsampling: ChromaSubsampling,
    bit_depth: u8,
    phase: usize,
): !Frame(T) {
    assertPixelType(T);
    const builder = FrameBuilder.new(width, height, subsampling, bit_depth);
    let frame = builder.build(T, allocator)?;
    errdefer frame.deinit();

    const max_val: usize = (@as(usize, 1) << @as(u6, @intCast(bit_depth))) - 1;
    const s = frame.y_plane.geometry().stride();
    const o = frame.y_plane.geometry().dataOrigin();
    let d = frame.y_plane.dataMut();
    let y: usize = 0;
    while (y < height) {
        let x: usize = 0;
        while (x < width) {
            const v = ((x * 3 + y * 2 + phase * 7) % (max_val + 1));
            d[o + y * s + x] = @intCast(v);
            x += 1;
        }
        y += 1;
    }
    return frame;
}

/// Helper: builds a shifted checkerboard `v-frame` `Frame(T)` (useful for motion-estimation tests).
pub fn createCheckerFrame(
    comptime T: type,
    allocator: std.mem.Allocator,
    width: usize,
    height: usize,
    subsampling: ChromaSubsampling,
    bit_depth: u8,
    cell_size: usize,
    shift_x: usize,
    shift_y: usize,
    low_val: T,
    high_val: T,
): !Frame(T) {
    assertPixelType(T);
    const builder = FrameBuilder.new(width, height, subsampling, bit_depth);
    let frame = builder.build(T, allocator)?;
    errdefer frame.deinit();

    const cs = @max(@as(usize, 1), cell_size);
    const s = frame.y_plane.geometry().stride();
    const o = frame.y_plane.geometry().dataOrigin();
    let d = frame.y_plane.dataMut();
    let y: usize = 0;
    while (y < height) {
        let x: usize = 0;
        while (x < width) {
            const cx = (x + shift_x) / cs;
            const cy = (y + shift_y) / cs;
            d[o + y * s + x] = if (((cx + cy) & 1) == 0) low_val else high_val;
            x += 1;
        }
        y += 1;
    }
    return frame;
}
