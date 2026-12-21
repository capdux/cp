// SVG PathData transformers (ROUND, TO_ABS, TO_REL, NORMALIZE_HVZ, NORMALIZE_ST,
// QT_TO_C, SANITIZE, MATRIX, ROTATE, TRANSLATE, SCALE, SKEW_X/Y, SYMMETRY,
// A_TO_C, ANNOTATE_ARCS, CALCULATE_BOUNDS, REMOVE_COLLINEAR, REVERSE_PATH)
// Source: npm/svg-pathdata@9.0.0

const std = @import("std");
import { ManagedVec } from "cap:col";

import {
    SVGCommand,
    SvgPathError,
    Point,
    Bounds,
    CLOSE_PATH,
    MOVE_TO,
    HORIZ_LINE_TO,
    VERT_LINE_TO,
    LINE_TO,
    CURVE_TO,
    SMOOTH_CURVE_TO,
    QUAD_TO,
    SMOOTH_QUAD_TO,
    ARC,
    LINE_COMMANDS,
    DRAWING_COMMANDS,
} from "./types.cp";
import {
    PI,
    a2c,
    annotateArcCommand,
    arcAt,
    arePointsCollinear,
    bezierAt,
    bezierRoot,
    intersectionUnitCircleLine,
} from "./mathUtils.cp";

/// Position tracker mirroring upstream `INFO(...)`.
pub struct PathTracker {
    prev_x: f64 = 0.0,
    prev_y: f64 = 0.0,
    path_start_x: f64 = std.math.nan(f64),
    path_start_y: f64 = std.math.nan(f64),

    pub fn ensureStart(cmd: SVGCommand): !void {
        if (std.math.isNan(_.path_start_x) and (cmd.cmd_type & MOVE_TO) == 0) {
            return SvgPathError.PathMustStartWithMoveTo;
        }
    }

    pub fn advance(*_, cmd: SVGCommand) {
        if ((cmd.cmd_type & CLOSE_PATH) != 0) {
            _.prev_x = _.path_start_x;
            _.prev_y = _.path_start_y;
        }
        if (cmd.hasX()) {
            _.prev_x = if (cmd.relative) _.prev_x + cmd.x else cmd.x;
        }
        if (cmd.hasY()) {
            _.prev_y = if (cmd.relative) _.prev_y + cmd.y else cmd.y;
        }
        if ((cmd.cmd_type & MOVE_TO) != 0) {
            _.path_start_x = _.prev_x;
            _.path_start_y = _.prev_y;
        }
    }
}

fn roundValFn(val: f64, factor: f64): f64 {
    return @round(val * factor) / factor;
}

/// Round all numeric fields of commands in-place.
pub fn roundCommands(commands: []SVGCommand, round_val: f64) {
    for (i of 0..commands.len) {
        let cmd = &commands[i];
        if (cmd.hasX1()) cmd.x1 = roundValFn(cmd.x1, round_val);
        if (cmd.hasY1()) cmd.y1 = roundValFn(cmd.y1, round_val);
        if (cmd.hasX2()) cmd.x2 = roundValFn(cmd.x2, round_val);
        if (cmd.hasY2()) cmd.y2 = roundValFn(cmd.y2, round_val);
        if (cmd.hasX()) cmd.x = roundValFn(cmd.x, round_val);
        if (cmd.hasY()) cmd.y = roundValFn(cmd.y, round_val);
        if (cmd.hasArc()) {
            cmd.rX = roundValFn(cmd.rX, round_val);
            cmd.rY = roundValFn(cmd.rY, round_val);
        }
    }
}

/// Convert relative commands to absolute coordinates in-place.
pub fn toAbsCommands(commands: []SVGCommand): !void {
    let tr = PathTracker{};
    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);
        if (cmd.relative) {
            if (cmd.hasX1()) cmd.x1 += tr.prev_x;
            if (cmd.hasY1()) cmd.y1 += tr.prev_y;
            if (cmd.hasX2()) cmd.x2 += tr.prev_x;
            if (cmd.hasY2()) cmd.y2 += tr.prev_y;
            if (cmd.hasX()) cmd.x += tr.prev_x;
            if (cmd.hasY()) cmd.y += tr.prev_y;
            cmd.relative = false;
        }
        tr.advance(cmd.*);
    }
}

/// Convert absolute commands to relative coordinates in-place.
pub fn toRelCommands(commands: []SVGCommand): !void {
    let tr = PathTracker{};
    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);
        if (!cmd.relative and cmd.cmd_type != CLOSE_PATH) {
            if (cmd.hasX1()) cmd.x1 -= tr.prev_x;
            if (cmd.hasY1()) cmd.y1 -= tr.prev_y;
            if (cmd.hasX2()) cmd.x2 -= tr.prev_x;
            if (cmd.hasY2()) cmd.y2 -= tr.prev_y;
            if (cmd.hasX()) cmd.x -= tr.prev_x;
            if (cmd.hasY()) cmd.y -= tr.prev_y;
            cmd.relative = true;
        }
        tr.advance(cmd.*);
    }
}

/// Convert H, V, Z, degenerate arcs (rX=0 or rY=0), and straight curves to L in-place.
pub fn normalizeHVZCommands(
    commands: []SVGCommand,
    normalize_z: bool,
    normalize_h: bool,
    normalize_v: bool,
    normalize_c: bool,
): !void {
    let tr = PathTracker{};
    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);
        const orig = cmd.*;

        if (normalize_h and (cmd.cmd_type & HORIZ_LINE_TO) != 0) {
            cmd.cmd_type = LINE_TO;
            cmd.y = if (cmd.relative) 0.0 else tr.prev_y;
        }
        if (normalize_v and (cmd.cmd_type & VERT_LINE_TO) != 0) {
            cmd.cmd_type = LINE_TO;
            cmd.x = if (cmd.relative) 0.0 else tr.prev_x;
        }
        if (normalize_z and (cmd.cmd_type & CLOSE_PATH) != 0) {
            cmd.cmd_type = LINE_TO;
            cmd.x = if (cmd.relative) tr.path_start_x - tr.prev_x else tr.path_start_x;
            cmd.y = if (cmd.relative) tr.path_start_y - tr.prev_y else tr.path_start_y;
        }
        if ((cmd.cmd_type & ARC) != 0 and (cmd.rX == 0.0 or cmd.rY == 0.0)) {
            cmd.cmd_type = LINE_TO;
            cmd.rX = 0.0;
            cmd.rY = 0.0;
            cmd.xRot = 0.0;
            cmd.lArcFlag = 0;
            cmd.sweepFlag = 0;
        }
        if (normalize_c and (cmd.cmd_type & QUAD_TO) != 0) {
            const sp = Point{ x: tr.prev_x, y: tr.prev_y };
            const cp = if (cmd.relative) Point{ x: tr.prev_x + cmd.x1, y: tr.prev_y + cmd.y1 } else Point{ x: cmd.x1, y: cmd.y1 };
            const ep = if (cmd.relative) Point{ x: tr.prev_x + cmd.x, y: tr.prev_y + cmd.y } else Point{ x: cmd.x, y: cmd.y };
            if (arePointsCollinear(sp, cp, ep)) {
                cmd.cmd_type = LINE_TO;
                cmd.x1 = 0.0;
                cmd.y1 = 0.0;
            }
        }
        if (normalize_c and (cmd.cmd_type & CURVE_TO) != 0) {
            const sp = Point{ x: tr.prev_x, y: tr.prev_y };
            const c1 = if (cmd.relative) Point{ x: tr.prev_x + cmd.x1, y: tr.prev_y + cmd.y1 } else Point{ x: cmd.x1, y: cmd.y1 };
            const c2 = if (cmd.relative) Point{ x: tr.prev_x + cmd.x2, y: tr.prev_y + cmd.y2 } else Point{ x: cmd.x2, y: cmd.y2 };
            const ep = if (cmd.relative) Point{ x: tr.prev_x + cmd.x, y: tr.prev_y + cmd.y } else Point{ x: cmd.x, y: cmd.y };
            if (arePointsCollinear(sp, c1, ep) and arePointsCollinear(sp, c2, ep)) {
                cmd.cmd_type = LINE_TO;
                cmd.x1 = 0.0;
                cmd.y1 = 0.0;
                cmd.x2 = 0.0;
                cmd.y2 = 0.0;
            }
        }

        // Advance tracker using mutated command (matching JS INFO behavior)
        * = orig;
        tr.advance(cmd.*);
    }
}

/// Convert smooth curves (S/s, T/t) to explicit C/c and Q/q in-place.
pub fn normalizeSTCommands(commands: []SVGCommand): !void {
    let tr = PathTracker{};
    let prev_c2x: f64 = std.math.nan(f64);
    let prev_c2y: f64 = std.math.nan(f64);
    let prev_qx: f64 = std.math.nan(f64);
    let prev_qy: f64 = std.math.nan(f64);

    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);

        if ((cmd.cmd_type & SMOOTH_CURVE_TO) != 0) {
            cmd.cmd_type = CURVE_TO;
            if (std.math.isNan(prev_c2x)) prev_c2x = tr.prev_x;
            if (std.math.isNan(prev_c2y)) prev_c2y = tr.prev_y;
            cmd.x1 = if (cmd.relative) tr.prev_x - prev_c2x else 2.0 * tr.prev_x - prev_c2x;
            cmd.y1 = if (cmd.relative) tr.prev_y - prev_c2y else 2.0 * tr.prev_y - prev_c2y;
        }
        if ((cmd.cmd_type & CURVE_TO) != 0) {
            prev_c2x = if (cmd.relative) tr.prev_x + cmd.x2 else cmd.x2;
            prev_c2y = if (cmd.relative) tr.prev_y + cmd.y2 else cmd.y2;
        } else {
            prev_c2x = std.math.nan(f64);
            prev_c2y = std.math.nan(f64);
        }

        if ((cmd.cmd_type & SMOOTH_QUAD_TO) != 0) {
            cmd.cmd_type = QUAD_TO;
            if (std.math.isNan(prev_qx)) prev_qx = tr.prev_x;
            if (std.math.isNan(prev_qy)) prev_qy = tr.prev_y;
            cmd.x1 = if (cmd.relative) tr.prev_x - prev_qx else 2.0 * tr.prev_x - prev_qx;
            cmd.y1 = if (cmd.relative) tr.prev_y - prev_qy else 2.0 * tr.prev_y - prev_qy;
        }
        if ((cmd.cmd_type & QUAD_TO) != 0) {
            prev_qx = if (cmd.relative) tr.prev_x + cmd.x1 else cmd.x1;
            prev_qy = if (cmd.relative) tr.prev_y + cmd.y1 else cmd.y1;
        } else {
            prev_qx = std.math.nan(f64);
            prev_qy = std.math.nan(f64);
        }

        tr.advance(cmd.*);
    }
}

/// Convert quadratic Beziers (Q/q, T/t) into equivalent cubic Beziers (C/c) in-place.
pub fn qtToCCommands(commands: []SVGCommand): !void {
    let tr = PathTracker{};
    let prev_qx1: f64 = std.math.nan(f64);
    let prev_qy1: f64 = std.math.nan(f64);

    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);

        if ((cmd.cmd_type & SMOOTH_QUAD_TO) != 0) {
            cmd.cmd_type = QUAD_TO;
            if (std.math.isNan(prev_qx1)) prev_qx1 = tr.prev_x;
            if (std.math.isNan(prev_qy1)) prev_qy1 = tr.prev_y;
            cmd.x1 = if (cmd.relative) tr.prev_x - prev_qx1 else 2.0 * tr.prev_x - prev_qx1;
            cmd.y1 = if (cmd.relative) tr.prev_y - prev_qy1 else 2.0 * tr.prev_y - prev_qy1;
        }
        if ((cmd.cmd_type & QUAD_TO) != 0) {
            prev_qx1 = if (cmd.relative) tr.prev_x + cmd.x1 else cmd.x1;
            prev_qy1 = if (cmd.relative) tr.prev_y + cmd.y1 else cmd.y1;
            const qx1 = cmd.x1;
            const qy1 = cmd.y1;
            cmd.cmd_type = CURVE_TO;
            cmd.x1 = ((if (cmd.relative) 0.0 else tr.prev_x) + qx1 * 2.0) / 3.0;
            cmd.y1 = ((if (cmd.relative) 0.0 else tr.prev_y) + qy1 * 2.0) / 3.0;
            cmd.x2 = (cmd.x + qx1 * 2.0) / 3.0;
            cmd.y2 = (cmd.y + qy1 * 2.0) / 3.0;
        } else {
            prev_qx1 = std.math.nan(f64);
            prev_qy1 = std.math.nan(f64);
        }

        tr.advance(cmd.*);
    }
}

/// Remove zero-length segments (within `eps`), returning a newly allocated command slice.
pub fn sanitizeCommands(alloc: std.mem.Allocator, commands: []const SVGCommand, eps: f64): ![]SVGCommand {
    let out: std.ArrayList(SVGCommand) = .empty;
    errdefer out.deinit(alloc);

    let tr = PathTracker{};
    let prev_c2x: f64 = std.math.nan(f64);
    let prev_c2y: f64 = std.math.nan(f64);
    let prev_qx: f64 = std.math.nan(f64);
    let prev_qy: f64 = std.math.nan(f64);

    for (cmd of commands) {
        try tr.ensureStart(cmd);
        let skip = false;
        let x1_rel: f64 = 0.0;
        let y1_rel: f64 = 0.0;

        if ((cmd.cmd_type & SMOOTH_CURVE_TO) != 0) {
            x1_rel = if (std.math.isNan(prev_c2x)) 0.0 else tr.prev_x - prev_c2x;
            y1_rel = if (std.math.isNan(prev_c2y)) 0.0 else tr.prev_y - prev_c2y;
        }
        if ((cmd.cmd_type & (CURVE_TO | SMOOTH_CURVE_TO)) != 0) {
            prev_c2x = if (cmd.relative) tr.prev_x + cmd.x2 else cmd.x2;
            prev_c2y = if (cmd.relative) tr.prev_y + cmd.y2 else cmd.y2;
        } else {
            prev_c2x = std.math.nan(f64);
            prev_c2y = std.math.nan(f64);
        }

        if ((cmd.cmd_type & SMOOTH_QUAD_TO) != 0) {
            prev_qx = if (std.math.isNan(prev_qx)) tr.prev_x else 2.0 * tr.prev_x - prev_qx;
            prev_qy = if (std.math.isNan(prev_qy)) tr.prev_y else 2.0 * tr.prev_y - prev_qy;
        } else if ((cmd.cmd_type & QUAD_TO) != 0) {
            prev_qx = if (cmd.relative) tr.prev_x + cmd.x1 else cmd.x1;
            prev_qy = if (cmd.relative) tr.prev_y + cmd.y1 else cmd.y1;
        } else {
            prev_qx = std.math.nan(f64);
            prev_qy = std.math.nan(f64);
        }

        const check_draw =
            (cmd.cmd_type & LINE_COMMANDS) != 0 or
            ((cmd.cmd_type & ARC) != 0 and (cmd.rX == 0.0 or cmd.rY == 0.0 or cmd.lArcFlag == 0)) or
            (cmd.cmd_type & (CURVE_TO | SMOOTH_CURVE_TO | QUAD_TO | SMOOTH_QUAD_TO)) != 0;

        if (check_draw) {
            const x_rel: f64 = if (!cmd.hasX()) 0.0 else if (cmd.relative) cmd.x else cmd.x - tr.prev_x;
            const y_rel: f64 = if (!cmd.hasY()) 0.0 else if (cmd.relative) cmd.y else cmd.y - tr.prev_y;

            if (!std.math.isNan(prev_qx)) {
                x1_rel = prev_qx - tr.prev_x;
            } else if (cmd.hasX1()) {
                x1_rel = if (cmd.relative) cmd.x1 else cmd.x1 - tr.prev_x;
            }
            if (!std.math.isNan(prev_qy)) {
                y1_rel = prev_qy - tr.prev_y;
            } else if (cmd.hasY1()) {
                y1_rel = if (cmd.relative) cmd.y1 else cmd.y1 - tr.prev_y;
            }

            const x2_rel: f64 = if (!cmd.hasX2()) 0.0 else if (cmd.relative) cmd.x2 else cmd.x2 - tr.prev_x;
            const y2_rel: f64 = if (!cmd.hasY2()) 0.0 else if (cmd.relative) cmd.y2 else cmd.y2 - tr.prev_y;

            if (@abs(x_rel) <= eps and @abs(y_rel) <= eps and
                @abs(x1_rel) <= eps and @abs(y1_rel) <= eps and
                @abs(x2_rel) <= eps and @abs(y2_rel) <= eps)
            {
                skip = true;
            }
        }

        if ((cmd.cmd_type & CLOSE_PATH) != 0) {
            if (@abs(tr.prev_x - tr.path_start_x) <= eps and @abs(tr.prev_y - tr.path_start_y) <= eps) {
                skip = true;
            }
        }

        if (!skip) {
            try out.append(alloc, cmd);
        }
        tr.advance(cmd);
    }

    return try out.toOwnedSlice(alloc);
}

/// Apply 2D affine matrix [a c e; b d f; 0 0 1] in-place.
pub fn matrixCommands(commands: []SVGCommand, a: f64, b: f64, c: f64, d: f64, e: f64, f: f64): !void {
    let tr = PathTracker{};
    const det = a * d - b * c;

    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);

        const orig_x1 = cmd.x1;
        const orig_x2 = cmd.x2;
        const com_rel = cmd.relative and !std.math.isNan(tr.path_start_x);
        const x = if (cmd.hasX()) cmd.x else if (com_rel) 0.0 else tr.prev_x;
        const y = if (cmd.hasY()) cmd.y else if (com_rel) 0.0 else tr.prev_y;

        if ((cmd.cmd_type & HORIZ_LINE_TO) != 0 and b != 0.0) {
            cmd.cmd_type = LINE_TO;
            cmd.y = if (cmd.relative) 0.0 else tr.prev_y;
        }
        if ((cmd.cmd_type & VERT_LINE_TO) != 0 and c != 0.0) {
            cmd.cmd_type = LINE_TO;
            cmd.x = if (cmd.relative) 0.0 else tr.prev_x;
        }

        const tx: f64 = if (com_rel) 0.0 else e;
        const ty: f64 = if (com_rel) 0.0 else f;

        if (cmd.hasX()) cmd.x = cmd.x * a + y * c + tx;
        if (cmd.hasY()) cmd.y = x * b + cmd.y * d + ty;
        if (cmd.hasX1()) cmd.x1 = cmd.x1 * a + cmd.y1 * c + tx;
        if (cmd.hasY1()) cmd.y1 = orig_x1 * b + cmd.y1 * d + ty;
        if (cmd.hasX2()) cmd.x2 = cmd.x2 * a + cmd.y2 * c + tx;
        if (cmd.hasY2()) cmd.y2 = orig_x2 * b + cmd.y2 * d + ty;

        if (cmd.hasArc()) {
            if (a != 1.0 or b != 0.0 or c != 0.0 or d != 1.0) {
                if (det == 0.0) {
                    cmd.cmd_type = LINE_TO;
                    cmd.rX = 0.0;
                    cmd.rY = 0.0;
                    cmd.xRot = 0.0;
                    cmd.lArcFlag = 0;
                    cmd.sweepFlag = 0;
                } else {
                    const x_rot = (cmd.xRot * PI) / 180.0;
                    const sin_rot = @sin(x_rot);
                    const cos_rot = @cos(x_rot);
                    const x_curve = 1.0 / (cmd.rX * cmd.rX);
                    const y_curve = 1.0 / (cmd.rY * cmd.rY);
                    const big_a = cos_rot * cos_rot * x_curve + sin_rot * sin_rot * y_curve;
                    const big_b = 2.0 * sin_rot * cos_rot * (x_curve - y_curve);
                    const big_c = sin_rot * sin_rot * x_curve + cos_rot * cos_rot * y_curve;

                    const a1 = big_a * d * d - big_b * b * d + big_c * b * b;
                    const b1 = big_b * (a * d + b * c) - 2.0 * (big_a * c * d + big_c * a * b);
                    const c1 = big_a * c * c - big_b * a * c + big_c * a * a;

                    const raw_angle = std.math.atan2(b1, a1 - c1) + PI;
                    const new_x_rot = @mod(raw_angle, PI) / 2.0;
                    const new_sin = @sin(new_x_rot);
                    const new_cos = @cos(new_x_rot);

                    cmd.rX = @abs(det) / @sqrt(a1 * new_cos * new_cos + b1 * new_sin * new_cos + c1 * new_sin * new_sin);
                    cmd.rY = @abs(det) / @sqrt(a1 * new_sin * new_sin - b1 * new_sin * new_cos + c1 * new_cos * new_cos);
                    cmd.xRot = (new_x_rot * 180.0) / PI;
                }
            }
            if (cmd.hasArc() and det < 0.0) {
                cmd.sweepFlag = if (cmd.sweepFlag == 0) 1 else 0;
            }
        }

        tr.advance(cmd.*);
    }
}

pub fn rotateCommands(commands: []SVGCommand, angle_rad: f64, x: f64, y: f64): !void {
    const s = @sin(angle_rad);
    const c = @cos(angle_rad);
    try matrixCommands(commands, c, s, -s, c, x - x * c + y * s, y - x * s - y * c);
}

pub fn translateCommands(commands: []SVGCommand, dx: f64, dy: f64): !void {
    try matrixCommands(commands, 1.0, 0.0, 0.0, 1.0, dx, dy);
}

pub fn scaleCommands(commands: []SVGCommand, sx: f64, sy: f64): !void {
    try matrixCommands(commands, sx, 0.0, 0.0, sy, 0.0, 0.0);
}

pub fn skewXCommands(commands: []SVGCommand, angle_rad: f64): !void {
    try matrixCommands(commands, 1.0, 0.0, @tan(angle_rad), 1.0, 0.0, 0.0);
}

pub fn skewYCommands(commands: []SVGCommand, angle_rad: f64): !void {
    try matrixCommands(commands, 1.0, @tan(angle_rad), 0.0, 1.0, 0.0, 0.0);
}

pub fn xAxisSymmetryCommands(commands: []SVGCommand, x_offset: f64): !void {
    try matrixCommands(commands, -1.0, 0.0, 0.0, 1.0, x_offset, 0.0);
}

pub fn yAxisSymmetryCommands(commands: []SVGCommand, y_offset: f64): !void {
    try matrixCommands(commands, 1.0, 0.0, 0.0, -1.0, 0.0, y_offset);
}

/// Convert all ARC commands into cubic Bezier `CURVE_TO` commands.
pub fn aToCCommands(alloc: std.mem.Allocator, commands: []const SVGCommand): ![]SVGCommand {
    let out: std.ArrayList(SVGCommand) = .empty;
    errdefer out.deinit(alloc);
    let tr = PathTracker{};

    for (cmd of commands) {
        try tr.ensureStart(cmd);
        if (cmd.cmd_type == ARC) {
            const x0 = if (cmd.relative) 0.0 else tr.prev_x;
            const y0 = if (cmd.relative) 0.0 else tr.prev_y;
            const curves = try a2c(alloc, cmd, x0, y0);
            defer { unsafe { alloc.free(curves); } }
            try out.appendSlice(alloc, curves);
        } else {
            try out.append(alloc, cmd);
        }
        tr.advance(cmd);
    }
    return try out.toOwnedSlice(alloc);
}

/// Populate `cX`, `cY`, `phi1`, `phi2` on all ARC commands in-place.
pub fn annotateArcsCommands(commands: []SVGCommand): !void {
    let tr = PathTracker{};
    for (i of 0..commands.len) {
        let cmd = &commands[i];
        try tr.ensureStart(cmd.*);
        if (cmd.cmd_type == ARC) {
            const x1 = if (cmd.relative) 0.0 else tr.prev_x;
            const y1 = if (cmd.relative) 0.0 else tr.prev_y;
            annotateArcCommand(cmd, x1, y1);
        }
        tr.advance(cmd.*);
    }
}

/// Compute tight geometric bounding box of a path (handling lines, Beziers, and elliptical arcs).
pub fn calculateBounds(alloc: std.mem.Allocator, commands: []const SVGCommand): !Bounds {
    let copy = try unsafe { alloc.dupe(SVGCommand, commands) };
    defer { unsafe { alloc.free(copy); } }

    try toAbsCommands(copy);
    try qtToCCommands(copy);
    try normalizeSTCommands(copy);

    let b = Bounds{
        minX: std.math.inf(f64),
        maxX: -std.math.inf(f64),
        minY: std.math.inf(f64),
        maxY: -std.math.inf(f64),
    };
    let tr = PathTracker{};

    for (i of 0..copy.len) {
        let c = copy[i];
        try tr.ensureStart(c);

        if ((c.cmd_type & DRAWING_COMMANDS) != 0) {
            if (tr.prev_x > b.maxX) b.maxX = tr.prev_x;
            if (tr.prev_x < b.minX) b.minX = tr.prev_x;
            if (tr.prev_y > b.maxY) b.maxY = tr.prev_y;
            if (tr.prev_y < b.minY) b.minY = tr.prev_y;
        }
        if ((c.cmd_type & HORIZ_LINE_TO) != 0) {
            if (c.x > b.maxX) b.maxX = c.x;
            if (c.x < b.minX) b.minX = c.x;
        }
        if ((c.cmd_type & VERT_LINE_TO) != 0) {
            if (c.y > b.maxY) b.maxY = c.y;
            if (c.y < b.minY) b.minY = c.y;
        }
        if ((c.cmd_type & LINE_TO) != 0) {
            if (c.x > b.maxX) b.maxX = c.x;
            if (c.x < b.minX) b.minX = c.x;
            if (c.y > b.maxY) b.maxY = c.y;
            if (c.y < b.minY) b.minY = c.y;
        }
        if ((c.cmd_type & CURVE_TO) != 0) {
            if (c.x > b.maxX) b.maxX = c.x;
            if (c.x < b.minX) b.minX = c.x;
            if (c.y > b.maxY) b.maxY = c.y;
            if (c.y < b.minY) b.minY = c.y;

            const xr = bezierRoot(tr.prev_x, c.x1, c.x2, c.x);
            for (t of xr.slice()) {
                if (t > 0.0 and t < 1.0) {
                    const vx = bezierAt(tr.prev_x, c.x1, c.x2, c.x, t);
                    if (vx > b.maxX) b.maxX = vx;
                    if (vx < b.minX) b.minX = vx;
                }
            }
            const yr = bezierRoot(tr.prev_y, c.y1, c.y2, c.y);
            for (t of yr.slice()) {
                if (t > 0.0 and t < 1.0) {
                    const vy = bezierAt(tr.prev_y, c.y1, c.y2, c.y, t);
                    if (vy > b.maxY) b.maxY = vy;
                    if (vy < b.minY) b.minY = vy;
                }
            }
        }
        if ((c.cmd_type & ARC) != 0) {
            if (c.x > b.maxX) b.maxX = c.x;
            if (c.x < b.minX) b.minX = c.x;
            if (c.y > b.maxY) b.maxY = c.y;
            if (c.y < b.minY) b.minY = c.y;

            annotateArcCommand(&c, tr.prev_x, tr.prev_y);
            const x_rot_rad = (c.xRot / 180.0) * PI;
            const x0 = @cos(x_rot_rad) * c.rX;
            const y0 = @sin(x_rot_rad) * c.rX;
            const x90 = -@sin(x_rot_rad) * c.rY;
            const y90 = @cos(x_rot_rad) * c.rY;

            const phi1 = c.phi1 ?? 0.0;
            const phi2 = c.phi2 ?? 0.0;
            const phi_min = if (phi1 < phi2) phi1 else if (phi2 < -180.0) phi2 + 360.0 else phi2;
            const phi_max = if (phi1 < phi2) phi2 else if (phi2 < -180.0) phi1 + 360.0 else phi1;

            const x_pts = intersectionUnitCircleLine(x90, -x0, 0.0);
            for (pt of x_pts.slice()) {
                let phi = std.math.atan2(pt.y, pt.x) * 180.0 / PI;
                if (phi < phi_min) phi += 360.0;
                if (phi > phi_min and phi < phi_max) {
                    const vx = arcAt(c.cX ?? 0.0, x0, x90, phi);
                    if (vx > b.maxX) b.maxX = vx;
                    if (vx < b.minX) b.minX = vx;
                }
            }
            const y_pts = intersectionUnitCircleLine(y90, -y0, 0.0);
            for (pt of y_pts.slice()) {
                let phi = std.math.atan2(pt.y, pt.x) * 180.0 / PI;
                if (phi < phi_min) phi += 360.0;
                if (phi > phi_min and phi < phi_max) {
                    const vy = arcAt(c.cY ?? 0.0, y0, y90, phi);
                    if (vy > b.maxY) b.maxY = vy;
                    if (vy < b.minY) b.minY = vy;
                }
            }
        }
        tr.advance(c);
    }

    return b;
}

/// Remove collinear intermediate line points, returning a newly allocated command slice.
pub fn removeCollinearCommands(alloc: std.mem.Allocator, commands: []const SVGCommand): ![]SVGCommand {
    if (commands.len <= 2) {
        return try unsafe { alloc.dupe(SVGCommand, commands) };
    }

    let copy = try unsafe { alloc.dupe(SVGCommand, commands) };
    defer { unsafe { alloc.free(copy); } }

    let points = try unsafe { alloc.alloc(Point, copy.len) };
    defer { unsafe { alloc.free(points); } }

    let tr = PathTracker{};
    for (i of 0..copy.len) {
        const cmd = copy[i];
        try tr.ensureStart(cmd);
        const px = if (cmd.hasX()) (if (cmd.relative) tr.prev_x + cmd.x else cmd.x) else tr.prev_x;
        const py = if (cmd.hasY()) (if (cmd.relative) tr.prev_y + cmd.y else cmd.y) else tr.prev_y;
        points[i] = Point{ x: px, y: py };
        tr.advance(cmd);
    }

    let results: std.ArrayList(SVGCommand) = .empty;
    errdefer results.deinit(alloc);
    let prev_point = points[0];
    try results.append(alloc, copy[0]);

    for (i of 1..copy.len) {
        const cmd = copy[i];
        if (i + 1 < copy.len and (cmd.cmd_type & LINE_COMMANDS) != 0 and (copy[i + 1].cmd_type & LINE_COMMANDS) != 0) {
            const next_point = points[i + 1];
            if (arePointsCollinear(prev_point, points[i], next_point)) {
                if (copy[i + 1].relative) {
                    if (copy[i + 1].hasX()) copy[i + 1].x = next_point.x - prev_point.x;
                    if (copy[i + 1].hasY()) copy[i + 1].y = next_point.y - prev_point.y;
                }
                continue;
            }
        }
        try results.append(alloc, cmd);
        prev_point = points[i];
    }

    return try results.toOwnedSlice(alloc);
}

fn reverseSubpath(alloc: std.mem.Allocator, sub: []const SVGCommand): ![]SVGCommand {
    const is_closed = sub.len > 0 and sub[sub.len - 1].cmd_type == CLOSE_PATH;
    const start_idx: usize = if (is_closed and sub.len >= 2) sub.len - 2 else sub.len - 1;

    let rev: std.ArrayList(SVGCommand) = .empty;
    errdefer rev.deinit(alloc);
    try rev.append(alloc, SVGCommand.moveTo(false, sub[start_idx].x, sub[start_idx].y));

    let i: usize = start_idx;
    while (i > 0) {
        const cur = sub[i];
        const prev = sub[i - 1];
        if (cur.relative) return SvgPathError.RelativeCommandNotSupported;

        if (cur.cmd_type == HORIZ_LINE_TO) {
            try rev.append(alloc, SVGCommand.horizLineTo(false, prev.x));
        } else if (cur.cmd_type == VERT_LINE_TO) {
            try rev.append(alloc, SVGCommand.vertLineTo(false, prev.y));
        } else if (cur.cmd_type == LINE_TO or cur.cmd_type == MOVE_TO) {
            try rev.append(alloc, SVGCommand.lineTo(false, prev.x, prev.y));
        } else if (cur.cmd_type == CURVE_TO) {
            try rev.append(alloc, SVGCommand.curveTo(false, cur.x2, cur.y2, cur.x1, cur.y1, prev.x, prev.y));
        } else {
            return SvgPathError.UnsupportedReverseCommand;
        }
        i -= 1;
    }

    if (is_closed) {
        try rev.append(alloc, SVGCommand.closePath());
    }
    return try rev.toOwnedSlice(alloc);
}

/// Reverse the order of absolute path commands (per subpath).
pub fn reversePathCommands(alloc: std.mem.Allocator, commands: []const SVGCommand, preserve_subpath_order: bool): ![]SVGCommand {
    if (commands.len < 2) {
        return try unsafe { alloc.dupe(SVGCommand, commands) };
    }

    let result: std.ArrayList(SVGCommand) = .empty;
    errdefer result.deinit(alloc);
    let processing = ManagedVec<SVGCommand>.init(alloc);

    let tr = PathTracker{};
    for (orig of commands) {
        try tr.ensureStart(orig);
        let cmd = orig;
        if (!cmd.hasX()) cmd.x = tr.prev_x;
        if (!cmd.hasY()) cmd.y = tr.prev_y;

        if (cmd.cmd_type == MOVE_TO and processing.items.len > 0) {
            const sub_rev = try reverseSubpath(alloc, processing.items);
            defer { unsafe { alloc.free(sub_rev); } }
            if (preserve_subpath_order) {
                try result.appendSlice(alloc, sub_rev);
            } else {
                try result.insertSlice(alloc, 0, sub_rev);
            }
            processing.clearRetainingCapacity();
        }
        try processing.push(cmd);
        tr.advance(orig);
    }

    if (processing.items.len > 0) {
        const sub_rev = try reverseSubpath(alloc, processing.items);
        defer { unsafe { alloc.free(sub_rev); } }
        if (preserve_subpath_order) {
            try result.appendSlice(alloc, sub_rev);
        } else {
            try result.insertSlice(alloc, 0, sub_rev);
        }
    }

    return try result.toOwnedSlice(alloc);
}
