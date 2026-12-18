// High-level 2D Canvas & Path shape helpers built on top of tiny-skia core rasterizer.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import {
    FLOAT_PI,
    Path,
    PathBuilder,
    Point,
    Rect,
    Stroke,
    Transform,
} from "tiny-skia-path";
import { Color, PremultipliedColorU8 } from "./color.cp";
import { Mask } from "./mask.cp";
import { FillRule, Paint } from "./paint.cp";
import * as painter from "./painter.cp";
import { Pixmap, PixmapMut, PixmapRef } from "./pixmap.cp";
import { PixmapPaint } from "./shaders/mod.cp";

const MAX_TRANSFORM_STACK: usize = 32;
const KAPPA: f32 = 0.5522847498;

/// Builds a rounded-rectangle `Path` with corner radii `(rx, ry)`.
pub fn buildRoundedRectPath(
    allocator: std.mem.Allocator,
    rect: Rect,
    rx_in: f32,
    ry_in: f32,
): Path? {
    const half_w = rect.width() * 0.5;
    const half_h = rect.height() * 0.5;
    let rx = if (rx_in < 0.0) 0.0 else if (rx_in > half_w) half_w else rx_in;
    let ry = if (ry_in < 0.0) 0.0 else if (ry_in > half_h) half_h else ry_in;

    if (rx == 0.0 || ry == 0.0) {
        return PathBuilder.fromRect(allocator, rect);
    }

    const l = rect.left();
    const t = rect.top();
    const r = rect.right();
    const b = rect.bottom();
    const kx = rx * KAPPA;
    const ky = ry * KAPPA;

    let pb = PathBuilder.init(allocator);
    defer pb.deinit();

    pb.moveTo(l + rx, t);
    pb.lineTo(r - rx, t);
    pb.cubicTo(r - rx + kx, t, r, t + ry - ky, r, t + ry);
    pb.lineTo(r, b - ry);
    pb.cubicTo(r, b - ry + ky, r - rx + kx, b, r - rx, b);
    pb.lineTo(l + rx, b);
    pb.cubicTo(l + rx - kx, b, l, b - ry + ky, l, b - ry);
    pb.lineTo(l, t + ry);
    pb.cubicTo(l, t + ry - ky, l + rx - kx, t, l + rx, t);
    pb.close();

    return pb.finish();
}

/// Builds an ellipse `Path` centered at `(cx, cy)` with radii `(rx, ry)`.
pub fn buildEllipsePath(
    allocator: std.mem.Allocator,
    cx: f32,
    cy: f32,
    rx: f32,
    ry: f32,
): Path? {
    if (rx <= 0.0 || ry <= 0.0) return null;
    const kx = rx * KAPPA;
    const ky = ry * KAPPA;

    let pb = PathBuilder.init(allocator);
    defer pb.deinit();

    pb.moveTo(cx + rx, cy);
    pb.cubicTo(cx + rx, cy + ky, cx + kx, cy + ry, cx, cy + ry);
    pb.cubicTo(cx - kx, cy + ry, cx - rx, cy + ky, cx - rx, cy);
    pb.cubicTo(cx - rx, cy - ky, cx - kx, cy - ry, cx, cy - ry);
    pb.cubicTo(cx + kx, cy - ry, cx + rx, cy - ky, cx + rx, cy);
    pb.close();

    return pb.finish();
}

/// Builds a circle `Path` centered at `(cx, cy)` with radius `r`.
pub fn buildCirclePath(
    allocator: std.mem.Allocator,
    cx: f32,
    cy: f32,
    r: f32,
): Path? {
    return buildEllipsePath(allocator, cx, cy, r, r);
}

/// Builds a closed polygon `Path` from vertices `pts`.
pub fn buildPolygonPath(
    allocator: std.mem.Allocator,
    pts: []const Point,
): Path? {
    if (pts.len < 3) return null;
    let pb = PathBuilder.init(allocator);
    defer pb.deinit();

    pb.moveTo(pts[0].x, pts[0].y);
    let i: usize = 1;
    while (i < pts.len) {
        pb.lineTo(pts[i].x, pts[i].y);
        i += 1;
    }
    pb.close();
    return pb.finish();
}

/// Builds a regular `sides`-sided polygon centered at `(cx, cy)` with circumradius `radius`.
pub fn buildRegularPolygonPath(
    allocator: std.mem.Allocator,
    cx: f32,
    cy: f32,
    radius: f32,
    sides: u32,
    start_angle: f32,
): Path? {
    if (sides < 3 || radius <= 0.0) return null;
    let pb = PathBuilder.init(allocator);
    defer pb.deinit();

    const step: f32 = (2.0 * FLOAT_PI) / @as(f32, @floatFromInt(sides));
    let i: u32 = 0;
    while (i < sides) {
        const angle = start_angle + step * @as(f32, @floatFromInt(i));
        const x = cx + radius * @cos(angle);
        const y = cy + radius * @sin(angle);
        if (i == 0) {
            pb.moveTo(x, y);
        } else {
            pb.lineTo(x, y);
        }
        i += 1;
    }
    pb.close();
    return pb.finish();
}

/// Builds a star `Path` with `points` spikes alternating between `outer_r` and `inner_r`.
pub fn buildStarPath(
    allocator: std.mem.Allocator,
    cx: f32,
    cy: f32,
    outer_r: f32,
    inner_r: f32,
    points: u32,
    start_angle: f32,
): Path? {
    if (points < 2 || outer_r <= 0.0 || inner_r <= 0.0) return null;
    let pb = PathBuilder.init(allocator);
    defer pb.deinit();

    const total = points * 2;
    const step: f32 = FLOAT_PI / @as(f32, @floatFromInt(points));
    let i: u32 = 0;
    while (i < total) {
        const r = if ((i & 1) == 0) outer_r else inner_r;
        const angle = start_angle + step * @as(f32, @floatFromInt(i));
        const x = cx + r * @cos(angle);
        const y = cy + r * @sin(angle);
        if (i == 0) {
            pb.moveTo(x, y);
        } else {
            pb.lineTo(x, y);
        }
        i += 1;
    }
    pb.close();
    return pb.finish();
}

/// Builds a single line segment `Path` from `(x0, y0)` to `(x1, y1)`.
pub fn buildLinePath(
    allocator: std.mem.Allocator,
    x0: f32,
    y0: f32,
    x1: f32,
    y1: f32,
): Path? {
    let pb = PathBuilder.init(allocator);
    defer pb.deinit();
    pb.moveTo(x0, y0);
    pb.lineTo(x1, y1);
    return pb.finish();
}

/// Stateful 2D Canvas wrapper over a `PixmapMut` with a transform stack and optional clip mask.
pub struct Canvas {
    allocator: std.mem.Allocator,
    pixmap: PixmapMut,
    transform: Transform,
    stack: [32]Transform,
    stack_len: usize,
    clip_mask: *const Mask?,

    pub static fn fromPixmap(pixmap: *Pixmap): Canvas {
        return Canvas {
            allocator: pixmap.allocator,
            pixmap: pixmap.asMut(),
            transform: Transform.identity(),
            stack: [Transform.identity(); 32],
            stack_len: 0,
            clip_mask: null,
        };
    }

    pub static fn fromPixmapMut(allocator: std.mem.Allocator, pixmap: PixmapMut): Canvas {
        return Canvas {
            allocator: allocator,
            pixmap: pixmap,
            transform: Transform.identity(),
            stack: [Transform.identity(); 32],
            stack_len: 0,
            clip_mask: null,
        };
    }

    pub fn width(): u32 {
        return _.pixmap.width();
    }

    pub fn height(): u32 {
        return _.pixmap.height();
    }

    pub fn currentTransform(): Transform {
        return _.transform;
    }

    pub fn save(*_) {
        if (_.stack_len < MAX_TRANSFORM_STACK) {
            _.stack[_.stack_len] = _.transform;
            _.stack_len += 1;
        }
    }

    pub fn restore(*_) {
        if (_.stack_len > 0) {
            _.stack_len -= 1;
            _.transform = _.stack[_.stack_len];
        }
    }

    pub fn resetTransform(*_) {
        _.transform = Transform.identity();
    }

    pub fn setTransform(*_, ts: Transform) {
        _.transform = ts;
    }

    pub fn translate(*_, tx: f32, ty: f32) {
        _.transform = _.transform.preTranslate(tx, ty);
    }

    pub fn scale(*_, sx: f32, sy: f32) {
        _.transform = _.transform.preScale(sx, sy);
    }

    pub fn rotate(*_, degrees: f32) {
        _.transform = _.transform.preRotate(degrees);
    }

    pub fn concat(*_, ts: Transform) {
        _.transform = _.transform.preConcat(ts);
    }

    pub fn setClipMask(*_, mask: *const Mask?) {
        _.clip_mask = mask;
    }

    pub fn clear(*_, color: Color) {
        _.pixmap.fill(color);
    }

    pub fn fillRect(*_, rect: Rect, paint: *const Paint) {
        painter.fillRect(_.allocator, &_.pixmap, rect, paint, _.transform, _.clip_mask);
    }

    pub fn fillPath(*_, path: *const Path, paint: *const Paint, fill_rule: FillRule) {
        painter.fillPath(_.allocator, &_.pixmap, path, paint, fill_rule, _.transform, _.clip_mask);
    }

    pub fn strokePath(*_, path: *const Path, paint: *const Paint, stroke: *const Stroke) {
        painter.strokePath(_.allocator, &_.pixmap, path, paint, stroke, _.transform, _.clip_mask);
    }

    pub fn fillRoundedRect(*_, rect: Rect, rx: f32, ry: f32, paint: *const Paint) {
        if (p := buildRoundedRectPath(_.allocator, rect, rx, ry)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.fillPath(&mut_p, paint, FillRule.Winding);
        }
    }

    pub fn strokeRoundedRect(*_, rect: Rect, rx: f32, ry: f32, paint: *const Paint, stroke: *const Stroke) {
        if (p := buildRoundedRectPath(_.allocator, rect, rx, ry)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.strokePath(&mut_p, paint, stroke);
        }
    }

    pub fn fillCircle(*_, cx: f32, cy: f32, r: f32, paint: *const Paint) {
        if (p := buildCirclePath(_.allocator, cx, cy, r)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.fillPath(&mut_p, paint, FillRule.Winding);
        }
    }

    pub fn strokeCircle(*_, cx: f32, cy: f32, r: f32, paint: *const Paint, stroke: *const Stroke) {
        if (p := buildCirclePath(_.allocator, cx, cy, r)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.strokePath(&mut_p, paint, stroke);
        }
    }

    pub fn fillEllipse(*_, cx: f32, cy: f32, rx: f32, ry: f32, paint: *const Paint) {
        if (p := buildEllipsePath(_.allocator, cx, cy, rx, ry)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.fillPath(&mut_p, paint, FillRule.Winding);
        }
    }

    pub fn fillPolygon(*_, pts: []const Point, paint: *const Paint, fill_rule: FillRule) {
        if (p := buildPolygonPath(_.allocator, pts)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.fillPath(&mut_p, paint, fill_rule);
        }
    }

    pub fn drawLine(*_, x0: f32, y0: f32, x1: f32, y1: f32, paint: *const Paint, stroke: *const Stroke) {
        if (p := buildLinePath(_.allocator, x0, y0, x1, y1)) {
            let mut_p = p;
            defer mut_p.deinit();
            _.strokePath(&mut_p, paint, stroke);
        }
    }

    pub fn drawPixmap(*_, x: i32, y: i32, src: PixmapRef, paint: *const PixmapPaint) {
        painter.drawPixmap(_.allocator, &_.pixmap, x, y, src, paint, _.transform, _.clip_mask);
    }

    pub fn applyMask(*_, mask: *const Mask) {
        painter.applyMask(&_.pixmap, mask);
    }

    pub fn pixel(x: u32, y: u32): PremultipliedColorU8? {
        return _.pixmap.asRef().pixel(x, y);
    }
}
