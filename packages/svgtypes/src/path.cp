// Copyright 2021 the SVG Types Authors
// SPDX-License-Identifier: Apache-2.0 OR MIT
// Ported 1:1 from crates.io/svgtypes@0.16.2 (`src/path.rs`).

const std = @import("std");
import { SvgError } from "./error.cp";
import { Stream } from "./stream.cp";

// ============================================================================
// PathSegment & PathParser
// ============================================================================

/// Payload structs for `PathSegment`.
pub struct PathMoveTo { abs: bool; x: f64; y: f64; }
pub struct PathLineTo { abs: bool; x: f64; y: f64; }
pub struct PathHLineTo { abs: bool; x: f64; }
pub struct PathVLineTo { abs: bool; y: f64; }
pub struct PathCurveTo { abs: bool; x1: f64; y1: f64; x2: f64; y2: f64; x: f64; y: f64; }
pub struct PathSmoothCurveTo { abs: bool; x2: f64; y2: f64; x: f64; y: f64; }
pub struct PathQuadratic { abs: bool; x1: f64; y1: f64; x: f64; y: f64; }
pub struct PathSmoothQuadratic { abs: bool; x: f64; y: f64; }
pub struct PathEllipticalArc {
    abs: bool;
    rx: f64;
    ry: f64;
    x_axis_rotation: f64;
    large_arc: bool;
    sweep: bool;
    x: f64;
    y: f64;
}
pub struct PathClosePath { abs: bool; }

/// Representation of a path segment matching `svgtypes::PathSegment`.
pub enum PathSegment {
    MoveTo: PathMoveTo,
    LineTo: PathLineTo,
    HorizontalLineTo: PathHLineTo,
    VerticalLineTo: PathVLineTo,
    CurveTo: PathCurveTo,
    SmoothCurveTo: PathSmoothCurveTo,
    Quadratic: PathQuadratic,
    SmoothQuadratic: PathSmoothQuadratic,
    EllipticalArc: PathEllipticalArc,
    ClosePath: PathClosePath,

    /// Returns `true` if the segment is absolute.
    fn isAbs(): bool {
        switch (_) {
            .MoveTo v => return v.abs,
            .LineTo v => return v.abs,
            .HorizontalLineTo v => return v.abs,
            .VerticalLineTo v => return v.abs,
            .CurveTo v => return v.abs,
            .SmoothCurveTo v => return v.abs,
            .Quadratic v => return v.abs,
            .SmoothQuadratic v => return v.abs,
            .EllipticalArc v => return v.abs,
            .ClosePath v => return v.abs,
        }
    }

    /// Returns the ASCII command byte (`'M'`/`'m'`, `'L'`/`'l'`, ..., `'Z'`/`'z'`).
    fn command(): u8 {
        if (_.isAbs()) {
            switch (_) {
                .MoveTo => return 'M',
                .LineTo => return 'L',
                .HorizontalLineTo => return 'H',
                .VerticalLineTo => return 'V',
                .CurveTo => return 'C',
                .SmoothCurveTo => return 'S',
                .Quadratic => return 'Q',
                .SmoothQuadratic => return 'T',
                .EllipticalArc => return 'A',
                .ClosePath => return 'Z',
            }
        }
        switch (_) {
            .MoveTo => return 'm',
            .LineTo => return 'l',
            .HorizontalLineTo => return 'h',
            .VerticalLineTo => return 'v',
            .CurveTo => return 'c',
            .SmoothCurveTo => return 's',
            .Quadratic => return 'q',
            .SmoothQuadratic => return 't',
            .EllipticalArc => return 'a',
            .ClosePath => return 'z',
        }
    }
}

/// A pull-based SVG path data (`d="..."`) parser.
/// Implicit commands (such as subsequent coordinate pairs after `M`/`m`) are
/// automatically converted into explicit commands (`L`/`l`, etc.).
pub struct PathParser {
    stream: Stream;
    prev_cmd: u8?;

    /// Creates a new `PathParser` from `text`.
    pub static fn from(text: []const u8): PathParser {
        return PathParser {
            stream: Stream.from(text),
            prev_cmd: null,
        };
    }

    /// Returns the next `PathSegment`, or `null` at the end of the path.
    pub fn next(*_): (PathSegment?)! {
        _.stream.skipSpaces();
        if (_.stream.atEnd()) {
            return null;
        }
        const seg = nextImpl(*_.stream, *_.prev_cmd) catch |e| {
            _.stream.jumpToEnd();
            return e;
        };
        return seg;
    }
}

fn nextImpl(s: *Stream, prev_cmd: *(u8?)): PathSegment! {
    const has_prev = prev_cmd.* != null;
    const first_char = s.currByteUnchecked();

    if (!has_prev && !isCmd(first_char)) {
        return SvgError.UnexpectedData;
    }
    if (!has_prev && first_char != 'M' && first_char != 'm') {
        // The first segment must be a MoveTo.
        return SvgError.UnexpectedData;
    }

    let is_implicit_move_to = false;
    let cmd: u8 = 0;

    if (isCmd(first_char)) {
        cmd = first_char;
        s.advance(1);
    } else if (isNumberStart(first_char) && has_prev) {
        const p_cmd = prev_cmd.*.?;
        if (p_cmd == 'Z' || p_cmd == 'z') {
            return SvgError.UnexpectedData;
        }
        if (p_cmd == 'M' || p_cmd == 'm') {
            is_implicit_move_to = true;
            cmd = if (isAbsolute(p_cmd)) 'L' else 'l';
        } else {
            cmd = p_cmd;
        }
    } else {
        return SvgError.UnexpectedData;
    }

    const cmdl = toRelative(cmd);
    const absolute = isAbsolute(cmd);
    let token: PathSegment = .ClosePath(PathClosePath { abs: absolute });

    switch (cmdl) {
        'm' => {
            token = .MoveTo(PathMoveTo {
                abs: absolute,
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        'l' => {
            token = .LineTo(PathLineTo {
                abs: absolute,
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        'h' => {
            token = .HorizontalLineTo(PathHLineTo {
                abs: absolute,
                x: try s.parseListNumber(),
            });
        },
        'v' => {
            token = .VerticalLineTo(PathVLineTo {
                abs: absolute,
                y: try s.parseListNumber(),
            });
        },
        'c' => {
            token = .CurveTo(PathCurveTo {
                abs: absolute,
                x1: try s.parseListNumber(),
                y1: try s.parseListNumber(),
                x2: try s.parseListNumber(),
                y2: try s.parseListNumber(),
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        's' => {
            token = .SmoothCurveTo(PathSmoothCurveTo {
                abs: absolute,
                x2: try s.parseListNumber(),
                y2: try s.parseListNumber(),
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        'q' => {
            token = .Quadratic(PathQuadratic {
                abs: absolute,
                x1: try s.parseListNumber(),
                y1: try s.parseListNumber(),
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        't' => {
            token = .SmoothQuadratic(PathSmoothQuadratic {
                abs: absolute,
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        'a' => {
            token = .EllipticalArc(PathEllipticalArc {
                abs: absolute,
                rx: try s.parseListNumber(),
                ry: try s.parseListNumber(),
                x_axis_rotation: try s.parseListNumber(),
                large_arc: try parseFlag(s),
                sweep: try parseFlag(s),
                x: try s.parseListNumber(),
                y: try s.parseListNumber(),
            });
        },
        'z' => {
            token = .ClosePath(PathClosePath { abs: absolute });
        },
        else => return SvgError.UnexpectedData,
    }

    if (is_implicit_move_to) {
        prev_cmd.* = if (absolute) 'M' else 'm';
    } else {
        prev_cmd.* = cmd;
    }

    return token;
}

fn isCmd(c: u8): bool {
    switch (c) {
        'M' | 'm' | 'Z' | 'z' | 'L' | 'l' | 'H' | 'h' | 'V' | 'v' |
        'C' | 'c' | 'S' | 's' | 'Q' | 'q' | 'T' | 't' | 'A' | 'a' => return true,
        else => return false,
    }
}

fn isAbsolute(c: u8): bool {
    switch (c) {
        'M' | 'Z' | 'L' | 'H' | 'V' | 'C' | 'S' | 'Q' | 'T' | 'A' => return true,
        else => return false,
    }
}

fn toRelative(c: u8): u8 {
    switch (c) {
        'M' => return 'm',
        'Z' => return 'z',
        'L' => return 'l',
        'H' => return 'h',
        'V' => return 'v',
        'C' => return 'c',
        'S' => return 's',
        'Q' => return 'q',
        'T' => return 't',
        'A' => return 'a',
        else => return c,
    }
}

fn isNumberStart(c: u8): bool {
    return (c >= '0' && c <= '9') || c == '.' || c == '-' || c == '+';
}

// By the SVG spec, `large-arc` and `sweep` are single-character `'0'`/`'1'` flags
// and may be written without separators (e.g. `10 20 30 01 10 20`).
fn parseFlag(s: *Stream): bool! {
    s.skipSpaces();
    const c = try s.currByte();
    if (c == '0' || c == '1') {
        s.advance(1);
        if (s.isCurrByteEq(',')) {
            s.advance(1);
        }
        s.skipSpaces();
        return c == '1';
    }
    return SvgError.UnexpectedData;
}

// ============================================================================
// SimplePathSegment & SimplifyingPathParser
// ============================================================================

/// Payload structs for `SimplePathSegment`.
pub struct SimpleXY { x: f64; y: f64; }
pub struct SimpleCurveTo { x1: f64; y1: f64; x2: f64; y2: f64; x: f64; y: f64; }
pub struct SimpleQuadratic { x1: f64; y1: f64; x: f64; y: f64; }

/// Representation of a simplified absolute path segment matching `svgtypes::SimplePathSegment`.
pub enum SimplePathSegment {
    MoveTo: SimpleXY,
    LineTo: SimpleXY,
    CurveTo: SimpleCurveTo,
    Quadratic: SimpleQuadratic,
    ClosePath,
}

/// High-level simplifying Path Data parser on top of `PathParser`.
/// Converts all relative commands, H/V lines, smooth curves/quadratics, and
/// elliptical arcs into absolute `MoveTo`, `LineTo`, `CurveTo`, `Quadratic`, and `ClosePath`.
pub struct SimplifyingPathParser {
    alloc: std.mem.Allocator;
    parser: PathParser;
    prev_mx: f64;
    prev_my: f64;
    prev_tx: f64;
    prev_ty: f64;
    prev_x: f64;
    prev_y: f64;
    prev_seg: PathSegment;
    prev_simple_seg: SimplePathSegment?;
    buffer: std.ArrayList(SimplePathSegment);

    /// Creates a new `SimplifyingPathParser` from `text`.
    pub static fn from(alloc: std.mem.Allocator, text: []const u8): SimplifyingPathParser {
        return SimplifyingPathParser {
            alloc: alloc,
            parser: PathParser.from(text),
            prev_mx: 0.0,
            prev_my: 0.0,
            prev_tx: 0.0,
            prev_ty: 0.0,
            prev_x: 0.0,
            prev_y: 0.0,
            prev_seg: .MoveTo(PathMoveTo { abs: true, x: 0.0, y: 0.0 }),
            prev_simple_seg: null,
            buffer: std.ArrayList(SimplePathSegment).empty,
        };
    }

    /// Releases the internal segment queue buffer.
    pub fn deinit(*_) {
        _.buffer.deinit(_.alloc);
    }

    /// Returns the next simplified `SimplePathSegment`, or `null` when exhausted.
    pub fn next(*_): (SimplePathSegment?)! {
        while (true) {
            if (_.buffer.items.len > 0) {
                return _.buffer.orderedRemove(0);
            }

            const opt_seg = try _.parser.next();
            const segment = opt_seg ?? return null;

            // If ClosePath is followed by any command other than MoveTo or ClosePath,
            // emit an implicit MoveTo back to `(prev_mx, prev_my)`.
            if (prev_s := _.prev_simple_seg) {
                switch (prev_s) {
                    .ClosePath => {
                        let need_move = true;
                        switch (segment) {
                            .MoveTo => need_move = false,
                            .ClosePath => need_move = false,
                            else => {},
                        }
                        if (need_move) {
                            const m_seg: SimplePathSegment = .MoveTo(SimpleXY { x: _.prev_mx, y: _.prev_my });
                            try _.buffer.append(_.alloc, m_seg);
                            _.prev_simple_seg = m_seg;
                        }
                    },
                    else => {},
                }
            }

            switch (segment) {
                .MoveTo m => {
                    let x = m.x;
                    let y = m.y;
                    if (!m.abs) {
                        let after_close = false;
                        if (ps := _.prev_simple_seg) {
                            switch (ps) {
                                .ClosePath => after_close = true,
                                else => {},
                            }
                        }
                        if (after_close) {
                            x += _.prev_mx;
                            y += _.prev_my;
                        } else {
                            x += _.prev_x;
                            y += _.prev_y;
                        }
                    }
                    try _.buffer.append(_.alloc, .MoveTo(SimpleXY { x: x, y: y }));
                    _.prev_seg = segment;
                },
                .LineTo l => {
                    let x = l.x;
                    let y = l.y;
                    if (!l.abs) {
                        x += _.prev_x;
                        y += _.prev_y;
                    }
                    try _.buffer.append(_.alloc, .LineTo(SimpleXY { x: x, y: y }));
                    _.prev_seg = segment;
                },
                .HorizontalLineTo h => {
                    let x = h.x;
                    if (!h.abs) {
                        x += _.prev_x;
                    }
                    try _.buffer.append(_.alloc, .LineTo(SimpleXY { x: x, y: _.prev_y }));
                    _.prev_seg = segment;
                },
                .VerticalLineTo v => {
                    let y = v.y;
                    if (!v.abs) {
                        y += _.prev_y;
                    }
                    try _.buffer.append(_.alloc, .LineTo(SimpleXY { x: _.prev_x, y: y }));
                    _.prev_seg = segment;
                },
                .CurveTo c => {
                    let x1 = c.x1;
                    let y1 = c.y1;
                    let x2 = c.x2;
                    let y2 = c.y2;
                    let x = c.x;
                    let y = c.y;
                    if (!c.abs) {
                        x1 += _.prev_x;
                        y1 += _.prev_y;
                        x2 += _.prev_x;
                        y2 += _.prev_y;
                        x += _.prev_x;
                        y += _.prev_y;
                    }
                    try _.buffer.append(_.alloc, .CurveTo(SimpleCurveTo {
                        x1: x1, y1: y1, x2: x2, y2: y2, x: x, y: y,
                    }));
                    _.prev_seg = .CurveTo(PathCurveTo {
                        abs: true, x1: x1, y1: y1, x2: x2, y2: y2, x: x, y: y,
                    });
                },
                .SmoothCurveTo sc => {
                    let x1 = _.prev_x;
                    let y1 = _.prev_y;
                    switch (_.prev_seg) {
                        .CurveTo pc => {
                            x1 = pc.x * 2.0 - pc.x2;
                            y1 = pc.y * 2.0 - pc.y2;
                        },
                        .SmoothCurveTo psc => {
                            x1 = psc.x * 2.0 - psc.x2;
                            y1 = psc.y * 2.0 - psc.y2;
                        },
                        else => {},
                    }
                    let x2 = sc.x2;
                    let y2 = sc.y2;
                    let x = sc.x;
                    let y = sc.y;
                    if (!sc.abs) {
                        x2 += _.prev_x;
                        y2 += _.prev_y;
                        x += _.prev_x;
                        y += _.prev_y;
                    }
                    try _.buffer.append(_.alloc, .CurveTo(SimpleCurveTo {
                        x1: x1, y1: y1, x2: x2, y2: y2, x: x, y: y,
                    }));
                    _.prev_seg = .SmoothCurveTo(PathSmoothCurveTo {
                        abs: true, x2: x2, y2: y2, x: x, y: y,
                    });
                },
                .Quadratic q => {
                    let x1 = q.x1;
                    let y1 = q.y1;
                    let x = q.x;
                    let y = q.y;
                    if (!q.abs) {
                        x1 += _.prev_x;
                        y1 += _.prev_y;
                        x += _.prev_x;
                        y += _.prev_y;
                    }
                    try _.buffer.append(_.alloc, .Quadratic(SimpleQuadratic {
                        x1: x1, y1: y1, x: x, y: y,
                    }));
                    _.prev_seg = .Quadratic(PathQuadratic {
                        abs: true, x1: x1, y1: y1, x: x, y: y,
                    });
                },
                .SmoothQuadratic sq => {
                    let x1 = _.prev_x;
                    let y1 = _.prev_y;
                    switch (_.prev_seg) {
                        .Quadratic pq => {
                            x1 = pq.x * 2.0 - pq.x1;
                            y1 = pq.y * 2.0 - pq.y1;
                        },
                        .SmoothQuadratic psq => {
                            x1 = psq.x * 2.0 - _.prev_tx;
                            y1 = psq.y * 2.0 - _.prev_ty;
                        },
                        else => {},
                    }
                    _.prev_tx = x1;
                    _.prev_ty = y1;

                    let x = sq.x;
                    let y = sq.y;
                    if (!sq.abs) {
                        x += _.prev_x;
                        y += _.prev_y;
                    }
                    try _.buffer.append(_.alloc, .Quadratic(SimpleQuadratic {
                        x1: x1, y1: y1, x: x, y: y,
                    }));
                    _.prev_seg = .SmoothQuadratic(PathSmoothQuadratic { abs: true, x: x, y: y });
                },
                .EllipticalArc arc => {
                    let x = arc.x;
                    let y = arc.y;
                    if (!arc.abs) {
                        x += _.prev_x;
                        y += _.prev_y;
                    }
                    try appendArcAsCubics(
                        _.alloc,
                        *_.buffer,
                        _.prev_x,
                        _.prev_y,
                        arc.rx,
                        arc.ry,
                        arc.x_axis_rotation * (std.math.pi / 180.0),
                        arc.large_arc,
                        arc.sweep,
                        x,
                        y,
                    );
                    _.prev_seg = segment;
                },
                .ClosePath => {
                    let already_closed = false;
                    if (ps := _.prev_simple_seg) {
                        switch (ps) {
                            .ClosePath => already_closed = true,
                            else => {},
                        }
                    }
                    if (!already_closed) {
                        try _.buffer.append(_.alloc, .ClosePath);
                    }
                    _.prev_seg = segment;
                },
            }

            // Update cursor state from the last buffered segment.
            if (_.buffer.items.len > 0) {
                const last_seg = _.buffer.items[_.buffer.items.len - 1];
                _.prev_simple_seg = last_seg;
                switch (last_seg) {
                    .MoveTo v => {
                        _.prev_x = v.x;
                        _.prev_y = v.y;
                        _.prev_mx = v.x;
                        _.prev_my = v.y;
                    },
                    .LineTo v => {
                        _.prev_x = v.x;
                        _.prev_y = v.y;
                    },
                    .CurveTo v => {
                        _.prev_x = v.x;
                        _.prev_y = v.y;
                    },
                    .Quadratic v => {
                        _.prev_x = v.x;
                        _.prev_y = v.y;
                    },
                    .ClosePath => {
                        _.prev_x = _.prev_mx;
                        _.prev_y = _.prev_my;
                    },
                }
            }
        }
    }
}

/// Converts an SVG elliptical arc to cubic Bezier segments per SVG 1.1 Appendix F.6.5/F.6.6.
/// Falls back to a `LineTo` for degenerate radii or coincident endpoints.
fn appendArcAsCubics(
    alloc: std.mem.Allocator,
    out: *std.ArrayList(SimplePathSegment),
    x1: f64,
    y1: f64,
    rx_in: f64,
    ry_in: f64,
    phi: f64,
    large_arc: bool,
    sweep: bool,
    x2: f64,
    y2: f64,
)! {
    let rx = @abs(rx_in);
    let ry = @abs(ry_in);
    if (rx == 0.0 || ry == 0.0 || (x1 == x2 && y1 == y2)) {
        try out.append(alloc, .LineTo(SimpleXY { x: x2, y: y2 }));
        return;
    }

    const cos_phi = @cos(phi);
    const sin_phi = @sin(phi);
    const dx2 = (x1 - x2) * 0.5;
    const dy2 = (y1 - y2) * 0.5;
    const x1p = cos_phi * dx2 + sin_phi * dy2;
    const y1p = -sin_phi * dx2 + cos_phi * dy2;

    let rx_sq = rx * rx;
    let ry_sq = ry * ry;
    const x1p_sq = x1p * x1p;
    const y1p_sq = y1p * y1p;

    const lambda = x1p_sq / rx_sq + y1p_sq / ry_sq;
    if (lambda > 1.0) {
        const s_lam = @sqrt(lambda);
        rx *= s_lam;
        ry *= s_lam;
        rx_sq = rx * rx;
        ry_sq = ry * ry;
    }

    const num = @max(0.0, rx_sq * ry_sq - rx_sq * y1p_sq - ry_sq * x1p_sq);
    const den = rx_sq * y1p_sq + ry_sq * x1p_sq;
    const sq_val = if (den > 0.0) @sqrt(num / den) else 0.0;
    const sign: f64 = if (large_arc == sweep) -1.0 else 1.0;
    const coef = sign * sq_val;

    const cxp = coef * (rx * y1p / ry);
    const cyp = coef * (-ry * x1p / rx);

    const cx = cos_phi * cxp - sin_phi * cyp + (x1 + x2) * 0.5;
    const cy = sin_phi * cxp + cos_phi * cyp + (y1 + y2) * 0.5;

    const ux = (x1p - cxp) / rx;
    const uy = (y1p - cyp) / ry;
    const vx = (-x1p - cxp) / rx;
    const vy = (-y1p - cyp) / ry;

    const theta1 = vecAngle(1.0, 0.0, ux, uy);
    let dtheta = vecAngle(ux, uy, vx, vy);
    if (!sweep && dtheta > 0.0) {
        dtheta -= 2.0 * std.math.pi;
    } else if (sweep && dtheta < 0.0) {
        dtheta += 2.0 * std.math.pi;
    }

    const segs_f = @ceil(@abs(dtheta) / (std.math.pi * 0.5));
    const n_segs: usize = @max(1, @as(usize, @intFromFloat(segs_f)));
    const delta = dtheta / @as(f64, @floatFromInt(n_segs));
    const alpha = (4.0 / 3.0) * @tan(delta * 0.25);

    let t = theta1;
    let i: usize = 0;
    while (i < n_segs) {
        const t_next = t + delta;
        const cos_t = @cos(t);
        const sin_t = @sin(t);
        const cos_n = @cos(t_next);
        const sin_n = @sin(t_next);

        const p1x = cos_t - alpha * sin_t;
        const p1y = sin_t + alpha * cos_t;
        const p2x = cos_n + alpha * sin_n;
        const p2y = sin_n - alpha * cos_n;

        const c1x = cx + cos_phi * rx * p1x - sin_phi * ry * p1y;
        const c1y = cy + sin_phi * rx * p1x + cos_phi * ry * p1y;
        const c2x = cx + cos_phi * rx * p2x - sin_phi * ry * p2y;
        const c2y = cy + sin_phi * rx * p2x + cos_phi * ry * p2y;
        const ex = if (i + 1 == n_segs) x2 else (cx + cos_phi * rx * cos_n - sin_phi * ry * sin_n);
        const ey = if (i + 1 == n_segs) y2 else (cy + sin_phi * rx * cos_n + cos_phi * ry * sin_n);

        try out.append(alloc, .CurveTo(SimpleCurveTo {
            x1: c1x, y1: c1y, x2: c2x, y2: c2y, x: ex, y: ey,
        }));
        t = t_next;
        i += 1;
    }
}

fn vecAngle(ux: f64, uy: f64, vx: f64, vy: f64): f64 {
    const dot = ux * vx + uy * vy;
    const len = @sqrt((ux * ux + uy * uy) * (vx * vx + vy * vy));
    if (len == 0.0) {
        return 0.0;
    }
    let ratio = dot / len;
    if (ratio < -1.0) { ratio = -1.0; }
    if (ratio > 1.0) { ratio = 1.0; }
    const ang = std.math.acos(ratio);
    return if (ux * vy - uy * vx < 0.0) -ang else ang;
}
