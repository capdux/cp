// Ported 1:1 from tiny-skia@0.12.0 `src/path64/point64.rs`
// Copyright 2012 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { Point } from "tiny-skia-path";

pub enum SearchAxis {
    X,
    Y,
}

pub struct Point64 {
    pub x: f64,
    pub y: f64,

    pub static fn fromXy(x: f64, y: f64): Point64 {
        return Point64 { x: x, y: y };
    }

    pub static fn fromPoint(p: Point): Point64 {
        return Point64 {
            x: @floatCast(p.x),
            y: @floatCast(p.y),
        };
    }

    pub static fn zero(): Point64 {
        return Point64 { x: 0.0, y: 0.0 };
    }

    pub fn toPoint(): Point {
        return Point.fromXy(@floatCast(_.x), @floatCast(_.y));
    }

    pub fn axisCoord(axis: SearchAxis): f64 {
        return switch (axis) {
            .X => _.x,
            .Y => _.y,
        };
    }
}
