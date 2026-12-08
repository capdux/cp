// packages/v-frame/src/plane/index.cp
// Two-dimensional video pixel plane with SIMD-aligned storage, padding, iterators, and bulk copy.
const std = @import("std");
import { assertPixelType, pixelByteWidth, pixelAbsDiff, pixelToLeBytes, pixelFromLeBytes } from "../pixel.cp";
import { AlignedData, DATA_ALIGNMENT, effectiveAlignment } from "./aligned.cp";
import { PlaneGeometry } from "./geometry.cp";
import { CopyError, CopyErrorDetail, SubsamplingError } from "./error.cp";

export { DATA_ALIGNMENT, effectiveAlignment, AlignedData } from "./aligned.cp";
export { PlaneGeometry } from "./geometry.cp";
export { CopyError, CopyErrorDetail, SubsamplingError } from "./error.cp";

/// Min/Max statistics returned by `Plane.minMaxPixels`.
pub fn MinMax(comptime T: type): type {
    return struct {
        pub min: T,
        pub max: T,
    };
}

/// Forward and reverse iterator over visible rows of a `Plane<T>`.
pub fn RowIter(comptime T: type): type {
    return struct {
        const Self = @This();
        data: []const T,
        geom: PlaneGeometry,
        front: usize,
        back: usize,

        pub fn next(*_): ([]const T)? {
            if (_.front >= _.back) return null;
            const y = _.front;
            _.front += 1;
            const start = _.geom.dataOrigin() + _.geom.stride() * y;
            return _.data[start .. start + _.geom.width()];
        }

        pub fn nextBack(*_): ([]const T)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            const y = _.back;
            const start = _.geom.dataOrigin() + _.geom.stride() * y;
            return _.data[start .. start + _.geom.width()];
        }

        pub fn len(): usize {
            return _.back - _.front;
        }
    };
}

/// Forward and reverse mutable iterator over visible rows of a `Plane<T>`.
pub fn RowIterMut(comptime T: type): type {
    return struct {
        const Self = @This();
        data: []T,
        geom: PlaneGeometry,
        front: usize,
        back: usize,

        pub fn next(*_): ([]T)? {
            if (_.front >= _.back) return null;
            const y = _.front;
            _.front += 1;
            const start = _.geom.dataOrigin() + _.geom.stride() * y;
            return _.data[start .. start + _.geom.width()];
        }

        pub fn nextBack(*_): ([]T)? {
            if (_.front >= _.back) return null;
            _.back -= 1;
            const y = _.back;
            const start = _.geom.dataOrigin() + _.geom.stride() * y;
            return _.data[start .. start + _.geom.width()];
        }

        pub fn len(): usize {
            return _.back - _.front;
        }
    };
}

/// Row-major iterator over all visible pixels of a `Plane<T>`.
pub fn PixelIter(comptime T: type): type {
    return struct {
        const Self = @This();
        data: []const T,
        geom: PlaneGeometry,
        x: usize = 0,
        y: usize = 0,
        remaining: usize,

        pub fn next(*_): T? {
            if (_.remaining == 0) return null;
            const idx = _.geom.dataOrigin() + _.geom.stride() * _.y + _.x;
            const val = _.data[idx];
            _.x += 1;
            if (_.x >= _.geom.width()) {
                _.x = 0;
                _.y += 1;
            }
            _.remaining -= 1;
            return val;
        }

        pub fn len(): usize {
            return _.remaining;
        }
    };
}

/// Row-major iterator over visible little-endian byte data of a `Plane<T>`.
pub fn ByteDataIter(comptime T: type): type {
    return struct {
        const Self = @This();
        pixels: PixelIter(T),
        cur_bytes: [2]u8 = [0, 0],
        byte_idx: usize = 0,
        byte_width: usize,
        remaining_bytes: usize,

        pub fn next(*_): u8? {
            if (_.remaining_bytes == 0) return null;
            if (_.byte_idx == 0) {
                const pix = _.pixels.next() orelse return null;
                _.cur_bytes = pixelToLeBytes(T, pix);
            }
            const b = _.cur_bytes[_.byte_idx];
            _.byte_idx += 1;
            if (_.byte_idx >= _.byte_width) {
                _.byte_idx = 0;
            }
            _.remaining_bytes -= 1;
            return b;
        }

        pub fn len(): usize {
            return _.remaining_bytes;
        }
    };
}

/// Two-dimensional plane of pixel data `T` (`u8` or `u16`) with optional border padding.
pub fn Plane(comptime T: type): type {
    assertPixelType(T);
    return struct {
        const Self = @This();
        pub data_buf: AlignedData(T),
        pub geom: PlaneGeometry,

        /// Create a zero-initialized plane with the given `PlaneGeometry`.
        pub static fn new(alloc: std.mem.Allocator, geom: PlaneGeometry): !Self {
            const pixel_count = geom.allocSize();
            return Self{
                .data_buf = AlignedData(T).new(alloc, pixel_count)?,
                .geom = geom,
            };
        }

        /// Create an uninitialized plane with the given `PlaneGeometry`.
        pub static fn newUninit(alloc: std.mem.Allocator, geom: PlaneGeometry): !Self {
            const pixel_count = geom.allocSize();
            return Self{
                .data_buf = AlignedData(T).newUninit(alloc, pixel_count)?,
                .geom = geom,
            };
        }

        pub fn deinit(*_) {
            _.data_buf.deinit();
        }

        pub fn clone(): !Self {
            return Self{
                .data_buf = _.data_buf.clone()?,
                .geom = _.geom,
            };
        }

        pub fn width(): usize {
            return _.geom.width();
        }

        pub fn height(): usize {
            return _.geom.height();
        }

        pub fn geometry(): PlaneGeometry {
            return _.geom;
        }

        /// Full backing slice including padding pixels (padding_api).
        pub fn data(): []const T {
            return _.data_buf.slice();
        }

        /// Full mutable backing slice including padding pixels (padding_api).
        pub fn dataMut(*_): []T {
            return _.data_buf.sliceMut();
        }

        /// Visible slice for row `y`, or `null` if `y >= height`.
        pub fn row(y: usize): ([]const T)? {
            const start = _.geom.rowOffset(y) orelse return null;
            return _.data_buf.slice()[start .. start + _.geom.width()];
        }

        /// Mutable visible slice for row `y`, or `null` if `y >= height`.
        pub fn rowMut(*_, y: usize): ([]T)? {
            const start = _.geom.rowOffset(y) orelse return null;
            return _.data_buf.sliceMut()[start .. start + _.geom.width()];
        }

        /// Iterator over visible rows from top to bottom (supports `nextBack`).
        pub fn rows(): RowIter(T) {
            return RowIter(T){
                .data = _.data_buf.slice(),
                .geom = _.geom,
                .front = 0,
                .back = _.geom.height(),
            };
        }

        /// Mutable iterator over visible rows from top to bottom.
        pub fn rowsMut(*_): RowIterMut(T) {
            return RowIterMut(T){
                .data = _.data_buf.sliceMut(),
                .geom = _.geom,
                .front = 0,
                .back = _.geom.height(),
            };
        }

        /// Read visible pixel at `(x, y)`, or `null` if out of bounds.
        pub fn pixel(x: usize, y: usize): T? {
            const idx = _.geom.pixelOffset(x, y) orelse return null;
            return _.data_buf.get(idx);
        }

        /// Mutable pointer to visible pixel at `(x, y)`, or `null` if out of bounds.
        pub fn pixelMut(*_, x: usize, y: usize): (*T)? {
            const idx = _.geom.pixelOffset(x, y) orelse return null;
            return _.data_buf.getMut(idx);
        }

        /// Write visible pixel at `(x, y)`. Returns `false` if out of bounds.
        pub fn setPixel(*_, x: usize, y: usize, val: T): bool {
            const idx = _.geom.pixelOffset(x, y) orelse return false;
            return _.data_buf.set(idx, val);
        }

        /// Row-major iterator over all visible pixels.
        pub fn pixels(): PixelIter(T) {
            return PixelIter(T){
                .data = _.data_buf.slice(),
                .geom = _.geom,
                .remaining = _.geom.visiblePixelCount(),
            };
        }

        /// Row-major iterator over visible little-endian byte data.
        pub fn byteData(): ByteDataIter(T) {
            const bw = pixelByteWidth(T);
            return ByteDataIter(T){
                .pixels = _.pixels(),
                .byte_width = bw,
                .remaining_bytes = _.geom.visiblePixelCount() * bw,
            };
        }

        /// Copy tightly packed pixel slice `src` (`width * height`) into visible pixels.
        pub fn copyFromSlice(*_, src: []const T): !void {
            const w = _.geom.width();
            const h = _.geom.height();
            const expected = w * h;
            if (src.len != expected) {
                return error.DataLength;
            }
            let y: usize = 0;
            while (y < h) {
                const dst_row = _.rowMut(y).?;
                @memcpy(dst_row, src[y * w .. (y + 1) * w]);
                y += 1;
            }
        }

        /// Copy tightly packed little-endian `u8` byte slice into visible pixels.
        pub fn copyFromU8Slice(*_, src: []const u8): !void {
            _.copyFromU8SliceWithStride(src, _.geom.width() * pixelByteWidth(T))?;
        }

        /// Copy little-endian `u8` byte slice with arbitrary byte `input_stride` per row.
        pub fn copyFromU8SliceWithStride(*_, src: []const u8, input_stride: usize): !void {
            const bw = pixelByteWidth(T);
            const w = _.geom.width();
            const h = _.geom.height();
            const row_bytes = w * bw;
            if (input_stride < row_bytes) {
                return error.InvalidStride;
            }
            if (src.len != input_stride * h) {
                return error.DataLength;
            }
            let y: usize = 0;
            while (y < h) {
                let dst_row = _.rowMut(y).?;
                const src_off = y * input_stride;
                if (comptime T == u8) {
                    @memcpy(dst_row, src[src_off .. src_off + w]);
                } else {
                    let x: usize = 0;
                    while (x < w) {
                        const off = src_off + x * 2;
                        dst_row[x] = pixelFromLeBytes(T, src[off .. off + 2]);
                        x += 1;
                    }
                }
                y += 1;
            }
        }

        /// Copy visible pixels out into a tightly packed little-endian `u8` destination buffer.
        pub fn copyToU8Slice(dst: []u8): !void {
            const bw = pixelByteWidth(T);
            const w = _.geom.width();
            const h = _.geom.height();
            if (dst.len != w * h * bw) {
                return error.DataLength;
            }
            let y: usize = 0;
            while (y < h) {
                const src_row = _.row(y).?;
                const dst_off = y * w * bw;
                if (comptime T == u8) {
                    @memcpy(dst[dst_off .. dst_off + w], src_row);
                } else {
                    let x: usize = 0;
                    while (x < w) {
                        const bytes = pixelToLeBytes(T, src_row[x]);
                        dst[dst_off + x * 2] = bytes[0];
                        dst[dst_off + x * 2 + 1] = bytes[1];
                        x += 1;
                    }
                }
                y += 1;
            }
        }

        /// Fill all visible pixels with `val`.
        pub fn fillVisible(*_, val: T) {
            let y: usize = 0;
            const h = _.geom.height();
            while (y < h) {
                const r = _.rowMut(y).?;
                @memset(r, val);
                y += 1;
            }
        }

        /// Fill the entire backing buffer (visible + padding) with `val`.
        pub fn fillAll(*_, val: T) {
            @memset(_.data_buf.sliceMut(), val);
        }

        /// Replicate edge pixels into left, right, top, and bottom padding borders.
        pub fn extendPadding(*_) {
            if (!_.geom.hasPadding()) return;
            const w = _.geom.width();
            const h = _.geom.height();
            const s = _.geom.stride();
            const pl = _.geom.padLeft();
            const pr = _.geom.padRight();
            const pt = _.geom.padTop();
            const pb = _.geom.padBottom();
            let buf = _.data_buf.sliceMut();

            // Left and right padding for every visible row
            let y: usize = 0;
            while (y < h) {
                const row_start = (pt + y) * s;
                const first_px = buf[row_start + pl];
                const last_px = buf[row_start + pl + w - 1];
                if (pl > 0) @memset(buf[row_start .. row_start + pl], first_px);
                if (pr > 0) @memset(buf[row_start + pl + w .. row_start + pl + w + pr], last_px);
                y += 1;
            }
            // Top padding replicates the first visible full stride row
            const top_src = buf[pt * s .. (pt + 1) * s];
            let ty: usize = 0;
            while (ty < pt) {
                @memcpy(buf[ty * s .. (ty + 1) * s], top_src);
                ty += 1;
            }
            // Bottom padding replicates the last visible full stride row
            const bot_src = buf[(pt + h - 1) * s .. (pt + h) * s];
            let by: usize = 0;
            while (by < pb) {
                const dst_y = pt + h + by;
                @memcpy(buf[dst_y * s .. (dst_y + 1) * s], bot_src);
                by += 1;
            }
        }

        /// Sum of all visible pixel values widened to `u64`.
        pub fn sumPixels(): u64 {
            let total: u64 = 0;
            let it = _.rows();
            while (r := it.next()) {
                for (px of r) {
                    total += @as(u64, px);
                }
            }
            return total;
        }

        /// Minimum and maximum visible pixel values.
        pub fn minMaxPixels(): MinMax(T) {
            let lo: T = _.pixel(0, 0).?;
            let hi: T = lo;
            let it = _.rows();
            while (r := it.next()) {
                for (px of r) {
                    if (px < lo) lo = px;
                    if (px > hi) hi = px;
                }
            }
            return MinMax(T){ .min = lo, .max = hi };
        }

        /// Sum of Absolute Differences (SAD) between visible pixels of two equal-sized planes.
        pub fn sad(other: Self): !u64 {
            if (_.geom.width() != other.geom.width() or _.geom.height() != other.geom.height()) {
                return error.DataLength;
            }
            let total: u64 = 0;
            let y: usize = 0;
            const h = _.geom.height();
            const w = _.geom.width();
            while (y < h) {
                const r1 = _.row(y).?;
                const r2 = other.row(y).?;
                let x: usize = 0;
                while (x < w) {
                    total += @as(u64, pixelAbsDiff(T, r1[x], r2[x]));
                    x += 1;
                }
                y += 1;
            }
            return total;
        }

        /// Structural equality of visible + padding geometry and buffer contents.
        pub fn eql(other: Self): bool {
            return _.geom.eql(other.geom) and _.data_buf.eql(other.data_buf);
        }
    };
}
