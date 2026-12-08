// Ported 1:1 from tiny-skia@0.12.0 `src/scan/path_aa.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect, Path, Rect } from "tiny-skia-path";
import { ScreenIntRect, intRectToScreenIntRect } from "../geom.cp";
import { leftShift } from "../math.cp";
import { FillRule } from "../paint.cp";
import { RasterPipelineBlitter } from "../pipeline/blitter.cp";
import * as scan_path from "./path.cp";
import { PathBlitter } from "./path.cp";
import { SHIFT, SuperBlitter } from "./super_blitter.cp";

pub fn fillPath(
    allocator: std.mem.Allocator,
    path: *const Path,
    fill_rule: FillRule,
    clip: ScreenIntRect,
    blitter: *RasterPipelineBlitter,
) {
    const b = path.bounds();
    const r = Rect.fromLtrb(@floor(b.left()), @floor(b.top()), @ceil(b.right()), @ceil(b.bottom())) orelse return;
    const ir = r.roundOut() orelse return;

    const clipped_ir = ir.intersect(clip.toIntRect()) orelse return;
    if (rectOverflowsShortShift(clipped_ir, SHIFT) != 0) {
        scan_path.fillPath(allocator, path, fill_rule, clip, blitter);
        return;
    }

    const MAX_CLIP_COORD: u32 = 32767;
    if (clip.right() > MAX_CLIP_COORD || clip.bottom() > MAX_CLIP_COORD) {
        return;
    }

    fillPathImpl(allocator, path, fill_rule, ir, clip, blitter);
}

fn rectOverflowsShortShift(rect: IntRect, shift: u5): i32 {
    return overflowsShortShift(rect.left(), shift)
        | overflowsShortShift(rect.top(), shift)
        | overflowsShortShift(rect.right(), shift)
        | overflowsShortShift(rect.bottom(), shift);
}

fn overflowsShortShift(value: i32, shift: u5): i32 {
    const s: u5 = 16 + shift;
    return (leftShift(value, s) >> s) -% value;
}

fn fillPathImpl(
    allocator: std.mem.Allocator,
    path: *const Path,
    fill_rule: FillRule,
    bounds: IntRect,
    clip: ScreenIntRect,
    blitter: *RasterPipelineBlitter,
) {
    let sb = SuperBlitter.new(allocator, bounds, clip, blitter) orelse return;
    defer sb.deinit(allocator);

    let path_contained_in_clip = false;
    if (b_rect := intRectToScreenIntRect(bounds)) {
        path_contained_in_clip = clip.contains(b_rect);
    }

    let pb = PathBlitter { Super: &sb };
    scan_path.fillPathImpl(
        allocator,
        path,
        fill_rule,
        clip,
        bounds.top(),
        bounds.bottom(),
        @as(i32, SHIFT),
        path_contained_in_clip,
        &pb,
    );
}
