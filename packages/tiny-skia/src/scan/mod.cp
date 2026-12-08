// Ported 1:1 from tiny-skia@0.12.0 `src/scan/mod.rs`
// Copyright 2011 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { IntRect, Rect } from "tiny-skia-path";
import { ScreenIntRect, intRectToScreenIntRect } from "../geom.cp";
import { RasterPipelineBlitter } from "../pipeline/blitter.cp";
import * as hairline from "./hairline.cp";
import * as hairline_aa from "./hairline_aa.cp";
import * as path from "./path.cp";
import * as path_aa from "./path_aa.cp";

pub const scan_hairline = hairline;
pub const scan_hairline_aa = hairline_aa;
pub const scan_path = path;
pub const scan_path_aa = path_aa;

pub fn fillRect(rect_in: Rect, clip: ScreenIntRect, blitter: *RasterPipelineBlitter) {
    if (ir := rect_in.round()) {
        fillIntRect(ir, clip, blitter);
    }
}

fn fillIntRect(rect_in: IntRect, clip: ScreenIntRect, blitter: *RasterPipelineBlitter) {
    const inter = rect_in.intersect(clip.toIntRect()) orelse return;
    const srect = intRectToScreenIntRect(inter) orelse return;
    blitter.blitRect(srect);
}

pub fn fillRectAa(rect: Rect, clip: ScreenIntRect, blitter: *RasterPipelineBlitter) {
    hairline_aa.fillRect(rect, clip, blitter);
}
