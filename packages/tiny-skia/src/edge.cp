// Ported 1:1 from tiny-skia@0.12.0 `src/edge.rs` (+ PathEdge/PathEdgeIter from `edge_builder.rs`)
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { Path, PathVerb, Point } from "tiny-skia-path";
import { fdot16, fdot6 } from "./fixed_point.cp";
import { leftShift, saturateI32FromF32 } from "./math.cp";

const MAX_COEFF_SHIFT: i32 = 6;

pub union(enum) Edge {
    Line: LineEdge,
    Quadratic: QuadraticEdge,
    Cubic: CubicEdge,

    pub fn asLine(): LineEdge {
        return switch (_) {
            .Line => |l| l,
            .Quadratic => |q| q.line,
            .Cubic => |c| c.line,
        };
    }

    pub fn asLinePtr(*_): *LineEdge {
        return switch (_.*) {
            .Line => |*l| l,
            .Quadratic => |*q| &q.line,
            .Cubic => |*c| &c.line,
        };
    }
}

pub struct LineEdge {
    pub prev: u32?,
    pub next: u32?,
    pub x: i32,
    pub dx: i32,
    pub first_y: i32,
    pub last_y: i32,
    pub winding: i8,

    pub static fn default(): LineEdge {
        return LineEdge {
            prev: null,
            next: null,
            x: 0,
            dx: 0,
            first_y: 0,
            last_y: 0,
            winding: 0,
        };
    }

    pub static fn new(p0: Point, p1: Point, shift: i32): LineEdge? {
        const sh: u5 = @intCast(shift + 6);
        const scale: f32 = @floatFromInt(@as(u32, 1) << sh);
        let x0: i32 = saturateI32FromF32(p0.x * scale);
        let y0: i32 = saturateI32FromF32(p0.y * scale);
        let x1: i32 = saturateI32FromF32(p1.x * scale);
        let y1: i32 = saturateI32FromF32(p1.y * scale);

        let winding: i8 = 1;
        if (y0 > y1) {
            const tx = x0;
            x0 = x1;
            x1 = tx;
            const ty = y0;
            y0 = y1;
            y1 = ty;
            winding = -1;
        }

        const top = fdot6.round(y0);
        const bottom = fdot6.round(y1);
        if (top == bottom) {
            return null;
        }

        const slope = fdot6.div(x1 -% x0, y1 -% y0);
        const dy = computeDy(top, y0);

        return LineEdge {
            next: null,
            prev: null,
            x: fdot6.toFdot16(x0 +% fdot16.mul(slope, dy)),
            dx: slope,
            first_y: top,
            last_y: bottom -% 1,
            winding: winding,
        };
    }

    pub fn isVertical(): bool {
        return _.dx == 0;
    }

    pub fn update(*_, x0_in: i32, y0_in: i32, x1_in: i32, y1_in: i32): bool {
        const y0 = y0_in >> 10;
        const y1 = y1_in >> 10;
        const top = fdot6.round(y0);
        const bottom = fdot6.round(y1);
        if (top == bottom) {
            return false;
        }

        const x0 = x0_in >> 10;
        const x1 = x1_in >> 10;
        const slope = fdot6.div(x1 -% x0, y1 -% y0);
        const dy = computeDy(top, y0);

        _.x = fdot6.toFdot16(x0 +% fdot16.mul(slope, dy));
        _.dx = slope;
        _.first_y = top;
        _.last_y = bottom -% 1;
        return true;
    }
}

pub struct QuadraticEdge {
    pub line: LineEdge,
    pub curve_count: i8,
    curve_shift: u8,
    qx: i32,
    qy: i32,
    qdx: i32,
    qdy: i32,
    qddx: i32,
    qddy: i32,
    q_last_x: i32,
    q_last_y: i32,

    pub static fn new(points: []const Point, shift: i32): QuadraticEdge? {
        let quad = QuadraticEdge.new2(points, shift) orelse return null;
        if (quad.update()) {
            return quad;
        }
        return null;
    }

    static fn new2(points: []const Point, shift_in: i32): QuadraticEdge? {
        let shift = shift_in;
        const sh: u5 = @intCast(shift + 6);
        const scale: f32 = @floatFromInt(@as(u32, 1) << sh);
        let x0: i32 = saturateI32FromF32(points[0].x * scale);
        let y0: i32 = saturateI32FromF32(points[0].y * scale);
        const x1: i32 = saturateI32FromF32(points[1].x * scale);
        const y1: i32 = saturateI32FromF32(points[1].y * scale);
        let x2: i32 = saturateI32FromF32(points[2].x * scale);
        let y2: i32 = saturateI32FromF32(points[2].y * scale);

        let winding: i8 = 1;
        if (y0 > y2) {
            const tx = x0;
            x0 = x2;
            x2 = tx;
            const ty = y0;
            y0 = y2;
            y2 = ty;
            winding = -1;
        }

        const top = fdot6.round(y0);
        const bottom = fdot6.round(y2);
        if (top == bottom) {
            return null;
        }

        const dx = (leftShift(x1, 1) -% x0 -% x2) >> 2;
        const dy = (leftShift(y1, 1) -% y0 -% y2) >> 2;
        shift = diffToShift(dx, dy, shift);

        if (shift == 0) {
            shift = 1;
        } else if (shift > MAX_COEFF_SHIFT) {
            shift = MAX_COEFF_SHIFT;
        }

        const s_u5: u5 = @intCast(shift);
        const sm1_u5: u5 = @intCast(shift - 1);
        const curve_count: i8 = @intCast(@as(i32, 1) << s_u5);
        const curve_shift: u8 = @intCast(shift - 1);

        let a = fdot6ToFixedDiv2(x0 -% x1 -% x1 +% x2);
        let b = fdot6.toFdot16(x1 -% x0);
        const qx = fdot6.toFdot16(x0);
        const qdx = b +% (a >> s_u5);
        const qddx = a >> sm1_u5;

        a = fdot6ToFixedDiv2(y0 -% y1 -% y1 +% y2);
        b = fdot6.toFdot16(y1 -% y0);
        const qy = fdot6.toFdot16(y0);
        const qdy = b +% (a >> s_u5);
        const qddy = a >> sm1_u5;

        const q_last_x = fdot6.toFdot16(x2);
        const q_last_y = fdot6.toFdot16(y2);

        return QuadraticEdge {
            line: LineEdge {
                next: null,
                prev: null,
                x: 0,
                dx: 0,
                first_y: 0,
                last_y: 0,
                winding: winding,
            },
            curve_count: curve_count,
            curve_shift: curve_shift,
            qx: qx,
            qy: qy,
            qdx: qdx,
            qdy: qdy,
            qddx: qddx,
            qddy: qddy,
            q_last_x: q_last_x,
            q_last_y: q_last_y,
        };
    }

    pub fn update(*_): bool {
        let success = false;
        let count = _.curve_count;
        let oldx = _.qx;
        let oldy = _.qy;
        let dx = _.qdx;
        let dy = _.qdy;
        let newx: i32 = 0;
        let newy: i32 = 0;
        const shift: u5 = @intCast(_.curve_shift);

        while (true) {
            count -= 1;
            if (count > 0) {
                newx = oldx +% (dx >> shift);
                dx = dx +% _.qddx;
                newy = oldy +% (dy >> shift);
                dy = dy +% _.qddy;
            } else {
                newx = _.q_last_x;
                newy = _.q_last_y;
            }
            success = _.line.update(oldx, oldy, newx, newy);
            oldx = newx;
            oldy = newy;
            if (count == 0 || success) break;
        }

        _.qx = newx;
        _.qy = newy;
        _.qdx = dx;
        _.qdy = dy;
        _.curve_count = count;
        return success;
    }
}

pub struct CubicEdge {
    pub line: LineEdge,
    pub curve_count: i8,
    curve_shift: u8,
    dshift: u8,
    cx: i32,
    cy: i32,
    cdx: i32,
    cdy: i32,
    cddx: i32,
    cddy: i32,
    cdddx: i32,
    cdddy: i32,
    c_last_x: i32,
    c_last_y: i32,

    pub static fn new(points: []const Point, shift: i32): CubicEdge? {
        let cubic = CubicEdge.new2(points, shift, true) orelse return null;
        if (cubic.update()) {
            return cubic;
        }
        return null;
    }

    static fn new2(points: []const Point, shift_in: i32, sort_y: bool): CubicEdge? {
        let shift = shift_in;
        const sh: u5 = @intCast(shift + 6);
        const scale: f32 = @floatFromInt(@as(u32, 1) << sh);
        let x0: i32 = saturateI32FromF32(points[0].x * scale);
        let y0: i32 = saturateI32FromF32(points[0].y * scale);
        let x1: i32 = saturateI32FromF32(points[1].x * scale);
        let y1: i32 = saturateI32FromF32(points[1].y * scale);
        let x2: i32 = saturateI32FromF32(points[2].x * scale);
        let y2: i32 = saturateI32FromF32(points[2].y * scale);
        let x3: i32 = saturateI32FromF32(points[3].x * scale);
        let y3: i32 = saturateI32FromF32(points[3].y * scale);

        let winding: i8 = 1;
        if (sort_y && y0 > y3) {
            const tx0 = x0; x0 = x3; x3 = tx0;
            const tx1 = x1; x1 = x2; x2 = tx1;
            const ty0 = y0; y0 = y3; y3 = ty0;
            const ty1 = y1; y1 = y2; y2 = ty1;
            winding = -1;
        }

        const top = fdot6.round(y0);
        const bot = fdot6.round(y3);
        if (sort_y && top == bot) {
            return null;
        }

        const dx = cubicDeltaFromLine(x0, x1, x2, x3);
        const dy = cubicDeltaFromLine(y0, y1, y2, y3);
        shift = diffToShift(dx, dy, 2) + 1;
        if (shift > MAX_COEFF_SHIFT) {
            shift = MAX_COEFF_SHIFT;
        }

        let up_shift: i32 = 6;
        let down_shift: i32 = shift + up_shift - 10;
        if (down_shift < 0) {
            down_shift = 0;
            up_shift = 10 - shift;
        }

        const s_u5: u5 = @intCast(shift);
        const s2_u5: u5 = @intCast(2 * shift);
        const sm1_u5: u5 = @intCast(shift - 1);
        const up_u5: u5 = @intCast(up_shift);

        const curve_count: i8 = @truncate(leftShift(-1, s_u5));
        const curve_shift: u8 = @intCast(shift);
        const dshift: u8 = @intCast(down_shift);

        let b = fdot6UpShift(3 *% (x1 -% x0), up_u5);
        let c = fdot6UpShift(3 *% (x0 -% x1 -% x1 +% x2), up_u5);
        let d = fdot6UpShift(x3 +% 3 *% (x1 -% x2) -% x0, up_u5);

        const cx = fdot6.toFdot16(x0);
        const cdx = b +% (c >> s_u5) +% (d >> s2_u5);
        const cddx = 2 *% c +% ((3 *% d) >> sm1_u5);
        const cdddx = (3 *% d) >> sm1_u5;

        b = fdot6UpShift(3 *% (y1 -% y0), up_u5);
        c = fdot6UpShift(3 *% (y0 -% y1 -% y1 +% y2), up_u5);
        d = fdot6UpShift(y3 +% 3 *% (y1 -% y2) -% y0, up_u5);

        const cy = fdot6.toFdot16(y0);
        const cdy = b +% (c >> s_u5) +% (d >> s2_u5);
        const cddy = 2 *% c +% ((3 *% d) >> sm1_u5);
        const cdddy = (3 *% d) >> sm1_u5;

        const c_last_x = fdot6.toFdot16(x3);
        const c_last_y = fdot6.toFdot16(y3);

        return CubicEdge {
            line: LineEdge {
                next: null,
                prev: null,
                x: 0,
                dx: 0,
                first_y: 0,
                last_y: 0,
                winding: winding,
            },
            curve_count: curve_count,
            curve_shift: curve_shift,
            dshift: dshift,
            cx: cx,
            cy: cy,
            cdx: cdx,
            cdy: cdy,
            cddx: cddx,
            cddy: cddy,
            cdddx: cdddx,
            cdddy: cdddy,
            c_last_x: c_last_x,
            c_last_y: c_last_y,
        };
    }

    pub fn update(*_): bool {
        let success = false;
        let count = _.curve_count;
        let oldx = _.cx;
        let oldy = _.cy;
        let newx: i32 = 0;
        let newy: i32 = 0;
        const ddshift: u5 = @intCast(_.curve_shift);
        const dshift: u5 = @intCast(_.dshift);

        while (true) {
            count += 1;
            if (count < 0) {
                newx = oldx +% (_.cdx >> dshift);
                _.cdx = _.cdx +% (_.cddx >> ddshift);
                _.cddx = _.cddx +% _.cdddx;

                newy = oldy +% (_.cdy >> dshift);
                _.cdy = _.cdy +% (_.cddy >> ddshift);
                _.cddy = _.cddy +% _.cdddy;
            } else {
                newx = _.c_last_x;
                newy = _.c_last_y;
            }

            if (newy < oldy) {
                newy = oldy;
            }

            success = _.line.update(oldx, oldy, newx, newy);
            oldx = newx;
            oldy = newy;
            if (count == 0 || success) break;
        }

        _.cx = newx;
        _.cy = newy;
        _.curve_count = count;
        return success;
    }
}

fn computeDy(top: i32, y0: i32): i32 {
    return leftShift(top, 6) +% 32 -% y0;
}

fn diffToShift(dx: i32, dy: i32, shift_aa: i32): i32 {
    let dist = cheapDistance(dx, dy);
    const sh1: u5 = @intCast(2 + shift_aa);
    const sh2: u5 = @intCast(3 + shift_aa);
    dist = (dist +% (@as(i32, 1) << sh1)) >> sh2;
    const udist: u32 = @bitCast(dist);
    const lz: i32 = @intCast(@clz(udist));
    return (32 - lz) >> 1;
}

fn cheapDistance(dx_in: i32, dy_in: i32): i32 {
    const dx: i32 = if (dx_in < 0) 0 -% dx_in else dx_in;
    const dy: i32 = if (dy_in < 0) 0 -% dy_in else dy_in;
    if (dx > dy) {
        return dx +% (dy >> 1);
    } else {
        return dy +% (dx >> 1);
    }
}

fn fdot6ToFixedDiv2(value: i32): i32 {
    return leftShift(value, 9);
}

fn fdot6UpShift(x: i32, up_shift: u5): i32 {
    return leftShift(x, up_shift);
}

fn cubicDeltaFromLine(a: i32, b: i32, c: i32, d: i32): i32 {
    const one_third = ((a *% 8 -% b *% 15 +% 6 *% c +% d) *% 19) >> 9;
    const two_third = ((a +% 6 *% b -% c *% 15 +% d *% 8) *% 19) >> 9;
    const a1: i32 = if (one_third < 0) 0 -% one_third else one_third;
    const a2: i32 = if (two_third < 0) 0 -% two_third else two_third;
    return if (a1 > a2) a1 else a2;
}

/// Path edge segment emitted during scan-conversion edge iteration.
pub union(enum) PathEdge {
    LineTo: [2]Point,
    QuadTo: [3]Point,
    CubicTo: [4]Point,
}

/// Lightweight Path iterator that yields auto-closed edges (no Move/Close).
pub struct PathEdgeIter {
    verbs: []const PathVerb,
    points: []const Point,
    verb_index: usize,
    points_index: usize,
    move_to: Point,
    needs_close_line: bool,

    pub static fn new(path: *const Path): PathEdgeIter {
        return PathEdgeIter {
            verbs: path.verbs(),
            points: path.points(),
            verb_index: 0,
            points_index: 0,
            move_to: Point.zero(),
            needs_close_line: false,
        };
    }

    fn closeLine(*_): PathEdge? {
        _.needs_close_line = false;
        return PathEdge { LineTo: [_.points[_.points_index - 1], _.move_to] };
    }

    pub fn next(*_): PathEdge? {
        while (_.verb_index < _.verbs.len) {
            const verb = _.verbs[_.verb_index];
            _.verb_index += 1;

            switch (verb) {
                .Move => {
                    if (_.needs_close_line) {
                        const res = _.closeLine();
                        _.move_to = _.points[_.points_index];
                        _.points_index += 1;
                        return res;
                    }
                    _.move_to = _.points[_.points_index];
                    _.points_index += 1;
                },
                .Close => {
                    if (_.needs_close_line) {
                        return _.closeLine();
                    }
                },
                .Line => {
                    _.needs_close_line = true;
                    const p0 = _.points[_.points_index - 1];
                    const p1 = _.points[_.points_index];
                    _.points_index += 1;
                    return PathEdge { LineTo: [p0, p1] };
                },
                .Quad => {
                    _.needs_close_line = true;
                    const p0 = _.points[_.points_index - 1];
                    const p1 = _.points[_.points_index];
                    const p2 = _.points[_.points_index + 1];
                    _.points_index += 2;
                    return PathEdge { QuadTo: [p0, p1, p2] };
                },
                .Cubic => {
                    _.needs_close_line = true;
                    const p0 = _.points[_.points_index - 1];
                    const p1 = _.points[_.points_index];
                    const p2 = _.points[_.points_index + 1];
                    const p3 = _.points[_.points_index + 2];
                    _.points_index += 3;
                    return PathEdge { CubicTo: [p0, p1, p2, p3] };
                },
            }
        }

        if (_.needs_close_line) {
            return _.closeLine();
        }
        return null;
    }
}

pub fn edgeIter(path: *const Path): PathEdgeIter {
    return PathEdgeIter.new(path);
}
