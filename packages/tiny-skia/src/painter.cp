// Ported 1:1 from tiny-skia@0.12.0 `src/painter.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import {
    LineCap,
    Path,
    PathBuilder,
    PathStroker,
    Point,
    Rect,
    Stroke,
    Transform,
    ave,
    dashPath,
    half,
    isNearlyZero,
    strokePath as buildStrokedPath,
} from "tiny-skia-path";
import { ColorSpace } from "./color.cp";
import { intSizeToScreenIntRect } from "./geom.cp";
import { Mask } from "./mask.cp";
import { FillRule, Paint } from "./paint.cp";
import { RasterPipelineBlitter } from "./pipeline/blitter.cp";
import { AAMaskCtx, MaskCtx, RasterPipelineBuilder } from "./pipeline/ctx.cp";
import { RasterPipeline } from "./pipeline/mod.cp";
import { SpreadMode, Stage } from "./pipeline/stage.cp";
import { Pixmap, PixmapMut, PixmapRef, SubMaskRef, SubPixmapMut } from "./pixmap.cp";
import * as scan_hairline from "./scan/hairline.cp";
import * as scan_hairline_aa from "./scan/hairline_aa.cp";
import * as scan_mod from "./scan/mod.cp";
import * as scan_path from "./scan/path.cp";
import * as scan_path_aa from "./scan/path_aa.cp";
import { PixmapPaint, Shader } from "./shaders/mod.cp";
import { DrawTiler, isTooBigForMath } from "./tiler.cp";

export { FillRule, Paint, DrawTiler };

const DUMMY_PIXEL: [4]u8 = [0, 0, 0, 0];

/// Draws a filled rectangle onto `pixmap`.
pub fn fillRect(
    allocator: std.mem.Allocator,
    pixmap: *PixmapMut,
    rect: Rect,
    paint: *const Paint,
    transform: Transform,
    mask: *const Mask?,
) {
    if (transform.isIdentity() && !DrawTiler.required(pixmap.width(), pixmap.height())) {
        const clip = intSizeToScreenIntRect(pixmap.size(), 0, 0);
        const submask: SubMaskRef? = if (m := mask) m.asSubmask() else null;
        let subpix = pixmap.asSubpixmap();
        let blitter = RasterPipelineBlitter.new(paint, submask, &subpix) orelse return;
        if (paint.anti_alias) {
            scan_mod.fillRectAa(rect, clip, &blitter);
        } else {
            scan_mod.fillRect(rect, clip, &blitter);
        }
    } else {
        let path = PathBuilder.fromRect(allocator, rect);
        defer path.deinit();
        fillPath(allocator, pixmap, &path, paint, FillRule.Winding, transform, mask);
    }
}

/// Draws a filled path onto `pixmap`.
pub fn fillPath(
    allocator: std.mem.Allocator,
    pixmap: *PixmapMut,
    path: *const Path,
    paint: *const Paint,
    fill_rule: FillRule,
    transform: Transform,
    mask: *const Mask?,
) {
    if (transform.isIdentity()) {
        const path_bounds = path.bounds();
        if (isNearlyZero(path_bounds.width()) || isNearlyZero(path_bounds.height())) {
            return;
        }
        if (isTooBigForMath(path)) {
            return;
        }

        if (tiler_val := DrawTiler.new(pixmap.width(), pixmap.height())) {
            let tiler = tiler_val;
            let work_path = path.clone(allocator);
            defer work_path.deinit();
            let work_paint = paint.*;

            while (tile := tiler.next()) {
                const ts_neg = Transform.fromTranslate(
                    -@as(f32, @floatFromInt(tile.x())),
                    -@as(f32, @floatFromInt(tile.y())),
                );
                if (!work_path.transformInPlace(ts_neg)) return;
                work_paint.shader.transform(ts_neg);

                const clip_rect = intSizeToScreenIntRect(tile.size(), 0, 0);
                if (subpix_val := pixmap.subpixmap(tile.toIntRect())) {
                    let subpix = subpix_val;
                    const submask: SubMaskRef? = if (m := mask) m.submask(tile.toIntRect()) else null;
                    if (blitter_val := RasterPipelineBlitter.new(&work_paint, submask, &subpix)) {
                        let blitter = blitter_val;
                        if (work_paint.anti_alias) {
                            scan_path_aa.fillPath(allocator, &work_path, fill_rule, clip_rect, &blitter);
                        } else {
                            scan_path.fillPath(allocator, &work_path, fill_rule, clip_rect, &blitter);
                        }
                    }
                }

                const ts_pos = Transform.fromTranslate(
                    @floatFromInt(tile.x()),
                    @floatFromInt(tile.y()),
                );
                if (!work_path.transformInPlace(ts_pos)) return;
                work_paint.shader.transform(ts_pos);
            }
        } else {
            const clip_rect = intSizeToScreenIntRect(pixmap.size(), 0, 0);
            const submask: SubMaskRef? = if (m := mask) m.asSubmask() else null;
            let subpix = pixmap.asSubpixmap();
            let blitter = RasterPipelineBlitter.new(paint, submask, &subpix) orelse return;
            if (paint.anti_alias) {
                scan_path_aa.fillPath(allocator, path, fill_rule, clip_rect, &blitter);
            } else {
                scan_path.fillPath(allocator, path, fill_rule, clip_rect, &blitter);
            }
        }
    } else {
        let work_path = path.clone(allocator);
        defer work_path.deinit();
        if (!work_path.transformInPlace(transform)) return;

        let work_paint = paint.*;
        work_paint.shader.transform(transform);
        fillPath(allocator, pixmap, &work_path, &work_paint, fill_rule, Transform.identity(), mask);
    }
}

/// Strokes a path onto `pixmap`.
pub fn strokePath(
    allocator: std.mem.Allocator,
    pixmap: *PixmapMut,
    path: *const Path,
    paint: *const Paint,
    stroke: *const Stroke,
    transform: Transform,
    mask: *const Mask?,
) {
    if (stroke.width < 0.0) return;

    const res_scale = PathStroker.computeResolutionScale(transform);

    let dashed_opt: Path? = null;
    defer {
        if (dp := dashed_opt) {
            let dp_mut = dp;
            dp_mut.deinit();
        }
    }

    let active_path: *const Path = path;
    if (dash := stroke.dash) {
        const dp = dashPath(allocator, path.*, dash, res_scale) orelse return;
        dashed_opt = dp;
        active_path = &dashed_opt.?;
    }

    if (coverage := treatAsHairline(paint, stroke, transform)) {
        let work_paint = paint.*;
        if (coverage != 1.0 && work_paint.blend_mode.shouldPreScaleCoverage()) {
            const scale: i32 = @intFromFloat(coverage * 256.0);
            const new_alpha: i32 = (255 * scale) >> 8;
            work_paint.shader.applyOpacity(@as(f32, @floatFromInt(new_alpha)) / 255.0);
        }

        if (tiler_val := DrawTiler.new(pixmap.width(), pixmap.height())) {
            let tiler = tiler_val;
            let work_path = active_path.clone(allocator);
            defer work_path.deinit();

            if (!transform.isIdentity()) {
                work_paint.shader.transform(transform);
                if (!work_path.transformInPlace(transform)) return;
            }

            while (tile := tiler.next()) {
                const ts_neg = Transform.fromTranslate(
                    -@as(f32, @floatFromInt(tile.x())),
                    -@as(f32, @floatFromInt(tile.y())),
                );
                if (!work_path.transformInPlace(ts_neg)) return;
                work_paint.shader.transform(ts_neg);

                if (subpix_val := pixmap.subpixmap(tile.toIntRect())) {
                    let subpix = subpix_val;
                    const submask: SubMaskRef? = if (m := mask) m.submask(tile.toIntRect()) else null;
                    strokeHairline(&work_path, &work_paint, stroke.line_cap, submask, &subpix);
                }

                const ts_pos = Transform.fromTranslate(
                    @floatFromInt(tile.x()),
                    @floatFromInt(tile.y()),
                );
                if (!work_path.transformInPlace(ts_pos)) return;
                work_paint.shader.transform(ts_pos);
            }
        } else {
            let subpix = pixmap.asSubpixmap();
            const submask: SubMaskRef? = if (m := mask) m.asSubmask() else null;
            if (!transform.isIdentity()) {
                work_paint.shader.transform(transform);
                let work_path = active_path.clone(allocator);
                defer work_path.deinit();
                if (!work_path.transformInPlace(transform)) return;
                strokeHairline(&work_path, &work_paint, stroke.line_cap, submask, &subpix);
            } else {
                strokeHairline(active_path, &work_paint, stroke.line_cap, submask, &subpix);
            }
        }
    } else {
        let stroked = buildStrokedPath(allocator, active_path.*, stroke.*, res_scale) orelse return;
        defer stroked.deinit();
        fillPath(allocator, pixmap, &stroked, paint, FillRule.Winding, transform, mask);
    }
}

fn strokeHairline(
    path: *const Path,
    paint: *const Paint,
    line_cap: LineCap,
    mask: SubMaskRef?,
    pixmap: *SubPixmapMut,
) {
    const clip = intSizeToScreenIntRect(pixmap.size, 0, 0);
    let blitter = RasterPipelineBlitter.new(paint, mask, pixmap) orelse return;
    if (paint.anti_alias) {
        scan_hairline_aa.strokePath(path, line_cap, clip, &blitter);
    } else {
        scan_hairline.strokePath(path, line_cap, clip, &blitter);
    }
}

/// Draws a source `PixmapRef` onto `pixmap` at `(x, y)`.
pub fn drawPixmap(
    allocator: std.mem.Allocator,
    pixmap: *PixmapMut,
    x: i32,
    y: i32,
    src: PixmapRef,
    paint: *const PixmapPaint,
    transform: Transform,
    mask: *const Mask?,
) {
    const rect = src.size().toIntRect(x, y).toRect();
    const patt_transform = Transform.fromTranslate(@floatFromInt(x), @floatFromInt(y));
    const p = Paint {
        shader: Shader.pattern(src, SpreadMode.Pad, paint.quality, paint.opacity, patt_transform),
        blend_mode: paint.blend_mode,
        anti_alias: false,
        force_hq_pipeline: false,
        colorspace: ColorSpace.Linear,
    };
    fillRect(allocator, pixmap, rect, &p, transform, mask);
}

/// Applies an alpha `Mask` to an already-drawn `PixmapMut` via `DestinationIn`.
pub fn applyMask(pixmap: *PixmapMut, mask: *const Mask) {
    if (pixmap.width() != mask.width() || pixmap.height() != mask.height()) {
        return;
    }

    const pixmap_src = PixmapRef.fromBytes(DUMMY_PIXEL[0..4], 1, 1).?;
    let builder = RasterPipelineBuilder.new();
    builder.push(Stage.LoadMaskU8);
    builder.push(Stage.LoadDestination);
    builder.push(Stage.DestinationIn);
    builder.push(Stage.Store);
    let rp = RasterPipeline.compile(builder);

    const rect = intSizeToScreenIntRect(pixmap.size(), 0, 0);
    const submask = mask.asSubmask();
    const mctx = MaskCtx { data: submask.data, real_width: submask.real_width };
    let subpix = pixmap.asSubpixmap();
    rp.run(rect, AAMaskCtx.default(), mctx, pixmap_src, &subpix);
}

/// Convenience wrapper to draw a filled rectangle on an owned `Pixmap`.
pub fn pixmapFillRect(
    pixmap: *Pixmap,
    rect: Rect,
    paint: *const Paint,
    transform: Transform,
    mask: *const Mask?,
) {
    let pm = pixmap.asMut();
    fillRect(pixmap.allocator, &pm, rect, paint, transform, mask);
}

/// Convenience wrapper to draw a filled path on an owned `Pixmap`.
pub fn pixmapFillPath(
    pixmap: *Pixmap,
    path: *const Path,
    paint: *const Paint,
    fill_rule: FillRule,
    transform: Transform,
    mask: *const Mask?,
) {
    let pm = pixmap.asMut();
    fillPath(pixmap.allocator, &pm, path, paint, fill_rule, transform, mask);
}

/// Convenience wrapper to stroke a path on an owned `Pixmap`.
pub fn pixmapStrokePath(
    pixmap: *Pixmap,
    path: *const Path,
    paint: *const Paint,
    stroke: *const Stroke,
    transform: Transform,
    mask: *const Mask?,
) {
    let pm = pixmap.asMut();
    strokePath(pixmap.allocator, &pm, path, paint, stroke, transform, mask);
}

/// Convenience wrapper to draw a source pixmap on an owned `Pixmap`.
pub fn pixmapDrawPixmap(
    pixmap: *Pixmap,
    x: i32,
    y: i32,
    src: PixmapRef,
    paint: *const PixmapPaint,
    transform: Transform,
    mask: *const Mask?,
) {
    let pm = pixmap.asMut();
    drawPixmap(pixmap.allocator, &pm, x, y, src, paint, transform, mask);
}

/// Convenience wrapper to apply a mask on an owned `Pixmap`.
pub fn pixmapApplyMask(pixmap: *Pixmap, mask: *const Mask) {
    let pm = pixmap.asMut();
    applyMask(&pm, mask);
}

fn fastLen(p: Point): f32 {
    let x = @abs(p.x);
    let y = @abs(p.y);
    if (x < y) {
        const t = x;
        x = y;
        y = t;
    }
    return x + half(y);
}

fn treatAsHairline(paint: *const Paint, stroke: *const Stroke, ts_in: Transform): f32? {
    if (stroke.width == 0.0) {
        return 1.0;
    }
    if (!paint.anti_alias) {
        return null;
    }

    const ts = Transform.fromRow(ts_in.sx, ts_in.ky, ts_in.kx, ts_in.sy, 0.0, 0.0);

    let points: [2]Point = [
        Point.fromXy(stroke.width, 0.0),
        Point.fromXy(0.0, stroke.width),
    ];
    ts.mapPoints(points[0..2]);

    const len0 = fastLen(points[0]);
    const len1 = fastLen(points[1]);
    if (len0 <= 1.0 && len1 <= 1.0) {
        return ave(len0, len1);
    }
    return null;
}
