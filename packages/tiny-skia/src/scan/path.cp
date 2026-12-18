// Ported 1:1 from tiny-skia@0.12.0 `src/scan/path.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect, Path, Rect, saturateFromF64 } from "tiny-skia-path";
import { Edge, LineEdge } from "../edge.cp";
import { BasicEdgeBuilder, ShiftedIntRect } from "../edge_builder.cp";
import { fdot16, fdot6 } from "../fixed_point.cp";
import { ScreenIntRect, intRectToScreenIntRect } from "../geom.cp";
import { FillRule } from "../paint.cp";
import { RasterPipelineBlitter } from "../pipeline/blitter.cp";
import { SuperBlitter } from "./super_blitter.cp";

const CONSERVATIVE_ROUND_BIAS: f64 = 0.5 + 1.5 / 64.0;

pub union(enum) PathBlitter {
    Direct: *RasterPipelineBlitter,
    Super: *SuperBlitter,

    pub fn blitH(*_, x: u32, y: u32, width: u32) {
        switch (_.*) {
            .Direct => |b| b.blitH(x, y, width),
            .Super => |b| b.blitH(x, y, width),
        }
    }
}

pub fn fillPath(
    allocator: std.mem.Allocator,
    path: *const Path,
    fill_rule: FillRule,
    clip: ScreenIntRect,
    blitter: *RasterPipelineBlitter,
) {
    const ir = conservativeRoundToInt(path.bounds()) orelse return;
    let path_contained_in_clip = false;
    if (bounds := intRectToScreenIntRect(ir)) {
        path_contained_in_clip = clip.contains(bounds);
    }
    let pb = PathBlitter { Direct: blitter };
    fillPathImpl(
        allocator,
        path,
        fill_rule,
        clip,
        ir.y(),
        ir.bottom(),
        0,
        path_contained_in_clip,
        &pb,
    );
}

fn conservativeRoundToInt(src: Rect): IntRect? {
    return IntRect.fromLtrb(
        roundDownToInt(src.left()),
        roundDownToInt(src.top()),
        roundUpToInt(src.right()),
        roundUpToInt(src.bottom()),
    );
}

fn roundDownToInt(x: f32): i32 {
    const x64: f64 = @floatCast(x);
    const xx: f64 = x64 - CONSERVATIVE_ROUND_BIAS;
    return saturateFromF64(@ceil(xx));
}

fn roundUpToInt(x: f32): i32 {
    const x64: f64 = @floatCast(x);
    const xx: f64 = x64 + CONSERVATIVE_ROUND_BIAS;
    return saturateFromF64(@floor(xx));
}

pub fn fillPathImpl(
    allocator: std.mem.Allocator,
    path: *const Path,
    fill_rule: FillRule,
    clip_rect: ScreenIntRect,
    start_y_in: i32,
    stop_y_in: i32,
    shift_edges_up: i32,
    path_contained_in_clip: bool,
    blitter: *PathBlitter,
) {
    const shifted_clip = ShiftedIntRect.new(clip_rect, shift_edges_up) orelse return;
    const clip_opt: ShiftedIntRect? = if (path_contained_in_clip) null else shifted_clip;
    let built = BasicEdgeBuilder.buildEdges(allocator, path, clip_opt, shift_edges_up) orelse return;
    defer built.deinit(allocator);

    // Sort edges by (first_y, x)
    sortEdges(built.items);

    const n = built.items.len;
    // Build sentinel-wrapped edge array: [head, ...built, tail]
    let edges = std.ArrayListUnmanaged(Edge).empty;
    defer edges.deinit(allocator);
    edges.ensureTotalCapacity(allocator, n + 2) catch return;

    const EDGE_HEAD_Y: i32 = std.math.minInt(i32);
    const EDGE_TAIL_Y: i32 = std.math.maxInt(i32);

    let head = LineEdge.default();
    head.prev = null;
    head.next = 1;
    head.x = std.math.minInt(i32);
    head.first_y = EDGE_HEAD_Y;
    edges.appendAssumeCapacity(Edge { Line: head });

    let i: usize = 0;
    while (i < n) {
        let e = built.items[i];
        let lp = e.asLinePtr();
        lp.prev = @intCast(i);
        lp.next = @intCast(i + 2);
        edges.appendAssumeCapacity(e);
        i += 1;
    }

    let tail = LineEdge.default();
    tail.prev = @intCast(n);
    tail.next = null;
    tail.first_y = EDGE_TAIL_Y;
    edges.appendAssumeCapacity(Edge { Line: tail });

    const sh: u5 = @intCast(shift_edges_up);
    let start_y: i32 = start_y_in << sh;
    let stop_y: i32 = stop_y_in << sh;

    const top: i32 = @intCast(shifted_clip.shifted().y());
    if (!path_contained_in_clip && start_y < top) {
        start_y = top;
    }
    const bottom: i32 = @intCast(shifted_clip.shifted().bottom());
    if (!path_contained_in_clip && stop_y > bottom) {
        stop_y = bottom;
    }

    if (start_y < 0 || stop_y <= start_y) return;

    walkEdges(
        fill_rule,
        @intCast(start_y),
        @intCast(stop_y),
        shifted_clip.shifted().right(),
        edges.items,
        blitter,
    );
}

fn edgeLess(a: Edge, b: Edge): bool {
    const la = a.asLine();
    const lb = b.asLine();
    if (la.first_y != lb.first_y) {
        return la.first_y < lb.first_y;
    }
    return la.x < lb.x;
}

fn sortEdges(items: []Edge) {
    // Shell sort: O(n log n) typical, zero extra memory, clean in pure CP
    let gap: usize = items.len / 2;
    while (gap > 0) {
        let i: usize = gap;
        while (i < items.len) {
            const temp = items[i];
            let j: usize = i;
            while (j >= gap && edgeLess(temp, items[j - gap])) {
                items[j] = items[j - gap];
                j -= gap;
            }
            items[j] = temp;
            i += 1;
        }
        gap /= 2;
    }
}

fn walkEdges(
    fill_rule: FillRule,
    start_y: u32,
    stop_y: u32,
    right_clip: u32,
    edges: []Edge,
    blitter: *PathBlitter,
) {
    let curr_y = start_y;
    const winding_mask: i32 = if (fill_rule == FillRule.EvenOdd) 1 else -1;

    while (true) {
        let w: i32 = 0;
        let left: u32 = 0;
        let prev_x: i32 = edges[0].asLine().x;
        let curr_idx: usize = @as(usize, edges[0].asLine().next.?);

        while (edges[curr_idx].asLine().first_y <= @as(i32, @intCast(curr_y))) {
            const curr_line = edges[curr_idx].asLine();
            const xi = fdot16.roundToI32(curr_line.x);
            const x: u32 = if (xi < 0) 0 else @intCast(xi);

            if ((w & winding_mask) == 0) {
                left = x;
            }

            w += @as(i32, curr_line.winding);

            if ((w & winding_mask) == 0) {
                if (x > left) {
                    blitter.blitH(left, curr_y, x - left);
                }
            }

            const next_idx = curr_line.next.?;

            if (curr_line.last_y == @as(i32, @intCast(curr_y))) {
                switch (edges[curr_idx]) {
                    .Line => {
                        removeEdge(curr_idx, edges);
                    },
                    .Quadratic => |*quad| {
                        if (quad.curve_count > 0 && quad.update()) {
                            const new_x = quad.line.x;
                            if (new_x < prev_x) {
                                backwardInsertEdgeBasedOnX(curr_idx, edges);
                            } else {
                                prev_x = new_x;
                            }
                        } else {
                            removeEdge(curr_idx, edges);
                        }
                    },
                    .Cubic => |*cubic| {
                        if (cubic.curve_count < 0 && cubic.update()) {
                            const new_x = cubic.line.x;
                            if (new_x < prev_x) {
                                backwardInsertEdgeBasedOnX(curr_idx, edges);
                            } else {
                                prev_x = new_x;
                            }
                        } else {
                            removeEdge(curr_idx, edges);
                        }
                    },
                }
            } else {
                let lp = edges[curr_idx].asLinePtr();
                const new_x = lp.x +% lp.dx;
                lp.x = new_x;
                if (new_x < prev_x) {
                    backwardInsertEdgeBasedOnX(curr_idx, edges);
                } else {
                    prev_x = new_x;
                }
            }

            curr_idx = @as(usize, next_idx);
        }

        if ((w & winding_mask) != 0) {
            if (right_clip > left) {
                blitter.blitH(left, curr_y, right_clip - left);
            }
        }

        curr_y += 1;
        if (curr_y >= stop_y) break;

        insertNewEdges(curr_idx, @intCast(curr_y), edges);
    }
}

fn removeEdge(curr_idx: usize, edges: []Edge) {
    const prev = edges[curr_idx].asLine().prev.?;
    const next = edges[curr_idx].asLine().next.?;
    edges[@as(usize, prev)].asLinePtr().next = next;
    edges[@as(usize, next)].asLinePtr().prev = prev;
}

fn backwardInsertEdgeBasedOnX(curr_idx: usize, edges: []Edge) {
    const x = edges[curr_idx].asLine().x;
    let prev_idx: usize = @as(usize, edges[curr_idx].asLine().prev.?);
    while (prev_idx != 0) {
        if (edges[prev_idx].asLine().x > x) {
            prev_idx = @as(usize, edges[prev_idx].asLine().prev.?);
        } else {
            break;
        }
    }

    const next_idx: usize = @as(usize, edges[prev_idx].asLine().next.?);
    if (next_idx != curr_idx) {
        removeEdge(curr_idx, edges);
        insertEdgeAfter(curr_idx, prev_idx, edges);
    }
}

fn insertEdgeAfter(curr_idx: usize, after_idx: usize, edges: []Edge) {
    const after_next = edges[after_idx].asLine().next.?;
    edges[curr_idx].asLinePtr().prev = @intCast(after_idx);
    edges[curr_idx].asLinePtr().next = after_next;
    edges[@as(usize, after_next)].asLinePtr().prev = @intCast(curr_idx);
    edges[after_idx].asLinePtr().next = @intCast(curr_idx);
}

fn backwardInsertStart(prev_idx_in: usize, x: i32, edges: []Edge): usize {
    let prev_idx = prev_idx_in;
    while (prev := edges[prev_idx].asLine().prev) {
        prev_idx = @as(usize, prev);
        if (edges[prev_idx].asLine().x <= x) break;
    }
    return prev_idx;
}

fn insertNewEdges(new_idx_in: usize, curr_y: i32, edges: []Edge) {
    let new_idx = new_idx_in;
    if (edges[new_idx].asLine().first_y != curr_y) return;

    const prev_idx: usize = @as(usize, edges[new_idx].asLine().prev.?);
    if (edges[prev_idx].asLine().x <= edges[new_idx].asLine().x) return;

    let start_idx = backwardInsertStart(prev_idx, edges[new_idx].asLine().x, edges);
    while (true) {
        const next_idx: usize = @as(usize, edges[new_idx].asLine().next.?);
        let keep_edge = false;
        while (true) {
            const after_idx: usize = @as(usize, edges[start_idx].asLine().next.?);
            if (after_idx == new_idx) {
                keep_edge = true;
                break;
            }
            if (edges[after_idx].asLine().x >= edges[new_idx].asLine().x) {
                break;
            }
            start_idx = after_idx;
        }

        if (!keep_edge) {
            removeEdge(new_idx, edges);
            insertEdgeAfter(new_idx, start_idx, edges);
        }

        start_idx = new_idx;
        new_idx = next_idx;
        if (edges[new_idx].asLine().first_y != curr_y) break;
    }
}
