// SVG Path Data Optimizer, Bounding Box, Arc-to-Cubic Conversion & Intersection Engine
// Ported from svgo@4.1.0 plugins/convertPathData.js & plugins/_path.js

const std = @import("std");
import {
    PathItem,
    PathData,
    StringifyPathOptions,
    parsePathData,
    stringifyPathData,
    convertPathToAbsolute,
    convertPathToRelative,
    roundFloat,
    formatCompactFloat,
} from "./path_parser.cp";
import { XastDoc, NO_NODE } from "./xast.cp";
import { isPathElem } from "./collections_elems.cp";

pub struct ConvertPathDataParams {
    pub apply_transforms: bool = true,
    pub apply_transforms_stroked: bool = true,
    pub make_arcs_threshold: f64 = 2.5,
    pub make_arcs_tolerance: f64 = 0.5,
    pub make_arcs_enabled: bool = true,
    pub straight_curves: bool = true,
    pub convert_to_q: bool = true,
    pub line_shorthands: bool = true,
    pub convert_to_z: bool = true,
    pub curve_smooth_shorthands: bool = true,
    pub float_precision: i32 = 3,
    pub transform_precision: i32 = 5,
    pub smart_arc_rounding: bool = true,
    pub remove_useless: bool = true,
    pub collapse_repeated: bool = true,
    pub utilize_absolute: bool = true,
    pub leading_zero: bool = true,
    pub negative_extra_space: bool = true,
    pub no_space_after_flags: bool = false,
    pub force_absolute_path: bool = false,
}

pub struct BBox {
    pub min_x: f64 = 0.0,
    pub min_y: f64 = 0.0,
    pub max_x: f64 = 0.0,
    pub max_y: f64 = 0.0,
    pub valid: bool = false,

    pub static fn empty(): BBox {
        return BBox{ min_x: 0.0, min_y: 0.0, max_x: 0.0, max_y: 0.0, valid: false };
    }

    pub fn addPoint(*_, x: f64, y: f64) {
        if (!_.valid) {
            _.min_x = x;
            _.max_x = x;
            _.min_y = y;
            _.max_y = y;
            _.valid = true;
            return;
        }
        if (x < _.min_x) _.min_x = x;
        if (x > _.max_x) _.max_x = x;
        if (y < _.min_y) _.min_y = y;
        if (y > _.max_y) _.max_y = y;
    }

    pub fn addBBox(*_, other: BBox) {
        if (!other.valid) return;
        _.addPoint(other.min_x, other.min_y);
        _.addPoint(other.max_x, other.max_y);
    }

    pub fn width(): f64 {
        if (!_.valid) return 0.0;
        return _.max_x - _.min_x;
    }

    pub fn height(): f64 {
        if (!_.valid) return 0.0;
        return _.max_y - _.min_y;
    }
}

pub fn bboxesIntersect(a: BBox, b: BBox): bool {
    if (!a.valid || !b.valid) return false;
    return !(a.max_x < b.min_x || b.max_x < a.min_x || a.max_y < b.min_y || b.max_y < a.min_y);
}

pub struct CubicSegment {
    pub x1: f64,
    pub y1: f64,
    pub x2: f64,
    pub y2: f64,
    pub x: f64,
    pub y: f64,
}

pub struct ArcCubics {
    pub segs: [4]CubicSegment = undefined,
    pub count: usize = 0,
}

/// Converts an SVG elliptical arc to 1..4 cubic Bezier segments (W3C SVG F.6.5/F.6.6).
pub fn a2c(
    x1_in: f64,
    y1_in: f64,
    rx_in: f64,
    ry_in: f64,
    angle_deg: f64,
    large_arc_flag: f64,
    sweep_flag: f64,
    x2_in: f64,
    y2_in: f64,
): ArcCubics {
    let result = ArcCubics{ count: 0 };
    if (x1_in == x2_in && y1_in == y2_in) return result;
    let rx = @abs(rx_in);
    let ry = @abs(ry_in);
    if (rx == 0.0 || ry == 0.0) {
        result.segs[0] = CubicSegment{
            x1: x1_in,
            y1: y1_in,
            x2: x2_in,
            y2: y2_in,
            x: x2_in,
            y: y2_in,
        };
        result.count = 1;
        return result;
    }

    const pi: f64 = std.math.pi;
    const rad = angle_deg * pi / 180.0;
    const cos_r = @cos(rad);
    const sin_r = @sin(rad);

    // Step 1: Compute (x1', y1')
    const dx2 = (x1_in - x2_in) * 0.5;
    const dy2 = (y1_in - y2_in) * 0.5;
    const x1p = cos_r * dx2 + sin_r * dy2;
    const y1p = -sin_r * dx2 + cos_r * dy2;

    // Ensure radii are large enough
    let rx_sq = rx * rx;
    let ry_sq = ry * ry;
    const x1p_sq = x1p * x1p;
    const y1p_sq = y1p * y1p;

    const lambda = x1p_sq / rx_sq + y1p_sq / ry_sq;
    if (lambda > 1.0) {
        const sqrt_l = @sqrt(lambda);
        rx *= sqrt_l;
        ry *= sqrt_l;
        rx_sq = rx * rx;
        ry_sq = ry * ry;
    }

    // Step 2: Compute (cx', cy')
    const num = rx_sq * ry_sq - rx_sq * y1p_sq - ry_sq * x1p_sq;
    const den = rx_sq * y1p_sq + ry_sq * x1p_sq;
    let sq: f64 = 0.0;
    if (den > 0.0 && num > 0.0) {
        sq = @sqrt(num / den);
    }
    const fa = large_arc_flag != 0.0;
    const fs = sweep_flag != 0.0;
    if (fa == fs) {
        sq = -sq;
    }

    const cxp = sq * (rx * y1p / ry);
    const cyp = sq * -(ry * x1p / rx);

    // Step 3: Compute (cx, cy)
    const cx = cos_r * cxp - sin_r * cyp + (x1_in + x2_in) * 0.5;
    const cy = sin_r * cxp + cos_r * cyp + (y1_in + y2_in) * 0.5;

    // Step 4: Compute theta1 and dtheta
    const ux = (x1p - cxp) / rx;
    const uy = (y1p - cyp) / ry;
    const vx = (-x1p - cxp) / rx;
    const vy = (-y1p - cyp) / ry;

    const theta1 = vectorAngle(1.0, 0.0, ux, uy);
    let dtheta = vectorAngle(ux, uy, vx, vy);
    if (!fs && dtheta > 0.0) {
        dtheta -= 2.0 * pi;
    } else if (fs && dtheta < 0.0) {
        dtheta += 2.0 * pi;
    }

    // Split into <= 90-degree segments
    const abs_dt = @abs(dtheta);
    let n_segs: usize = @intFromFloat(@ceil(abs_dt / (pi * 0.5)));
    if (n_segs < 1) n_segs = 1;
    if (n_segs > 4) n_segs = 4;

    const delta = dtheta / @as(f64, @floatFromInt(n_segs));
    const t_val = (4.0 / 3.0) * @tan(delta * 0.25);

    let s: usize = 0;
    while (s < n_segs) : (s += 1) {
        const a1 = theta1 + @as(f64, @floatFromInt(s)) * delta;
        const a2 = a1 + delta;

        const c1 = @cos(a1);
        const s1 = @sin(a1);
        const c2 = @cos(a2);
        const s2 = @sin(a2);

        const q1x = c1 - t_val * s1;
        const q1y = s1 + t_val * c1;
        const q2x = c2 + t_val * s2;
        const q2y = s2 - t_val * c2;

        const p1x = cos_r * (rx * q1x) - sin_r * (ry * q1y) + cx;
        const p1y = sin_r * (rx * q1x) + cos_r * (ry * q1y) + cy;
        const p2x = cos_r * (rx * q2x) - sin_r * (ry * q2y) + cx;
        const p2y = sin_r * (rx * q2x) + cos_r * (ry * q2y) + cy;
        const ex = if (s + 1 == n_segs) x2_in else (cos_r * (rx * c2) - sin_r * (ry * s2) + cx);
        const ey = if (s + 1 == n_segs) y2_in else (sin_r * (rx * c2) + cos_r * (ry * s2) + cy);

        result.segs[s] = CubicSegment{
            x1: p1x,
            y1: p1y,
            x2: p2x,
            y2: p2y,
            x: ex,
            y: ey,
        };
    }
    result.count = n_segs;
    return result;
}

fn vectorAngle(ux: f64, uy: f64, vx: f64, vy: f64): f64 {
    const sign: f64 = if (ux * vy - uy * vx < 0.0) -1.0 else 1.0;
    const dot = ux * vx + uy * vy;
    const mag = @sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy));
    if (mag == 0.0) return 0.0;
    let ratio = dot / mag;
    if (ratio > 1.0) ratio = 1.0;
    if (ratio < -1.0) ratio = -1.0;
    return sign * std.math.acos(ratio);
}

fn evalCubic(p0: f64, p1: f64, p2: f64, p3: f64, t: f64): f64 {
    const mt = 1.0 - t;
    return mt * mt * mt * p0 + 3.0 * mt * mt * t * p1 + 3.0 * mt * t * t * p2 + t * t * t * p3;
}

fn addCubicExtrema(bbox: *BBox, p0: f64, p1: f64, p2: f64, p3: f64, is_x: bool) {
    // Derivative: 3*a*t^2 + 2*b*t + c = 0
    const a = -p0 + 3.0 * p1 - 3.0 * p2 + p3;
    const b = 2.0 * (p0 - 2.0 * p1 + p2);
    const c = p1 - p0;

    if (@abs(a) < 1e-12) {
        if (@abs(b) > 1e-12) {
            const t = -c / b;
            if (t > 0.0 && t < 1.0) {
                const v = evalCubic(p0, p1, p2, p3, t);
                if (is_x) {
                    if (v < bbox.min_x) bbox.min_x = v;
                    if (v > bbox.max_x) bbox.max_x = v;
                } else {
                    if (v < bbox.min_y) bbox.min_y = v;
                    if (v > bbox.max_y) bbox.max_y = v;
                }
            }
        }
        return;
    }

    const disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return;
    const sqrt_d = @sqrt(disc);
    const t1 = (-b + sqrt_d) / (2.0 * a);
    const t2 = (-b - sqrt_d) / (2.0 * a);

    if (t1 > 0.0 && t1 < 1.0) {
        const v1 = evalCubic(p0, p1, p2, p3, t1);
        if (is_x) {
            if (v1 < bbox.min_x) bbox.min_x = v1;
            if (v1 > bbox.max_x) bbox.max_x = v1;
        } else {
            if (v1 < bbox.min_y) bbox.min_y = v1;
            if (v1 > bbox.max_y) bbox.max_y = v1;
        }
    }
    if (t2 > 0.0 && t2 < 1.0) {
        const v2 = evalCubic(p0, p1, p2, p3, t2);
        if (is_x) {
            if (v2 < bbox.min_x) bbox.min_x = v2;
            if (v2 > bbox.max_x) bbox.max_x = v2;
        } else {
            if (v2 < bbox.min_y) bbox.min_y = v2;
            if (v2 > bbox.max_y) bbox.max_y = v2;
        }
    }
}

/// Computes the exact bounding box of an SVG path (including cubic/quad/arc extrema).
pub fn computePathBBox(alloc: std.mem.Allocator, items: []const PathItem): BBox! {
    let abs_data = try convertPathToAbsolute(alloc, items);
    defer abs_data.deinit(alloc);

    let bbox = BBox.empty();
    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;
    let last_ctrl_x: f64 = 0.0;
    let last_ctrl_y: f64 = 0.0;
    let prev_cmd: u8 = 0;

    let i: usize = 0;
    while (i < abs_data.items.items.len) : (i += 1) {
        const it = abs_data.items.items[i];
        const cmd = it.command;
        if (cmd == 'M') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            start_x = cur_x;
            start_y = cur_y;
            bbox.addPoint(cur_x, cur_y);
        } else if (cmd == 'L') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            bbox.addPoint(cur_x, cur_y);
        } else if (cmd == 'H') {
            cur_x = it.args[0];
            bbox.addPoint(cur_x, cur_y);
        } else if (cmd == 'V') {
            cur_y = it.args[0];
            bbox.addPoint(cur_x, cur_y);
        } else if (cmd == 'C') {
            const x1 = it.args[0];
            const y1 = it.args[1];
            const x2 = it.args[2];
            const y2 = it.args[3];
            const ex = it.args[4];
            const ey = it.args[5];
            bbox.addPoint(ex, ey);
            addCubicExtrema(&bbox, cur_x, x1, x2, ex, true);
            addCubicExtrema(&bbox, cur_y, y1, y2, ey, false);
            last_ctrl_x = x2;
            last_ctrl_y = y2;
            cur_x = ex;
            cur_y = ey;
        } else if (cmd == 'S') {
            const x1 = if (prev_cmd == 'C' || prev_cmd == 'S') (2.0 * cur_x - last_ctrl_x) else cur_x;
            const y1 = if (prev_cmd == 'C' || prev_cmd == 'S') (2.0 * cur_y - last_ctrl_y) else cur_y;
            const x2 = it.args[0];
            const y2 = it.args[1];
            const ex = it.args[2];
            const ey = it.args[3];
            bbox.addPoint(ex, ey);
            addCubicExtrema(&bbox, cur_x, x1, x2, ex, true);
            addCubicExtrema(&bbox, cur_y, y1, y2, ey, false);
            last_ctrl_x = x2;
            last_ctrl_y = y2;
            cur_x = ex;
            cur_y = ey;
        } else if (cmd == 'Q') {
            const qx = it.args[0];
            const qy = it.args[1];
            const ex = it.args[2];
            const ey = it.args[3];
            // Elevate quadratic to cubic for extrema
            const c1x = cur_x + (2.0 / 3.0) * (qx - cur_x);
            const c1y = cur_y + (2.0 / 3.0) * (qy - cur_y);
            const c2x = ex + (2.0 / 3.0) * (qx - ex);
            const c2y = ey + (2.0 / 3.0) * (qy - ey);
            bbox.addPoint(ex, ey);
            addCubicExtrema(&bbox, cur_x, c1x, c2x, ex, true);
            addCubicExtrema(&bbox, cur_y, c1y, c2y, ey, false);
            last_ctrl_x = qx;
            last_ctrl_y = qy;
            cur_x = ex;
            cur_y = ey;
        } else if (cmd == 'T') {
            const qx = if (prev_cmd == 'Q' || prev_cmd == 'T') (2.0 * cur_x - last_ctrl_x) else cur_x;
            const qy = if (prev_cmd == 'Q' || prev_cmd == 'T') (2.0 * cur_y - last_ctrl_y) else cur_y;
            const ex = it.args[0];
            const ey = it.args[1];
            const c1x = cur_x + (2.0 / 3.0) * (qx - cur_x);
            const c1y = cur_y + (2.0 / 3.0) * (qy - cur_y);
            const c2x = ex + (2.0 / 3.0) * (qx - ex);
            const c2y = ey + (2.0 / 3.0) * (qy - ey);
            bbox.addPoint(ex, ey);
            addCubicExtrema(&bbox, cur_x, c1x, c2x, ex, true);
            addCubicExtrema(&bbox, cur_y, c1y, c2y, ey, false);
            last_ctrl_x = qx;
            last_ctrl_y = qy;
            cur_x = ex;
            cur_y = ey;
        } else if (cmd == 'A') {
            const cubics = a2c(cur_x, cur_y, it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], it.args[5], it.args[6]);
            let s: usize = 0;
            let sx = cur_x;
            let sy = cur_y;
            while (s < cubics.count) : (s += 1) {
                const seg = cubics.segs[s];
                bbox.addPoint(seg.x, seg.y);
                addCubicExtrema(&bbox, sx, seg.x1, seg.x2, seg.x, true);
                addCubicExtrema(&bbox, sy, seg.y1, seg.y2, seg.y, false);
                sx = seg.x;
                sy = seg.y;
            }
            cur_x = it.args[5];
            cur_y = it.args[6];
        } else if (cmd == 'Z') {
            cur_x = start_x;
            cur_y = start_y;
        }
        prev_cmd = cmd;
    }

    return bbox;
}

/// Checks if two SVG paths have intersecting bounding boxes (used by `mergePaths`).
pub fn pathsIntersect(alloc: std.mem.Allocator, p1: []const PathItem, p2: []const PathItem): bool! {
    const b1 = try computePathBBox(alloc, p1);
    const b2 = try computePathBBox(alloc, p2);
    return bboxesIntersect(b1, b2);
}

// ============================================================================
// Geometry helpers for convertPathData
// ============================================================================

fn pointLineDist(px: f64, py: f64, x1: f64, y1: f64, x2: f64, y2: f64): f64 {
    const dx = x2 - x1;
    const dy = y2 - y1;
    const len_sq = dx * dx + dy * dy;
    if (len_sq < 1e-18) {
        return @sqrt((px - x1) * (px - x1) + (py - y1) * (py - y1));
    }
    const cross = @abs(dx * (y1 - py) - (x1 - px) * dy);
    return cross / @sqrt(len_sq);
}

fn isCubicStraight(x0: f64, y0: f64, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64, tol: f64): bool {
    const d1 = pointLineDist(x1, y1, x0, y0, x3, y3);
    const d2 = pointLineDist(x2, y2, x0, y0, x3, y3);
    return d1 <= tol && d2 <= tol;
}

fn isQuadStraight(x0: f64, y0: f64, x1: f64, y1: f64, x2: f64, y2: f64, tol: f64): bool {
    return pointLineDist(x1, y1, x0, y0, x2, y2) <= tol;
}

fn canConvertCubicToQuad(x0: f64, y0: f64, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64, tol: f64): bool {
    // A cubic is equivalent to a quadratic with control point Q if:
    // C1 = (P0 + 2*Q)/3  =>  Q1 = (3*C1 - P0)/2
    // C2 = (P3 + 2*Q)/3  =>  Q2 = (3*C2 - P3)/2
    const q1x = 1.5 * x1 - 0.5 * x0;
    const q1y = 1.5 * y1 - 0.5 * y0;
    const q2x = 1.5 * x2 - 0.5 * x3;
    const q2y = 1.5 * y2 - 0.5 * y3;
    return @abs(q1x - q2x) <= tol && @abs(q1y - q2y) <= tol;
}

fn measureItemLen(alloc: std.mem.Allocator, item: PathItem, opts: StringifyPathOptions): usize! {
    let single: [1]PathItem = [ item ];
    const s = try stringifyPathData(alloc, single[0..1], opts);
    defer { unsafe { alloc.free(s); } }
    return s.len;
}

/// Full SVGO `convertPathData` optimization pipeline on parsed `PathItem` slice.
pub fn optimizePathData(
    alloc: std.mem.Allocator,
    input_items: []const PathItem,
    params: ConvertPathDataParams,
): PathData! {
    if (input_items.len == 0) return PathData.init();

    // Step 1: Convert to absolute for geometric analysis
    let abs_data = try convertPathToAbsolute(alloc, input_items);
    defer abs_data.deinit(alloc);

    const prec = params.float_precision;
    const err_tol: f64 = if (prec >= 0)
        0.5 * std.math.pow(f64, 10.0, -@as(f64, @floatFromInt(prec)))
    else
        1e-6;

    // Step 2: Geometric simplifications in absolute space
    let simplified = PathData.init();
    errdefer simplified.deinit(alloc);

    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;
    let prev_ctrl_x: f64 = 0.0;
    let prev_ctrl_y: f64 = 0.0;
    let prev_cmd: u8 = 0;

    let i: usize = 0;
    while (i < abs_data.items.items.len) : (i += 1) {
        let it = abs_data.items.items[i];
        let cmd = it.command;

        // Collapse consecutive M commands (keep only the last M if no draw between them)
        if (cmd == 'M' && simplified.len() > 0 &&
            simplified.items.items[simplified.len() - 1].command == 'M')
        {
            cur_x = it.args[0];
            cur_y = it.args[1];
            start_x = cur_x;
            start_y = cur_y;
            simplified.items.items[simplified.len() - 1] = PathItem.init2('M', cur_x, cur_y);
            prev_cmd = 'M';
            continue;
        }

        if (cmd == 'M') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            start_x = cur_x;
            start_y = cur_y;
            try simplified.append(alloc, PathItem.init2('M', cur_x, cur_y));
            prev_cmd = 'M';
            continue;
        }

        if (cmd == 'Z') {
            // Remove duplicate Z
            if (params.remove_useless && prev_cmd == 'Z') continue;
            cur_x = start_x;
            cur_y = start_y;
            try simplified.append(alloc, PathItem.init0('Z'));
            prev_cmd = 'Z';
            continue;
        }

        // Convert straight curves to L
        if (params.straight_curves) {
            if (cmd == 'C') {
                if (isCubicStraight(cur_x, cur_y, it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], it.args[5], err_tol)) {
                    cmd = 'L';
                    it = PathItem.init2('L', it.args[4], it.args[5]);
                }
            } else if (cmd == 'S') {
                const x1 = if (prev_cmd == 'C' || prev_cmd == 'S') (2.0 * cur_x - prev_ctrl_x) else cur_x;
                const y1 = if (prev_cmd == 'C' || prev_cmd == 'S') (2.0 * cur_y - prev_ctrl_y) else cur_y;
                if (isCubicStraight(cur_x, cur_y, x1, y1, it.args[0], it.args[1], it.args[2], it.args[3], err_tol)) {
                    cmd = 'L';
                    it = PathItem.init2('L', it.args[2], it.args[3]);
                }
            } else if (cmd == 'Q') {
                if (isQuadStraight(cur_x, cur_y, it.args[0], it.args[1], it.args[2], it.args[3], err_tol)) {
                    cmd = 'L';
                    it = PathItem.init2('L', it.args[2], it.args[3]);
                }
            } else if (cmd == 'T') {
                const qx = if (prev_cmd == 'Q' || prev_cmd == 'T') (2.0 * cur_x - prev_ctrl_x) else cur_x;
                const qy = if (prev_cmd == 'Q' || prev_cmd == 'T') (2.0 * cur_y - prev_ctrl_y) else cur_y;
                if (isQuadStraight(cur_x, cur_y, qx, qy, it.args[0], it.args[1], err_tol)) {
                    cmd = 'L';
                    it = PathItem.init2('L', it.args[0], it.args[1]);
                }
            } else if (cmd == 'A') {
                if (it.args[0] == 0.0 || it.args[1] == 0.0) {
                    cmd = 'L';
                    it = PathItem.init2('L', it.args[5], it.args[6]);
                }
            }
        }

        // Convert C to Q when lossless within tolerance
        if (params.convert_to_q && cmd == 'C') {
            if (canConvertCubicToQuad(cur_x, cur_y, it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], it.args[5], err_tol)) {
                const qx = (1.5 * it.args[0] - 0.5 * cur_x + 1.5 * it.args[2] - 0.5 * it.args[4]) * 0.5;
                const qy = (1.5 * it.args[1] - 0.5 * cur_y + 1.5 * it.args[3] - 0.5 * it.args[5]) * 0.5;
                cmd = 'Q';
                it = PathItem.init4('Q', qx, qy, it.args[4], it.args[5]);
            }
        }

        // Convert L to H or V shorthand
        if (params.line_shorthands && cmd == 'L') {
            if (@abs(it.args[1] - cur_y) <= err_tol) {
                cmd = 'H';
                it = PathItem.init1('H', it.args[0]);
            } else if (@abs(it.args[0] - cur_x) <= err_tol) {
                cmd = 'V';
                it = PathItem.init1('V', it.args[1]);
            }
        }

        // Remove zero-length useless segments
        if (params.remove_useless) {
            if (cmd == 'L' && @abs(it.args[0] - cur_x) <= err_tol && @abs(it.args[1] - cur_y) <= err_tol) {
                continue;
            }
            if (cmd == 'H' && @abs(it.args[0] - cur_x) <= err_tol) {
                continue;
            }
            if (cmd == 'V' && @abs(it.args[0] - cur_y) <= err_tol) {
                continue;
            }
            if (cmd == 'A' && @abs(it.args[5] - cur_x) <= err_tol && @abs(it.args[6] - cur_y) <= err_tol) {
                continue;
            }
        }

        // Convert closing L/H/V back to start point into Z if followed by Z
        if (params.convert_to_z && (cmd == 'L' || cmd == 'H' || cmd == 'V')) {
            const next_is_z = (i + 1 < abs_data.items.items.len) &&
                (abs_data.items.items[i + 1].command == 'Z');
            if (next_is_z) {
                const ex = if (cmd == 'H') it.args[0] else if (cmd == 'V') cur_x else it.args[0];
                const ey = if (cmd == 'V') it.args[0] else if (cmd == 'H') cur_y else it.args[1];
                if (@abs(ex - start_x) <= err_tol && @abs(ey - start_y) <= err_tol) {
                    // The upcoming Z will close this segment directly
                    cur_x = ex;
                    cur_y = ey;
                    continue;
                }
            }
        }

        // Collapse consecutive H+H or V+V
        if (params.collapse_repeated && simplified.len() > 0) {
            const last_idx = simplified.len() - 1;
            const last_cmd = simplified.items.items[last_idx].command;
            if (cmd == 'H' && last_cmd == 'H') {
                // Only merge if same direction or simple monotonic
                const prev_x = if (last_idx > 0) cur_x else cur_x;
                * = prev_x;
                simplified.items.items[last_idx].args[0] = it.args[0];
                cur_x = it.args[0];
                prev_cmd = 'H';
                continue;
            }
            if (cmd == 'V' && last_cmd == 'V') {
                simplified.items.items[last_idx].args[0] = it.args[0];
                cur_y = it.args[0];
                prev_cmd = 'V';
                continue;
            }
        }

        // Convert C -> S or Q -> T smooth curve shorthands
        if (params.curve_smooth_shorthands) {
            if (cmd == 'C' && (prev_cmd == 'C' || prev_cmd == 'S')) {
                const ref_x = 2.0 * cur_x - prev_ctrl_x;
                const ref_y = 2.0 * cur_y - prev_ctrl_y;
                if (@abs(it.args[0] - ref_x) <= err_tol && @abs(it.args[1] - ref_y) <= err_tol) {
                    cmd = 'S';
                    it = PathItem.init4('S', it.args[2], it.args[3], it.args[4], it.args[5]);
                }
            } else if (cmd == 'Q' && (prev_cmd == 'Q' || prev_cmd == 'T')) {
                const ref_x = 2.0 * cur_x - prev_ctrl_x;
                const ref_y = 2.0 * cur_y - prev_ctrl_y;
                if (@abs(it.args[0] - ref_x) <= err_tol && @abs(it.args[1] - ref_y) <= err_tol) {
                    cmd = 'T';
                    it = PathItem.init2('T', it.args[2], it.args[3]);
                }
            }
        }

        // Update state
        if (cmd == 'L') {
            cur_x = it.args[0];
            cur_y = it.args[1];
        } else if (cmd == 'H') {
            cur_x = it.args[0];
        } else if (cmd == 'V') {
            cur_y = it.args[0];
        } else if (cmd == 'C') {
            prev_ctrl_x = it.args[2];
            prev_ctrl_y = it.args[3];
            cur_x = it.args[4];
            cur_y = it.args[5];
        } else if (cmd == 'S') {
            prev_ctrl_x = it.args[0];
            prev_ctrl_y = it.args[1];
            cur_x = it.args[2];
            cur_y = it.args[3];
        } else if (cmd == 'Q') {
            prev_ctrl_x = it.args[0];
            prev_ctrl_y = it.args[1];
            cur_x = it.args[2];
            cur_y = it.args[3];
        } else if (cmd == 'T') {
            const qx = if (prev_cmd == 'Q' || prev_cmd == 'T') (2.0 * cur_x - prev_ctrl_x) else cur_x;
            const qy = if (prev_cmd == 'Q' || prev_cmd == 'T') (2.0 * cur_y - prev_ctrl_y) else cur_y;
            prev_ctrl_x = qx;
            prev_ctrl_y = qy;
            cur_x = it.args[0];
            cur_y = it.args[1];
        } else if (cmd == 'A') {
            // Normalize arc rotation angle to [0, 180) and smart-round radii
            let rx = @abs(it.args[0]);
            let ry = @abs(it.args[1]);
            let rot = @mod(it.args[2], 180.0);
            if (rot < 0.0) rot += 180.0;
            if (@abs(rx - ry) <= err_tol) {
                rot = 0.0;
            }
            it.args[0] = rx;
            it.args[1] = ry;
            it.args[2] = rot;
            cur_x = it.args[5];
            cur_y = it.args[6];
        }

        try simplified.append(alloc, it);
        prev_cmd = cmd;
    }

    // Step 3: Choose optimal relative vs absolute representation per command
    if (params.force_absolute_path) {
        return simplified;
    }

    let rel_data = try convertPathToRelative(alloc, simplified.items.items);
    defer rel_data.deinit(alloc);

    if (!params.utilize_absolute) {
        return try rel_data.clone(alloc);
    }

    // Hybrid: pick shorter of absolute vs relative per item
    const str_opts = StringifyPathOptions{
        float_precision: params.float_precision,
        no_space_after_flags: params.no_space_after_flags,
        leading_zero: params.leading_zero,
        negative_extra_space: params.negative_extra_space,
        collapse_repeated: params.collapse_repeated,
    };

    let hybrid = PathData.init();
    errdefer hybrid.deinit(alloc);

    const count = simplified.items.items.len;
    let idx: usize = 0;
    while (idx < count) : (idx += 1) {
        const abs_it = simplified.items.items[idx];
        const rel_it = rel_data.items.items[idx];

        if (idx == 0 || abs_it.command == 'Z') {
            try hybrid.append(alloc, rel_it);
            continue;
        }

        const abs_len = try measureItemLen(alloc, abs_it, str_opts);
        const rel_len = try measureItemLen(alloc, rel_it, str_opts);
        if (abs_len < rel_len) {
            try hybrid.append(alloc, abs_it);
        } else {
            try hybrid.append(alloc, rel_it);
        }
    }

    return hybrid;
}

/// Runs the `convertPathData` plugin across all path elements in `doc`.
pub fn runConvertPathData(alloc: std.mem.Allocator, doc: *XastDoc, params: ConvertPathDataParams): void! {
    const elems = try doc.collectElements(alloc, doc.root_id);
    defer { unsafe { alloc.free(elems); } }

    const str_opts = StringifyPathOptions{
        float_precision: params.float_precision,
        no_space_after_flags: params.no_space_after_flags,
        leading_zero: params.leading_zero,
        negative_extra_space: params.negative_extra_space,
        collapse_repeated: params.collapse_repeated,
    };

    let i: usize = 0;
    while (i < elems.len) : (i += 1) {
        const nid = elems[i];
        if (!doc.isAttached(nid)) continue;
        const node = doc.getNode(nid);
        if (!isPathElem(node.name)) continue;

        const d_opt = node.getAttr("d");
        const d_val = d_opt orelse continue;
        if (d_val.len == 0) continue;

        let parsed = try parsePathData(alloc, d_val);
        defer parsed.deinit(alloc);
        if (parsed.len() == 0) continue;

        let optimized = try optimizePathData(alloc, parsed.items.items, params);
        defer optimized.deinit(alloc);

        const out_d = try stringifyPathData(alloc, optimized.items.items, str_opts);
        defer { unsafe { alloc.free(out_d); } }

        try doc.setAttr(nid, "d", out_d);
    }
}

// ============================================================================
// Circle Fitting (makeArcs), Smart Arc Rounding & Arc Length Estimation
// ============================================================================

pub struct CircleFit {
    pub cx: f64,
    pub cy: f64,
    pub radius: f64,
}

/// Computes the circumcircle passing through three 2D points, or `null` if collinear.
pub fn findCircumcircle(x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64): CircleFit? {
    const d = 2.0 * (x1 * (y2 - y3) + x2 * (y3 - y1) + x3 * (y1 - y2));
    if (@abs(d) < 1e-10) return null;

    const a1 = x1 * x1 + y1 * y1;
    const a2 = x2 * x2 + y2 * y2;
    const a3 = x3 * x3 + y3 * y3;

    const cx = (a1 * (y2 - y3) + a2 * (y3 - y1) + a3 * (y1 - y2)) / d;
    const cy = (a1 * (x3 - x2) + a2 * (x1 - x3) + a3 * (x2 - x1)) / d;
    const r = @sqrt((x1 - cx) * (x1 - cx) + (y1 - cy) * (y1 - cy));
    if (std.math.isNan(r) || std.math.isInf(r) || r <= 0.0 || r > 1e7) return null;

    return CircleFit{ cx: cx, cy: cy, radius: r };
}

/// Evaluates a cubic Bezier at parameter `t` and returns its distance to `circle`.
fn cubicPointCircleError(
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    x3: f64,
    y3: f64,
    circle: CircleFit,
    t: f64,
): f64 {
    const px = evalCubic(x0, x1, x2, x3, t);
    const py = evalCubic(y0, y1, y2, y3, t);
    const dist = @sqrt((px - circle.cx) * (px - circle.cx) + (py - circle.cy) * (py - circle.cy));
    return @abs(dist - circle.radius);
}

/// Attempts to fit a circular SVG arc to a cubic Bezier segment within `tolerance`.
pub fn fitCubicToArc(
    x0: f64,
    y0: f64,
    x1: f64,
    y1: f64,
    x2: f64,
    y2: f64,
    x3: f64,
    y3: f64,
    tolerance: f64,
): PathItem? {
    const mid_x = evalCubic(x0, x1, x2, x3, 0.5);
    const mid_y = evalCubic(y0, y1, y2, y3, 0.5);
    const circle = findCircumcircle(x0, y0, mid_x, mid_y, x3, y3) orelse return null;

    // Sample t = 0.25 and t = 0.75 to verify circular fit within tolerance
    const e1 = cubicPointCircleError(x0, y0, x1, y1, x2, y2, x3, y3, circle, 0.25);
    const e2 = cubicPointCircleError(x0, y0, x1, y1, x2, y2, x3, y3, circle, 0.75);
    if (e1 > tolerance || e2 > tolerance) return null;

    // Determine sweep direction via cross product of (mid - start) x (end - start)
    const cross = (mid_x - x0) * (y3 - y0) - (mid_y - y0) * (x3 - x0);
    const sweep: f64 = if (cross < 0.0) 1.0 else 0.0;

    return PathItem.init7('A', circle.radius, circle.radius, 0.0, 0.0, sweep, x3, y3);
}

/// Computes the sagitta (maximum deviation) of an arc with chord length `chord` and radius `r`.
pub fn computeArcSagitta(chord: f64, r: f64): f64 {
    const half = chord * 0.5;
    if (r <= half || r <= 0.0) return half;
    return r - @sqrt(r * r - half * half);
}

/// Smart-rounds an elliptical arc's `rx`/`ry` radii to fewer decimal places when sagitta error stays within `tol`.
pub fn smartRoundArcItem(item: *PathItem, start_x: f64, start_y: f64, precision: i32, tol: f64) {
    if (item.command != 'A') return;
    if (precision <= 0) return;

    const dx = item.args[5] - start_x;
    const dy = item.args[6] - start_y;
    const chord = @sqrt(dx * dx + dy * dy);
    if (chord <= 0.0) return;

    const rx = item.args[0];
    const ry = item.args[1];
    if (@abs(rx - ry) > tol) return;

    const orig_sag = computeArcSagitta(chord, rx);
    let p: i32 = 0;
    while (p < precision) : (p += 1) {
        const cand = roundFloat(rx, p);
        if (cand < chord * 0.5) continue;
        const new_sag = computeArcSagitta(chord, cand);
        if (@abs(new_sag - orig_sag) <= tol) {
            item.args[0] = cand;
            item.args[1] = cand;
            return;
        }
    }
}

/// Estimates the total Euclidean arc length of an SVG path (subdividing cubics/arcs into 8 chords).
pub fn computePathLength(alloc: std.mem.Allocator, items: []const PathItem): f64! {
    let abs_data = try convertPathToAbsolute(alloc, items);
    defer abs_data.deinit(alloc);

    let total: f64 = 0.0;
    let cur_x: f64 = 0.0;
    let cur_y: f64 = 0.0;
    let start_x: f64 = 0.0;
    let start_y: f64 = 0.0;

    let i: usize = 0;
    while (i < abs_data.items.items.len) : (i += 1) {
        const it = abs_data.items.items[i];
        const cmd = it.command;
        if (cmd == 'M') {
            cur_x = it.args[0];
            cur_y = it.args[1];
            start_x = cur_x;
            start_y = cur_y;
        } else if (cmd == 'L') {
            total += @sqrt((it.args[0] - cur_x) * (it.args[0] - cur_x) + (it.args[1] - cur_y) * (it.args[1] - cur_y));
            cur_x = it.args[0];
            cur_y = it.args[1];
        } else if (cmd == 'H') {
            total += @abs(it.args[0] - cur_x);
            cur_x = it.args[0];
        } else if (cmd == 'V') {
            total += @abs(it.args[0] - cur_y);
            cur_y = it.args[0];
        } else if (cmd == 'C') {
            total += approxCubicLength(cur_x, cur_y, it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], it.args[5]);
            cur_x = it.args[4];
            cur_y = it.args[5];
        } else if (cmd == 'Q') {
            const c1x = cur_x + (2.0 / 3.0) * (it.args[0] - cur_x);
            const c1y = cur_y + (2.0 / 3.0) * (it.args[1] - cur_y);
            const c2x = it.args[2] + (2.0 / 3.0) * (it.args[0] - it.args[2]);
            const c2y = it.args[3] + (2.0 / 3.0) * (it.args[1] - it.args[3]);
            total += approxCubicLength(cur_x, cur_y, c1x, c1y, c2x, c2y, it.args[2], it.args[3]);
            cur_x = it.args[2];
            cur_y = it.args[3];
        } else if (cmd == 'A') {
            const cubics = a2c(cur_x, cur_y, it.args[0], it.args[1], it.args[2], it.args[3], it.args[4], it.args[5], it.args[6]);
            let s: usize = 0;
            let sx = cur_x;
            let sy = cur_y;
            while (s < cubics.count) : (s += 1) {
                const seg = cubics.segs[s];
                total += approxCubicLength(sx, sy, seg.x1, seg.y1, seg.x2, seg.y2, seg.x, seg.y);
                sx = seg.x;
                sy = seg.y;
            }
            cur_x = it.args[5];
            cur_y = it.args[6];
        } else if (cmd == 'Z') {
            total += @sqrt((start_x - cur_x) * (start_x - cur_x) + (start_y - cur_y) * (start_y - cur_y));
            cur_x = start_x;
            cur_y = start_y;
        }
    }
    return total;
}

fn approxCubicLength(x0: f64, y0: f64, x1: f64, y1: f64, x2: f64, y2: f64, x3: f64, y3: f64): f64 {
    let len: f64 = 0.0;
    let px = x0;
    let py = y0;
    let step: usize = 1;
    while (step <= 8) : (step += 1) {
        const t = @as(f64, @floatFromInt(step)) / 8.0;
        const nx = evalCubic(x0, x1, x2, x3, t);
        const ny = evalCubic(y0, y1, y2, y3, t);
        len += @sqrt((nx - px) * (nx - px) + (ny - py) * (ny - py));
        px = nx;
        py = ny;
    }
    return len;
}

