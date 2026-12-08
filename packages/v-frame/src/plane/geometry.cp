// packages/v-frame/src/plane/geometry.cp
// Describes the geometry of a video plane, including visible dimensions, stride, padding, and subsampling.
const std = @import("std");
import { ChromaSubsampling } from "../chroma.cp";
import { SubsamplingError } from "./error.cp";

/// Describes the geometry of a plane, including dimensions and padding on all four sides.
/// `stride` is always equal to `width + pad_left + pad_right` and guaranteed non-zero.
pub struct PlaneGeometry {
    width_val: usize,
    height_val: usize,
    stride_val: usize,
    pad_left_val: usize,
    pad_right_val: usize,
    pad_top_val: usize,
    pad_bottom_val: usize,
    subsampling_x_val: u8,
    subsampling_y_val: u8,

    /// Returns a new `PlaneGeometry` with the given dimensions, padding, and subsampling.
    /// Returns `null` if `width`, `height`, `subsampling_x`, or `subsampling_y` is zero,
    /// or if stride / allocation size overflows `usize`.
    pub static fn new(
        w: usize,
        h: usize,
        p_left: usize,
        p_right: usize,
        p_top: usize,
        p_bottom: usize,
        ss_x: u8,
        ss_y: u8,
    ): PlaneGeometry? {
        if (w == 0 or h == 0 or ss_x == 0 or ss_y == 0) {
            return null;
        }
        const s1 = std.math.add(usize, w, p_left) catch return null;
        const s2 = std.math.add(usize, s1, p_right) catch return null;
        const ah1 = std.math.add(usize, h, p_top) catch return null;
        const ah2 = std.math.add(usize, ah1, p_bottom) catch return null;
        * = std.math.mul(usize, ah2, s2) catch return null;

        return PlaneGeometry{
            .width_val = w,
            .height_val = h,
            .stride_val = s2,
            .pad_left_val = p_left,
            .pad_right_val = p_right,
            .pad_top_val = p_top,
            .pad_bottom_val = p_bottom,
            .subsampling_x_val = ss_x,
            .subsampling_y_val = ss_y,
        };
    }

    /// Returns a new `PlaneGeometry` with zero padding.
    pub static fn unpadded(w: usize, h: usize, ss_x: u8, ss_y: u8): PlaneGeometry? {
        return PlaneGeometry.new(w, h, 0, 0, 0, 0, ss_x, ss_y);
    }

    pub fn width(): usize {
        return _.width_val;
    }

    pub fn height(): usize {
        return _.height_val;
    }

    pub fn stride(): usize {
        return _.stride_val;
    }

    pub fn padLeft(): usize {
        return _.pad_left_val;
    }

    pub fn padRight(): usize {
        return _.pad_right_val;
    }

    pub fn padTop(): usize {
        return _.pad_top_val;
    }

    pub fn padBottom(): usize {
        return _.pad_bottom_val;
    }

    pub fn subsamplingX(): u8 {
        return _.subsampling_x_val;
    }

    pub fn subsamplingY(): u8 {
        return _.subsampling_y_val;
    }

    pub fn hasPadding(): bool {
        return _.pad_left_val > 0 or _.pad_right_val > 0 or _.pad_top_val > 0 or _.pad_bottom_val > 0;
    }

    /// Returns a new `PlaneGeometry` subsampled from `_` according to `subsampling`.
    /// Returns `null` for `Monochrome`, a new `PlaneGeometry` for YUV formats, or
    /// `error.InvalidSubsampling` if dimensions or padding are not evenly divisible.
    pub fn forSubsampling(subsampling: ChromaSubsampling): !PlaneGeometry? {
        return switch (subsampling) {
            .Monochrome => null,
            .Yuv444 => _,
            .Yuv420 => _.subsampled(2, 2)?,
            .Yuv422 => _.subsampled(2, 1)?,
        };
    }

    pub fn subsampled(x: usize, y: usize): !PlaneGeometry {
        if (x == 0 or y == 0 or x > 255 or y > 255) {
            return error.InvalidSubsampling;
        }
        if ((_.width_val % x) != 0 or
            (_.height_val % y) != 0 or
            (_.pad_left_val % x) != 0 or
            (_.pad_right_val % x) != 0 or
            (_.pad_top_val % y) != 0 or
            (_.pad_bottom_val % y) != 0)
        {
            return error.InvalidSubsampling;
        }
        return PlaneGeometry.new(
            _.width_val / x,
            _.height_val / y,
            _.pad_left_val / x,
            _.pad_right_val / x,
            _.pad_top_val / y,
            _.pad_bottom_val / y,
            @intCast(x),
            @intCast(y),
        ) orelse return error.InvalidSubsampling;
    }

    /// Index of the first visible pixel `(0, 0)` in the flat buffer.
    pub fn dataOrigin(): usize {
        return _.stride_val * _.pad_top_val + _.pad_left_val;
    }

    /// Total height of the plane buffer, including top and bottom padding.
    pub fn allocHeight(): usize {
        return _.height_val + _.pad_top_val + _.pad_bottom_val;
    }

    /// Total number of pixels in the allocated buffer (including all padding).
    pub fn allocSize(): usize {
        return _.allocHeight() * _.stride_val;
    }

    /// Number of visible pixels (`width * height`).
    pub fn visiblePixelCount(): usize {
        return _.width_val * _.height_val;
    }

    /// Buffer offset of the start of visible row `y`, or `null` if `y >= height`.
    pub fn rowOffset(y: usize): usize? {
        if (y >= _.height_val) return null;
        return _.dataOrigin() + _.stride_val * y;
    }

    /// Buffer offset of visible pixel `(x, y)`, or `null` if out of bounds.
    pub fn pixelOffset(x: usize, y: usize): usize? {
        if (x >= _.width_val or y >= _.height_val) return null;
        return _.dataOrigin() + _.stride_val * y + x;
    }

    pub fn isInBounds(x: usize, y: usize): bool {
        return x < _.width_val and y < _.height_val;
    }

    pub fn eql(other: PlaneGeometry): bool {
        return _.width_val == other.width_val and
            _.height_val == other.height_val and
            _.stride_val == other.stride_val and
            _.pad_left_val == other.pad_left_val and
            _.pad_right_val == other.pad_right_val and
            _.pad_top_val == other.pad_top_val and
            _.pad_bottom_val == other.pad_bottom_val and
            _.subsampling_x_val == other.subsampling_x_val and
            _.subsampling_y_val == other.subsampling_y_val;
    }
}
