// Ported 1:1 from tiny-skia@0.12.0 `src/scan/path_aa.rs` (SuperBlitter)
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect } from "tiny-skia-path";
import { AlphaRuns } from "../alpha_runs.cp";
import { ScreenIntRect, intRectToScreenIntRect } from "../geom.cp";
import { RasterPipelineBlitter } from "../pipeline/blitter.cp";

pub const SUPERSAMPLE_SHIFT: u5 = 2;
pub const SHIFT: u5 = SUPERSAMPLE_SHIFT;
pub const SCALE: u32 = @as(u32, 1) << SHIFT;
pub const MASK: u32 = SCALE - 1;

pub struct SuperBlitter {
    real_blitter: *RasterPipelineBlitter,
    curr_iy: i32,
    width: u32,
    left: u32,
    super_left: u32,
    curr_y: i32,
    top: i32,
    runs: AlphaRuns,
    offset_x: usize,

    pub static fn new(
        allocator: std.mem.Allocator,
        bounds: IntRect,
        clip_rect: ScreenIntRect,
        blitter: *RasterPipelineBlitter,
    ): SuperBlitter? {
        const inter = bounds.intersect(clip_rect.toIntRect()) orelse return null;
        const sect = intRectToScreenIntRect(inter) orelse return null;
        const runs = AlphaRuns.init(allocator, sect.width()) catch return null;
        const top_i: i32 = @intCast(sect.top());
        const super_top: i32 = @intCast(sect.top() << SHIFT);
        return SuperBlitter {
            real_blitter: blitter,
            curr_iy: top_i - 1,
            width: sect.width(),
            left: sect.left(),
            super_left: sect.left() << SHIFT,
            curr_y: super_top - 1,
            top: top_i,
            runs: runs,
            offset_x: 0,
        };
    }

    pub fn deinit(*_, allocator: std.mem.Allocator) {
        _.flush();
        _.runs.deinit(allocator);
    }

    pub fn flush(*_) {
        if (_.curr_iy >= _.top) {
            if (!_.runs.isEmpty()) {
                _.real_blitter.blitAntiH(
                    _.left,
                    @intCast(_.curr_iy),
                    _.runs.alpha.items,
                    _.runs.runs.items,
                );
                _.runs.reset(_.width);
                _.offset_x = 0;
            }
            _.curr_iy = _.top - 1;
        }
    }

    pub fn blitH(*_, x_in: u32, y: u32, width_in: u32) {
        if (width_in == 0) return;
        const iy: i32 = @intCast(y >> SHIFT);

        let x = x_in;
        let width = width_in;
        if (x >= _.super_left) {
            x -= _.super_left;
        } else {
            width = x + width;
            x = 0;
        }

        const yi: i32 = @intCast(y);
        if (_.curr_y != yi) {
            _.offset_x = 0;
            _.curr_y = yi;
        }

        if (iy != _.curr_iy) {
            _.flush();
            _.curr_iy = iy;
        }

        const start = x;
        const stop = x + width;
        if (stop <= start) return;

        let fb = start & MASK;
        let fe = stop & MASK;
        let n: i32 = @as(i32, @intCast(stop >> SHIFT)) - @as(i32, @intCast(start >> SHIFT)) - 1;

        if (n < 0) {
            fb = fe - fb;
            n = 0;
            fe = 0;
        } else {
            if (fb == 0) {
                n += 1;
            } else {
                fb = SCALE - fb;
            }
        }

        const max_val_u32: u32 = (@as(u32, 1) << (8 - SHIFT)) - (((y & MASK) + 1) >> SHIFT);
        const max_value: u8 = @intCast(max_val_u32);
        _.offset_x = _.runs.add(
            x >> SHIFT,
            coverageToPartialAlpha(fb),
            @intCast(n),
            coverageToPartialAlpha(fe),
            max_value,
            _.offset_x,
        );
    }
}

fn coverageToPartialAlpha(aa: u32): u8 {
    return @intCast((aa << (8 - 2 * SHIFT)) & 0xFF);
}
