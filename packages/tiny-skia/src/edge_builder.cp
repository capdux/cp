// Ported 1:1 from tiny-skia@0.12.0 `src/edge_builder.rs`
// Copyright 2011 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { Path, Point } from "tiny-skia-path";
import { CubicEdge, Edge, LineEdge, PathEdge, QuadraticEdge, edgeIter } from "./edge.cp";
import { EdgeClipperIter } from "./edge_clipper.cp";
import { ScreenIntRect } from "./geom.cp";
import * as path_geometry from "./path_geometry.cp";

enum Combine {
    No,
    Partial,
    Total,
}

pub struct ShiftedIntRect {
    shifted_rect: ScreenIntRect,
    shift: u5,

    pub static fn new(rect: ScreenIntRect, shift: i32): ShiftedIntRect? {
        const sh: u5 = @intCast(shift);
        const shifted_r = ScreenIntRect.fromXywh(
            rect.x() << sh,
            rect.y() << sh,
            rect.width() << sh,
            rect.height() << sh,
        ) orelse return null;
        return ShiftedIntRect { shifted_rect: shifted_r, shift: sh };
    }

    pub fn shifted(): ScreenIntRect {
        return _.shifted_rect;
    }

    pub fn recover(): ScreenIntRect {
        return ScreenIntRect.fromXywh(
            _.shifted_rect.x() >> _.shift,
            _.shifted_rect.y() >> _.shift,
            _.shifted_rect.width() >> _.shift,
            _.shifted_rect.height() >> _.shift,
        ).?;
    }
}

pub struct BasicEdgeBuilder {
    pub edges: std.ArrayListUnmanaged(Edge),
    clip_shift: i32,

    pub static fn new(clip_shift: i32): BasicEdgeBuilder {
        return BasicEdgeBuilder {
            edges: std.ArrayListUnmanaged(Edge).empty,
            clip_shift: clip_shift,
        };
    }

    pub static fn buildEdges(
        allocator: std.mem.Allocator,
        path: *const Path,
        clip: ShiftedIntRect?,
        clip_shift: i32,
    ): std.ArrayListUnmanaged(Edge)? {
        const can_cull_to_the_right = false;
        let builder = BasicEdgeBuilder.new(clip_shift);
        if (!builder.build(allocator, path, clip, can_cull_to_the_right)) {
            builder.edges.deinit(allocator);
            return null;
        }
        if (builder.edges.items.len < 2) {
            builder.edges.deinit(allocator);
            return null;
        }
        return builder.edges;
    }

    pub fn build(
        *_,
        allocator: std.mem.Allocator,
        path: *const Path,
        clip: ShiftedIntRect?,
        can_cull_to_the_right: bool,
    ): bool {
        if (c := clip) {
            const clip_rect = c.recover().toRect();
            let it = EdgeClipperIter.new(path, clip_rect, can_cull_to_the_right);
            while (edges := it.next()) {
                const sl = edges.slice();
                let i: usize = 0;
                while (i < sl.len) {
                    switch (sl[i]) {
                        .LineTo => |pts| {
                            if (!pts[0].isFinite() || !pts[1].isFinite()) return false;
                            _.pushLine(allocator, &pts);
                        },
                        .QuadTo => |pts| {
                            if (!pts[0].isFinite() || !pts[1].isFinite() || !pts[2].isFinite()) return false;
                            _.pushQuad(allocator, pts[0..3]);
                        },
                        .CubicTo => |pts| {
                            if (!pts[0].isFinite() || !pts[1].isFinite() || !pts[2].isFinite() || !pts[3].isFinite()) {
                                return false;
                            }
                            _.pushCubic(allocator, pts[0..4]);
                        },
                    }
                    i += 1;
                }
            }
        } else {
            let it = edgeIter(path);
            while (edge := it.next()) {
                switch (edge) {
                    .LineTo => |pts| {
                        _.pushLine(allocator, &pts);
                    },
                    .QuadTo => |pts| {
                        let mono_x: [5]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero()];
                        const n = path_geometry.chopQuadAtYExtrema(&pts, &mono_x);
                        let i: usize = 0;
                        while (i <= n) {
                            _.pushQuad(allocator, mono_x[i * 2 .. 5]);
                            i += 1;
                        }
                    },
                    .CubicTo => |pts| {
                        let mono_y: [10]Point = [
                            Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                            Point.zero(), Point.zero(), Point.zero(), Point.zero(), Point.zero(),
                        ];
                        const n = path_geometry.chopCubicAtYExtrema(&pts, &mono_y);
                        let i: usize = 0;
                        while (i <= n) {
                            _.pushCubic(allocator, mono_y[i * 3 .. 10]);
                            i += 1;
                        }
                    },
                }
            }
        }
        return true;
    }

    fn pushLine(*_, allocator: std.mem.Allocator, points: *const [2]Point) {
        if (edge := LineEdge.new(points[0], points[1], _.clip_shift)) {
            let combine = Combine.No;
            if (edge.isVertical() && _.edges.items.len > 0) {
                const last_idx = _.edges.items.len - 1;
                switch (_.edges.items[last_idx]) {
                    .Line => |*last| {
                        combine = combineVertical(&edge, last);
                    },
                    else => {},
                }
            }

            switch (combine) {
                .Total => {
                    * = _.edges.pop();
                },
                .Partial => {},
                .No => {
                    _.edges.append(allocator, Edge { Line: edge }) catch return;
                },
            }
        }
    }

    fn pushQuad(*_, allocator: std.mem.Allocator, points: []const Point) {
        if (edge := QuadraticEdge.new(points, _.clip_shift)) {
            _.edges.append(allocator, Edge { Quadratic: edge }) catch return;
        }
    }

    fn pushCubic(*_, allocator: std.mem.Allocator, points: []const Point) {
        if (edge := CubicEdge.new(points, _.clip_shift)) {
            _.edges.append(allocator, Edge { Cubic: edge }) catch return;
        }
    }
}

fn combineVertical(edge: *const LineEdge, last: *LineEdge): Combine {
    if (last.dx != 0 || edge.x != last.x) {
        return Combine.No;
    }

    if (edge.winding == last.winding) {
        if (edge.last_y + 1 == last.first_y) {
            last.first_y = edge.first_y;
            return Combine.Partial;
        } else if (edge.first_y == last.last_y + 1) {
            last.last_y = edge.last_y;
            return Combine.Partial;
        } else {
            return Combine.No;
        }
    }

    if (edge.first_y == last.first_y) {
        if (edge.last_y == last.last_y) {
            return Combine.Total;
        } else if (edge.last_y < last.last_y) {
            last.first_y = edge.last_y + 1;
            return Combine.Partial;
        } else {
            last.first_y = last.last_y + 1;
            last.last_y = edge.last_y;
            last.winding = edge.winding;
            return Combine.Partial;
        }
    }

    if (edge.last_y == last.last_y) {
        if (edge.first_y > last.first_y) {
            last.last_y = edge.first_y - 1;
        } else {
            last.last_y = last.first_y - 1;
            last.first_y = edge.first_y;
            last.winding = edge.winding;
        }
        return Combine.Partial;
    }

    return Combine.No;
}
