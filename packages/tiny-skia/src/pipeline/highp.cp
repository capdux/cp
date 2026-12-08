// Ported 1:1 from tiny-skia@0.12.0 `src/pipeline/highp.rs`
// Copyright 2018 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { PremultipliedColorU8 } from "../color.cp";
import { ScreenIntRect } from "../geom.cp";
import { PixmapRef, SubPixmapMut } from "../pixmap.cp";
import { F32x8 } from "../wide/f32x8_t.cp";
import { I32x8 } from "../wide/i32x8_t.cp";
import { U32x8 } from "../wide/u32x8_t.cp";
import { AAMaskCtx, Context, GradientCtx, MaskCtx, SamplerCtx } from "./ctx.cp";
import { SpreadMode, Stage } from "./stage.cp";

pub const STAGE_WIDTH: usize = 8;

struct HighpState {
    pixmap_src: PixmapRef,
    pixmap_dst: *SubPixmapMut,
    ctx: *Context,
    mask_ctx: MaskCtx,
    aa_mask_ctx: AAMaskCtx,
    r: F32x8,
    g: F32x8,
    b: F32x8,
    a: F32x8,
    dr: F32x8,
    dg: F32x8,
    db: F32x8,
    da: F32x8,
    tail: usize,
    dx: usize,
    dy: usize,
}

pub fn start(
    stages: []const Stage,
    rect: ScreenIntRect,
    aa_mask_ctx: AAMaskCtx,
    mask_ctx: MaskCtx,
    ctx: *Context,
    pixmap_src: PixmapRef,
    pixmap_dst: *SubPixmapMut,
) {
    let p = HighpState {
        pixmap_src: pixmap_src,
        pixmap_dst: pixmap_dst,
        ctx: ctx,
        mask_ctx: mask_ctx,
        aa_mask_ctx: aa_mask_ctx,
        r: F32x8.default(),
        g: F32x8.default(),
        b: F32x8.default(),
        a: F32x8.default(),
        dr: F32x8.default(),
        dg: F32x8.default(),
        db: F32x8.default(),
        da: F32x8.default(),
        tail: 0,
        dx: 0,
        dy: 0,
    };

    let y = rect.y();
    const bottom = rect.bottom();
    const end: usize = @as(usize, rect.right());
    while (y < bottom) {
        let x: usize = @as(usize, rect.x());
        while (x + STAGE_WIDTH <= end) {
            p.dx = x;
            p.dy = @as(usize, y);
            p.tail = STAGE_WIDTH;
            runStages(&p, stages);
            x += STAGE_WIDTH;
        }
        if (x < end) {
            p.dx = x;
            p.dy = @as(usize, y);
            p.tail = end - x;
            runStages(&p, stages);
        }
        y += 1;
    }
}

fn runStages(p: *HighpState, stages: []const Stage) {
    let i: usize = 0;
    while (i < stages.len) {
        const st = stages[i];
        switch (st) {
            .MoveSourceToDestination => {
                p.dr = p.r;
                p.dg = p.g;
                p.db = p.b;
                p.da = p.a;
            },
            .MoveDestinationToSource => {
                p.r = p.dr;
                p.g = p.dg;
                p.b = p.db;
                p.a = p.da;
            },
            .Clamp0 => {
                const z = F32x8.default();
                p.r = p.r.max(z);
                p.g = p.g.max(z);
                p.b = p.b.max(z);
                p.a = p.a.max(z);
            },
            .ClampA => {
                const one = F32x8.splat(1.0);
                p.r = p.r.min(one);
                p.g = p.g.min(one);
                p.b = p.b.min(one);
                p.a = p.a.min(one);
            },
            .Premultiply => {
                p.r = p.r.mul(p.a);
                p.g = p.g.mul(p.a);
                p.b = p.b.mul(p.a);
            },
            .UniformColor => {
                const uc = p.ctx.uniform_color;
                p.r = F32x8.splat(uc.r);
                p.g = F32x8.splat(uc.g);
                p.b = F32x8.splat(uc.b);
                p.a = F32x8.splat(uc.a);
            },
            .SeedShader => {
                const iota = F32x8.new([0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5]);
                p.r = F32x8.splat(@floatFromInt(p.dx)).add(iota);
                p.g = F32x8.splat(@as(f32, @floatFromInt(p.dy)) + 0.5);
                p.b = F32x8.splat(1.0);
                p.a = F32x8.default();
                p.dr = F32x8.default();
                p.dg = F32x8.default();
                p.db = F32x8.default();
                p.da = F32x8.default();
            },
            .LoadDestination => {
                load8888Dst(p.pixmap_dst, p.dx, p.dy, p.tail, &p.dr, &p.dg, &p.db, &p.da);
            },
            .Store => {
                store8888Dst(p.pixmap_dst, p.dx, p.dy, p.tail, p.r, p.g, p.b, p.a);
            },
            .LoadDestinationU8 => {
                let da = F32x8.default();
                let k: usize = 0;
                while (k < p.tail) {
                    da.data[k] = @as(f32, @floatFromInt(p.pixmap_dst.getMask(p.dx + k, p.dy))) * (1.0 / 255.0);
                    k += 1;
                }
                p.da = da;
            },
            .StoreU8 => {
                const a_i = unnorm(p.a);
                let k: usize = 0;
                while (k < p.tail) {
                    p.pixmap_dst.setMask(p.dx + k, p.dy, @intCast(a_i.data[k]));
                    k += 1;
                }
            },
            .Gather => {
                const ix = gatherIx(p.pixmap_src, p.r, p.g);
                const gathered = p.pixmap_src.gather(ix);
                load8888Array(&gathered, &p.r, &p.g, &p.b, &p.a);
            },
            .LoadMaskU8 => {
                const off = p.mask_ctx.offset(p.dx, p.dy);
                let c: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
                let k: usize = 0;
                while (k < p.tail) {
                    if (off + k < p.mask_ctx.data.len) {
                        c[k] = @as(f32, @floatFromInt(p.mask_ctx.data[off + k])) * (1.0 / 255.0);
                    }
                    k += 1;
                }
                p.r = F32x8.default();
                p.g = F32x8.default();
                p.b = F32x8.default();
                p.a = F32x8.new(c);
            },
            .MaskU8 => {
                const off = p.mask_ctx.offset(p.dx, p.dy);
                let c: [8]f32 = [0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0];
                let any_nz = false;
                let k: usize = 0;
                while (k < p.tail) {
                    if (off + k < p.mask_ctx.data.len) {
                        const v = p.mask_ctx.data[off + k];
                        if (v != 0) any_nz = true;
                        c[k] = @as(f32, @floatFromInt(v)) * (1.0 / 255.0);
                    }
                    k += 1;
                }
                if (!any_nz) return;
                const cv = F32x8.new(c);
                p.r = p.r.mul(cv);
                p.g = p.g.mul(cv);
                p.b = p.b.mul(cv);
                p.a = p.a.mul(cv);
            },
            .ScaleU8 => {
                const d = p.aa_mask_ctx.copyAtXy(p.dx, p.dy, p.tail);
                const c = F32x8.new([
                    @as(f32, @floatFromInt(d[0])) * (1.0 / 255.0),
                    @as(f32, @floatFromInt(d[1])) * (1.0 / 255.0),
                    0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
                ]);
                p.r = p.r.mul(c);
                p.g = p.g.mul(c);
                p.b = p.b.mul(c);
                p.a = p.a.mul(c);
            },
            .LerpU8 => {
                const d = p.aa_mask_ctx.copyAtXy(p.dx, p.dy, p.tail);
                const c = F32x8.new([
                    @as(f32, @floatFromInt(d[0])) * (1.0 / 255.0),
                    @as(f32, @floatFromInt(d[1])) * (1.0 / 255.0),
                    0.0, 0.0, 0.0, 0.0, 0.0, 0.0,
                ]);
                p.r = lerpF32(p.dr, p.r, c);
                p.g = lerpF32(p.dg, p.g, c);
                p.b = lerpF32(p.db, p.b, c);
                p.a = lerpF32(p.da, p.a, c);
            },
            .Scale1Float => {
                const c = F32x8.splat(p.ctx.current_coverage);
                p.r = p.r.mul(c);
                p.g = p.g.mul(c);
                p.b = p.b.mul(c);
                p.a = p.a.mul(c);
            },
            .Lerp1Float => {
                const c = F32x8.splat(p.ctx.current_coverage);
                p.r = lerpF32(p.dr, p.r, c);
                p.g = lerpF32(p.dg, p.g, c);
                p.b = lerpF32(p.db, p.b, c);
                p.a = lerpF32(p.da, p.a, c);
            },
            .Clear => {
                p.r = F32x8.default();
                p.g = F32x8.default();
                p.b = F32x8.default();
                p.a = F32x8.default();
            },
            .SourceAtop => {
                const inv_sa = invF32(p.a);
                p.r = p.r.mul(p.da).add(p.dr.mul(inv_sa));
                p.g = p.g.mul(p.da).add(p.dg.mul(inv_sa));
                p.b = p.b.mul(p.da).add(p.db.mul(inv_sa));
                p.a = p.a.mul(p.da).add(p.da.mul(inv_sa));
            },
            .DestinationAtop => {
                const inv_da = invF32(p.da);
                p.r = p.dr.mul(p.a).add(p.r.mul(inv_da));
                p.g = p.dg.mul(p.a).add(p.g.mul(inv_da));
                p.b = p.db.mul(p.a).add(p.b.mul(inv_da));
                p.a = p.da.mul(p.a).add(p.a.mul(inv_da));
            },
            .SourceIn => {
                p.r = p.r.mul(p.da);
                p.g = p.g.mul(p.da);
                p.b = p.b.mul(p.da);
                p.a = p.a.mul(p.da);
            },
            .DestinationIn => {
                p.r = p.dr.mul(p.a);
                p.g = p.dg.mul(p.a);
                p.b = p.db.mul(p.a);
                p.a = p.da.mul(p.a);
            },
            .SourceOut => {
                const inv_da = invF32(p.da);
                p.r = p.r.mul(inv_da);
                p.g = p.g.mul(inv_da);
                p.b = p.b.mul(inv_da);
                p.a = p.a.mul(inv_da);
            },
            .DestinationOut => {
                const inv_sa = invF32(p.a);
                p.r = p.dr.mul(inv_sa);
                p.g = p.dg.mul(inv_sa);
                p.b = p.db.mul(inv_sa);
                p.a = p.da.mul(inv_sa);
            },
            .SourceOver => {
                const inv_sa = invF32(p.a);
                p.r = mad8(p.dr, inv_sa, p.r);
                p.g = mad8(p.dg, inv_sa, p.g);
                p.b = mad8(p.db, inv_sa, p.b);
                p.a = mad8(p.da, inv_sa, p.a);
            },
            .DestinationOver => {
                const inv_da = invF32(p.da);
                p.r = mad8(p.r, inv_da, p.dr);
                p.g = mad8(p.g, inv_da, p.dg);
                p.b = mad8(p.b, inv_da, p.db);
                p.a = mad8(p.a, inv_da, p.da);
            },
            .Modulate => {
                p.r = p.r.mul(p.dr);
                p.g = p.g.mul(p.dg);
                p.b = p.b.mul(p.db);
                p.a = p.a.mul(p.da);
            },
            .Multiply => {
                const inv_sa = invF32(p.a);
                const inv_da = invF32(p.da);
                p.r = p.r.mul(inv_da).add(p.dr.mul(inv_sa)).add(p.r.mul(p.dr));
                p.g = p.g.mul(inv_da).add(p.dg.mul(inv_sa)).add(p.g.mul(p.dg));
                p.b = p.b.mul(inv_da).add(p.db.mul(inv_sa)).add(p.b.mul(p.db));
                p.a = p.a.mul(inv_da).add(p.da.mul(inv_sa)).add(p.a.mul(p.da));
            },
            .Screen => {
                p.r = p.r.add(p.dr).sub(p.r.mul(p.dr));
                p.g = p.g.add(p.dg).sub(p.g.mul(p.dg));
                p.b = p.b.add(p.db).sub(p.b.mul(p.db));
                p.a = p.a.add(p.da).sub(p.a.mul(p.da));
            },
            .Xor => {
                const inv_sa = invF32(p.a);
                const inv_da = invF32(p.da);
                p.r = p.r.mul(inv_da).add(p.dr.mul(inv_sa));
                p.g = p.g.mul(inv_da).add(p.dg.mul(inv_sa));
                p.b = p.b.mul(inv_da).add(p.db.mul(inv_sa));
                p.a = p.a.mul(inv_da).add(p.da.mul(inv_sa));
            },
            .Plus => {
                const one = F32x8.splat(1.0);
                p.r = p.r.add(p.dr).min(one);
                p.g = p.g.add(p.dg).min(one);
                p.b = p.b.add(p.db).min(one);
                p.a = p.a.add(p.da).min(one);
            },
            .Darken => {
                p.r = p.r.add(p.dr).sub(p.r.mul(p.da).max(p.dr.mul(p.a)));
                p.g = p.g.add(p.dg).sub(p.g.mul(p.da).max(p.dg.mul(p.a)));
                p.b = p.b.add(p.db).sub(p.b.mul(p.da).max(p.db.mul(p.a)));
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .Lighten => {
                p.r = p.r.add(p.dr).sub(p.r.mul(p.da).min(p.dr.mul(p.a)));
                p.g = p.g.add(p.dg).sub(p.g.mul(p.da).min(p.dg.mul(p.a)));
                p.b = p.b.add(p.db).sub(p.b.mul(p.da).min(p.db.mul(p.a)));
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .Difference => {
                p.r = p.r.add(p.dr).sub(two8(p.r.mul(p.da).min(p.dr.mul(p.a))));
                p.g = p.g.add(p.dg).sub(two8(p.g.mul(p.da).min(p.dg.mul(p.a))));
                p.b = p.b.add(p.db).sub(two8(p.b.mul(p.da).min(p.db.mul(p.a))));
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .Exclusion => {
                p.r = p.r.add(p.dr).sub(two8(p.r.mul(p.dr)));
                p.g = p.g.add(p.dg).sub(two8(p.g.mul(p.dg)));
                p.b = p.b.add(p.db).sub(two8(p.b.mul(p.db)));
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .ColorBurn => {
                p.r = colorBurnChannel(p.r, p.dr, p.a, p.da);
                p.g = colorBurnChannel(p.g, p.dg, p.a, p.da);
                p.b = colorBurnChannel(p.b, p.db, p.a, p.da);
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .ColorDodge => {
                p.r = colorDodgeChannel(p.r, p.dr, p.a, p.da);
                p.g = colorDodgeChannel(p.g, p.dg, p.a, p.da);
                p.b = colorDodgeChannel(p.b, p.db, p.a, p.da);
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .HardLight => {
                p.r = hardLightChannel(p.r, p.dr, p.a, p.da);
                p.g = hardLightChannel(p.g, p.dg, p.a, p.da);
                p.b = hardLightChannel(p.b, p.db, p.a, p.da);
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .Overlay => {
                p.r = overlayChannel(p.r, p.dr, p.a, p.da);
                p.g = overlayChannel(p.g, p.dg, p.a, p.da);
                p.b = overlayChannel(p.b, p.db, p.a, p.da);
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .SoftLight => {
                p.r = softLightChannel(p.r, p.dr, p.a, p.da);
                p.g = softLightChannel(p.g, p.dg, p.a, p.da);
                p.b = softLightChannel(p.b, p.db, p.a, p.da);
                p.a = mad8(p.da, invF32(p.a), p.a);
            },
            .Hue => {
                hueK(&p.r, &p.g, &p.b, &p.a, p.dr, p.dg, p.db, p.da);
            },
            .Saturation => {
                saturationK(&p.r, &p.g, &p.b, &p.a, p.dr, p.dg, p.db, p.da);
            },
            .Color => {
                colorK(&p.r, &p.g, &p.b, &p.a, p.dr, p.dg, p.db, p.da);
            },
            .Luminosity => {
                luminosityK(&p.r, &p.g, &p.b, &p.a, p.dr, p.dg, p.db, p.da);
            },
            .SourceOverRgba => {
                load8888Dst(p.pixmap_dst, p.dx, p.dy, p.tail, &p.dr, &p.dg, &p.db, &p.da);
                const inv_sa = invF32(p.a);
                p.r = mad8(p.dr, inv_sa, p.r);
                p.g = mad8(p.dg, inv_sa, p.g);
                p.b = mad8(p.db, inv_sa, p.b);
                p.a = mad8(p.da, inv_sa, p.a);
                store8888Dst(p.pixmap_dst, p.dx, p.dy, p.tail, p.r, p.g, p.b, p.a);
            },
            .Transform => {
                const ts = p.ctx.transform;
                const tr = mad8(p.r, F32x8.splat(ts.sx), mad8(p.g, F32x8.splat(ts.kx), F32x8.splat(ts.tx)));
                const tg = mad8(p.r, F32x8.splat(ts.ky), mad8(p.g, F32x8.splat(ts.sy), F32x8.splat(ts.ty)));
                p.r = tr;
                p.g = tg;
            },
            .Reflect => {
                p.r = exclusiveReflect(p.r, p.ctx.limit_x.scale, p.ctx.limit_x.inv_scale);
                p.g = exclusiveReflect(p.g, p.ctx.limit_y.scale, p.ctx.limit_y.inv_scale);
            },
            .Repeat => {
                p.r = exclusiveRepeat(p.r, p.ctx.limit_x.scale, p.ctx.limit_x.inv_scale);
                p.g = exclusiveRepeat(p.g, p.ctx.limit_y.scale, p.ctx.limit_y.inv_scale);
            },
            .Bilinear => {
                const x = p.r;
                const fx = x.add(F32x8.splat(0.5)).fract();
                const y = p.g;
                const fy = y.add(F32x8.splat(0.5)).fract();
                const one = F32x8.splat(1.0);
                const wx: [2]F32x8 = [one.sub(fx), fx];
                const wy: [2]F32x8 = [one.sub(fy), fy];
                sampler2x2(p.pixmap_src, &p.ctx.sampler, x, y, &wx, &wy, &p.r, &p.g, &p.b, &p.a);
            },
            .Bicubic => {
                const x = p.r;
                const fx = x.add(F32x8.splat(0.5)).fract();
                const y = p.g;
                const fy = y.add(F32x8.splat(0.5)).fract();
                const one = F32x8.splat(1.0);
                const wx: [4]F32x8 = [
                    bicubicFar(one.sub(fx)),
                    bicubicNear(one.sub(fx)),
                    bicubicNear(fx),
                    bicubicFar(fx),
                ];
                const wy: [4]F32x8 = [
                    bicubicFar(one.sub(fy)),
                    bicubicNear(one.sub(fy)),
                    bicubicNear(fy),
                    bicubicFar(fy),
                ];
                sampler4x4(p.pixmap_src, &p.ctx.sampler, x, y, &wx, &wy, &p.r, &p.g, &p.b, &p.a);
            },
            .PadX1 => {
                p.r = p.r.normalize();
            },
            .ReflectX1 => {
                const xm1 = p.r.sub(F32x8.splat(1.0));
                const half_floor = xm1.mul(F32x8.splat(0.5)).floor();
                p.r = xm1.sub(two8(half_floor)).sub(F32x8.splat(1.0)).abs().normalize();
            },
            .RepeatX1 => {
                p.r = p.r.sub(p.r.floor()).normalize();
            },
            .Gradient => {
                const gctx = &p.ctx.gradient;
                let idx = U32x8.default();
                let s: usize = 1;
                while (s < gctx.len) {
                    const tt = gctx.t_values[s].get();
                    let k: usize = 0;
                    while (k < 8) {
                        if (p.r.data[k] >= tt) idx.data[k] += 1;
                        k += 1;
                    }
                    s += 1;
                }
                gradientLookup(gctx, idx, p.r, &p.r, &p.g, &p.b, &p.a);
            },
            .EvenlySpaced2StopGradient => {
                const gctx = p.ctx.evenly_spaced_2_stop_gradient;
                const t = p.r;
                p.r = mad8(t, F32x8.splat(gctx.factor.r), F32x8.splat(gctx.bias.r));
                p.g = mad8(t, F32x8.splat(gctx.factor.g), F32x8.splat(gctx.bias.g));
                p.b = mad8(t, F32x8.splat(gctx.factor.b), F32x8.splat(gctx.bias.b));
                p.a = mad8(t, F32x8.splat(gctx.factor.a), F32x8.splat(gctx.bias.a));
            },
            .XYToUnitAngle => {
                const x = p.r;
                const y = p.g;
                const x_abs = x.abs();
                const y_abs = y.abs();
                const slope = x_abs.min(y_abs).div(x_abs.max(y_abs));
                const s = slope.mul(slope);
                const c0 = F32x8.splat(0.15912117063999176025390625);
                const c1 = F32x8.splat(-5.185396969318389892578125e-2);
                const c2 = F32x8.splat(2.476101927459239959716796875e-2);
                const c3 = F32x8.splat(-7.0547382347285747528076171875e-3);
                let phi = slope.mul(c0.add(s.mul(c1.add(s.mul(c2.add(s.mul(c3)))))));
                phi = x_abs.cmpLt(y_abs).blend(F32x8.splat(0.25).sub(phi), phi);
                phi = x.cmpLt(F32x8.splat(0.0)).blend(F32x8.splat(0.5).sub(phi), phi);
                phi = y.cmpLt(F32x8.splat(0.0)).blend(F32x8.splat(1.0).sub(phi), phi);
                phi = phi.cmpNe(phi).blend(F32x8.splat(0.0), phi);
                p.r = phi;
            },
            .XYToRadius => {
                p.r = p.r.mul(p.r).add(p.g.mul(p.g)).sqrt();
            },
            .XYTo2PtConicalFocalOnCircle => {
                p.r = p.r.add(p.g.mul(p.g).div(p.r));
            },
            .XYTo2PtConicalWellBehaved => {
                const p0 = F32x8.splat(p.ctx.two_point_conical_gradient.p0);
                p.r = p.r.mul(p.r).add(p.g.mul(p.g)).sqrt().sub(p.r.mul(p0));
            },
            .XYTo2PtConicalGreater => {
                const p0 = F32x8.splat(p.ctx.two_point_conical_gradient.p0);
                p.r = p.r.mul(p.r).sub(p.g.mul(p.g)).sqrt().sub(p.r.mul(p0));
            },
            .XYTo2PtConicalSmaller => {
                const p0 = F32x8.splat(p.ctx.two_point_conical_gradient.p0);
                p.r = p.r.mul(p.r).sub(p.g.mul(p.g)).sqrt().neg().sub(p.r.mul(p0));
            },
            .XYTo2PtConicalStrip => {
                const p0 = F32x8.splat(p.ctx.two_point_conical_gradient.p0);
                p.r = p.r.add(p0.sub(p.g.mul(p.g)).sqrt());
            },
            .Mask2PtConicalNan => {
                const t = p.r;
                const is_deg = t.cmpNe(t);
                p.r = is_deg.blend(F32x8.default(), t);
                p.ctx.two_point_conical_gradient.mask = condToMask(is_deg.toU32x8Bitcast().bitNot());
            },
            .Mask2PtConicalDegenerates => {
                const t = p.r;
                const is_deg = t.cmpLe(F32x8.default()).bitOr(t.cmpNe(t));
                p.r = is_deg.blend(F32x8.default(), t);
                p.ctx.two_point_conical_gradient.mask = condToMask(is_deg.toU32x8Bitcast().bitNot());
            },
            .ApplyVectorMask => {
                const mask = p.ctx.two_point_conical_gradient.mask;
                p.r = F32x8.fromU32x8Bitcast(p.r.toU32x8Bitcast().bitAnd(mask));
                p.g = F32x8.fromU32x8Bitcast(p.g.toU32x8Bitcast().bitAnd(mask));
                p.b = F32x8.fromU32x8Bitcast(p.b.toU32x8Bitcast().bitAnd(mask));
                p.a = F32x8.fromU32x8Bitcast(p.a.toU32x8Bitcast().bitAnd(mask));
            },
            .Alter2PtConicalCompensateFocal => {
                p.r = p.r.add(F32x8.splat(p.ctx.two_point_conical_gradient.p1));
            },
            .Alter2PtConicalUnswap => {
                p.r = F32x8.splat(1.0).sub(p.r);
            },
            .NegateX => {
                p.r = p.r.neg();
            },
            .ApplyConcentricScaleBias => {
                const p0 = F32x8.splat(p.ctx.two_point_conical_gradient.p0);
                const p1 = F32x8.splat(p.ctx.two_point_conical_gradient.p1);
                p.r = p.r.mul(p0).add(p1);
            },
            .GammaExpand2 => {
                p.r = p.r.mul(p.r);
                p.g = p.g.mul(p.g);
                p.b = p.b.mul(p.b);
            },
            .GammaExpandDestination2 => {
                p.dr = p.dr.mul(p.dr);
                p.dg = p.dg.mul(p.dg);
                p.db = p.db.mul(p.db);
            },
            .GammaCompress2 => {
                p.r = p.r.sqrt();
                p.g = p.g.sqrt();
                p.b = p.b.sqrt();
            },
            .GammaExpand22 => {
                p.r = p.r.powf(2.2);
                p.g = p.g.powf(2.2);
                p.b = p.b.powf(2.2);
            },
            .GammaExpandDestination22 => {
                p.dr = p.dr.powf(2.2);
                p.dg = p.dg.powf(2.2);
                p.db = p.db.powf(2.2);
            },
            .GammaCompress22 => {
                p.r = p.r.powf(0.45454545);
                p.g = p.g.powf(0.45454545);
                p.b = p.b.powf(0.45454545);
            },
            .GammaExpandSrgb => {
                p.r = srgbExpand(p.r);
                p.g = srgbExpand(p.g);
                p.b = srgbExpand(p.b);
            },
            .GammaExpandDestinationSrgb => {
                p.dr = srgbExpand(p.dr);
                p.dg = srgbExpand(p.dg);
                p.db = srgbExpand(p.db);
            },
            .GammaCompressSrgb => {
                p.r = srgbCompress(p.r);
                p.g = srgbCompress(p.g);
                p.b = srgbCompress(p.b);
            },
        }
        i += 1;
    }
}

fn colorBurnChannel(s: F32x8, d: F32x8, sa: F32x8, da: F32x8): F32x8 {
    const inner = sa.mul(da.sub(da.min(da.sub(d).mul(sa).mul(s.recipFast()))))
        .add(s.mul(invF32(da)))
        .add(d.mul(invF32(sa)));
    return d.cmpEq(da).blend(
        d.add(s.mul(invF32(da))),
        s.cmpEq(F32x8.default()).blend(d.mul(invF32(sa)), inner),
    );
}

fn colorDodgeChannel(s: F32x8, d: F32x8, sa: F32x8, da: F32x8): F32x8 {
    const inner = sa.mul(da.min(d.mul(sa).mul(sa.sub(s).recipFast())))
        .add(s.mul(invF32(da)))
        .add(d.mul(invF32(sa)));
    return d.cmpEq(F32x8.default()).blend(
        s.mul(invF32(da)),
        s.cmpEq(sa).blend(s.add(d.mul(invF32(sa))), inner),
    );
}

fn hardLightChannel(s: F32x8, d: F32x8, sa: F32x8, da: F32x8): F32x8 {
    return s.mul(invF32(da))
        .add(d.mul(invF32(sa)))
        .add(two8(s).cmpLe(sa).blend(
            two8(s.mul(d)),
            sa.mul(da).sub(two8(da.sub(d).mul(sa.sub(s)))),
        ));
}

fn overlayChannel(s: F32x8, d: F32x8, sa: F32x8, da: F32x8): F32x8 {
    return s.mul(invF32(da))
        .add(d.mul(invF32(sa)))
        .add(two8(d).cmpLe(da).blend(
            two8(s.mul(d)),
            sa.mul(da).sub(two8(da.sub(d).mul(sa.sub(s)))),
        ));
}

fn softLightChannel(s: F32x8, d: F32x8, sa: F32x8, da: F32x8): F32x8 {
    const m = da.cmpGt(F32x8.default()).blend(d.div(da), F32x8.default());
    const s2 = two8(s);
    const m4 = two8(two8(m));
    const one = F32x8.splat(1.0);
    const dark_src = d.mul(sa.add(s2.sub(sa).mul(one.sub(m))));
    const dark_dst = m4.mul(m4).add(m4).mul(m.sub(one)).add(F32x8.splat(7.0).mul(m));
    const lite_dst = m.sqrt().sub(m);
    const lite_src = d.mul(sa).add(da.mul(s2.sub(sa)).mul(two8(two8(d)).cmpLe(da).blend(dark_dst, lite_dst)));
    return s.mul(invF32(da)).add(d.mul(invF32(sa))).add(s2.cmpLe(sa).blend(dark_src, lite_src));
}

fn sat(r: F32x8, g: F32x8, b: F32x8): F32x8 {
    return r.max(g.max(b)).sub(r.min(g.min(b)));
}

fn lum(r: F32x8, g: F32x8, b: F32x8): F32x8 {
    return r.mul(F32x8.splat(0.30)).add(g.mul(F32x8.splat(0.59))).add(b.mul(F32x8.splat(0.11)));
}

fn setSat(r: *F32x8, g: *F32x8, b: *F32x8, s: F32x8) {
    const mn = r.min(g.min(b.*));
    const mx = r.max(g.max(b.*));
    const st = mx.sub(mn);
    const z = F32x8.default();
    const eq0 = st.cmpEq(z);
    r.* = eq0.blend(z, r.sub(mn).mul(s).div(st));
    g.* = eq0.blend(z, g.sub(mn).mul(s).div(st));
    b.* = eq0.blend(z, b.sub(mn).mul(s).div(st));
}

fn setLum(r: *F32x8, g: *F32x8, b: *F32x8, l: F32x8) {
    const diff = l.sub(lum(r.*, g.*, b.*));
    r.* = r.add(diff);
    g.* = g.add(diff);
    b.* = b.add(diff);
}

fn clipColorChannel(c_in: F32x8, mn: F32x8, mx: F32x8, l: F32x8, a: F32x8): F32x8 {
    const z = F32x8.default();
    let c = mx.cmpGe(z).blend(c_in, l.add(c_in.sub(l).mul(l).div(l.sub(mn))));
    c = mx.cmpGt(a).blend(l.add(c.sub(l).mul(a.sub(l)).div(mx.sub(l))), c);
    return c.max(z);
}

fn clipColor(r: *F32x8, g: *F32x8, b: *F32x8, a: F32x8) {
    const mn = r.min(g.min(b.*));
    const mx = r.max(g.max(b.*));
    const l = lum(r.*, g.*, b.*);
    r.* = clipColorChannel(r.*, mn, mx, l, a);
    g.* = clipColorChannel(g.*, mn, mx, l, a);
    b.* = clipColorChannel(b.*, mn, mx, l, a);
}

fn hueK(r: *F32x8, g: *F32x8, b: *F32x8, a: *F32x8, dr: F32x8, dg: F32x8, db: F32x8, da: F32x8) {
    let rr = r.mul(a.*);
    let gg = g.mul(a.*);
    let bb = b.mul(a.*);
    setSat(&rr, &gg, &bb, sat(dr, dg, db).mul(a.*));
    setLum(&rr, &gg, &bb, lum(dr, dg, db).mul(a.*));
    clipColor(&rr, &gg, &bb, a.mul(da));
    const inv_da = invF32(da);
    const inv_a = invF32(a.*);
    r.* = r.mul(inv_da).add(dr.mul(inv_a)).add(rr);
    g.* = g.mul(inv_da).add(dg.mul(inv_a)).add(gg);
    b.* = b.mul(inv_da).add(db.mul(inv_a)).add(bb);
    a.* = a.add(da).sub(a.mul(da));
}

fn saturationK(r: *F32x8, g: *F32x8, b: *F32x8, a: *F32x8, dr: F32x8, dg: F32x8, db: F32x8, da: F32x8) {
    let rr = dr.mul(a.*);
    let gg = dg.mul(a.*);
    let bb = db.mul(a.*);
    setSat(&rr, &gg, &bb, sat(r.*, g.*, b.*).mul(da));
    setLum(&rr, &gg, &bb, lum(dr, dg, db).mul(a.*));
    clipColor(&rr, &gg, &bb, a.mul(da));
    const inv_da = invF32(da);
    const inv_a = invF32(a.*);
    r.* = r.mul(inv_da).add(dr.mul(inv_a)).add(rr);
    g.* = g.mul(inv_da).add(dg.mul(inv_a)).add(gg);
    b.* = b.mul(inv_da).add(db.mul(inv_a)).add(bb);
    a.* = a.add(da).sub(a.mul(da));
}

fn colorK(r: *F32x8, g: *F32x8, b: *F32x8, a: *F32x8, dr: F32x8, dg: F32x8, db: F32x8, da: F32x8) {
    let rr = r.mul(da);
    let gg = g.mul(da);
    let bb = b.mul(da);
    setLum(&rr, &gg, &bb, lum(dr, dg, db).mul(a.*));
    clipColor(&rr, &gg, &bb, a.mul(da));
    const inv_da = invF32(da);
    const inv_a = invF32(a.*);
    r.* = r.mul(inv_da).add(dr.mul(inv_a)).add(rr);
    g.* = g.mul(inv_da).add(dg.mul(inv_a)).add(gg);
    b.* = b.mul(inv_da).add(db.mul(inv_a)).add(bb);
    a.* = a.add(da).sub(a.mul(da));
}

fn luminosityK(r: *F32x8, g: *F32x8, b: *F32x8, a: *F32x8, dr: F32x8, dg: F32x8, db: F32x8, da: F32x8) {
    let rr = dr.mul(a.*);
    let gg = dg.mul(a.*);
    let bb = db.mul(a.*);
    setLum(&rr, &gg, &bb, lum(r.*, g.*, b.*).mul(da));
    clipColor(&rr, &gg, &bb, a.mul(da));
    const inv_da = invF32(da);
    const inv_a = invF32(a.*);
    r.* = r.mul(inv_da).add(dr.mul(inv_a)).add(rr);
    g.* = g.mul(inv_da).add(dg.mul(inv_a)).add(gg);
    b.* = b.mul(inv_da).add(db.mul(inv_a)).add(bb);
    a.* = a.add(da).sub(a.mul(da));
}

fn gatherIx(pixmap: PixmapRef, x_in: F32x8, y_in: F32x8): U32x8 {
    const w = ulpSub(@floatFromInt(pixmap.width()));
    const h = ulpSub(@floatFromInt(pixmap.height()));
    const z = F32x8.default();
    const x = x_in.max(z).min(F32x8.splat(w));
    const y = y_in.max(z).min(F32x8.splat(h));
    const pw: i32 = @intCast(pixmap.width());
    return y.truncInt().mul(I32x8.splat(pw)).add(x.truncInt()).toU32x8Bitcast();
}

fn ulpSub(v: f32): f32 {
    const bits: u32 = @bitCast(v);
    if (bits == 0) return 0.0;
    return @bitCast(bits - 1);
}

fn exclusiveReflect(v: F32x8, limit_f: f32, inv_limit_f: f32): F32x8 {
    const limit = F32x8.splat(limit_f);
    const inv_limit = F32x8.splat(inv_limit_f);
    const vm = v.sub(limit);
    const fl = vm.mul(inv_limit.mul(F32x8.splat(0.5))).floor();
    return vm.sub(limit.add(limit).mul(fl)).sub(limit).abs();
}

fn exclusiveRepeat(v: F32x8, limit_f: f32, inv_limit_f: f32): F32x8 {
    return v.sub(v.mul(F32x8.splat(inv_limit_f)).floor().mul(F32x8.splat(limit_f)));
}

fn tileCoord(v: F32x8, mode: SpreadMode, limit: f32, inv_limit: f32): F32x8 {
    return switch (mode) {
        .Pad => v,
        .Repeat => exclusiveRepeat(v, limit, inv_limit),
        .Reflect => exclusiveReflect(v, limit, inv_limit),
    };
}

fn samplePixel(
    pixmap: PixmapRef,
    ctx: *const SamplerCtx,
    x_in: F32x8,
    y_in: F32x8,
    r: *F32x8,
    g: *F32x8,
    b: *F32x8,
    a: *F32x8,
) {
    const x = tileCoord(x_in, ctx.spread_mode, @floatFromInt(pixmap.width()), ctx.inv_width);
    const y = tileCoord(y_in, ctx.spread_mode, @floatFromInt(pixmap.height()), ctx.inv_height);
    const ix = gatherIx(pixmap, x, y);
    const gathered = pixmap.gather(ix);
    load8888Array(&gathered, r, g, b, a);
}

fn sampler2x2(
    pixmap: PixmapRef,
    ctx: *const SamplerCtx,
    cx: F32x8,
    cy: F32x8,
    wx: *const [2]F32x8,
    wy: *const [2]F32x8,
    r: *F32x8,
    g: *F32x8,
    b: *F32x8,
    a: *F32x8,
) {
    r.* = F32x8.default();
    g.* = F32x8.default();
    b.* = F32x8.default();
    a.* = F32x8.default();
    const one = F32x8.splat(1.0);
    let y = cy.add(F32x8.splat(-0.5));
    let j: usize = 0;
    while (j < 2) {
        let x = cx.add(F32x8.splat(-0.5));
        let i: usize = 0;
        while (i < 2) {
            let rr = F32x8.default();
            let gg = F32x8.default();
            let bb = F32x8.default();
            let aa = F32x8.default();
            samplePixel(pixmap, ctx, x, y, &rr, &gg, &bb, &aa);
            const w = wx[i].mul(wy[j]);
            r.* = mad8(w, rr, r.*);
            g.* = mad8(w, gg, g.*);
            b.* = mad8(w, bb, b.*);
            a.* = mad8(w, aa, a.*);
            x = x.add(one);
            i += 1;
        }
        y = y.add(one);
        j += 1;
    }
}

fn sampler4x4(
    pixmap: PixmapRef,
    ctx: *const SamplerCtx,
    cx: F32x8,
    cy: F32x8,
    wx: *const [4]F32x8,
    wy: *const [4]F32x8,
    r: *F32x8,
    g: *F32x8,
    b: *F32x8,
    a: *F32x8,
) {
    r.* = F32x8.default();
    g.* = F32x8.default();
    b.* = F32x8.default();
    a.* = F32x8.default();
    const one = F32x8.splat(1.0);
    let y = cy.add(F32x8.splat(-1.5));
    let j: usize = 0;
    while (j < 4) {
        let x = cx.add(F32x8.splat(-1.5));
        let i: usize = 0;
        while (i < 4) {
            let rr = F32x8.default();
            let gg = F32x8.default();
            let bb = F32x8.default();
            let aa = F32x8.default();
            samplePixel(pixmap, ctx, x, y, &rr, &gg, &bb, &aa);
            const w = wx[i].mul(wy[j]);
            r.* = mad8(w, rr, r.*);
            g.* = mad8(w, gg, g.*);
            b.* = mad8(w, bb, b.*);
            a.* = mad8(w, aa, a.*);
            x = x.add(one);
            i += 1;
        }
        y = y.add(one);
        j += 1;
    }
}

fn bicubicNear(t: F32x8): F32x8 {
    return mad8(
        t,
        mad8(
            t,
            mad8(F32x8.splat(-21.0 / 18.0), t, F32x8.splat(27.0 / 18.0)),
            F32x8.splat(9.0 / 18.0),
        ),
        F32x8.splat(1.0 / 18.0),
    );
}

fn bicubicFar(t: F32x8): F32x8 {
    return t.mul(t).mul(mad8(F32x8.splat(7.0 / 18.0), t, F32x8.splat(-6.0 / 18.0)));
}

fn gradientLookup(
    ctx: *const GradientCtx,
    idx: U32x8,
    t: F32x8,
    r: *F32x8,
    g: *F32x8,
    b: *F32x8,
    a: *F32x8,
) {
    let fr = F32x8.default();
    let fg = F32x8.default();
    let fb = F32x8.default();
    let fa = F32x8.default();
    let br = F32x8.default();
    let bg = F32x8.default();
    let bb = F32x8.default();
    let ba = F32x8.default();

    let k: usize = 0;
    while (k < 8) {
        const ix: usize = @as(usize, idx.data[k]);
        fr.data[k] = ctx.factors[ix].r;
        fg.data[k] = ctx.factors[ix].g;
        fb.data[k] = ctx.factors[ix].b;
        fa.data[k] = ctx.factors[ix].a;
        br.data[k] = ctx.biases[ix].r;
        bg.data[k] = ctx.biases[ix].g;
        bb.data[k] = ctx.biases[ix].b;
        ba.data[k] = ctx.biases[ix].a;
        k += 1;
    }

    r.* = mad8(t, fr, br);
    g.* = mad8(t, fg, bg);
    b.* = mad8(t, fb, bb);
    a.* = mad8(t, fa, ba);
}

fn srgbExpand(x: F32x8): F32x8 {
    const small = x.cmpLe(F32x8.splat(0.04045));
    const linear = x.div(F32x8.splat(12.92));
    const exp = x.add(F32x8.splat(0.055)).div(F32x8.splat(1.055)).powf(2.4);
    return small.blend(linear, exp);
}

fn srgbCompress(x: F32x8): F32x8 {
    const small = x.cmpLe(F32x8.splat(0.0031308));
    const linear = x.mul(F32x8.splat(12.92));
    const exp = x.powf(0.416666666).mul(F32x8.splat(1.055)).sub(F32x8.splat(0.055));
    return small.blend(linear, exp);
}

fn condToMask(cond: U32x8): U32x8 {
    let out = U32x8.default();
    let k: usize = 0;
    while (k < 8) {
        out.data[k] = if (cond.data[k] != 0) 0xFFFFFFFF else 0;
        k += 1;
    }
    return out;
}

fn load8888Array(
    data: *const [8]PremultipliedColorU8,
    r: *F32x8,
    g: *F32x8,
    b: *F32x8,
    a: *F32x8,
) {
    const FACTOR: f32 = 1.0 / 255.0;
    let rr = F32x8.default();
    let gg = F32x8.default();
    let bb = F32x8.default();
    let aa = F32x8.default();
    let k: usize = 0;
    while (k < 8) {
        rr.data[k] = @as(f32, @floatFromInt(data[k].red())) * FACTOR;
        gg.data[k] = @as(f32, @floatFromInt(data[k].green())) * FACTOR;
        bb.data[k] = @as(f32, @floatFromInt(data[k].blue())) * FACTOR;
        aa.data[k] = @as(f32, @floatFromInt(data[k].alpha())) * FACTOR;
        k += 1;
    }
    r.* = rr;
    g.* = gg;
    b.* = bb;
    a.* = aa;
}

fn load8888Dst(
    pixmap: *SubPixmapMut,
    dx: usize,
    dy: usize,
    tail: usize,
    r: *F32x8,
    g: *F32x8,
    b: *F32x8,
    a: *F32x8,
) {
    const FACTOR: f32 = 1.0 / 255.0;
    let rr = F32x8.default();
    let gg = F32x8.default();
    let bb = F32x8.default();
    let aa = F32x8.default();
    let k: usize = 0;
    while (k < tail) {
        const px = pixmap.getPixel(dx + k, dy);
        rr.data[k] = @as(f32, @floatFromInt(px.red())) * FACTOR;
        gg.data[k] = @as(f32, @floatFromInt(px.green())) * FACTOR;
        bb.data[k] = @as(f32, @floatFromInt(px.blue())) * FACTOR;
        aa.data[k] = @as(f32, @floatFromInt(px.alpha())) * FACTOR;
        k += 1;
    }
    r.* = rr;
    g.* = gg;
    b.* = bb;
    a.* = aa;
}

fn store8888Dst(
    pixmap: *SubPixmapMut,
    dx: usize,
    dy: usize,
    tail: usize,
    r: F32x8,
    g: F32x8,
    b: F32x8,
    a: F32x8,
) {
    const ri = unnorm(r);
    const gi = unnorm(g);
    const bi = unnorm(b);
    const ai = unnorm(a);
    let k: usize = 0;
    while (k < tail) {
        pixmap.setPixel(
            dx + k,
            dy,
            PremultipliedColorU8.fromRgbaUnchecked(
                @intCast(ri.data[k]),
                @intCast(gi.data[k]),
                @intCast(bi.data[k]),
                @intCast(ai.data[k]),
            ),
        );
        k += 1;
    }
}

fn unnorm(v: F32x8): I32x8 {
    return v.max(F32x8.default()).min(F32x8.splat(1.0)).mul(F32x8.splat(255.0)).roundInt();
}

fn invF32(v: F32x8): F32x8 {
    return F32x8.splat(1.0).sub(v);
}

fn two8(v: F32x8): F32x8 {
    return v.add(v);
}

fn mad8(f: F32x8, m: F32x8, a: F32x8): F32x8 {
    return f.mul(m).add(a);
}

fn lerpF32(from_val: F32x8, to_val: F32x8, t: F32x8): F32x8 {
    return mad8(to_val.sub(from_val), t, from_val);
}
