// Ported 1:1 from tiny-skia@0.12.0 `src/painter.rs` (DrawTiler & is_too_big_for_math)
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { Path, SCALAR_MAX } from "tiny-skia-path";
import { ScreenIntRect } from "./geom.cp";

/// Rejects paths whose device-coordinate bounds are too close to max float.
pub fn isTooBigForMath(path: *const Path): bool {
    const SCALE_DOWN: f32 = 0.25;
    const MAX_VAL: f32 = SCALAR_MAX * SCALE_DOWN;
    const b = path.bounds();
    return !(b.left() >= -MAX_VAL && b.top() >= -MAX_VAL && b.right() <= MAX_VAL && b.bottom() <= MAX_VAL);
}

/// Splits large target pixmaps (> 8191px) into renderable tiles.
pub struct DrawTiler {
    image_width: u32,
    image_height: u32,
    x_offset: u32,
    y_offset: u32,
    finished: bool,

    pub const MAX_DIMENSIONS: u32 = 8192 - 1;

    pub static fn required(image_width: u32, image_height: u32): bool {
        return image_width > DrawTiler.MAX_DIMENSIONS || image_height > DrawTiler.MAX_DIMENSIONS;
    }

    pub static fn new(image_width: u32, image_height: u32): DrawTiler? {
        if (DrawTiler.required(image_width, image_height)) {
            return DrawTiler {
                image_width: image_width,
                image_height: image_height,
                x_offset: 0,
                y_offset: 0,
                finished: false,
            };
        }
        return null;
    }

    pub fn next(*_): ScreenIntRect? {
        if (_.finished) return null;

        if (_.x_offset < _.image_width && _.y_offset < _.image_height) {
            const rem_w = _.image_width - _.x_offset;
            const rem_h = _.image_height - _.y_offset;
            const w = if (rem_w < DrawTiler.MAX_DIMENSIONS) rem_w else DrawTiler.MAX_DIMENSIONS;
            const h = if (rem_h < DrawTiler.MAX_DIMENSIONS) rem_h else DrawTiler.MAX_DIMENSIONS;
            const r = ScreenIntRect.fromXywh(_.x_offset, _.y_offset, w, h);

            _.x_offset += DrawTiler.MAX_DIMENSIONS;
            if (_.x_offset >= _.image_width) {
                _.x_offset = 0;
                _.y_offset += DrawTiler.MAX_DIMENSIONS;
            }
            return r;
        }

        _.finished = true;
        return null;
    }
}
