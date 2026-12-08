// Ported 1:1 from tiny-skia@0.12.0 `src/pipeline/lowp.rs`
// Copyright 2018 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { PremultipliedColorU8 } from "../color.cp";
import { ScreenIntRect } from "../geom.cp";
import { SubPixmapMut } from "../pixmap.cp";
import { F32x8 } from "../wide/f32x8_t.cp";
import { F32x16 } from "../wide/f32x16_t.cp";
import { U16x16 } from "../wide/u16x16_t.cp";
import { AAMaskCtx, Context, GradientCtx, MaskCtx } from "./ctx.cp";
import { Stage } from "./stage.cp";

pub const STAGE_WIDTH: usize = 16;

/// Returns true if `stage` is supported by the low-precision (u16x16) pipeline.
pub fn isStageSupported(stage: Stage): bool {
    return switch (stage) {
        .MoveSourceToDestination,
        .MoveDestinationToSource,
        .Premultiply,
        .UniformColor,
        .SeedShader,
        .LoadDestination,
        .Store,
        .LoadDestinationU8,
        .StoreU8,
        .LoadMaskU8,
        .MaskU8,
        .ScaleU8,
        .LerpU8,
        .Scale1Float,
        .Lerp1Float,
        .DestinationAtop,
        .DestinationIn,
        .DestinationOut,
        .DestinationOver,
        .SourceAtop,
        .SourceIn,
        .SourceOut,
        .SourceOver,
        .Clear,
        .Modulate,
        .Multiply,
        .Plus,
        .Screen,
        .Xor,
        .Darken,
        .Difference,
        .Exclusion,
        .HardLight,
        .Lighten,
        .Overlay,
        .SourceOverRgba,
        .Transform,
        .PadX1,
        .ReflectX1,
        .RepeatX1,
        .Gradient,
        .EvenlySpaced2StopGradient,
        .XYToRadius => true,
        else => false,
    };
}

struct LowpState {
    pixmap: *SubPixmapMut,
    mask_ctx: MaskCtx,
    aa_mask_ctx: AAMaskCtx,
    ctx: *Context,
    r: U16x16,
    g: U16x16,
    b: U16x16,
    a: U16x16,
    dr: U16x16,
    dg: U16x16,
    db: U16x16,
    da: U16x16,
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
    pixmap: *SubPixmapMut,
) {
    let p = LowpState {
        pixmap: pixmap,
        mask_ctx: mask_ctx,
        aa_mask_ctx: aa_mask_ctx,
        ctx: ctx,
        r: U16x16.default(),
        g: U16x16.default(),
        b: U16x16.default(),
        a: U16x16.default(),
        dr: U16x16.default(),
        dg: U16x16.default(),
        db: U16x16.default(),
        da: U16x16.default(),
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

fn runStages(p: *LowpState, stages: []const Stage) {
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
            .Premultiply => {
                p.r = div255(p.r.mul(p.a));
                p.g = div255(p.g.mul(p.a));
                p.b = div255(p.b.mul(p.a));
            },
            .UniformColor => {
                const uc = p.ctx.uniform_color;
                p.r = U16x16.splat(uc.rgba[0]);
                p.g = U16x16.splat(uc.rgba[1]);
                p.b = U16x16.splat(uc.rgba[2]);
                p.a = U16x16.splat(uc.rgba[3]);
            },
            .SeedShader => {
                const iota = F32x16.new(
                    F32x8.new([0.5, 1.5, 2.5, 3.5, 4.5, 5.5, 6.5, 7.5]),
                    F32x8.new([8.5, 9.5, 10.5, 11.5, 12.5, 13.5, 14.5, 15.5]),
                );
                const x = F32x16.splat(@floatFromInt(p.dx)).add(iota);
                const y = F32x16.splat(@as(f32, @floatFromInt(p.dy)) + 0.5);
                splitF32x16(x, &p.r, &p.g);
                splitF32x16(y, &p.b, &p.a);
            },
            .LoadDestination => {
                load8888(p.pixmap, p.dx, p.dy, p.tail, &p.dr, &p.dg, &p.db, &p.da);
            },
            .Store => {
                store8888(p.pixmap, p.dx, p.dy, p.tail, p.r, p.g, p.b, p.a);
            },
            .LoadDestinationU8 => {
                load8(p.pixmap, p.dx, p.dy, p.tail, &p.da);
            },
            .StoreU8 => {
                store8(p.pixmap, p.dx, p.dy, p.tail, p.a);
            },
            .LoadMaskU8 => {
                const off = p.mask_ctx.offset(p.dx, p.dy);
                let c = U16x16.default();
                let k: usize = 0;
                while (k < p.tail) {
                    if (off + k < p.mask_ctx.data.len) {
                        c.data[k] = @as(u16, p.mask_ctx.data[off + k]);
                    }
                    k += 1;
                }
                p.r = U16x16.splat(0);
                p.g = U16x16.splat(0);
                p.b = U16x16.splat(0);
                p.a = c;
            },
            .MaskU8 => {
                const off = p.mask_ctx.offset(p.dx, p.dy);
                let c = U16x16.default();
                let any_nz = false;
                let k: usize = 0;
                while (k < p.tail) {
                    if (off + k < p.mask_ctx.data.len) {
                        const v: u16 = @as(u16, p.mask_ctx.data[off + k]);
                        c.data[k] = v;
                        if (v != 0) any_nz = true;
                    }
                    k += 1;
                }
                if (!any_nz) return;
                p.r = div255(p.r.mul(c));
                p.g = div255(p.g.mul(c));
                p.b = div255(p.b.mul(c));
                p.a = div255(p.a.mul(c));
            },
            .ScaleU8 => {
                const d = p.aa_mask_ctx.copyAtXy(p.dx, p.dy, p.tail);
                const c = U16x16.new([
                    @as(u16, d[0]), @as(u16, d[1]), 0, 0, 0, 0, 0, 0,
                    0, 0, 0, 0, 0, 0, 0, 0,
                ]);
                p.r = div255(p.r.mul(c));
                p.g = div255(p.g.mul(c));
                p.b = div255(p.b.mul(c));
                p.a = div255(p.a.mul(c));
            },
            .LerpU8 => {
                const d = p.aa_mask_ctx.copyAtXy(p.dx, p.dy, p.tail);
                const c = U16x16.new([
                    @as(u16, d[0]), @as(u16, d[1]), 0, 0, 0, 0, 0, 0,
                    0, 0, 0, 0, 0, 0, 0, 0,
                ]);
                p.r = lerpU16(p.dr, p.r, c);
                p.g = lerpU16(p.dg, p.g, c);
                p.b = lerpU16(p.db, p.b, c);
                p.a = lerpU16(p.da, p.a, c);
            },
            .Scale1Float => {
                const c = fromFloat(p.ctx.current_coverage);
                p.r = div255(p.r.mul(c));
                p.g = div255(p.g.mul(c));
                p.b = div255(p.b.mul(c));
                p.a = div255(p.a.mul(c));
            },
            .Lerp1Float => {
                const c = fromFloat(p.ctx.current_coverage);
                p.r = lerpU16(p.dr, p.r, c);
                p.g = lerpU16(p.dg, p.g, c);
                p.b = lerpU16(p.db, p.b, c);
                p.a = lerpU16(p.da, p.a, c);
            },
            .Clear => {
                p.r = U16x16.splat(0);
                p.g = U16x16.splat(0);
                p.b = U16x16.splat(0);
                p.a = U16x16.splat(0);
            },
            .SourceAtop => {
                const inv_sa = invU16(p.a);
                p.r = div255(p.r.mul(p.da).add(p.dr.mul(inv_sa)));
                p.g = div255(p.g.mul(p.da).add(p.dg.mul(inv_sa)));
                p.b = div255(p.b.mul(p.da).add(p.db.mul(inv_sa)));
                p.a = div255(p.a.mul(p.da).add(p.da.mul(inv_sa)));
            },
            .DestinationAtop => {
                const inv_da = invU16(p.da);
                p.r = div255(p.dr.mul(p.a).add(p.r.mul(inv_da)));
                p.g = div255(p.dg.mul(p.a).add(p.g.mul(inv_da)));
                p.b = div255(p.db.mul(p.a).add(p.b.mul(inv_da)));
                p.a = div255(p.da.mul(p.a).add(p.a.mul(inv_da)));
            },
            .SourceIn => {
                p.r = div255(p.r.mul(p.da));
                p.g = div255(p.g.mul(p.da));
                p.b = div255(p.b.mul(p.da));
                p.a = div255(p.a.mul(p.da));
            },
            .DestinationIn => {
                p.r = div255(p.dr.mul(p.a));
                p.g = div255(p.dg.mul(p.a));
                p.b = div255(p.db.mul(p.a));
                p.a = div255(p.da.mul(p.a));
            },
            .SourceOut => {
                const inv_da = invU16(p.da);
                p.r = div255(p.r.mul(inv_da));
                p.g = div255(p.g.mul(inv_da));
                p.b = div255(p.b.mul(inv_da));
                p.a = div255(p.a.mul(inv_da));
            },
            .DestinationOut => {
                const inv_sa = invU16(p.a);
                p.r = div255(p.dr.mul(inv_sa));
                p.g = div255(p.dg.mul(inv_sa));
                p.b = div255(p.db.mul(inv_sa));
                p.a = div255(p.da.mul(inv_sa));
            },
            .SourceOver => {
                const inv_sa = invU16(p.a);
                p.r = p.r.add(div255(p.dr.mul(inv_sa)));
                p.g = p.g.add(div255(p.dg.mul(inv_sa)));
                p.b = p.b.add(div255(p.db.mul(inv_sa)));
                p.a = p.a.add(div255(p.da.mul(inv_sa)));
            },
            .DestinationOver => {
                const inv_da = invU16(p.da);
                p.r = p.dr.add(div255(p.r.mul(inv_da)));
                p.g = p.dg.add(div255(p.g.mul(inv_da)));
                p.b = p.db.add(div255(p.b.mul(inv_da)));
                p.a = p.da.add(div255(p.a.mul(inv_da)));
            },
            .Modulate => {
                p.r = div255(p.r.mul(p.dr));
                p.g = div255(p.g.mul(p.dg));
                p.b = div255(p.b.mul(p.db));
                p.a = div255(p.a.mul(p.da));
            },
            .Multiply => {
                const inv_sa = invU16(p.a);
                const inv_da = invU16(p.da);
                p.r = div255(p.r.mul(inv_da).add(p.dr.mul(inv_sa)).add(p.r.mul(p.dr)));
                p.g = div255(p.g.mul(inv_da).add(p.dg.mul(inv_sa)).add(p.g.mul(p.dg)));
                p.b = div255(p.b.mul(inv_da).add(p.db.mul(inv_sa)).add(p.b.mul(p.db)));
                p.a = div255(p.a.mul(inv_da).add(p.da.mul(inv_sa)).add(p.a.mul(p.da)));
            },
            .Screen => {
                p.r = p.r.add(p.dr).sub(div255(p.r.mul(p.dr)));
                p.g = p.g.add(p.dg).sub(div255(p.g.mul(p.dg)));
                p.b = p.b.add(p.db).sub(div255(p.b.mul(p.db)));
                p.a = p.a.add(p.da).sub(div255(p.a.mul(p.da)));
            },
            .Xor => {
                const inv_sa = invU16(p.a);
                const inv_da = invU16(p.da);
                p.r = div255(p.r.mul(inv_da).add(p.dr.mul(inv_sa)));
                p.g = div255(p.g.mul(inv_da).add(p.dg.mul(inv_sa)));
                p.b = div255(p.b.mul(inv_da).add(p.db.mul(inv_sa)));
                p.a = div255(p.a.mul(inv_da).add(p.da.mul(inv_sa)));
            },
            .Plus => {
                const c255 = U16x16.splat(255);
                p.r = p.r.add(p.dr).min(c255);
                p.g = p.g.add(p.dg).min(c255);
                p.b = p.b.add(p.db).min(c255);
                p.a = p.a.add(p.da).min(c255);
            },
            .Darken => {
                p.r = p.r.add(p.dr).sub(div255(p.r.mul(p.da).max(p.dr.mul(p.a))));
                p.g = p.g.add(p.dg).sub(div255(p.g.mul(p.da).max(p.dg.mul(p.a))));
                p.b = p.b.add(p.db).sub(div255(p.b.mul(p.da).max(p.db.mul(p.a))));
                p.a = p.a.add(div255(p.da.mul(invU16(p.a))));
            },
            .Lighten => {
                p.r = p.r.add(p.dr).sub(div255(p.r.mul(p.da).min(p.dr.mul(p.a))));
                p.g = p.g.add(p.dg).sub(div255(p.g.mul(p.da).min(p.dg.mul(p.a))));
                p.b = p.b.add(p.db).sub(div255(p.b.mul(p.da).min(p.db.mul(p.a))));
                p.a = p.a.add(div255(p.da.mul(invU16(p.a))));
            },
            .Exclusion => {
                const two = U16x16.splat(2);
                p.r = p.r.add(p.dr).sub(two.mul(div255(p.r.mul(p.dr))));
                p.g = p.g.add(p.dg).sub(two.mul(div255(p.g.mul(p.dg))));
                p.b = p.b.add(p.db).sub(two.mul(div255(p.b.mul(p.db))));
                p.a = p.a.add(div255(p.da.mul(invU16(p.a))));
            },
            .Difference => {
                const two = U16x16.splat(2);
                p.r = p.r.add(p.dr).sub(two.mul(div255(p.r.mul(p.da).min(p.dr.mul(p.a)))));
                p.g = p.g.add(p.dg).sub(two.mul(div255(p.g.mul(p.da).min(p.dg.mul(p.a)))));
                p.b = p.b.add(p.db).sub(two.mul(div255(p.b.mul(p.da).min(p.db.mul(p.a)))));
                p.a = p.a.add(div255(p.da.mul(invU16(p.a))));
            },
            .HardLight => {
                p.r = hardLightChannel(p.r, p.dr, p.a, p.da);
                p.g = hardLightChannel(p.g, p.dg, p.a, p.da);
                p.b = hardLightChannel(p.b, p.db, p.a, p.da);
                p.a = p.a.add(div255(p.da.mul(invU16(p.a))));
            },
            .Overlay => {
                p.r = overlayChannel(p.r, p.dr, p.a, p.da);
                p.g = overlayChannel(p.g, p.dg, p.a, p.da);
                p.b = overlayChannel(p.b, p.db, p.a, p.da);
                p.a = p.a.add(div255(p.da.mul(invU16(p.a))));
            },
            .SourceOverRgba => {
                load8888(p.pixmap, p.dx, p.dy, p.tail, &p.dr, &p.dg, &p.db, &p.da);
                const inv_sa = invU16(p.a);
                p.r = p.r.add(div255(p.dr.mul(inv_sa)));
                p.g = p.g.add(div255(p.dg.mul(inv_sa)));
                p.b = p.b.add(div255(p.db.mul(inv_sa)));
                p.a = p.a.add(div255(p.da.mul(inv_sa)));
                store8888(p.pixmap, p.dx, p.dy, p.tail, p.r, p.g, p.b, p.a);
            },
            .Transform => {
                const ts = p.ctx.transform;
                const x = joinF32x16(p.r, p.g);
                const y = joinF32x16(p.b, p.a);
                const nx = mad16(x, F32x16.splat(ts.sx), mad16(y, F32x16.splat(ts.kx), F32x16.splat(ts.tx)));
                const ny = mad16(x, F32x16.splat(ts.ky), mad16(y, F32x16.splat(ts.sy), F32x16.splat(ts.ty)));
                splitF32x16(nx, &p.r, &p.g);
                splitF32x16(ny, &p.b, &p.a);
            },
            .PadX1 => {
                const x = joinF32x16(p.r, p.g).normalize();
                splitF32x16(x, &p.r, &p.g);
            },
            .ReflectX1 => {
                const x = joinF32x16(p.r, p.g);
                const xm1 = x.sub(F32x16.splat(1.0));
                const half_floor = xm1.mul(F32x16.splat(0.5)).floor();
                const doubled = half_floor.add(half_floor);
                const res = xm1.sub(doubled).sub(F32x16.splat(1.0)).abs().normalize();
                splitF32x16(res, &p.r, &p.g);
            },
            .RepeatX1 => {
                const x = joinF32x16(p.r, p.g);
                const res = x.sub(x.floor()).normalize();
                splitF32x16(res, &p.r, &p.g);
            },
            .Gradient => {
                const gctx = &p.ctx.gradient;
                const t = joinF32x16(p.r, p.g);
                let idx = U16x16.splat(0);
                let s: usize = 1;
                while (s < gctx.len) {
                    const tt = gctx.t_values[s].get();
                    let k: usize = 0;
                    while (k < 8) {
                        if (t.lo.data[k] >= tt) idx.data[k] += 1;
                        if (t.hi.data[k] >= tt) idx.data[k + 8] += 1;
                        k += 1;
                    }
                    s += 1;
                }
                gradientLookup(gctx, idx, t, &p.r, &p.g, &p.b, &p.a);
            },
            .EvenlySpaced2StopGradient => {
                const gctx = p.ctx.evenly_spaced_2_stop_gradient;
                const t = joinF32x16(p.r, p.g);
                roundF32ToU16(
                    mad16(t, F32x16.splat(gctx.factor.r), F32x16.splat(gctx.bias.r)),
                    mad16(t, F32x16.splat(gctx.factor.g), F32x16.splat(gctx.bias.g)),
                    mad16(t, F32x16.splat(gctx.factor.b), F32x16.splat(gctx.bias.b)),
                    mad16(t, F32x16.splat(gctx.factor.a), F32x16.splat(gctx.bias.a)),
                    &p.r,
                    &p.g,
                    &p.b,
                    &p.a,
                );
            },
            .XYToRadius => {
                const x = joinF32x16(p.r, p.g);
                const y = joinF32x16(p.b, p.a);
                const rad = x.mul(x).add(y.mul(y)).sqrt();
                splitF32x16(rad, &p.r, &p.g);
                splitF32x16(y, &p.b, &p.a);
            },
            else => {},
        }
        i += 1;
    }
}

fn hardLightChannel(s: U16x16, d: U16x16, sa: U16x16, da: U16x16): U16x16 {
    const two = U16x16.splat(2);
    const mask = s.add(s).cmpLe(sa);
    const branch_t = two.mul(s).mul(d);
    const branch_f = sa.mul(da).sub(two.mul(sa.sub(s)).mul(da.sub(d)));
    return div255(s.mul(invU16(da)).add(d.mul(invU16(sa))).add(mask.blend(branch_t, branch_f)));
}

fn overlayChannel(s: U16x16, d: U16x16, sa: U16x16, da: U16x16): U16x16 {
    const two = U16x16.splat(2);
    const mask = d.add(d).cmpLe(da);
    const branch_t = two.mul(s).mul(d);
    const branch_f = sa.mul(da).sub(two.mul(sa.sub(s)).mul(da.sub(d)));
    return div255(s.mul(invU16(da)).add(d.mul(invU16(sa))).add(mask.blend(branch_t, branch_f)));
}

fn gradientLookup(
    ctx: *const GradientCtx,
    idx: U16x16,
    t: F32x16,
    r: *U16x16,
    g: *U16x16,
    b: *U16x16,
    a: *U16x16,
) {
    let fr = F32x16.default();
    let fg = F32x16.default();
    let fb = F32x16.default();
    let fa = F32x16.default();
    let br = F32x16.default();
    let bg = F32x16.default();
    let bb = F32x16.default();
    let ba = F32x16.default();

    let k: usize = 0;
    while (k < 8) {
        const idx0: usize = @as(usize, idx.data[k]);
        fr.lo.data[k] = ctx.factors[idx0].r;
        fg.lo.data[k] = ctx.factors[idx0].g;
        fb.lo.data[k] = ctx.factors[idx0].b;
        fa.lo.data[k] = ctx.factors[idx0].a;
        br.lo.data[k] = ctx.biases[idx0].r;
        bg.lo.data[k] = ctx.biases[idx0].g;
        bb.lo.data[k] = ctx.biases[idx0].b;
        ba.lo.data[k] = ctx.biases[idx0].a;

        const idx1: usize = @as(usize, idx.data[k + 8]);
        fr.hi.data[k] = ctx.factors[idx1].r;
        fg.hi.data[k] = ctx.factors[idx1].g;
        fb.hi.data[k] = ctx.factors[idx1].b;
        fa.hi.data[k] = ctx.factors[idx1].a;
        br.hi.data[k] = ctx.biases[idx1].r;
        bg.hi.data[k] = ctx.biases[idx1].g;
        bb.hi.data[k] = ctx.biases[idx1].b;
        ba.hi.data[k] = ctx.biases[idx1].a;
        k += 1;
    }

    roundF32ToU16(
        mad16(t, fr, br),
        mad16(t, fg, bg),
        mad16(t, fb, bb),
        mad16(t, fa, ba),
        r,
        g,
        b,
        a,
    );
}

fn roundF32ToU16(
    rf: F32x16,
    gf: F32x16,
    bf: F32x16,
    af: F32x16,
    r: *U16x16,
    g: *U16x16,
    b: *U16x16,
    a: *U16x16,
) {
    const c255 = F32x16.splat(255.0);
    const half = F32x16.splat(0.5);
    rf.normalize().mul(c255).add(half).saveToU16x16(r);
    gf.normalize().mul(c255).add(half).saveToU16x16(g);
    bf.normalize().mul(c255).add(half).saveToU16x16(b);
    af.mul(c255).add(half).saveToU16x16(a);
}

fn load8888(
    pixmap: *SubPixmapMut,
    dx: usize,
    dy: usize,
    tail: usize,
    r: *U16x16,
    g: *U16x16,
    b: *U16x16,
    a: *U16x16,
) {
    let rr = U16x16.default();
    let gg = U16x16.default();
    let bb = U16x16.default();
    let aa = U16x16.default();
    let k: usize = 0;
    while (k < tail) {
        const px = pixmap.getPixel(dx + k, dy);
        rr.data[k] = @as(u16, px.red());
        gg.data[k] = @as(u16, px.green());
        bb.data[k] = @as(u16, px.blue());
        aa.data[k] = @as(u16, px.alpha());
        k += 1;
    }
    r.* = rr;
    g.* = gg;
    b.* = bb;
    a.* = aa;
}

fn store8888(
    pixmap: *SubPixmapMut,
    dx: usize,
    dy: usize,
    tail: usize,
    r: U16x16,
    g: U16x16,
    b: U16x16,
    a: U16x16,
) {
    let k: usize = 0;
    while (k < tail) {
        pixmap.setPixel(
            dx + k,
            dy,
            PremultipliedColorU8.fromRgbaUnchecked(
                @truncate(r.data[k]),
                @truncate(g.data[k]),
                @truncate(b.data[k]),
                @truncate(a.data[k]),
            ),
        );
        k += 1;
    }
}

fn load8(pixmap: *SubPixmapMut, dx: usize, dy: usize, tail: usize, a: *U16x16) {
    let aa = U16x16.default();
    let k: usize = 0;
    while (k < tail) {
        aa.data[k] = @as(u16, pixmap.getMask(dx + k, dy));
        k += 1;
    }
    a.* = aa;
}

fn store8(pixmap: *SubPixmapMut, dx: usize, dy: usize, tail: usize, a: U16x16) {
    let k: usize = 0;
    while (k < tail) {
        pixmap.setMask(dx + k, dy, @truncate(a.data[k]));
        k += 1;
    }
}

fn div255(v: U16x16): U16x16 {
    return v.add(U16x16.splat(255)).shr(8);
}

fn invU16(v: U16x16): U16x16 {
    return U16x16.splat(255).sub(v);
}

fn fromFloat(f: f32): U16x16 {
    const v: u16 = @intFromFloat(f * 255.0 + 0.5);
    return U16x16.splat(v);
}

fn lerpU16(from_val: U16x16, to_val: U16x16, t: U16x16): U16x16 {
    return div255(from_val.mul(invU16(t)).add(to_val.mul(t)));
}

/// Packs an F32x16 (16 floats = 64 bytes) into two U16x16 (32 bytes each).
fn splitF32x16(v: F32x16, lo: *U16x16, hi: *U16x16) {
    let i: usize = 0;
    while (i < 8) {
        const b0: u32 = @bitCast(v.lo.data[i]);
        lo.data[i * 2] = @truncate(b0 & 0xFFFF);
        lo.data[i * 2 + 1] = @truncate(b0 >> 16);

        const b1: u32 = @bitCast(v.hi.data[i]);
        hi.data[i * 2] = @truncate(b1 & 0xFFFF);
        hi.data[i * 2 + 1] = @truncate(b1 >> 16);
        i += 1;
    }
}

/// Unpacks two U16x16 into an F32x16.
fn joinF32x16(lo: U16x16, hi: U16x16): F32x16 {
    let out = F32x16.default();
    let i: usize = 0;
    while (i < 8) {
        const b0: u32 = @as(u32, lo.data[i * 2]) | (@as(u32, lo.data[i * 2 + 1]) << 16);
        out.lo.data[i] = @bitCast(b0);

        const b1: u32 = @as(u32, hi.data[i * 2]) | (@as(u32, hi.data[i * 2 + 1]) << 16);
        out.hi.data[i] = @bitCast(b1);
        i += 1;
    }
    return out;
}

fn mad16(f: F32x16, m: F32x16, a: F32x16): F32x16 {
    return f.mul(m).add(a);
}
