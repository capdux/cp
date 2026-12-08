// Ported 1:1 from tiny-skia@0.12.0 `src/pixmap.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect, IntSize } from "tiny-skia-path";
import { Color, PremultipliedColorU8 } from "./color.cp";
import { ScreenIntRect, intSizeToScreenIntRect } from "./geom.cp";
import { U32x8 } from "./wide/u32x8_t.cp";

/// Number of bytes per pixel (RGBA8).
pub const BYTES_PER_PIXEL: usize = 4;

fn minRowBytes(size: IntSize): usize? {
    const max_i32: u32 = @intCast(std.math.maxInt(i32));
    if (size.width() > max_i32) return null;
    const w: i32 = @intCast(size.width());
    const prod = @mulWithOverflow(w, @as(i32, BYTES_PER_PIXEL));
    if (prod[1] != 0 || prod[0] <= 0) return null;
    return @intCast(prod[0]);
}

fn computeDataLen(size: IntSize, row_bytes: usize): usize? {
    if (size.height() == 0) return null;
    const h: usize = @as(usize, size.height() - 1);
    const h_bytes = @mulWithOverflow(h, row_bytes);
    if (h_bytes[1] != 0) return null;
    const w_bytes = @mulWithOverflow(@as(usize, size.width()), BYTES_PER_PIXEL);
    if (w_bytes[1] != 0) return null;
    const total = @addWithOverflow(h_bytes[0], w_bytes[0]);
    if (total[1] != 0) return null;
    return total[0];
}

pub fn dataLenForSize(size: IntSize): usize? {
    const row_bytes = minRowBytes(size) orelse return null;
    return computeDataLen(size, row_bytes);
}

/// A container that owns premultiplied RGBA pixels.
/// The data is not aligned, therefore width == stride.
pub struct Pixmap {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    sz: IntSize,

    /// Allocates a new pixmap filled with transparent black `(0, 0, 0, 0)`.
    pub static fn new(allocator: std.mem.Allocator, w: u32, h: u32): Pixmap? {
        const sz_val = IntSize.fromWh(w, h) orelse return null;
        const data_len = dataLenForSize(sz_val) orelse return null;
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.resize(allocator, data_len) catch return null;
        @memset(buf.items, 0);
        return Pixmap {
            buf: buf,
            allocator: allocator,
            sz: sz_val,
        };
    }

    /// Creates a new pixmap from an existing RGBA byte buffer.
    pub static fn fromSlice(allocator: std.mem.Allocator, src_data: []const u8, sz_val: IntSize): Pixmap? {
        const data_len = dataLenForSize(sz_val) orelse return null;
        if (src_data.len != data_len) return null;
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.resize(allocator, data_len) catch return null;
        @memcpy(buf.items, src_data);
        return Pixmap {
            buf: buf,
            allocator: allocator,
            sz: sz_val,
        };
    }

    /// Frees the underlying pixel buffer.
    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
    }

    pub fn asRef(): PixmapRef {
        return PixmapRef {
            bytes: _.buf.items,
            sz: _.sz,
        };
    }

    pub fn asMut(*_): PixmapMut {
        return PixmapMut {
            bytes: _.buf.items,
            sz: _.sz,
        };
    }

    pub fn width(): u32 {
        return _.sz.width();
    }

    pub fn height(): u32 {
        return _.sz.height();
    }

    pub fn size(): IntSize {
        return _.sz;
    }

    /// Fills the entire pixmap with a specified color.
    pub fn fill(*_, color: Color) {
        const c = color.premultiply().toColorU8();
        let i: usize = 0;
        while (i < _.buf.items.len) {
            _.buf.items[i] = c.bytes[0];
            _.buf.items[i + 1] = c.bytes[1];
            _.buf.items[i + 2] = c.bytes[2];
            _.buf.items[i + 3] = c.bytes[3];
            i += 4;
        }
    }

    pub fn data(): []const u8 {
        return _.buf.items;
    }

    pub fn dataMut(*_): []u8 {
        return _.buf.items;
    }

    /// Returns a pixel color, or `null` when out of bounds.
    pub fn pixel(x: u32, y: u32): PremultipliedColorU8? {
        if (x >= _.sz.width() || y >= _.sz.height()) return null;
        const idx: usize = (@as(usize, y) * @as(usize, _.sz.width()) + @as(usize, x)) * BYTES_PER_PIXEL;
        return PremultipliedColorU8.fromRgbaUnchecked(
            _.buf.items[idx],
            _.buf.items[idx + 1],
            _.buf.items[idx + 2],
            _.buf.items[idx + 3],
        );
    }

    /// Sets a pixel color at `(x, y)` if in bounds.
    pub fn setPixel(*_, x: u32, y: u32, c: PremultipliedColorU8) {
        if (x >= _.sz.width() || y >= _.sz.height()) return;
        const idx: usize = (@as(usize, y) * @as(usize, _.sz.width()) + @as(usize, x)) * BYTES_PER_PIXEL;
        _.buf.items[idx] = c.bytes[0];
        _.buf.items[idx + 1] = c.bytes[1];
        _.buf.items[idx + 2] = c.bytes[2];
        _.buf.items[idx + 3] = c.bytes[3];
    }

    /// Returns a copy of the pixmap that intersects `rect`.
    pub fn cloneRect(rect: IntRect): Pixmap? {
        return _.asRef().cloneRect(_.allocator, rect);
    }

    /// Demultiplies all pixels in-place and returns the RGBA bytes.
    pub fn demultiplyInPlace(*_) {
        let i: usize = 0;
        while (i < _.buf.items.len) {
            const p = PremultipliedColorU8.fromRgbaUnchecked(
                _.buf.items[i],
                _.buf.items[i + 1],
                _.buf.items[i + 2],
                _.buf.items[i + 3],
            );
            const c = p.demultiply();
            _.buf.items[i] = c.bytes[0];
            _.buf.items[i + 1] = c.bytes[1];
            _.buf.items[i + 2] = c.bytes[2];
            _.buf.items[i + 3] = c.bytes[3];
            i += 4;
        }
    }

    /// Applies an alpha mask to this pixmap (multiplies each pixel by `mask_data[idx] / 255`).
    pub fn applyMaskData(*_, mask_data: []const u8) {
        const total = @as(usize, _.sz.width()) * @as(usize, _.sz.height());
        if (mask_data.len < total) return;
        let p: usize = 0;
        while (p < total) {
            const m: u32 = @as(u32, mask_data[p]);
            const off = p * 4;
            if (m == 0) {
                _.buf.items[off] = 0;
                _.buf.items[off + 1] = 0;
                _.buf.items[off + 2] = 0;
                _.buf.items[off + 3] = 0;
            } else if (m != 255) {
                let ch: usize = 0;
                while (ch < 4) {
                    const prod = @as(u32, _.buf.items[off + ch]) * m + 128;
                    _.buf.items[off + ch] = @intCast((prod + (prod >> 8)) >> 8);
                    ch += 1;
                }
            }
            p += 1;
        }
    }
}

/// A read-only view of premultiplied RGBA pixels.
pub struct PixmapRef {
    pub bytes: []const u8,
    pub sz: IntSize,

    pub static fn fromBytes(src_data: []const u8, w: u32, h: u32): PixmapRef? {
        const sz_val = IntSize.fromWh(w, h) orelse return null;
        const data_len = dataLenForSize(sz_val) orelse return null;
        if (src_data.len < data_len) return null;
        return PixmapRef {
            bytes: src_data[0..data_len],
            sz: sz_val,
        };
    }

    pub fn toOwned(allocator: std.mem.Allocator): Pixmap? {
        return Pixmap.fromSlice(allocator, _.bytes, _.sz);
    }

    pub fn width(): u32 {
        return _.sz.width();
    }

    pub fn height(): u32 {
        return _.sz.height();
    }

    pub fn size(): IntSize {
        return _.sz;
    }

    pub fn rect(): ScreenIntRect {
        return intSizeToScreenIntRect(_.sz, 0, 0);
    }

    pub fn data(): []const u8 {
        return _.bytes;
    }

    pub fn pixel(x: u32, y: u32): PremultipliedColorU8? {
        if (x >= _.sz.width() || y >= _.sz.height()) return null;
        const idx: usize = (@as(usize, y) * @as(usize, _.sz.width()) + @as(usize, x)) * BYTES_PER_PIXEL;
        return PremultipliedColorU8.fromRgbaUnchecked(
            _.bytes[idx],
            _.bytes[idx + 1],
            _.bytes[idx + 2],
            _.bytes[idx + 3],
        );
    }

    pub fn pixelAtIndex(idx: usize): PremultipliedColorU8 {
        const off = idx * BYTES_PER_PIXEL;
        if (off + 3 >= _.bytes.len) return PremultipliedColorU8.TRANSPARENT;
        return PremultipliedColorU8.fromRgbaUnchecked(
            _.bytes[off],
            _.bytes[off + 1],
            _.bytes[off + 2],
            _.bytes[off + 3],
        );
    }

    /// Gathers 8 pixels by flat pixel indices (used by highp raster pipeline).
    pub fn gather(index: U32x8): [8]PremultipliedColorU8 {
        return [
            _.pixelAtIndex(@as(usize, index.data[0])),
            _.pixelAtIndex(@as(usize, index.data[1])),
            _.pixelAtIndex(@as(usize, index.data[2])),
            _.pixelAtIndex(@as(usize, index.data[3])),
            _.pixelAtIndex(@as(usize, index.data[4])),
            _.pixelAtIndex(@as(usize, index.data[5])),
            _.pixelAtIndex(@as(usize, index.data[6])),
            _.pixelAtIndex(@as(usize, index.data[7])),
        ];
    }

    pub fn cloneRect(allocator: std.mem.Allocator, rect_in: IntRect): Pixmap? {
        const r = _.rect().toIntRect().intersect(rect_in) orelse return null;
        let out = Pixmap.new(allocator, r.width(), r.height()) orelse return null;
        const rx: u32 = @intCast(r.x());
        const ry: u32 = @intCast(r.y());
        let y: u32 = 0;
        while (y < r.height()) {
            let x: u32 = 0;
            while (x < r.width()) {
                const p = _.pixel(x + rx, y + ry) orelse PremultipliedColorU8.TRANSPARENT;
                out.setPixel(x, y, p);
                x += 1;
            }
            y += 1;
        }
        return out;
    }
}

/// A mutable view of premultiplied RGBA pixels.
pub struct PixmapMut {
    pub bytes: []u8,
    pub sz: IntSize,

    pub static fn fromBytes(src_data: []u8, w: u32, h: u32): PixmapMut? {
        const sz_val = IntSize.fromWh(w, h) orelse return null;
        const data_len = dataLenForSize(sz_val) orelse return null;
        if (src_data.len < data_len) return null;
        return PixmapMut {
            bytes: src_data[0..data_len],
            sz: sz_val,
        };
    }

    pub fn toOwned(allocator: std.mem.Allocator): Pixmap? {
        return Pixmap.fromSlice(allocator, _.bytes, _.sz);
    }

    pub fn asRef(): PixmapRef {
        return PixmapRef {
            bytes: _.bytes,
            sz: _.sz,
        };
    }

    pub fn width(): u32 {
        return _.sz.width();
    }

    pub fn height(): u32 {
        return _.sz.height();
    }

    pub fn size(): IntSize {
        return _.sz;
    }

    pub fn fill(*_, color: Color) {
        const c = color.premultiply().toColorU8();
        let i: usize = 0;
        while (i < _.bytes.len) {
            _.bytes[i] = c.bytes[0];
            _.bytes[i + 1] = c.bytes[1];
            _.bytes[i + 2] = c.bytes[2];
            _.bytes[i + 3] = c.bytes[3];
            i += 4;
        }
    }

    pub fn dataMut(*_): []u8 {
        return _.bytes;
    }

    pub fn asSubpixmap(*_): SubPixmapMut {
        return SubPixmapMut {
            data: _.bytes,
            size: _.sz,
            real_width: @as(usize, _.sz.width()),
        };
    }

    pub fn subpixmap(*_, rect_in: IntRect): SubPixmapMut? {
        const rect = _.sz.toIntRect(0, 0).intersect(rect_in) orelse return null;
        const row_bytes: usize = @as(usize, _.sz.width()) * BYTES_PER_PIXEL;
        const offset: usize = @as(usize, @intCast(rect.top())) * row_bytes + @as(usize, @intCast(rect.left())) * BYTES_PER_PIXEL;
        return SubPixmapMut {
            data: _.bytes[offset..],
            size: rect.size(),
            real_width: @as(usize, _.sz.width()),
        };
    }
}

/// A `PixmapMut` or `Mask` subregion used by tiled rendering and raster pipelines.
pub struct SubPixmapMut {
    pub data: []u8,
    pub size: IntSize,
    pub real_width: usize,

    pub fn offset(dx: usize, dy: usize): usize {
        return _.real_width * dy + dx;
    }

    pub fn getPixel(dx: usize, dy: usize): PremultipliedColorU8 {
        const off = _.offset(dx, dy) * BYTES_PER_PIXEL;
        if (off + 3 >= _.data.len) return PremultipliedColorU8.TRANSPARENT;
        return PremultipliedColorU8.fromRgbaUnchecked(
            _.data[off],
            _.data[off + 1],
            _.data[off + 2],
            _.data[off + 3],
        );
    }

    pub fn setPixel(*_, dx: usize, dy: usize, c: PremultipliedColorU8) {
        const off = _.offset(dx, dy) * BYTES_PER_PIXEL;
        if (off + 3 >= _.data.len) return;
        _.data[off] = c.bytes[0];
        _.data[off + 1] = c.bytes[1];
        _.data[off + 2] = c.bytes[2];
        _.data[off + 3] = c.bytes[3];
    }

    pub fn getMask(dx: usize, dy: usize): u8 {
        const off = _.offset(dx, dy);
        if (off >= _.data.len) return 0;
        return _.data[off];
    }

    pub fn setMask(*_, dx: usize, dy: usize, v: u8) {
        const off = _.offset(dx, dy);
        if (off >= _.data.len) return;
        _.data[off] = v;
    }
}

/// A read-only subregion of an 8-bit alpha `Mask`.
pub struct SubMaskRef {
    pub data: []const u8,
    pub size: IntSize,
    pub real_width: u32,

    pub fn offset(dx: usize, dy: usize): usize {
        return @as(usize, _.real_width) * dy + dx;
    }

    pub fn getAlpha(dx: usize, dy: usize): u8 {
        const off = _.offset(dx, dy);
        if (off >= _.data.len) return 0;
        return _.data[off];
    }
}
