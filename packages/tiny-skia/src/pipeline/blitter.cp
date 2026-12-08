// Ported 1:1 from tiny-skia@0.12.0 `src/pipeline/blitter.rs`
// Copyright 2016 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { BlendMode } from "../blend_mode.cp";
import { BlitMask } from "../blitter.cp";
import { ALPHA_U8_OPAQUE, ALPHA_U8_TRANSPARENT, Color, PremultipliedColorU8 } from "../color.cp";
import { ScreenIntRect } from "../geom.cp";
import { LENGTH_U32_ONE } from "../math.cp";
import { Paint } from "../paint.cp";
import { PixmapRef, SubMaskRef, SubPixmapMut } from "../pixmap.cp";
import { AAMaskCtx, MaskCtx, RasterPipelineBuilder } from "./ctx.cp";
import { RasterPipeline } from "./mod.cp";
import { Stage } from "./stage.cp";

const DUMMY_PIXEL: [4]u8 = [0, 0, 0, 0];

fn dummyPixmapRef(): PixmapRef {
    return PixmapRef.fromBytes(DUMMY_PIXEL[0..4], 1, 1).?;
}

fn subMaskToMaskCtx(m: SubMaskRef?): MaskCtx {
    if (mask := m) {
        return MaskCtx {
            data: mask.data,
            real_width: mask.real_width,
        };
    }
    return MaskCtx.default();
}

pub struct RasterPipelineBlitter {
    mask: SubMaskRef?,
    pixmap_src: PixmapRef,
    pixmap: *SubPixmapMut,
    memset2d_color: PremultipliedColorU8?,
    blit_anti_h_rp: RasterPipeline,
    blit_rect_rp: RasterPipeline,
    blit_mask_rp: RasterPipeline,
    is_mask: bool,

    pub static fn new(
        paint: *const Paint,
        mask: SubMaskRef?,
        pixmap: *SubPixmapMut,
    ): RasterPipelineBlitter? {
        if (m := mask) {
            if (m.size.width() != pixmap.size.width() || m.size.height() != pixmap.size.height()) {
                return null;
            }
        }

        if (paint.blend_mode == BlendMode.Destination) {
            return null;
        }
        if (paint.blend_mode == BlendMode.DestinationIn && paint.shader.isOpaque() && paint.isSolidColor()) {
            return null;
        }

        let blend_mode = paint.blend_mode;
        if (paint.shader.isOpaque() && blend_mode == BlendMode.SourceOver && mask == null) {
            blend_mode = BlendMode.Source;
        }

        let memset2d_color: PremultipliedColorU8? = null;
        if (paint.isSolidColor() && blend_mode == BlendMode.Source && mask == null) {
            switch (paint.shader) {
                .SolidColor => |c| {
                    memset2d_color = c.premultiply().toColorU8();
                },
                else => {},
            }
        }

        if (blend_mode == BlendMode.Clear && !paint.anti_alias && mask == null) {
            blend_mode = BlendMode.Source;
            memset2d_color = PremultipliedColorU8.TRANSPARENT;
        }

        // Build blit_anti_h_rp
        let p_anti = RasterPipelineBuilder.new();
        p_anti.setForceHqPipeline(paint.force_hq_pipeline);
        if (!paint.shader.pushStages(paint.colorspace, &p_anti)) return null;
        if (mask != null) p_anti.push(Stage.MaskU8);

        if (blend_mode.shouldPreScaleCoverage()) {
            p_anti.push(Stage.Scale1Float);
            p_anti.push(Stage.LoadDestination);
            if (st := paint.colorspace.expandDestStage()) p_anti.push(st);
            if (bst := blend_mode.toStage()) p_anti.push(bst);
        } else {
            p_anti.push(Stage.LoadDestination);
            if (st := paint.colorspace.expandDestStage()) p_anti.push(st);
            if (bst := blend_mode.toStage()) p_anti.push(bst);
            p_anti.push(Stage.Lerp1Float);
        }
        if (st := paint.colorspace.compressStage()) p_anti.push(st);
        p_anti.push(Stage.Store);
        const blit_anti_h_rp = RasterPipeline.compile(p_anti);

        // Build blit_rect_rp
        let p_rect = RasterPipelineBuilder.new();
        p_rect.setForceHqPipeline(paint.force_hq_pipeline);
        if (!paint.shader.pushStages(paint.colorspace, &p_rect)) return null;
        if (mask != null) p_rect.push(Stage.MaskU8);

        if (blend_mode == BlendMode.SourceOver && mask == null) {
            if (st := paint.colorspace.compressStage()) p_rect.push(st);
            p_rect.push(Stage.SourceOverRgba);
        } else {
            if (blend_mode != BlendMode.Source) {
                p_rect.push(Stage.LoadDestination);
                if (bst := blend_mode.toStage()) {
                    if (st := paint.colorspace.expandDestStage()) p_rect.push(st);
                    p_rect.push(bst);
                }
            }
            if (st := paint.colorspace.compressStage()) p_rect.push(st);
            p_rect.push(Stage.Store);
        }
        const blit_rect_rp = RasterPipeline.compile(p_rect);

        // Build blit_mask_rp
        let p_mask = RasterPipelineBuilder.new();
        p_mask.setForceHqPipeline(paint.force_hq_pipeline);
        if (!paint.shader.pushStages(paint.colorspace, &p_mask)) return null;
        if (mask != null) p_mask.push(Stage.MaskU8);

        if (blend_mode.shouldPreScaleCoverage()) {
            p_mask.push(Stage.ScaleU8);
            p_mask.push(Stage.LoadDestination);
            if (st := paint.colorspace.expandDestStage()) p_mask.push(st);
            if (bst := blend_mode.toStage()) p_mask.push(bst);
        } else {
            p_mask.push(Stage.LoadDestination);
            if (st := paint.colorspace.expandDestStage()) p_mask.push(st);
            if (bst := blend_mode.toStage()) p_mask.push(bst);
            p_mask.push(Stage.LerpU8);
        }
        if (st := paint.colorspace.compressStage()) p_mask.push(st);
        p_mask.push(Stage.Store);
        const blit_mask_rp = RasterPipeline.compile(p_mask);

        const pixmap_src: PixmapRef = switch (paint.shader) {
            .Pattern => |patt| patt.pixmap,
            else => dummyPixmapRef(),
        };

        return RasterPipelineBlitter {
            mask: mask,
            pixmap_src: pixmap_src,
            pixmap: pixmap,
            memset2d_color: memset2d_color,
            blit_anti_h_rp: blit_anti_h_rp,
            blit_rect_rp: blit_rect_rp,
            blit_mask_rp: blit_mask_rp,
            is_mask: false,
        };
    }

    pub static fn newMask(pixmap: *SubPixmapMut): RasterPipelineBlitter {
        const color = Color.WHITE.premultiply();
        const memset2d_color = color.toColorU8();

        let p_anti = RasterPipelineBuilder.new();
        p_anti.pushUniformColor(color);
        p_anti.push(Stage.LoadDestinationU8);
        p_anti.push(Stage.Lerp1Float);
        p_anti.push(Stage.StoreU8);

        let p_rect = RasterPipelineBuilder.new();
        p_rect.pushUniformColor(color);
        p_rect.push(Stage.StoreU8);

        let p_mask = RasterPipelineBuilder.new();
        p_mask.pushUniformColor(color);
        p_mask.push(Stage.LoadDestinationU8);
        p_mask.push(Stage.LerpU8);
        p_mask.push(Stage.StoreU8);

        return RasterPipelineBlitter {
            mask: null,
            pixmap_src: dummyPixmapRef(),
            pixmap: pixmap,
            memset2d_color: memset2d_color,
            blit_anti_h_rp: RasterPipeline.compile(p_anti),
            blit_rect_rp: RasterPipeline.compile(p_rect),
            blit_mask_rp: RasterPipeline.compile(p_mask),
            is_mask: true,
        };
    }

    pub fn blitH(*_, x: u32, y: u32, width: u32) {
        if (width == 0) return;
        const r = ScreenIntRect.fromXywhSafe(x, y, width, LENGTH_U32_ONE);
        _.blitRect(r);
    }

    pub fn blitAntiH(*_, x_in: u32, y: u32, aa: []u8, runs: []u16) {
        const mask_ctx = subMaskToMaskCtx(_.mask);
        let x = x_in;
        let aa_offset: usize = 0;
        let run_offset: usize = 0;
        let run = runs[0];
        while (run != 0) {
            const width: u32 = @as(u32, run);
            const alpha = aa[aa_offset];
            if (alpha == ALPHA_U8_TRANSPARENT) {
                // skip transparent span
            } else if (alpha == ALPHA_U8_OPAQUE) {
                _.blitH(x, y, width);
            } else {
                _.blit_anti_h_rp.ctx.current_coverage = @as(f32, @floatFromInt(alpha)) * (1.0 / 255.0);
                const rect = ScreenIntRect.fromXywhSafe(x, y, width, LENGTH_U32_ONE);
                _.blit_anti_h_rp.run(
                    rect,
                    AAMaskCtx.default(),
                    mask_ctx,
                    _.pixmap_src,
                    _.pixmap,
                );
            }

            x += width;
            run_offset += @as(usize, run);
            aa_offset += @as(usize, run);
            run = runs[run_offset];
        }
    }

    pub fn blitV(*_, x: u32, y: u32, height: u32, alpha: u8) {
        if (height == 0) return;
        const bounds = ScreenIntRect.fromXywhSafe(x, y, LENGTH_U32_ONE, height);
        const mask = BlitMask {
            image: [alpha, alpha],
            bounds: bounds,
            row_bytes: 0,
        };
        _.blitMask(&mask, bounds);
    }

    pub fn blitAntiH2(*_, x: u32, y: u32, alpha0: u8, alpha1: u8) {
        const bounds = ScreenIntRect.fromXywh(x, y, 2, 1) orelse return;
        const mask = BlitMask {
            image: [alpha0, alpha1],
            bounds: bounds,
            row_bytes: 2,
        };
        _.blitMask(&mask, bounds);
    }

    pub fn blitAntiV2(*_, x: u32, y: u32, alpha0: u8, alpha1: u8) {
        const bounds = ScreenIntRect.fromXywh(x, y, 1, 2) orelse return;
        const mask = BlitMask {
            image: [alpha0, alpha1],
            bounds: bounds,
            row_bytes: 1,
        };
        _.blitMask(&mask, bounds);
    }

    pub fn blitRect(*_, rect: ScreenIntRect) {
        if (c := _.memset2d_color) {
            if (_.is_mask) {
                let y: u32 = 0;
                while (y < rect.height()) {
                    const dy: usize = @as(usize, rect.y() + y);
                    let x: u32 = 0;
                    while (x < rect.width()) {
                        _.pixmap.setMask(@as(usize, rect.x() + x), dy, c.alpha());
                        x += 1;
                    }
                    y += 1;
                }
            } else {
                let y: u32 = 0;
                while (y < rect.height()) {
                    const dy: usize = @as(usize, rect.y() + y);
                    let x: u32 = 0;
                    while (x < rect.width()) {
                        _.pixmap.setPixel(@as(usize, rect.x() + x), dy, c);
                        x += 1;
                    }
                    y += 1;
                }
            }
            return;
        }

        const mask_ctx = subMaskToMaskCtx(_.mask);
        _.blit_rect_rp.run(
            rect,
            AAMaskCtx.default(),
            mask_ctx,
            _.pixmap_src,
            _.pixmap,
        );
    }

    pub fn blitMask(*_, mask: *const BlitMask, clip: ScreenIntRect) {
        const aa_mask_ctx = AAMaskCtx {
            pixels: mask.image,
            stride: mask.row_bytes,
            shift: @as(usize, mask.bounds.left() + mask.bounds.top() * mask.row_bytes),
        };
        const mask_ctx = subMaskToMaskCtx(_.mask);
        _.blit_mask_rp.run(clip, aa_mask_ctx, mask_ctx, _.pixmap_src, _.pixmap);
    }
}
