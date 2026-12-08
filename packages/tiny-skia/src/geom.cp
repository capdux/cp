// Ported 1:1 from tiny-skia@0.12.0 `src/geom.rs`
// Copyright 2006 The Android Open Source Project
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

const std = @import("std");
import { IntRect, IntSize, Rect } from "tiny-skia-path";
import { LengthU32 } from "./math.cp";

/// A screen `IntRect`.
///
/// Guarantees:
/// - X and Y are in `0..=i32::MAX` range.
/// - Width and height are in `1..=i32::MAX` range.
/// - `x + width` and `y + height` do not overflow.
pub struct ScreenIntRect {
    x_val: u32,
    y_val: u32,
    width_val: u32,
    height_val: u32,

    /// Creates a new `ScreenIntRect`.
    pub static fn fromXywh(px: u32, py: u32, pw: u32, ph: u32): ScreenIntRect? {
        const max_i32: u32 = @intCast(std.math.maxInt(i32));
        if (px > max_i32 || py > max_i32 || pw > max_i32 || ph > max_i32) {
            return null;
        }
        if (pw == 0 || ph == 0) {
            return null;
        }
        const sum_x = @addWithOverflow(px, pw);
        if (sum_x[1] != 0) return null;
        const sum_y = @addWithOverflow(py, ph);
        if (sum_y[1] != 0) return null;

        return ScreenIntRect {
            x_val: px,
            y_val: py,
            width_val: pw,
            height_val: ph,
        };
    }

    /// Creates a new `ScreenIntRect` without checks (caller guarantees invariants).
    pub static fn fromXywhSafe(px: u32, py: u32, pw: u32, ph: u32): ScreenIntRect {
        return ScreenIntRect {
            x_val: px,
            y_val: py,
            width_val: pw,
            height_val: ph,
        };
    }

    /// Returns rect's X position.
    pub fn x(): u32 {
        return _.x_val;
    }

    /// Returns rect's Y position.
    pub fn y(): u32 {
        return _.y_val;
    }

    /// Returns rect's width.
    pub fn width(): u32 {
        return _.width_val;
    }

    /// Returns rect's height.
    pub fn height(): u32 {
        return _.height_val;
    }

    /// Returns rect's width as `u32`.
    pub fn widthSafe(): u32 {
        return _.width_val;
    }

    /// Returns rect's height as `u32`.
    pub fn heightSafe(): u32 {
        return _.height_val;
    }

    /// Returns rect's left edge.
    pub fn left(): u32 {
        return _.x_val;
    }

    /// Returns rect's top edge.
    pub fn top(): u32 {
        return _.y_val;
    }

    /// Returns rect's right edge (at least 1).
    pub fn right(): u32 {
        return _.x_val + _.width_val;
    }

    /// Returns rect's bottom edge (at least 1).
    pub fn bottom(): u32 {
        return _.y_val + _.height_val;
    }

    /// Returns rect's size.
    pub fn size(): IntSize {
        return IntSize.fromWh(_.width_val, _.height_val).?;
    }

    /// Checks that this rect completely includes `other`.
    pub fn contains(other: ScreenIntRect): bool {
        return _.x_val <= other.x_val
            && _.y_val <= other.y_val
            && _.right() >= other.right()
            && _.bottom() >= other.bottom();
    }

    /// Checks equality with another `ScreenIntRect`.
    pub fn eql(other: ScreenIntRect): bool {
        return _.x_val == other.x_val
            && _.y_val == other.y_val
            && _.width_val == other.width_val
            && _.height_val == other.height_val;
    }

    /// Converts into an `IntRect`.
    pub fn toIntRect(): IntRect {
        return IntRect.fromXywh(
            @intCast(_.x_val),
            @intCast(_.y_val),
            _.width_val,
            _.height_val,
        ).?;
    }

    /// Converts into a `Rect`.
    pub fn toRect(): Rect {
        const fx: f32 = @floatFromInt(_.x_val);
        const fy: f32 = @floatFromInt(_.y_val);
        const fw: f32 = @floatFromInt(_.width_val);
        const fh: f32 = @floatFromInt(_.height_val);
        return Rect.fromLtrb(fx, fy, fx + fw, fy + fh).?;
    }
}

/// Converts an `IntSize` into a `ScreenIntRect` at position `(x, y)`.
pub fn intSizeToScreenIntRect(sz: IntSize, x: u32, y: u32): ScreenIntRect {
    return ScreenIntRect.fromXywh(x, y, sz.width(), sz.height()).?;
}

/// Converts an `IntRect` into a `ScreenIntRect` if `x >= 0` and `y >= 0`.
pub fn intRectToScreenIntRect(r: IntRect): ScreenIntRect? {
    if (r.x() < 0 || r.y() < 0) return null;
    return ScreenIntRect.fromXywh(@intCast(r.x()), @intCast(r.y()), r.width(), r.height());
}
