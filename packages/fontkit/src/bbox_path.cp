// BBox, Point, and Path vector geometry types for fontkit.
// Ported from fontkit@3.0.0 src/glyph/BBox.js and src/glyph/Path.js.

const std = @import("std");

/// Axis-aligned bounding box.
pub struct BBox {
    pub minX: f64,
    pub minY: f64,
    pub maxX: f64,
    pub maxY: f64,

    pub static fn empty(): BBox {
        return BBox {
            minX: std.math.inf(f64),
            minY: std.math.inf(f64),
            maxX: -std.math.inf(f64),
            maxY: -std.math.inf(f64),
        };
    }

    pub static fn init(minX: f64, minY: f64, maxX: f64, maxY: f64): BBox {
        return BBox { minX: minX, minY: minY, maxX: maxX, maxY: maxY };
    }

    pub fn width(): f64 {
        if (_.isEmpty()) return 0.0;
        return _.maxX - _.minX;
    }

    pub fn height(): f64 {
        if (_.isEmpty()) return 0.0;
        return _.maxY - _.minY;
    }

    pub fn isEmpty(): bool {
        return _.minX > _.maxX or _.minY > _.maxY or std.math.isInf(_.minX) or std.math.isInf(_.maxX);
    }

    pub fn addPoint(*_, x: f64, y: f64) {
        if (x < _.minX) _.minX = x;
        if (y < _.minY) _.minY = y;
        if (x > _.maxX) _.maxX = x;
        if (y > _.maxY) _.maxY = y;
    }

    pub fn merge(*_, other: BBox) {
        if (other.isEmpty()) return;
        _.addPoint(other.minX, other.minY);
        _.addPoint(other.maxX, other.maxY);
    }

    pub fn copy(): BBox {
        return BBox { minX: _.minX, minY: _.minY, maxX: _.maxX, maxY: _.maxY };
    }
}

/// 2D glyph contour point (used in TrueType simple/compound glyphs).
pub struct Point {
    pub onCurve: bool,
    pub endContour: bool,
    pub x: f64,
    pub y: f64,

    pub static fn init(onCurve: bool, endContour: bool, x: f64, y: f64): Point {
        return Point {
            onCurve: onCurve,
            endContour: endContour,
            x: x,
            y: y,
        };
    }

    pub fn copy(): Point {
        return Point {
            onCurve: _.onCurve,
            endContour: _.endContour,
            x: _.x,
            y: _.y,
        };
    }
}

/// Vector path command kind.
pub enum PathCommandKind {
    MoveTo,
    LineTo,
    QuadraticCurveTo,
    BezierCurveTo,
    ClosePath,
}

/// A single drawing command in a glyph outline path.
pub struct PathCommand {
    pub kind: PathCommandKind,
    pub args: [6]f64,
    pub argCount: u8,

    pub static fn moveTo(x: f64, y: f64): PathCommand {
        return PathCommand { kind: PathCommandKind.MoveTo, args: [x, y, 0, 0, 0, 0], argCount: 2 };
    }

    pub static fn lineTo(x: f64, y: f64): PathCommand {
        return PathCommand { kind: PathCommandKind.LineTo, args: [x, y, 0, 0, 0, 0], argCount: 2 };
    }

    pub static fn quadraticCurveTo(cpx: f64, cpy: f64, x: f64, y: f64): PathCommand {
        return PathCommand { kind: PathCommandKind.QuadraticCurveTo, args: [cpx, cpy, x, y, 0, 0], argCount: 4 };
    }

    pub static fn bezierCurveTo(cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): PathCommand {
        return PathCommand { kind: PathCommandKind.BezierCurveTo, args: [cp1x, cp1y, cp2x, cp2y, x, y], argCount: 6 };
    }

    pub static fn closePath(): PathCommand {
        return PathCommand { kind: PathCommandKind.ClosePath, args: [0, 0, 0, 0, 0, 0], argCount: 0 };
    }
}

/// Vector glyph outline path supporting SVG serialization, affine transforms, and exact/control bounding boxes.
pub struct Path {
    pub commands: std.ArrayListUnmanaged(PathCommand),
    pub allocator: std.mem.Allocator,

    pub static fn init(allocator: std.mem.Allocator): Path {
        return Path {
            commands: std.ArrayListUnmanaged(PathCommand).empty,
            allocator: allocator,
        };
    }

    pub fn deinit(*_) {
        _.commands.deinit(_.allocator);
    }

    pub fn moveTo(*_, x: f64, y: f64): !void {
        try _.commands.append(_.allocator, PathCommand.moveTo(x, y));
    }

    pub fn lineTo(*_, x: f64, y: f64): !void {
        try _.commands.append(_.allocator, PathCommand.lineTo(x, y));
    }

    pub fn quadraticCurveTo(*_, cpx: f64, cpy: f64, x: f64, y: f64): !void {
        try _.commands.append(_.allocator, PathCommand.quadraticCurveTo(cpx, cpy, x, y));
    }

    pub fn bezierCurveTo(*_, cp1x: f64, cp1y: f64, cp2x: f64, cp2y: f64, x: f64, y: f64): !void {
        try _.commands.append(_.allocator, PathCommand.bezierCurveTo(cp1x, cp1y, cp2x, cp2y, x, y));
    }

    pub fn closePath(*_): !void {
        try _.commands.append(_.allocator, PathCommand.closePath());
    }

    /// Control box (bounding box of all endpoints and control points).
    pub fn cbox(): BBox {
        let box = BBox.empty();
        let i: usize = 0;
        while (i < _.commands.items.len) {
            const cmd = _.commands.items[i];
            let j: usize = 0;
            while (j + 1 < @as(usize, cmd.argCount)) {
                box.addPoint(cmd.args[j], cmd.args[j + 1]);
                j += 2;
            }
            i += 1;
        }
        return box;
    }

    /// Exact bounding box (evaluating quadratic and cubic extrema).
    pub fn bbox(): BBox {
        let box = BBox.empty();
        let cx: f64 = 0.0;
        let cy: f64 = 0.0;
        let i: usize = 0;
        while (i < _.commands.items.len) {
            const cmd = _.commands.items[i];
            switch (cmd.kind) {
                PathCommandKind.MoveTo => {
                    cx = cmd.args[0];
                    cy = cmd.args[1];
                    box.addPoint(cx, cy);
                },
                PathCommandKind.LineTo => {
                    cx = cmd.args[0];
                    cy = cmd.args[1];
                    box.addPoint(cx, cy);
                },
                PathCommandKind.QuadraticCurveTo => {
                    const p1x = cmd.args[0];
                    const p1y = cmd.args[1];
                    const p2x = cmd.args[2];
                    const p2y = cmd.args[3];
                    box.addPoint(p2x, p2y);
                    // X extremum
                    const denomX = cx - 2.0 * p1x + p2x;
                    if (@abs(denomX) > 1e-12) {
                        const tx = (cx - p1x) / denomX;
                        if (tx > 0.0 and tx < 1.0) {
                            const omt = 1.0 - tx;
                            const ex = omt * omt * cx + 2.0 * omt * tx * p1x + tx * tx * p2x;
                            const ey = omt * omt * cy + 2.0 * omt * tx * p1y + tx * tx * p2y;
                            box.addPoint(ex, ey);
                        }
                    }
                    // Y extremum
                    const denomY = cy - 2.0 * p1y + p2y;
                    if (@abs(denomY) > 1e-12) {
                        const ty = (cy - p1y) / denomY;
                        if (ty > 0.0 and ty < 1.0) {
                            const omt = 1.0 - ty;
                            const ex = omt * omt * cx + 2.0 * omt * ty * p1x + ty * ty * p2x;
                            const ey = omt * omt * cy + 2.0 * omt * ty * p1y + ty * ty * p2y;
                            box.addPoint(ex, ey);
                        }
                    }
                    cx = p2x;
                    cy = p2y;
                },
                PathCommandKind.BezierCurveTo => {
                    const p1x = cmd.args[0];
                    const p1y = cmd.args[1];
                    const p2x = cmd.args[2];
                    const p2y = cmd.args[3];
                    const p3x = cmd.args[4];
                    const p3y = cmd.args[5];
                    box.addPoint(p3x, p3y);
                    evalCubicExtrema(&box, cx, cy, p1x, p1y, p2x, p2y, p3x, p3y);
                    cx = p3x;
                    cy = p3y;
                },
                PathCommandKind.ClosePath => {},
            }
            i += 1;
        }
        return box;
    }

    /// Return a new transformed Path using a 2D affine matrix [m0, m1, m2, m3, m4, m5].
    pub fn transform(allocator: std.mem.Allocator, m0: f64, m1: f64, m2: f64, m3: f64, m4: f64, m5: f64): !Path {
        let out = Path.init(allocator);
        errdefer out.deinit();
        let i: usize = 0;
        while (i < _.commands.items.len) {
            let cmd = _.commands.items[i];
            let j: usize = 0;
            while (j + 1 < @as(usize, cmd.argCount)) {
                const x = cmd.args[j];
                const y = cmd.args[j + 1];
                cmd.args[j] = m0 * x + m2 * y + m4;
                cmd.args[j + 1] = m1 * x + m3 * y + m5;
                j += 2;
            }
            try out.commands.append(allocator, cmd);
            i += 1;
        }
        return out;
    }

    pub fn translate(allocator: std.mem.Allocator, x: f64, y: f64): !Path {
        return try _.transform(allocator, 1.0, 0.0, 0.0, 1.0, x, y);
    }

    pub fn rotate(allocator: std.mem.Allocator, angle: f64): !Path {
        const c = @cos(angle);
        const s = @sin(angle);
        return try _.transform(allocator, c, s, -s, c, 0.0, 0.0);
    }

    pub fn scale(allocator: std.mem.Allocator, scaleX: f64, scaleY: f64): !Path {
        return try _.transform(allocator, scaleX, 0.0, 0.0, scaleY, 0.0, 0.0);
    }

    /// Serialize the path into an SVG `d` attribute string.
    pub fn toSVG(allocator: std.mem.Allocator): ![]u8 {
        let out = std.ArrayListUnmanaged(u8).empty;
        errdefer out.deinit(allocator);
        let numBuf: [64]u8 = undefined;
        let i: usize = 0;
        while (i < _.commands.items.len) {
            const cmd = _.commands.items[i];
            switch (cmd.kind) {
                PathCommandKind.MoveTo => {
                    try out.append(allocator, 'M');
                    try appendFmtNum(allocator, &out, &numBuf, cmd.args[0]);
                    try out.append(allocator, ' ');
                    try appendFmtNum(allocator, &out, &numBuf, cmd.args[1]);
                },
                PathCommandKind.LineTo => {
                    try out.append(allocator, 'L');
                    try appendFmtNum(allocator, &out, &numBuf, cmd.args[0]);
                    try out.append(allocator, ' ');
                    try appendFmtNum(allocator, &out, &numBuf, cmd.args[1]);
                },
                PathCommandKind.QuadraticCurveTo => {
                    try out.append(allocator, 'Q');
                    let k: usize = 0;
                    while (k < 4) {
                        if (k > 0) try out.append(allocator, ' ');
                        try appendFmtNum(allocator, &out, &numBuf, cmd.args[k]);
                        k += 1;
                    }
                },
                PathCommandKind.BezierCurveTo => {
                    try out.append(allocator, 'C');
                    let k: usize = 0;
                    while (k < 6) {
                        if (k > 0) try out.append(allocator, ' ');
                        try appendFmtNum(allocator, &out, &numBuf, cmd.args[k]);
                        k += 1;
                    }
                },
                PathCommandKind.ClosePath => {
                    try out.append(allocator, 'Z');
                },
            }
            i += 1;
        }
        return try out.toOwnedSlice(allocator);
    }
}

fn appendFmtNum(allocator: std.mem.Allocator, out: *std.ArrayListUnmanaged(u8), buf: *[64]u8, val: f64): !void {
    const rounded = @round(val * 100.0) / 100.0;
    const intVal: i64 = @as(i64, @intFromFloat(rounded));
    if (@as(f64, @floatFromInt(intVal)) == rounded) {
        const s = std.fmt.bufPrint(buf, "{d}", .{intVal}) catch return;
        try out.appendSlice(allocator, s);
    } else {
        const s = std.fmt.bufPrint(buf, "{d:.2}", .{rounded}) catch return;
        try out.appendSlice(allocator, s);
    }
}

fn evalCubicExtrema(box: *BBox, p0x: f64, p0y: f64, p1x: f64, p1y: f64, p2x: f64, p2y: f64, p3x: f64, p3y: f64) {
    evalCubicAxis(box, p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y, true);
    evalCubicAxis(box, p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y, false);
}

fn evalCubicAxis(box: *BBox, p0x: f64, p0y: f64, p1x: f64, p1y: f64, p2x: f64, p2y: f64, p3x: f64, p3y: f64, useX: bool) {
    const c0 = if (useX) p0x else p0y;
    const c1 = if (useX) p1x else p1y;
    const c2 = if (useX) p2x else p2y;
    const c3 = if (useX) p3x else p3y;
    const a = 3.0 * (-c0 + 3.0 * c1 - 3.0 * c2 + c3);
    const b = 6.0 * (c0 - 2.0 * c1 + c2);
    const c = 3.0 * (c1 - c0);

    if (@abs(a) < 1e-12) {
        if (@abs(b) > 1e-12) {
            const t = -c / b;
            if (t > 0.0 and t < 1.0) {
                addCubicPoint(box, t, p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y);
            }
        }
        return;
    }
    const disc = b * b - 4.0 * a * c;
    if (disc < 0.0) return;
    const sq = @sqrt(disc);
    const t1 = (-b + sq) / (2.0 * a);
    const t2 = (-b - sq) / (2.0 * a);
    if (t1 > 0.0 and t1 < 1.0) addCubicPoint(box, t1, p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y);
    if (t2 > 0.0 and t2 < 1.0) addCubicPoint(box, t2, p0x, p0y, p1x, p1y, p2x, p2y, p3x, p3y);
}

fn addCubicPoint(box: *BBox, t: f64, p0x: f64, p0y: f64, p1x: f64, p1y: f64, p2x: f64, p2y: f64, p3x: f64, p3y: f64) {
    const u = 1.0 - t;
    const uu = u * u;
    const uuu = uu * u;
    const tt = t * t;
    const ttt = tt * t;
    const x = uuu * p0x + 3.0 * uu * t * p1x + 3.0 * u * tt * p2x + ttt * p3x;
    const y = uuu * p0y + 3.0 * uu * t * p1y + 3.0 * u * tt * p2y + ttt * p3y;
    box.addPoint(x, y);
}
