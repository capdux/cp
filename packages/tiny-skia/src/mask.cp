// Ported 1:1 from tiny-skia@0.12.0 `src/mask.rs`
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect, IntSize, Path, Transform, isNearlyZero } from "tiny-skia-path";
import { premultiplyU8 } from "./color.cp";
import { intSizeToScreenIntRect } from "./geom.cp";
import { saturateU8FromF32 } from "./math.cp";
import { FillRule } from "./paint.cp";
import { RasterPipelineBlitter } from "./pipeline/blitter.cp";
import { PixmapRef, SubMaskRef, SubPixmapMut } from "./pixmap.cp";
import * as scan_path from "./scan/path.cp";
import * as scan_path_aa from "./scan/path_aa.cp";
import { DrawTiler, isTooBigForMath } from "./tiler.cp";

/// A mask type.
pub enum MaskType {
    /// Transfers only the Alpha channel from `Pixmap` to `Mask`.
    Alpha,
    /// Transfers RGB channels as luminance (`Y = 0.2126 * R + 0.7152 * G + 0.0722 * B`).
    Luminance,
}

/// An 8-bit alpha clipping/coverage mask.
pub struct Mask {
    buf: std.ArrayListUnmanaged(u8),
    allocator: std.mem.Allocator,
    sz: IntSize,

    /// Allocates a new zero-filled mask of the given size.
    pub static fn new(allocator: std.mem.Allocator, w: u32, h: u32): Mask? {
        const sz_val = IntSize.fromWh(w, h) orelse return null;
        const len: usize = @as(usize, w) * @as(usize, h);
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.resize(allocator, len) catch return null;
        @memset(buf.items, 0);
        return Mask {
            buf: buf,
            allocator: allocator,
            sz: sz_val,
        };
    }

    /// Creates a new mask from a `PixmapRef`.
    pub static fn fromPixmap(allocator: std.mem.Allocator, pixmap: PixmapRef, mask_type: MaskType): Mask? {
        let mask = Mask.new(allocator, pixmap.width(), pixmap.height()) orelse return null;
        const total: usize = @as(usize, pixmap.width()) * @as(usize, pixmap.height());

        switch (mask_type) {
            .Alpha => {
                let i: usize = 0;
                while (i < total) {
                    const p = pixmap.pixelAtIndex(i);
                    mask.buf.items[i] = p.alpha();
                    i += 1;
                }
            },
            .Luminance => {
                let i: usize = 0;
                while (i < total) {
                    const p = pixmap.pixelAtIndex(i);
                    let r: f32 = @as(f32, @floatFromInt(p.red())) / 255.0;
                    let g: f32 = @as(f32, @floatFromInt(p.green())) / 255.0;
                    let b: f32 = @as(f32, @floatFromInt(p.blue())) / 255.0;
                    const a: f32 = @as(f32, @floatFromInt(p.alpha())) / 255.0;
                    if (p.alpha() != 0) {
                        r /= a;
                        g /= a;
                        b /= a;
                    }
                    const luma = r * 0.2126 + g * 0.7152 + b * 0.0722;
                    mask.buf.items[i] = saturateU8FromF32(@ceil(luma * a * 255.0));
                    i += 1;
                }
            },
        }
        return mask;
    }

    /// Creates a new mask from an existing byte slice.
    pub static fn fromSlice(allocator: std.mem.Allocator, src_data: []const u8, sz_val: IntSize): Mask? {
        const expected: usize = @as(usize, sz_val.width()) * @as(usize, sz_val.height());
        if (src_data.len != expected) return null;
        let buf = std.ArrayListUnmanaged(u8).empty;
        buf.resize(allocator, expected) catch return null;
        @memcpy(buf.items, src_data);
        return Mask {
            buf: buf,
            allocator: allocator,
            sz: sz_val,
        };
    }

    pub fn deinit(*_) {
        _.buf.deinit(_.allocator);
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

    pub fn data(): []const u8 {
        return _.buf.items;
    }

    pub fn dataMut(*_): []u8 {
        return _.buf.items;
    }

    pub fn asSubmask(): SubMaskRef {
        return SubMaskRef {
            data: _.buf.items,
            size: _.sz,
            real_width: _.sz.width(),
        };
    }

    pub fn submask(rect_in: IntRect): SubMaskRef? {
        const rect = _.sz.toIntRect(0, 0).intersect(rect_in) orelse return null;
        const row_bytes: usize = @as(usize, _.sz.width());
        const offset: usize = @as(usize, @intCast(rect.top())) * row_bytes + @as(usize, @intCast(rect.left()));
        return SubMaskRef {
            data: _.buf.items[offset..],
            size: rect.size(),
            real_width: _.sz.width(),
        };
    }

    pub fn asSubpixmap(*_): SubPixmapMut {
        return SubPixmapMut {
            data: _.buf.items,
            size: _.sz,
            real_width: @as(usize, _.sz.width()),
        };
    }

    pub fn subpixmap(*_, rect_in: IntRect): SubPixmapMut? {
        const rect = _.sz.toIntRect(0, 0).intersect(rect_in) orelse return null;
        const row_bytes: usize = @as(usize, _.sz.width());
        const offset: usize = @as(usize, @intCast(rect.top())) * row_bytes + @as(usize, @intCast(rect.left()));
        return SubPixmapMut {
            data: _.buf.items[offset..],
            size: rect.size(),
            real_width: @as(usize, _.sz.width()),
        };
    }

    /// Draws a filled path onto the mask (accumulating onto existing data).
    pub fn fillPath(
        *_,
        path: *const Path,
        fill_rule: FillRule,
        anti_alias: bool,
        transform: Transform,
    ) {
        if (transform.isIdentity()) {
            const path_bounds = path.bounds();
            if (isNearlyZero(path_bounds.width()) || isNearlyZero(path_bounds.height())) {
                return;
            }
            if (isTooBigForMath(path)) {
                return;
            }

            if (tiler_val := DrawTiler.new(_.width(), _.height())) {
                let tiler = tiler_val;
                let work_path = path.clone(_.allocator);
                defer work_path.deinit();

                while (tile := tiler.next()) {
                    const ts_neg = Transform.fromTranslate(
                        -@as(f32, @floatFromInt(tile.x())),
                        -@as(f32, @floatFromInt(tile.y())),
                    );
                    if (!work_path.transformInPlace(ts_neg)) return;

                    const clip_rect = intSizeToScreenIntRect(tile.size(), 0, 0);
                    if (subpix_val := _.subpixmap(tile.toIntRect())) {
                        let subpix = subpix_val;
                        let blitter = RasterPipelineBlitter.newMask(&subpix);
                        if (anti_alias) {
                            scan_path_aa.fillPath(_.allocator, &work_path, fill_rule, clip_rect, &blitter);
                        } else {
                            scan_path.fillPath(_.allocator, &work_path, fill_rule, clip_rect, &blitter);
                        }
                    }

                    const ts_pos = Transform.fromTranslate(
                        @floatFromInt(tile.x()),
                        @floatFromInt(tile.y()),
                    );
                    if (!work_path.transformInPlace(ts_pos)) return;
                }
            } else {
                const clip_rect = intSizeToScreenIntRect(_.sz, 0, 0);
                let subpix = _.asSubpixmap();
                let blitter = RasterPipelineBlitter.newMask(&subpix);
                if (anti_alias) {
                    scan_path_aa.fillPath(_.allocator, path, fill_rule, clip_rect, &blitter);
                } else {
                    scan_path.fillPath(_.allocator, path, fill_rule, clip_rect, &blitter);
                }
            }
        } else {
            let work_path = path.clone(_.allocator);
            defer work_path.deinit();
            if (!work_path.transformInPlace(transform)) return;
            _.fillPath(&work_path, fill_rule, anti_alias, Transform.identity());
        }
    }

    /// Intersects the provided path with the current clipping mask.
    pub fn intersectPath(
        *_,
        path: *const Path,
        fill_rule: FillRule,
        anti_alias: bool,
        transform: Transform,
    ) {
        let tmp_mask = Mask.new(_.allocator, _.width(), _.height()) orelse return;
        defer tmp_mask.deinit();
        tmp_mask.fillPath(path, fill_rule, anti_alias, transform);

        let i: usize = 0;
        while (i < _.buf.items.len) {
            _.buf.items[i] = premultiplyU8(_.buf.items[i], tmp_mask.buf.items[i]);
            i += 1;
        }
    }

    /// Inverts all mask alpha values (`255 - a`).
    pub fn invert(*_) {
        let i: usize = 0;
        while (i < _.buf.items.len) {
            _.buf.items[i] = 255 - _.buf.items[i];
            i += 1;
        }
    }

    /// Zero-fills the mask buffer.
    pub fn clear(*_) {
        @memset(_.buf.items, 0);
    }
}
