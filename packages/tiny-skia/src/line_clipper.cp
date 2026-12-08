// Ported 1:1 from tiny-skia@0.12.0 `src/line_clipper.rs`
// Copyright 2011 Google Inc.
// Copyright 2020 Yevhenii Reizner
// Use of this source code is governed by a BSD-style license.

import { Point, Rect, ave, isNearlyZero } from "tiny-skia-path";

pub const MAX_POINTS: usize = 4;

/// Clip the line `src[0]..src[1]` against `clip_rect`, ignoring segments completely
/// above or below the clip. Portions to the left or right are turned into vertical
/// segments aligned to the clip edges.
/// Returns the slice of resulting points stored in `points`.
pub fn clip(
    src: *const [2]Point,
    clip_rect: Rect,
    can_cull_to_the_right: bool,
    points: *[4]Point,
): []const Point {
    let index0: usize = if (src[0].y < src[1].y) 0 else 1;
    let index1: usize = if (src[0].y < src[1].y) 1 else 0;

    if (src[index1].y <= clip_rect.top()) {
        return points[0..0];
    }
    if (src[index0].y >= clip_rect.bottom()) {
        return points[0..0];
    }

    let tmp: [2]Point = [src[0], src[1]];

    if (src[index0].y < clip_rect.top()) {
        tmp[index0] = Point.fromXy(sectWithHorizontal(src, clip_rect.top()), clip_rect.top());
    }
    if (tmp[index1].y > clip_rect.bottom()) {
        tmp[index1] = Point.fromXy(sectWithHorizontal(src, clip_rect.bottom()), clip_rect.bottom());
    }

    let result_storage: [4]Point = [Point.zero(), Point.zero(), Point.zero(), Point.zero()];
    let line_count: usize = 1;
    let reverse: bool = false;

    if (src[0].x < src[1].x) {
        index0 = 0;
        index1 = 1;
        reverse = false;
    } else {
        index0 = 1;
        index1 = 0;
        reverse = true;
    }

    let use_tmp = false;
    if (tmp[index1].x <= clip_rect.left()) {
        tmp[0].x = clip_rect.left();
        tmp[1].x = clip_rect.left();
        reverse = false;
        use_tmp = true;
    } else if (tmp[index0].x >= clip_rect.right()) {
        if (can_cull_to_the_right) {
            return points[0..0];
        }
        tmp[0].x = clip_rect.right();
        tmp[1].x = clip_rect.right();
        reverse = false;
        use_tmp = true;
    } else {
        let offset: usize = 0;

        if (tmp[index0].x < clip_rect.left()) {
            result_storage[offset] = Point.fromXy(clip_rect.left(), tmp[index0].y);
            offset += 1;
            result_storage[offset] = Point.fromXy(
                clip_rect.left(),
                sectClampWithVertical(&tmp, clip_rect.left()),
            );
        } else {
            result_storage[offset] = tmp[index0];
        }
        offset += 1;

        if (tmp[index1].x > clip_rect.right()) {
            result_storage[offset] = Point.fromXy(
                clip_rect.right(),
                sectClampWithVertical(&tmp, clip_rect.right()),
            );
            offset += 1;
            result_storage[offset] = Point.fromXy(clip_rect.right(), tmp[index1].y);
        } else {
            result_storage[offset] = tmp[index1];
        }

        line_count = offset;
    }

    if (use_tmp) {
        points[0] = tmp[0];
        points[1] = tmp[1];
        return points[0..2];
    }

    if (reverse) {
        let i: usize = 0;
        while (i <= line_count) {
            points[line_count - i] = result_storage[i];
            i += 1;
        }
    } else {
        let i: usize = 0;
        while (i <= line_count) {
            points[i] = result_storage[i];
            i += 1;
        }
    }

    return points[0 .. line_count + 1];
}

fn sectWithHorizontal(src: *const [2]Point, y: f32): f32 {
    const dy = src[1].y - src[0].y;
    if (isNearlyZero(dy)) {
        return ave(src[0].x, src[1].x);
    } else {
        const x0: f64 = @floatCast(src[0].x);
        const y0: f64 = @floatCast(src[0].y);
        const x1: f64 = @floatCast(src[1].x);
        const y1: f64 = @floatCast(src[1].y);
        const y64: f64 = @floatCast(y);
        const result = x0 + (y64 - y0) * (x1 - x0) / (y1 - y0);
        return @floatCast(pinUnsortedF64(result, x0, x1));
    }
}

fn sectClampWithVertical(src: *const [2]Point, x: f32): f32 {
    const y = sectWithVertical(src, x);
    return pinUnsortedF32(y, src[0].y, src[1].y);
}

fn sectWithVertical(src: *const [2]Point, x: f32): f32 {
    const dx = src[1].x - src[0].x;
    if (isNearlyZero(dx)) {
        return ave(src[0].y, src[1].y);
    } else {
        const x0: f64 = @floatCast(src[0].x);
        const y0: f64 = @floatCast(src[0].y);
        const x1: f64 = @floatCast(src[1].x);
        const y1: f64 = @floatCast(src[1].y);
        const x64: f64 = @floatCast(x);
        const result = y0 + (x64 - x0) * (y1 - y0) / (x1 - x0);
        return @floatCast(result);
    }
}

fn pinUnsortedF32(value: f32, limit0_in: f32, limit1_in: f32): f32 {
    let limit0 = limit0_in;
    let limit1 = limit1_in;
    if (limit1 < limit0) {
        const t = limit0;
        limit0 = limit1;
        limit1 = t;
    }
    if (value < limit0) return limit0;
    if (value > limit1) return limit1;
    return value;
}

fn pinUnsortedF64(value: f64, limit0_in: f64, limit1_in: f64): f64 {
    let limit0 = limit0_in;
    let limit1 = limit1_in;
    if (limit1 < limit0) {
        const t = limit0;
        limit0 = limit1;
        limit1 = t;
    }
    if (value < limit0) return limit0;
    if (value > limit1) return limit1;
    return value;
}

/// Intersect the line segment against `clip_rect`.
pub fn intersect(src: *const [2]Point, clip_rect: Rect, dst: *[2]Point): bool {
    const min_x = if (src[0].x < src[1].x) src[0].x else src[1].x;
    const min_y = if (src[0].y < src[1].y) src[0].y else src[1].y;
    const max_x = if (src[0].x > src[1].x) src[0].x else src[1].x;
    const max_y = if (src[0].y > src[1].y) src[0].y else src[1].y;

    if (bounds := Rect.fromLtrb(min_x, min_y, max_x, max_y)) {
        if (containsNoEmptyCheck(clip_rect, bounds)) {
            dst[0] = src[0];
            dst[1] = src[1];
            return true;
        }
        if (nestedLt(bounds.right(), clip_rect.left(), bounds.width())
            || nestedLt(clip_rect.right(), bounds.left(), bounds.width())
            || nestedLt(bounds.bottom(), clip_rect.top(), bounds.height())
            || nestedLt(clip_rect.bottom(), bounds.top(), bounds.height()))
        {
            return false;
        }
    }

    let index0: usize = if (src[0].y < src[1].y) 0 else 1;
    let index1: usize = if (src[0].y < src[1].y) 1 else 0;
    let tmp: [2]Point = [src[0], src[1]];

    if (tmp[index0].y < clip_rect.top()) {
        tmp[index0] = Point.fromXy(sectWithHorizontal(src, clip_rect.top()), clip_rect.top());
    }
    if (tmp[index1].y > clip_rect.bottom()) {
        tmp[index1] = Point.fromXy(sectWithHorizontal(src, clip_rect.bottom()), clip_rect.bottom());
    }

    index0 = if (tmp[0].x < tmp[1].x) 0 else 1;
    index1 = if (tmp[0].x < tmp[1].x) 1 else 0;

    if (tmp[index1].x <= clip_rect.left() || tmp[index0].x >= clip_rect.right()) {
        if (tmp[0].x != tmp[1].x || tmp[0].x < clip_rect.left() || tmp[0].x > clip_rect.right()) {
            return false;
        }
    }

    if (tmp[index0].x < clip_rect.left()) {
        tmp[index0] = Point.fromXy(clip_rect.left(), sectWithVertical(src, clip_rect.left()));
    }
    if (tmp[index1].x > clip_rect.right()) {
        tmp[index1] = Point.fromXy(clip_rect.right(), sectWithVertical(src, clip_rect.right()));
    }

    dst[0] = tmp[0];
    dst[1] = tmp[1];
    return true;
}

fn nestedLt(a: f32, b: f32, dim: f32): bool {
    return a <= b && (a < b || dim > 0.0);
}

fn containsNoEmptyCheck(outer: Rect, inner: Rect): bool {
    return outer.left() <= inner.left()
        && outer.top() <= inner.top()
        && outer.right() >= inner.right()
        && outer.bottom() >= inner.bottom();
}
