// Plane regions, slices, and box-filter downscaling built directly on `v-frame`.
const std = @import("std");
import { Plane, PlaneGeometry, pixelToU16, assertPixelType } from "v-frame";
import { fastIdiv } from "../math.cp";

/// 2D signed coordinate offset within a plane.
pub const PlaneOffset = struct {
    x: isize,
    y: isize,

    pub static fn new(x: isize, y: isize): PlaneOffset {
        return PlaneOffset { x: x, y: y };
    }

    pub static fn zero(): PlaneOffset {
        return PlaneOffset { x: 0, y: 0 };
    }

    pub fn add(dx: isize, dy: isize): PlaneOffset {
        return PlaneOffset { x: _.x + dx, y: _.y + dy };
    }
};

/// Axis-aligned rectangle inside a plane in pixel coordinates.
pub const Rect = struct {
    x: isize,
    y: isize,
    width: usize,
    height: usize,

    pub static fn new(x: isize, y: isize, width: usize, height: usize): Rect {
        return Rect { x: x, y: y, width: width, height: height };
    }

    pub fn area(): usize {
        return _.width * _.height;
    }

    pub fn contains(px: isize, py: isize): bool {
        return px >= _.x and py >= _.y and
            px < _.x + @as(isize, @intCast(_.width)) and
            py < _.y + @as(isize, @intCast(_.height));
    }
};

/// Read-only view of a rectangular sub-region of a `v-frame` `Plane(T)`.
pub fn PlaneRegion(comptime T: type): type {
    assertPixelType(T);
    return struct {
        plane: *const Plane(T),
        rect: Rect,

        const Self = @This();

        pub static fn fromPlane(plane: *const Plane(T)): Self {
            return Self {
                plane: plane,
                rect: Rect.new(0, 0, plane.width(), plane.height()),
            };
        }

        pub static fn new(plane: *const Plane(T), rect: Rect): Self {
            return Self {
                plane: plane,
                rect: rect,
            };
        }

        pub fn width(): usize {
            return _.rect.width;
        }

        pub fn height(): usize {
            return _.rect.height;
        }

        pub fn stride(): usize {
            return _.plane.geometry().stride();
        }

        /// Reads a pixel at `(x, y)` relative to the region origin, clamping to plane bounds.
        pub fn pixelClamped(x: isize, y: isize): T {
            const gx = _.rect.x + x;
            const gy = _.rect.y + y;
            const max_x: isize = @intCast(_.plane.width() - 1);
            const max_y: isize = @intCast(_.plane.height() - 1);
            const cx: usize = @intCast(if (gx < 0) 0 else if (gx > max_x) max_x else gx);
            const cy: usize = @intCast(if (gy < 0) 0 else if (gy > max_y) max_y else gy);
            return _.plane.pixel(cx, cy).?;
        }

        /// Returns a read-only slice for row `y` within this region.
        pub fn rowSlice(y: usize): []const T {
            const gy: usize = @intCast(_.rect.y + @as(isize, @intCast(y)));
            const gx: usize = @intCast(_.rect.x);
            const origin = _.plane.geometry().dataOrigin();
            const s = _.plane.geometry().stride();
            const start = origin + gy * s + gx;
            return _.plane.data()[start .. start + _.rect.width];
        }

        /// Creates a nested sub-region offset by `(dx, dy)` with dimensions `(w, h)`.
        pub fn subRegion(dx: isize, dy: isize, w: usize, h: usize): Self {
            return Self {
                plane: _.plane,
                rect: Rect.new(_.rect.x + dx, _.rect.y + dy, w, h),
            };
        }
    };
}

/// Mutable view of a rectangular sub-region of a `v-frame` `Plane(T)`.
pub fn PlaneRegionMut(comptime T: type): type {
    assertPixelType(T);
    return struct {
        plane: *Plane(T),
        rect: Rect,

        const Self = @This();

        pub static fn fromPlane(plane: *Plane(T)): Self {
            return Self {
                plane: plane,
                rect: Rect.new(0, 0, plane.width(), plane.height()),
            };
        }

        pub static fn new(plane: *Plane(T), rect: Rect): Self {
            return Self {
                plane: plane,
                rect: rect,
            };
        }

        pub fn width(): usize {
            return _.rect.width;
        }

        pub fn height(): usize {
            return _.rect.height;
        }

        pub fn asConst(): PlaneRegion(T) {
            return PlaneRegion(T).new(_.plane, _.rect);
        }

        pub fn rowSliceMut(*_, y: usize): []T {
            const gy: usize = @intCast(_.rect.y + @as(isize, @intCast(y)));
            const gx: usize = @intCast(_.rect.x);
            const origin = _.plane.geometry().dataOrigin();
            const s = _.plane.geometry().stride();
            const start = origin + gy * s + gx;
            return _.plane.dataMut()[start .. start + _.rect.width];
        }
    };
}

/// Downscales `src` in-place into `dst` by a power-of-two box-filter factor `scale` (2, 4, 8, 16, 32).
pub fn downscaleInPlace(
    comptime T: type,
    src: *const Plane(T),
    dst: *Plane(T),
    scale: usize,
) {
    assertPixelType(T);
    const out_w = fastIdiv(src.width(), scale);
    const out_h = fastIdiv(src.height(), scale);
    const src_stride = src.geometry().stride();
    const src_origin = src.geometry().dataOrigin();
    const src_data = src.data();

    const dst_stride = dst.geometry().stride();
    const dst_origin = dst.geometry().dataOrigin();
    let dst_data = dst.dataMut();

    const area: u64 = @intCast(scale * scale);
    const half: u64 = area >> 1;

    let y: usize = 0;
    while (y < out_h) {
        const sy_base = y * scale;
        let x: usize = 0;
        while (x < out_w) {
            const sx_base = x * scale;
            let sum: u64 = 0;
            let dy: usize = 0;
            while (dy < scale) {
                const row_off = src_origin + (sy_base + dy) * src_stride + sx_base;
                let dx: usize = 0;
                while (dx < scale) {
                    sum += @as(u64, pixelToU16(T, src_data[row_off + dx]));
                    dx += 1;
                }
                dy += 1;
            }
            const avg: u16 = @intCast((sum + half) / area);
            dst_data[dst_origin + y * dst_stride + x] = @intCast(avg);
            x += 1;
        }
        y += 1;
    }
}

/// Allocates a new `v-frame` `Plane(T)` downscaled by power-of-two factor `scale`.
pub fn downscale(
    comptime T: type,
    allocator: std.mem.Allocator,
    src: *const Plane(T),
    scale: usize,
): !Plane(T) {
    assertPixelType(T);
    const out_w = @max(@as(usize, 1), fastIdiv(src.width(), scale));
    const out_h = @max(@as(usize, 1), fastIdiv(src.height(), scale));
    const geom = PlaneGeometry.unpadded(out_w, out_h, 1, 1) orelse return error.InvalidDimensions;
    let dst = Plane(T).new(allocator, geom)?;
    errdefer dst.deinit();
    downscaleInPlace(T, src, &dst, scale);
    return dst;
}

/// Computes the arithmetic mean pixel value of a `Plane(T)`.
pub fn planeMean(comptime T: type, plane: *const Plane(T)): f64 {
    assertPixelType(T);
    const w = plane.width();
    const h = plane.height();
    if (w == 0 or h == 0) return 0.0;
    const s = plane.geometry().stride();
    const origin = plane.geometry().dataOrigin();
    const data = plane.data();

    let total: u64 = 0;
    let y: usize = 0;
    while (y < h) {
        const row_off = origin + y * s;
        let x: usize = 0;
        while (x < w) {
            total += @as(u64, pixelToU16(T, data[row_off + x]));
            x += 1;
        }
        y += 1;
    }
    return @as(f64, @floatFromInt(total)) / @as(f64, @floatFromInt(w * h));
}

/// Computes the variance of pixel values in a `Plane(T)`.
pub fn planeVariance(comptime T: type, plane: *const Plane(T)): f64 {
    assertPixelType(T);
    const w = plane.width();
    const h = plane.height();
    if (w == 0 or h == 0) return 0.0;
    const mean = planeMean(T, plane);
    const s = plane.geometry().stride();
    const origin = plane.geometry().dataOrigin();
    const data = plane.data();

    let sum_sq: f64 = 0.0;
    let y: usize = 0;
    while (y < h) {
        const row_off = origin + y * s;
        let x: usize = 0;
        while (x < w) {
            const v: f64 = @floatFromInt(pixelToU16(T, data[row_off + x]));
            const diff = v - mean;
            sum_sq += diff * diff;
            x += 1;
        }
        y += 1;
    }
    return sum_sq / @as(f64, @floatFromInt(w * h));
}

/// Copies a rectangular region of `src` into `dst` at `(dst_x, dst_y)`.
pub fn copyPlaneRegion(
    comptime T: type,
    src: *const Plane(T),
    dst: *Plane(T),
    width: usize,
    height: usize,
) {
    assertPixelType(T);
    const copy_w = @min(width, @min(src.width(), dst.width()));
    const copy_h = @min(height, @min(src.height(), dst.height()));
    const src_s = src.geometry().stride();
    const src_o = src.geometry().dataOrigin();
    const dst_s = dst.geometry().stride();
    const dst_o = dst.geometry().dataOrigin();
    const src_d = src.data();
    const dst_d = dst.dataMut();

    let y: usize = 0;
    while (y < copy_h) {
        const s_off = src_o + y * src_s;
        const d_off = dst_o + y * dst_s;
        @memcpy(dst_d[d_off .. d_off + copy_w], src_d[s_off .. s_off + copy_w]);
        y += 1;
    }
}
