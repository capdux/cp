// Ported 1:1 from tiny-skia@0.12.0 `src/scan/hairline_aa.rs`
// Copyright 2011 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect, LineCap, Path, Point, Rect } from "tiny-skia-path";
import { AlphaRuns } from "../alpha_runs.cp";
import { fdot16, fdot6, fdot8 } from "../fixed_point.cp";
import { ScreenIntRect, intRectToScreenIntRect } from "../geom.cp";
import * as line_clipper from "../line_clipper.cp";
import { LENGTH_U32_ONE } from "../math.cp";
import { RasterPipelineBlitter } from "../pipeline/blitter.cp";
import * as hairline from "./hairline.cp";

struct FixedRect {
    left: i32,
    top: i32,
    right: i32,
    bottom: i32,

    pub static fn fromRect(src: Rect): FixedRect {
        return FixedRect {
            left: fdot16.fromF32(src.left()),
            top: fdot16.fromF32(src.top()),
            right: fdot16.fromF32(src.right()),
            bottom: fdot16.fromF32(src.bottom()),
        };
    }
}

fn alphaMul(value: u8, alpha256: i32): u8 {
    const a: i32 = (@as(i32, value) * alpha256) >> 8;
    if (a <= 0) return 0;
    if (a >= 255) return 255;
    return @intCast(a);
}

fn toAlpha(a: i32): u8 {
    if (a <= 0) return 0;
    if (a >= 255) return 255;
    return @intCast(a);
}

pub fn fillRect(rect_in: Rect, clip: ScreenIntRect, blitter: *RasterPipelineBlitter) {
    const rect = rect_in.intersect(clip.toRect()) orelse return;
    const fr = FixedRect.fromRect(rect);
    fillDot8(
        fdot8.fromFdot16(fr.left),
        fdot8.fromFdot16(fr.top),
        fdot8.fromFdot16(fr.right),
        fdot8.fromFdot16(fr.bottom),
        true,
        blitter,
    );
}

fn fillDot8(l: i32, t: i32, r: i32, b: i32, fill_inner: bool, blitter: *RasterPipelineBlitter) {
    if (l >= r || t >= b) return;

    let top = t >> 8;
    if (top == ((b - 1) >> 8)) {
        doScanline(l, top, r, toAlpha(b - t - 1), blitter);
        return;
    }

    if ((t & 0xFF) != 0) {
        doScanline(l, top, r, toAlpha(256 - (t & 0xFF)), blitter);
        top += 1;
    }

    const bottom = b >> 8;
    const height = bottom - top;
    if (height > 0 && top >= 0) {
        const h_u32: u32 = @intCast(height);
        const top_u32: u32 = @intCast(top);
        let left = l >> 8;
        if (left == ((r - 1) >> 8)) {
            if (left >= 0) {
                blitter.blitV(@intCast(left), top_u32, h_u32, toAlpha(r - l - 1));
            }
        } else {
            if ((l & 0xFF) != 0) {
                if (left >= 0) {
                    blitter.blitV(@intCast(left), top_u32, h_u32, toAlpha(256 - (l & 0xFF)));
                }
                left += 1;
            }

            const right = r >> 8;
            const width = right - left;
            if (fill_inner && width > 0 && left >= 0) {
                const rect = ScreenIntRect.fromXywhSafe(@intCast(left), top_u32, @intCast(width), h_u32);
                blitter.blitRect(rect);
            }

            if ((r & 0xFF) != 0 && right >= 0) {
                blitter.blitV(@intCast(right), top_u32, h_u32, toAlpha(r & 0xFF));
            }
        }
    }

    if ((b & 0xFF) != 0) {
        doScanline(l, bottom, r, toAlpha(b & 0xFF), blitter);
    }
}

fn doScanline(l: i32, top_i: i32, r: i32, alpha: u8, blitter: *RasterPipelineBlitter) {
    if (top_i < 0) return;
    const top: u32 = @intCast(top_i);

    if ((l >> 8) == ((r - 1) >> 8)) {
        const left = l >> 8;
        if (left >= 0) {
            blitter.blitV(@intCast(left), top, LENGTH_U32_ONE, alphaMul(alpha, r - l));
        }
        return;
    }

    let left = l >> 8;
    if ((l & 0xFF) != 0) {
        if (left >= 0) {
            blitter.blitV(@intCast(left), top, LENGTH_U32_ONE, alphaMul(alpha, 256 - (l & 0xFF)));
        }
        left += 1;
    }

    const right = r >> 8;
    const width = right - left;
    if (width > 0 && left >= 0) {
        callHlineBlitterDirect(@intCast(left), top, @intCast(width), alpha, blitter);
    }

    if ((r & 0xFF) != 0 && right >= 0) {
        blitter.blitV(@intCast(right), top, LENGTH_U32_ONE, alphaMul(alpha, r & 0xFF));
    }
}

fn callHlineBlitterDirect(x_in: u32, y: u32, count_in: u32, alpha: u8, blitter: *RasterPipelineBlitter) {
    const HLINE_STACK_BUFFER: usize = 100;
    let runs: [101]u16 = [0; 101];
    let aa: [100]u8 = [0; 100];

    let x = x_in;
    let count = count_in;
    while (count > 0) {
        aa[0] = alpha;
        const n: u32 = if (count > HLINE_STACK_BUFFER) HLINE_STACK_BUFFER else count;
        runs[0] = @intCast(n);
        runs[@as(usize, n)] = 0;
        blitter.blitAntiH(x, y, aa[0..100], runs[0..101]);
        x += n;
        count -= n;
    }
}

pub fn strokePath(
    path: *const Path,
    line_cap: LineCap,
    clip: ScreenIntRect,
    blitter: *RasterPipelineBlitter,
) {
    hairline.strokePathImpl(path, line_cap, clip, antiHairLineRgn, blitter);
}

fn antiHairLineRgn(points: []const Point, clip: ScreenIntRect?, blitter: *RasterPipelineBlitter) {
    const max_c: f32 = 32767.0;
    const fixed_bounds = Rect.fromLtrb(-max_c, -max_c, max_c, max_c).?;
    const clip_bounds: Rect? = if (c := clip) c.toRect().outset(1.0, 1.0) else null;

    if (points.len < 2) return;
    let i: usize = 0;
    while (i + 1 < points.len) {
        let pts: [2]Point = [Point.zero(), Point.zero()];
        const seg: [2]Point = [points[i], points[i + 1]];
        if (!line_clipper.intersect(&seg, fixed_bounds, &pts)) {
            i += 1;
            continue;
        }
        if (cb := clip_bounds) {
            const tmp = pts;
            if (!line_clipper.intersect(&tmp, cb, &pts)) {
                i += 1;
                continue;
            }
        }

        const x0 = fdot6.fromF32(pts[0].x);
        const y0 = fdot6.fromF32(pts[0].y);
        const x1 = fdot6.fromF32(pts[1].x);
        const y1 = fdot6.fromF32(pts[1].y);

        if (c := clip) {
            const left = if (x0 < x1) x0 else x1;
            const top = if (y0 < y1) y0 else y1;
            const right = if (x0 > x1) x0 else x1;
            const bottom = if (y0 > y1) y0 else y1;

            const ir = IntRect.fromLtrb(
                fdot6.floor(left) - 1,
                fdot6.floor(top) - 1,
                fdot6.ceil(right) + 1,
                fdot6.ceil(bottom) + 1,
            ) orelse return;

            const clip_ir = c.toIntRect();
            if (clip_ir.intersect(ir) == null) {
                i += 1;
                continue;
            }

            if (!clip_ir.contains(ir)) {
                if (inter := ir.intersect(clip_ir)) {
                    if (subclip := intRectToScreenIntRect(inter)) {
                        doAntiHairline(x0, y0, x1, y1, subclip, blitter);
                    }
                }
                i += 1;
                continue;
            }
        }

        doAntiHairline(x0, y0, x1, y1, null, blitter);
        i += 1;
    }
}

enum BlitterKind {
    HLine,
    Horish,
    VLine,
    Vertish,
}

struct HairTarget {
    blitter: *RasterPipelineBlitter,
    clip: ScreenIntRect?,

    pub fn blitAntiH(*_, x: u32, y: u32, aa_in: []u8, runs_in: []u16) {
        if (clip := _.clip) {
            if (y < clip.top() || y >= clip.bottom() || x >= clip.right()) return;
            let x0 = x;
            let x1 = x + computeAntiWidth(runs_in);
            if (x1 <= clip.left()) return;

            let start_off: usize = 0;
            if (x0 < clip.left()) {
                const dx = clip.left() - x0;
                AlphaRuns.breakAt(aa_in, runs_in, @intCast(dx));
                start_off = @as(usize, dx);
                x0 = clip.left();
            }
            if (x1 > clip.right()) {
                x1 = clip.right();
                AlphaRuns.breakAt(aa_in[start_off..], runs_in[start_off..], @intCast(x1 - x0));
                runs_in[start_off + @as(usize, x1 - x0)] = 0;
            }
            _.blitter.blitAntiH(x0, y, aa_in[start_off..], runs_in[start_off..]);
        } else {
            _.blitter.blitAntiH(x, y, aa_in, runs_in);
        }
    }

    pub fn blitV(*_, x: u32, y: u32, height: u32, alpha: u8) {
        if (clip := _.clip) {
            if (x < clip.left() || x >= clip.right()) return;
            let y0 = y;
            let y1 = y + height;
            if (y0 < clip.top()) y0 = clip.top();
            if (y1 > clip.bottom()) y1 = clip.bottom();
            if (y0 < y1) {
                _.blitter.blitV(x, y0, y1 - y0, alpha);
            }
        } else {
            _.blitter.blitV(x, y, height, alpha);
        }
    }

    pub fn blitAntiH2(*_, x: u32, y: u32, alpha0: u8, alpha1: u8) {
        if (_.clip != null) {
            let aa: [2]u8 = [alpha0, alpha1];
            let runs: [3]u16 = [1, 1, 0];
            _.blitAntiH(x, y, aa[0..2], runs[0..3]);
        } else {
            _.blitter.blitAntiH2(x, y, alpha0, alpha1);
        }
    }

    pub fn blitAntiV2(*_, x: u32, y: u32, alpha0: u8, alpha1: u8) {
        if (_.clip != null) {
            let aa0: [1]u8 = [alpha0];
            let runs0: [2]u16 = [1, 0];
            _.blitAntiH(x, y, aa0[0..1], runs0[0..2]);
            let aa1: [1]u8 = [alpha1];
            let runs1: [2]u16 = [1, 0];
            _.blitAntiH(x, y + 1, aa1[0..1], runs1[0..2]);
        } else {
            _.blitter.blitAntiV2(x, y, alpha0, alpha1);
        }
    }

    pub fn callHline(*_, x_in: u32, y_opt: u32?, count_in: u32, alpha: u8) {
        const y = y_opt orelse return;
        const HLINE_STACK_BUFFER: usize = 100;
        let runs: [101]u16 = [0; 101];
        let aa: [100]u8 = [0; 100];
        let x = x_in;
        let count = count_in;
        while (count > 0) {
            aa[0] = alpha;
            const n: u32 = if (count > HLINE_STACK_BUFFER) HLINE_STACK_BUFFER else count;
            runs[0] = @intCast(n);
            runs[@as(usize, n)] = 0;
            _.blitAntiH(x, y, aa[0..100], runs[0..101]);
            x += n;
            count -= n;
        }
    }
}

fn doAntiHairline(
    x0_in: i32,
    y0_in: i32,
    x1_in: i32,
    y1_in: i32,
    clip_in: ScreenIntRect?,
    blitter: *RasterPipelineBlitter,
) {
    let x0 = x0_in;
    let y0 = y0_in;
    let x1 = x1_in;
    let y1 = y1_in;
    let clip_opt = clip_in;

    if (anyBadInts(x0, y0, x1, y1) != 0) return;

    const dx_raw = x1 -% x0;
    const dy_raw = y1 -% y0;
    const adx: i32 = if (dx_raw < 0) 0 -% dx_raw else dx_raw;
    const ady: i32 = if (dy_raw < 0) 0 -% dy_raw else dy_raw;

    if (adx > fdot6.fromI32(511) || ady > fdot6.fromI32(511)) {
        const hx = (x0 >> 1) +% (x1 >> 1);
        const hy = (y0 >> 1) +% (y1 >> 1);
        doAntiHairline(x0, y0, hx, hy, clip_opt, blitter);
        doAntiHairline(hx, hy, x1, y1, clip_opt, blitter);
        return;
    }

    let scale_start: i32 = 0;
    let scale_stop: i32 = 0;
    let istart: i32 = 0;
    let istop: i32 = 0;
    let fstart: i32 = 0;
    let slope: i32 = 0;
    let kind = BlitterKind.HLine;

    if (adx > ady) {
        if (x0 > x1) {
            const tx = x0; x0 = x1; x1 = tx;
            const ty = y0; y0 = y1; y1 = ty;
        }

        istart = fdot6.floor(x0);
        istop = fdot6.ceil(x1);
        fstart = fdot6.toFdot16(y0);
        if (y0 == y1) {
            slope = 0;
            kind = BlitterKind.HLine;
        } else {
            slope = fdot16.fastDiv(y1 -% y0, x1 -% x0);
            fstart = fstart +% ((slope *% (32 -% (x0 & 63)) +% 32) >> 6);
            kind = BlitterKind.Horish;
        }

        if (istop - istart == 1) {
            scale_start = x1 -% x0;
            scale_stop = 0;
        } else {
            scale_start = 64 -% (x0 & 63);
            scale_stop = x1 & 63;
        }

        if (c := clip_opt) {
            const clip = c.toIntRect();
            if (istart >= clip.right() || istop <= clip.left()) return;
            if (istart < clip.left()) {
                fstart = fstart +% slope *% (clip.left() - istart);
                istart = clip.left();
                scale_start = 64;
                if (istop - istart == 1) {
                    scale_start = contribution64(x1);
                    scale_stop = 0;
                }
            }
            if (istop > clip.right()) {
                istop = clip.right();
                scale_stop = 0;
            }
            if (istart >= istop) return;

            let top: i32 = 0;
            let bottom: i32 = 0;
            if (slope >= 0) {
                top = fdot16.floorToI32(fstart -% fdot16.HALF);
                bottom = fdot16.ceilToI32(fstart +% (istop - istart - 1) *% slope +% fdot16.HALF);
            } else {
                bottom = fdot16.ceilToI32(fstart +% fdot16.HALF);
                top = fdot16.floorToI32(fstart +% (istop - istart - 1) *% slope -% fdot16.HALF);
            }
            top -= 1;
            bottom += 1;
            if (top >= clip.bottom() || bottom <= clip.top()) return;
            if (clip.top() <= top && clip.bottom() >= bottom) {
                clip_opt = null;
            }
        }
    } else {
        if (y0 > y1) {
            const tx = x0; x0 = x1; x1 = tx;
            const ty = y0; y0 = y1; y1 = ty;
        }

        istart = fdot6.floor(y0);
        istop = fdot6.ceil(y1);
        fstart = fdot6.toFdot16(x0);
        if (x0 == x1) {
            if (y0 == y1) return;
            slope = 0;
            kind = BlitterKind.VLine;
        } else {
            slope = fdot16.fastDiv(x1 -% x0, y1 -% y0);
            fstart = fstart +% ((slope *% (32 -% (y0 & 63)) +% 32) >> 6);
            kind = BlitterKind.Vertish;
        }

        if (istop - istart == 1) {
            scale_start = y1 -% y0;
            scale_stop = 0;
        } else {
            scale_start = 64 -% (y0 & 63);
            scale_stop = y1 & 63;
        }

        if (c := clip_opt) {
            const clip = c.toIntRect();
            if (istart >= clip.bottom() || istop <= clip.top()) return;
            if (istart < clip.top()) {
                fstart = fstart +% slope *% (clip.top() - istart);
                istart = clip.top();
                scale_start = 64;
                if (istop - istart == 1) {
                    scale_start = contribution64(y1);
                    scale_stop = 0;
                }
            }
            if (istop > clip.bottom()) {
                istop = clip.bottom();
                scale_stop = 0;
            }
            if (istart >= istop) return;

            let left: i32 = 0;
            let right: i32 = 0;
            if (slope >= 0) {
                left = fdot16.floorToI32(fstart -% fdot16.HALF);
                right = fdot16.ceilToI32(fstart +% (istop - istart - 1) *% slope +% fdot16.HALF);
            } else {
                right = fdot16.ceilToI32(fstart +% fdot16.HALF);
                left = fdot16.floorToI32(fstart +% (istop - istart - 1) *% slope -% fdot16.HALF);
            }
            left -= 1;
            right += 1;
            if (left >= clip.right() || right <= clip.left()) return;
            if (clip.left() <= left && clip.right() >= right) {
                clip_opt = null;
            }
        }
    }

    if (istart < 0 || istop <= istart) return;

    let target = HairTarget { blitter: blitter, clip: clip_opt };
    let u_start: u32 = @intCast(istart);
    const u_stop: u32 = @intCast(istop);

    fstart = drawCap(kind, &target, u_start, fstart, slope, scale_start);
    u_start += 1;
    const stop_adj: u32 = if (scale_stop > 0) 1 else 0;
    if (u_stop > u_start + stop_adj) {
        const full_spans = u_stop - u_start - stop_adj;
        fstart = drawLine(kind, &target, u_start, u_start + full_spans, fstart, slope);
    }
    if (scale_stop > 0) {
        * = drawCap(kind, &target, u_stop - 1, fstart, slope, scale_stop);
    }
}

fn drawCap(kind: BlitterKind, target: *HairTarget, pos: u32, f_in: i32, slope: i32, mod64: i32): i32 {
    let f = f_in +% (fdot16.ONE / 2);
    if (f < 0) f = 0;
    const coord: u32 = @intCast(f >> 16);
    const a: u8 = @intCast((f >> 8) & 0xFF);

    switch (kind) {
        .HLine => {
            const ma0 = fdot6.smallScale(a, mod64);
            if (ma0 != 0) target.callHline(pos, coord, LENGTH_U32_ONE, ma0);
            const ma1 = fdot6.smallScale(255 - a, mod64);
            if (ma1 != 0 && coord > 0) target.callHline(pos, coord - 1, LENGTH_U32_ONE, ma1);
            return f -% (fdot16.ONE / 2);
        },
        .Horish => {
            const a0 = fdot6.smallScale(255 - a, mod64);
            const a1 = fdot6.smallScale(a, mod64);
            const y_top: u32 = if (coord > 1) coord - 1 else 0;
            target.blitAntiV2(pos, y_top, a0, a1);
            return f +% slope -% (fdot16.ONE / 2);
        },
        .VLine => {
            const ma0 = fdot6.smallScale(a, mod64);
            if (ma0 != 0) target.blitV(coord, pos, LENGTH_U32_ONE, ma0);
            const ma1 = fdot6.smallScale(255 - a, mod64);
            if (ma1 != 0) {
                const x_left: u32 = if (coord > 1) coord - 1 else 0;
                target.blitV(x_left, pos, LENGTH_U32_ONE, ma1);
            }
            return f -% (fdot16.ONE / 2);
        },
        .Vertish => {
            const x_left: u32 = if (coord > 1) coord - 1 else 0;
            target.blitAntiH2(x_left, pos, fdot6.smallScale(255 - a, mod64), fdot6.smallScale(a, mod64));
            return f +% slope -% (fdot16.ONE / 2);
        },
    }
}

fn drawLine(kind: BlitterKind, target: *HairTarget, start_pos: u32, stop_pos: u32, f_in: i32, slope: i32): i32 {
    if (stop_pos <= start_pos) return f_in;
    const count = stop_pos - start_pos;
    let f = f_in +% (fdot16.ONE / 2);

    switch (kind) {
        .HLine => {
            if (f < 0) f = 0;
            const y: u32 = @intCast(f >> 16);
            const a: u8 = @intCast((f >> 8) & 0xFF);
            if (a != 0) target.callHline(start_pos, y, count, a);
            const a2: u8 = 255 - a;
            if (a2 != 0 && y > 0) target.callHline(start_pos, y - 1, count, a2);
            return f -% (fdot16.ONE / 2);
        },
        .Horish => {
            let x = start_pos;
            while (x < stop_pos) {
                if (f < 0) f = 0;
                const lower_y: u32 = @intCast(f >> 16);
                const a: u8 = @intCast((f >> 8) & 0xFF);
                const y_top: u32 = if (lower_y > 1) lower_y - 1 else 0;
                target.blitAntiV2(x, y_top, 255 - a, a);
                f = f +% slope;
                x += 1;
            }
            return f -% (fdot16.ONE / 2);
        },
        .VLine => {
            if (f < 0) f = 0;
            const x: u32 = @intCast(f >> 16);
            const a: u8 = @intCast((f >> 8) & 0xFF);
            if (a != 0) target.blitV(x, start_pos, count, a);
            const a2: u8 = 255 - a;
            if (a2 != 0) {
                const x_left: u32 = if (x > 1) x - 1 else 0;
                target.blitV(x_left, start_pos, count, a2);
            }
            return f -% (fdot16.ONE / 2);
        },
        .Vertish => {
            let y = start_pos;
            while (y < stop_pos) {
                if (f < 0) f = 0;
                const x: u32 = @intCast(f >> 16);
                const a: u8 = @intCast((f >> 8) & 0xFF);
                const x_left: u32 = if (x > 1) x - 1 else 0;
                target.blitAntiH2(x_left, y, 255 - a, a);
                f = f +% slope;
                y += 1;
            }
            return f -% (fdot16.ONE / 2);
        },
    }
}

fn badInt(x: i32): i32 {
    return x & (0 -% x);
}

fn anyBadInts(a: i32, b: i32, c: i32, d: i32): i32 {
    return (badInt(a) | badInt(b) | badInt(c) | badInt(d)) >> 31;
}

fn contribution64(ordinate: i32): i32 {
    return ((ordinate -% 1) & 63) + 1;
}

fn computeAntiWidth(runs: []const u16): u32 {
    let i: usize = 0;
    let width: u32 = 0;
    while (i < runs.len) {
        const count = runs[i];
        if (count == 0) break;
        width += @as(u32, count);
        i += @as(usize, count);
    }
    return width;
}
