// Geometric & Bezier math utilities for svg-pathdata (npm/svg-pathdata@9.0.0)

const std = @import("std");
import { Point, SVGCommand, CURVE_TO } from "./types.cp";

pub const PI: f64 = std.math.pi;
pub const DEG: f64 = PI / 180.0;

pub struct Roots2 {
    len: usize = 0,
    items: [2]f64 = [0.0, 0.0],

    pub fn slice(): []const f64 {
        return _.items[0.._.len];
    }
}

pub struct Points2 {
    len: usize = 0,
    items: [2]Point = [Point{ x: 0.0, y: 0.0 }, Point{ x: 0.0, y: 0.0 }],

    pub fn slice(): []const Point {
        return _.items[0.._.len];
    }
}

pub fn rotate(p: Point, rad: f64): Point {
    const c = @cos(rad);
    const s = @sin(rad);
    return Point{
        x: p.x * c - p.y * s,
        y: p.x * s + p.y * c,
    };
}

/// W3C SVG F.6.5 Conversion from endpoint to center parameterization.
/// Fixes rX/rY, normalizes lArcFlag/sweepFlag, and populates cX, cY, phi1, phi2 (in degrees).
pub fn annotateArcCommand(c: *SVGCommand, x1: f64, y1: f64) {
    c.lArcFlag = if (c.lArcFlag == 0) 0 else 1;
    c.sweepFlag = if (c.sweepFlag == 0) 0 else 1;
    let rX = c.rX;
    let rY = c.rY;
    const x = c.x;
    const y = c.y;

    if (@abs(rX) < 1e-10 or @abs(rY) < 1e-10) {
        c.rX = 0.0;
        c.rY = 0.0;
        c.cX = (x1 + x) / 2.0;
        c.cY = (y1 + y) / 2.0;
        c.phi1 = 0.0;
        c.phi2 = 0.0;
        return;
    }

    rX = @abs(c.rX);
    rY = @abs(c.rY);
    const x_rot_rad = (c.xRot / 180.0) * PI;
    const p1_ = rotate(Point{ x: (x1 - x) / 2.0, y: (y1 - y) / 2.0 }, -x_rot_rad);
    const x1_ = p1_.x;
    const y1_ = p1_.y;
    const test_value = (x1_ * x1_) / (rX * rX) + (y1_ * y1_) / (rY * rY);

    if (1.0 < test_value) {
        const s = @sqrt(test_value);
        rX *= s;
        rY *= s;
    }
    c.rX = rX;
    c.rY = rY;

    const rX2 = rX * rX;
    const rY2 = rY * rY;
    const c_scale_temp = rX2 * y1_ * y1_ + rY2 * x1_ * x1_;
    const num = rX2 * rY2 - c_scale_temp;
    const radicand: f64 = if (num > 0.0 and c_scale_temp != 0.0) num / c_scale_temp else 0.0;
    const sign: f64 = if (c.lArcFlag != c.sweepFlag) 1.0 else -1.0;
    const c_scale = sign * @sqrt(radicand);
    const cx_ = ((rX * y1_) / rY) * c_scale;
    const cy_ = ((-rY * x1_) / rX) * c_scale;
    const c_rot = rotate(Point{ x: cx_, y: cy_ }, x_rot_rad);

    c.cX = c_rot.x + (x1 + x) / 2.0;
    c.cY = c_rot.y + (y1 + y) / 2.0;

    let phi1 = std.math.atan2((y1_ - cy_) / rY, (x1_ - cx_) / rX);
    let phi2 = std.math.atan2((-y1_ - cy_) / rY, (-x1_ - cx_) / rX);
    if (c.sweepFlag == 0 and phi2 > phi1) {
        phi2 -= 2.0 * PI;
    }
    if (c.sweepFlag == 1 and phi2 < phi1) {
        phi2 += 2.0 * PI;
    }
    c.phi1 = phi1 * 180.0 / PI;
    c.phi2 = phi2 * 180.0 / PI;
}

/// Solves a*x + b*y = c intersected with x^2 + y^2 = 1.
pub fn intersectionUnitCircleLine(a: f64, b: f64, c: f64): Points2 {
    const ab2 = a * a + b * b;
    const term_sqr = ab2 - c * c;
    if (term_sqr < 0.0 or ab2 == 0.0) {
        return Points2{};
    }
    if (term_sqr == 0.0) {
        return Points2{
            len: 1,
            items: [Point{ x: (a * c) / ab2, y: (b * c) / ab2 }, Point{ x: 0.0, y: 0.0 }],
        };
    }
    const term = @sqrt(term_sqr);
    return Points2{
        len: 2,
        items: [
            Point{ x: (a * c + b * term) / ab2, y: (b * c - a * term) / ab2 },
            Point{ x: (a * c - b * term) / ab2, y: (b * c + a * term) / ab2 },
        ],
    };
}

pub fn lerp(a: f64, b: f64, t: f64): f64 {
    return (1.0 - t) * a + t * b;
}

pub fn arcAt(c: f64, x1: f64, x2: f64, phi_deg: f64): f64 {
    const rad = (phi_deg / 180.0) * PI;
    return c + @cos(rad) * x1 + @sin(rad) * x2;
}

fn pqFormula(p: f64, q: f64, precision: f64): Roots2 {
    const disc_x4 = (p * p) / 4.0 - q;
    if (disc_x4 < -precision) {
        return Roots2{};
    }
    if (disc_x4 <= precision) {
        return Roots2{ len: 1, items: [-p / 2.0, 0.0] };
    }
    const root = @sqrt(disc_x4);
    return Roots2{ len: 2, items: [-(p / 2.0) - root, -(p / 2.0) + root] };
}

pub fn bezierRoot(x0: f64, x1: f64, x2: f64, x3: f64): Roots2 {
    const eps: f64 = 1e-6;
    const x01 = x1 - x0;
    const x12 = x2 - x1;
    const x23 = x3 - x2;
    const a = 3.0 * x01 + 3.0 * x23 - 6.0 * x12;
    const b = (x12 - x01) * 6.0;
    const c = 3.0 * x01;

    if (@abs(a) < eps) {
        if (@abs(b) < eps) return Roots2{};
        return Roots2{ len: 1, items: [-c / b, 0.0] };
    }
    return pqFormula(b / a, c / a, eps);
}

pub fn bezierAt(x0: f64, x1: f64, x2: f64, x3: f64, t: f64): f64 {
    const s = 1.0 - t;
    const c0 = s * s * s;
    const c1 = 3.0 * s * s * t;
    const c2 = 3.0 * s * t * t;
    const c3 = t * t * t;
    return x0 * c0 + x1 * c1 + x2 * c2 + x3 * c3;
}

/// Converts an elliptical arc command into 1..N cubic Bezier `CURVE_TO` commands.
pub fn a2c(alloc: std.mem.Allocator, arc_in: SVGCommand, x0: f64, y0: f64): ![]SVGCommand {
    let arc = arc_in;
    if (arc.cX == null or arc.cX.? == 0.0) {
        annotateArcCommand(&arc, x0, y0);
    }
    const x_rot_rad = (arc.xRot / 180.0) * PI;

    if (@abs(arc.rX) < 1e-10 or @abs(arc.rY) < 1e-10) {
        let out = try unsafe { alloc.alloc(SVGCommand, 1) };
        out[0] = SVGCommand.curveTo(
            arc.relative,
            x0 + (arc.x - x0) / 3.0,
            y0 + (arc.y - y0) / 3.0,
            x0 + (2.0 * (arc.x - x0)) / 3.0,
            y0 + (2.0 * (arc.y - y0)) / 3.0,
            arc.x,
            arc.y,
        );
        return out;
    }

    const phi1 = arc.phi1 ?? 0.0;
    const phi2 = arc.phi2 ?? 0.0;
    const cX = arc.cX ?? 0.0;
    const cY = arc.cY ?? 0.0;
    const phi_min = if (phi1 < phi2) phi1 else phi2;
    const phi_max = if (phi1 > phi2) phi1 else phi2;
    const delta_phi_total = phi_max - phi_min;
    const part_count_f = @ceil(delta_phi_total / 90.0);
    const part_count: usize = if (part_count_f < 1.0) 1 else @intFromFloat(part_count_f);

    let result = try unsafe { alloc.alloc(SVGCommand, part_count) };
    let prev_x = x0;
    let prev_y = y0;

    for (i of 0..part_count) {
        const fi: f64 = @floatFromInt(i);
        const fn_total: f64 = @floatFromInt(part_count);
        const phi_start = lerp(phi1, phi2, fi / fn_total);
        const phi_end = lerp(phi1, phi2, (fi + 1.0) / fn_total);
        const delta_phi = phi_end - phi_start;
        const f = (4.0 / 3.0) * @tan((delta_phi * DEG) / 4.0);

        const cos_s = @cos(phi_start * DEG);
        const sin_s = @sin(phi_start * DEG);
        const x1 = cos_s - f * sin_s;
        const y1 = sin_s + f * cos_s;
        const ux = @cos(phi_end * DEG);
        const uy = @sin(phi_end * DEG);
        const x2 = ux + f * uy;
        const y2 = uy - f * ux;

        const r1 = rotate(Point{ x: x1 * arc.rX, y: y1 * arc.rY }, x_rot_rad);
        const r2 = rotate(Point{ x: x2 * arc.rX, y: y2 * arc.rY }, x_rot_rad);
        const re = rotate(Point{ x: ux * arc.rX, y: uy * arc.rY }, x_rot_rad);

        let cmd = SVGCommand{
            cmd_type: CURVE_TO,
            relative: arc.relative,
            x1: cX + r1.x,
            y1: cY + r1.y,
            x2: cX + r2.x,
            y2: cY + r2.y,
            x: cX + re.x,
            y: cY + re.y,
        };
        if (arc.relative) {
            cmd.x1 -= prev_x;
            cmd.y1 -= prev_y;
            cmd.x2 -= prev_x;
            cmd.y2 -= prev_y;
            cmd.x -= prev_x;
            cmd.y -= prev_y;
        }
        prev_x = cX + re.x;
        prev_y = cY + re.y;
        result[i] = cmd;
    }
    return result;
}

/// Returns true if p1, p2, p3 are collinear and p2 lies on the segment p1-p3.
pub fn arePointsCollinear(p1: Point, p2: Point, p3: Point): bool {
    const v1x = p2.x - p1.x;
    const v1y = p2.y - p1.y;
    const v2x = p3.x - p1.x;
    const v2y = p3.y - p1.y;
    const cross = v1x * v2y - v1y * v2x;
    if (@abs(cross) >= 1e-10) {
        return false;
    }
    const dot = v1x * v2x + v1y * v2y;
    const len_sq_v1 = v1x * v1x + v1y * v1y;
    const len_sq_v2 = v2x * v2x + v2y * v2y;
    return 0.0 <= dot and dot <= len_sq_v2 and len_sq_v1 <= len_sq_v2;
}
