// packages/emath/src/rect.cp — 2D axis-aligned bounding rectangle (emath::Rect)
const std = @import("std");
import { clampF32, lerpF32 } from "./math_ext.cp";
import { Vec2 } from "./vec2.cp";
import { Pos2 } from "./pos2.cp";
import { Rangef } from "./range.cp";
import { Rot2 } from "./rot2.cp";

/// A rectangular region of space.
/// Usually a `Rect` has a positive (or zero) size, and then `min <= max`.
/// In these cases `min` is the left-top corner and `max` is the right-bottom corner.
pub struct Rect {
    /// One of the corners of the rectangle, usually the left top one.
    pub min: Pos2 = Pos2.ZERO,
    /// The other corner, opposing `min`. Usually the right bottom one.
    pub max: Pos2 = Pos2.ZERO,

    /// Infinite rectangle that contains every point.
    pub const EVERYTHING: Rect = Rect{
        .min = Pos2{ .x = -std.math.inf(f32), .y = -std.math.inf(f32) },
        .max = Pos2{ .x = std.math.inf(f32), .y = std.math.inf(f32) },
    };

    /// The inverse of `EVERYTHING`: stretches from positive infinity to negative infinity.
    /// Contains no points. Identity element for `unionWith`.
    pub const NOTHING: Rect = Rect{
        .min = Pos2{ .x = std.math.inf(f32), .y = std.math.inf(f32) },
        .max = Pos2{ .x = -std.math.inf(f32), .y = -std.math.inf(f32) },
    };

    /// An invalid `Rect` filled with `NaN`.
    pub const NAN: Rect = Rect{
        .min = Pos2{ .x = std.math.nan(f32), .y = std.math.nan(f32) },
        .max = Pos2{ .x = std.math.nan(f32), .y = std.math.nan(f32) },
    };

    /// A `Rect` filled with zeroes.
    pub const ZERO: Rect = Rect{ .min = Pos2.ZERO, .max = Pos2.ZERO };

    pub static fn fromMinMax(min_p: Pos2, max_p: Pos2): Rect {
        return Rect{ .min = min_p, .max = max_p };
    }

    /// Left-top corner plus a size (stretching right and down).
    pub static fn fromMinSize(min_p: Pos2, size_v: Vec2): Rect {
        return Rect{
            .min = min_p,
            .max = min_p.addVec(size_v),
        };
    }

    /// A bounding box around a center position and size.
    pub static fn fromCenterSize(center_p: Pos2, size_v: Vec2): Rect {
        const half = size_v.scale(0.5);
        return Rect{
            .min = center_p.subVec(half),
            .max = center_p.addVec(half),
        };
    }

    /// Construct from horizontal and vertical `Rangef`.
    pub static fn fromXYRanges(x_range: Rangef, y_range: Rangef): Rect {
        return Rect{
            .min = Pos2{ .x = x_range.min, .y = y_range.min },
            .max = Pos2{ .x = x_range.max, .y = y_range.max },
        };
    }

    /// Returns the bounding rectangle of the two points.
    pub static fn fromTwoPos(a: Pos2, b: Pos2): Rect {
        return Rect{
            .min = a.min(b),
            .max = a.max(b),
        };
    }

    /// A zero-sized rectangle located at a single point `point` (matching `Rect::from_pos`).
    pub static fn fromPos(point: Pos2): Rect {
        return Rect{ .min = point, .max = point };
    }

    /// Construct from `[min, max]` array.
    pub static fn fromArray(arr: [2]Pos2): Rect {
        return Rect{ .min = arr[0], .max = arr[1] };
    }

    /// Bounding rectangle around a slice of points (`NOTHING` if empty).
    pub static fn fromPoints(points: []const Pos2): Rect {
        let r = Rect.NOTHING;
        let i: usize = 0;
        while (i < points.len) {
            r.extendWith(points[i]);
            i += 1;
        }
        return r;
    }

    /// A `Rect` that contains every point to the right of `x`.
    pub static fn everythingRightOf(x: f32): Rect {
        let r = Rect.EVERYTHING;
        r.min.x = x;
        return r;
    }

    /// A `Rect` that contains every point to the left of `x`.
    pub static fn everythingLeftOf(x: f32): Rect {
        let r = Rect.EVERYTHING;
        r.max.x = x;
        return r;
    }

    /// A `Rect` that contains every point below `y`.
    pub static fn everythingBelow(y: f32): Rect {
        let r = Rect.EVERYTHING;
        r.min.y = y;
        return r;
    }

    /// A `Rect` that contains every point above `y`.
    pub static fn everythingAbove(y: f32): Rect {
        let r = Rect.EVERYTHING;
        r.max.y = y;
        return r;
    }

    pub fn eq(other: Rect): bool {
        return _.min.eq(other.min) and _.max.eq(other.max);
    }

    /// Copy of this rect with `min.x` replaced.
    pub fn withMinX(min_x: f32): Rect {
        return Rect{ .min = Pos2{ .x = min_x, .y = _.min.y }, .max = _.max };
    }

    /// Copy of this rect with `min.y` replaced.
    pub fn withMinY(min_y: f32): Rect {
        return Rect{ .min = Pos2{ .x = _.min.x, .y = min_y }, .max = _.max };
    }

    /// Copy of this rect with `max.x` replaced.
    pub fn withMaxX(max_x: f32): Rect {
        return Rect{ .min = _.min, .max = Pos2{ .x = max_x, .y = _.max.y } };
    }

    /// Copy of this rect with `max.y` replaced.
    pub fn withMaxY(max_y: f32): Rect {
        return Rect{ .min = _.min, .max = Pos2{ .x = _.max.x, .y = max_y } };
    }

    /// Expand by `amnt` on all sides.
    pub fn expand(amnt: f32): Rect {
        return _.expand2(Vec2.splat(amnt));
    }

    /// Expand by `amnt.x` horizontally and `amnt.y` vertically.
    pub fn expand2(amnt: Vec2): Rect {
        return Rect{
            .min = _.min.subVec(amnt),
            .max = _.max.addVec(amnt),
        };
    }

    /// Shrink by `amnt` on all sides.
    pub fn shrink(amnt: f32): Rect {
        return _.expand(-amnt);
    }

    /// Shrink by `amnt.x` horizontally and `amnt.y` vertically.
    pub fn shrink2(amnt: Vec2): Rect {
        return _.expand2(amnt.neg());
    }

    /// Translate by `delta`.
    pub fn translate(delta: Vec2): Rect {
        return Rect{
            .min = _.min.addVec(delta),
            .max = _.max.addVec(delta),
        };
    }

    /// Scale both `min` and `max` from the origin by `factor`.
    pub fn scaleFromOrigin(factor: f32): Rect {
        return Rect{
            .min = Pos2{ .x = _.min.x * factor, .y = _.min.y * factor },
            .max = Pos2{ .x = _.max.x * factor, .y = _.max.y * factor },
        };
    }

    /// Rotate around center by 90 degrees (swapping width & height).
    pub fn rot90(): Rect {
        const c = _.center();
        const s = _.size();
        return Rect.fromCenterSize(c, Vec2{ .x = s.y, .y = s.x });
    }

    /// Intersect two rectangles.
    pub fn intersect(other: Rect): Rect {
        return Rect{
            .min = _.min.max(other.min),
            .max = _.max.min(other.max),
        };
    }

    /// Bounding union of two rectangles.
    pub fn unionWith(other: Rect): Rect {
        return Rect{
            .min = _.min.min(other.min),
            .max = _.max.max(other.max),
        };
    }

    /// Extend in-place to include point `p`.
    pub fn extendWith(*_, p: Pos2) {
        _.min = _.min.min(p);
        _.max = _.max.max(p);
    }

    /// Extend in-place to include `x`.
    pub fn extendWithX(*_, x: f32) {
        if (x < _.min.x) _.min.x = x;
        if (x > _.max.x) _.max.x = x;
    }

    /// Extend in-place to include `y`.
    pub fn extendWithY(*_, y: f32) {
        if (y < _.min.y) _.min.y = y;
        if (y > _.max.y) _.max.y = y;
    }

    /// Set center while preserving size.
    pub fn setCenter(*_, center_p: Pos2) {
        const delta = center_p.subPos(_.center());
        _.min = _.min.addVec(delta);
        _.max = _.max.addVec(delta);
    }

    /// Set width keeping left edge fixed.
    pub fn setWidth(*_, w: f32) {
        _.max.x = _.min.x + w;
    }

    /// Set height keeping top edge fixed.
    pub fn setHeight(*_, h: f32) {
        _.max.y = _.min.y + h;
    }

    /// Set left edge.
    pub fn setLeft(*_, x: f32) { _.min.x = x; }
    /// Set right edge.
    pub fn setRight(*_, x: f32) { _.max.x = x; }
    /// Set top edge.
    pub fn setTop(*_, y: f32) { _.min.y = y; }
    /// Set bottom edge.
    pub fn setBottom(*_, y: f32) { _.max.y = y; }

    /// Size vector `max - min`.
    pub fn size(): Vec2 {
        return _.max.subPos(_.min);
    }

    pub fn width(): f32 {
        return _.max.x - _.min.x;
    }

    pub fn height(): f32 {
        return _.max.y - _.min.y;
    }

    pub fn area(): f32 {
        return _.width() * _.height();
    }

    /// `width / height`, or `NaN` if height is 0.
    pub fn aspectRatio(): f32 {
        return _.width() / _.height();
    }

    pub fn left(): f32 { return _.min.x; }
    pub fn right(): f32 { return _.max.x; }
    pub fn top(): f32 { return _.min.y; }
    pub fn bottom(): f32 { return _.max.y; }

    pub fn xRange(): Rangef { return Rangef{ .min = _.min.x, .max = _.max.x }; }
    pub fn yRange(): Rangef { return Rangef{ .min = _.min.y, .max = _.max.y }; }

    pub fn center(): Pos2 {
        return Pos2{
            .x = 0.5 * (_.min.x + _.max.x),
            .y = 0.5 * (_.min.y + _.max.y),
        };
    }

    pub fn leftTop(): Pos2 { return Pos2{ .x = _.min.x, .y = _.min.y }; }
    pub fn centerTop(): Pos2 { return Pos2{ .x = 0.5 * (_.min.x + _.max.x), .y = _.min.y }; }
    pub fn rightTop(): Pos2 { return Pos2{ .x = _.max.x, .y = _.min.y }; }
    pub fn leftCenter(): Pos2 { return Pos2{ .x = _.min.x, .y = 0.5 * (_.min.y + _.max.y) }; }
    pub fn rightCenter(): Pos2 { return Pos2{ .x = _.max.x, .y = 0.5 * (_.min.y + _.max.y) }; }
    pub fn leftBottom(): Pos2 { return Pos2{ .x = _.min.x, .y = _.max.y }; }
    pub fn centerBottom(): Pos2 { return Pos2{ .x = 0.5 * (_.min.x + _.max.x), .y = _.max.y }; }
    pub fn rightBottom(): Pos2 { return Pos2{ .x = _.max.x, .y = _.max.y }; }

    /// Linearly interpolate inside the rectangle using normalized UV coordinates `(u, v)`.
    pub fn lerpInside(t: Vec2): Pos2 {
        return Pos2{
            .x = lerpF32(_.min.x, _.max.x, t.x),
            .y = lerpF32(_.min.y, _.max.y, t.y),
        };
    }

    /// True if `p` is inside or on the boundary of this rectangle.
    pub fn contains(p: Pos2): bool {
        return _.min.x <= p.x and p.x <= _.max.x and _.min.y <= p.y and p.y <= _.max.y;
    }

    /// True if `self` completely contains `other`.
    pub fn containsRect(other: Rect): bool {
        return _.contains(other.min) and _.contains(other.max);
    }

    /// True if `self` and `other` share at least one point.
    pub fn intersects(other: Rect): bool {
        return _.min.x <= other.max.x and other.min.x <= _.max.x and
            _.min.y <= other.max.y and other.min.y <= _.max.y;
    }

    /// Clamp point `p` to lie inside this rectangle.
    pub fn clamp(p: Pos2): Pos2 {
        return p.clamp(_.min, _.max);
    }

    /// Squared distance from `p` to this rectangle (0 if inside).
    pub fn distanceSqToPos(p: Pos2): f32 {
        let dx: f32 = 0.0;
        if (p.x < _.min.x) {
            dx = _.min.x - p.x;
        } else if (p.x > _.max.x) {
            dx = p.x - _.max.x;
        }
        let dy: f32 = 0.0;
        if (p.y < _.min.y) {
            dy = _.min.y - p.y;
        } else if (p.y > _.max.y) {
            dy = p.y - _.max.y;
        }
        return dx * dx + dy * dy;
    }

    /// Distance from `p` to this rectangle (0 if inside).
    pub fn distanceToPos(p: Pos2): f32 {
        return @sqrt(_.distanceSqToPos(p));
    }

    /// Signed distance to boundary: negative inside, positive outside.
    pub fn signedDistanceToPos(p: Pos2): f32 {
        const dx = @max(_.min.x - p.x, p.x - _.max.x);
        const dy = @max(_.min.y - p.y, p.y - _.max.y);
        if (dx > 0.0 and dy > 0.0) {
            return std.math.hypot(dx, dy);
        }
        return if (dx > dy) dx else dy;
    }

    /// True if `width >= 0` and `height >= 0`.
    pub fn isPositive(): bool {
        return _.min.x <= _.max.x and _.min.y <= _.max.y;
    }

    /// True if `width < 0` or `height < 0`.
    pub fn isNegative(): bool {
        return _.min.x > _.max.x or _.min.y > _.max.y;
    }

    /// True if both corners are finite.
    pub fn isFinite(): bool {
        return _.min.isFinite() and _.max.isFinite();
    }

    /// True if any coordinate is NaN.
    pub fn anyNan(): bool {
        return _.min.anyNan() or _.max.anyNan();
    }

    /// Split horizontally at `x`, returning `[left_rect, right_rect]`.
    pub fn splitLeftRightAtX(x: f32): [2]Rect {
        const sx = clampF32(x, _.min.x, _.max.x);
        return [
            Rect{ .min = _.min, .max = Pos2{ .x = sx, .y = _.max.y } },
            Rect{ .min = Pos2{ .x = sx, .y = _.min.y }, .max = _.max },
        ];
    }

    /// Split horizontally at fraction `frac` in `[0, 1]`.
    pub fn splitLeftRightAtFraction(frac: f32): [2]Rect {
        return _.splitLeftRightAtX(lerpF32(_.min.x, _.max.x, frac));
    }

    /// Split vertically at `y`, returning `[top_rect, bottom_rect]`.
    pub fn splitTopBottomAtY(y: f32): [2]Rect {
        const sy = clampF32(y, _.min.y, _.max.y);
        return [
            Rect{ .min = _.min, .max = Pos2{ .x = _.max.x, .y = sy } },
            Rect{ .min = Pos2{ .x = _.min.x, .y = sy }, .max = _.max },
        ];
    }

    /// Split vertically at fraction `frac` in `[0, 1]`.
    pub fn splitTopBottomAtFraction(frac: f32): [2]Rect {
        return _.splitTopBottomAtY(lerpF32(_.min.y, _.max.y, frac));
    }

    /// Floor both corners.
    pub fn floor(): Rect {
        return Rect{ .min = _.min.floor(), .max = _.max.floor() };
    }

    /// Round both corners.
    pub fn round(): Rect {
        return Rect{ .min = _.min.round(), .max = _.max.round() };
    }

    /// Ceil both corners.
    pub fn ceil(): Rect {
        return Rect{ .min = _.min.ceil(), .max = _.max.ceil() };
    }

    /// Return `[min, max]` as a 2-element array.
    pub fn toArray(): [2]Pos2 {
        return [_.min, _.max];
    }

    /// Return the 4 corners `[leftTop, rightTop, rightBottom, leftBottom]`.
    pub fn corners(): [4]Pos2 {
        return [_.leftTop(), _.rightTop(), _.rightBottom(), _.leftBottom()];
    }

    /// Scale up by `scale_factor` in each direction, keeping the center fixed (`Rect::scale_from_center`).
    pub fn scaleFromCenter(scale_factor: f32): Rect {
        return _.scaleFromCenter2(Vec2.splat(scale_factor));
    }

    /// Scale up by `scale_factor.x` / `scale_factor.y`, keeping the center fixed (`Rect::scale_from_center2`).
    pub fn scaleFromCenter2(scale_factor: Vec2): Rect {
        return Rect.fromCenterSize(_.center(), _.size().mul(scale_factor));
    }

    /// Rotate the 4 corners by `rot` around the origin and return their axis-aligned bounding box (`Rect::rotate_bb`).
    pub fn rotateBb(rot: Rot2): Rect {
        const a = rot.mulVec(_.leftTop().toVec2());
        const b = rot.mulVec(_.rightTop().toVec2());
        const c = rot.mulVec(_.leftBottom().toVec2());
        const d = rot.mulVec(_.rightBottom().toVec2());
        const min_v = a.min(b).min(c).min(d);
        const max_v = a.max(b).max(c).max(d);
        return Rect{
            .min = Pos2.fromVec2(min_v),
            .max = Pos2.fromVec2(max_v),
        };
    }

    /// Upstream alias for `unionWith`.
    pub fn unionRect(other: Rect): Rect {
        return _.unionWith(other);
    }

    /// Extend in-place to enclose `other`.
    pub fn extendWithRect(*_, other: Rect) {
        _.min = _.min.min(other.min);
        _.max = _.max.max(other.max);
    }

    /// Multiply both corners by scalar `factor` (matching `Mul<f32> for Rect`).
    pub fn mulScalar(factor: f32): Rect {
        return _.scaleFromOrigin(factor);
    }

    /// Divide both corners by scalar `factor` (matching `Div<f32> for Rect`).
    pub fn divScalar(factor: f32): Rect {
        return Rect{
            .min = Pos2{ .x = _.min.x / factor, .y = _.min.y / factor },
            .max = Pos2{ .x = _.max.x / factor, .y = _.max.y / factor },
        };
    }

    /// Horizontal center coordinate.
    pub fn centerX(): f32 {
        return 0.5 * (_.min.x + _.max.x);
    }

    /// Vertical center coordinate.
    pub fn centerY(): f32 {
        return 0.5 * (_.min.y + _.max.y);
    }

    /// Set horizontal center while preserving width.
    pub fn setCenterX(*_, cx: f32) {
        const dx = cx - _.centerX();
        _.min.x += dx;
        _.max.x += dx;
    }

    /// Set vertical center while preserving height.
    pub fn setCenterY(*_, cy: f32) {
        const dy = cy - _.centerY();
        _.min.y += dy;
        _.max.y += dy;
    }

    /// Mutable pointer to left edge (`min.x`).
    pub fn leftMut(*_): *f32 { return &_.min.x; }
    /// Mutable pointer to right edge (`max.x`).
    pub fn rightMut(*_): *f32 { return &_.max.x; }
    /// Mutable pointer to top edge (`min.y`).
    pub fn topMut(*_): *f32 { return &_.min.y; }
    /// Mutable pointer to bottom edge (`max.y`).
    pub fn bottomMut(*_): *f32 { return &_.max.y; }

    /// `[w/h, 1]` for wide rects and `[1, h/w]` for portrait rects (`Rect::square_proportions`).
    pub fn squareProportions(): Vec2 {
        const w = _.width();
        const h = _.height();
        if (w > h) {
            return Vec2{ .x = w / h, .y = 1.0 };
        }
        return Vec2{ .x = 1.0, .y = h / w };
    }

    /// Linearly interpolate both `min` and `max` toward `other` (`Rect::lerp_towards`).
    pub fn lerpTowards(other: Rect, t: f32): Rect {
        return Rect{
            .min = _.min.lerp(other.min, t),
            .max = _.max.lerp(other.max, t),
        };
    }

    /// The extent along `axis`: `0` for x, `1` for y (`Rect::range_along`).
    pub fn rangeAlong(axis: usize): Rangef {
        if (axis == 0) return _.xRange();
        return _.yRange();
    }

    /// The size along `axis`: `0` for width, `1` for height (`Rect::size_along`).
    pub fn sizeAlong(axis: usize): f32 {
        if (axis == 0) return _.width();
        return _.height();
    }

    /// Vertical range from bottom to top (`max.y..=min.y`, matching `Rect::bottom_up_range`).
    pub fn bottomUpRange(): Rangef {
        return Rangef{ .min = _.max.y, .max = _.min.y };
    }

    /// Ensure `min <= max` along both axes by swapping inverted edges.
    pub fn asPositive(): Rect {
        return Rect.fromTwoPos(_.min, _.max);
    }

    /// Approximate equality within `eps`.
    pub fn approxEq(other: Rect, eps: f32): bool {
        return _.min.approxEq(other.min, eps) and _.max.approxEq(other.max, eps);
    }

    /// Does this `Rect` intersect the ray starting at `origin` with normalized direction `dir`?
    /// A ray starting inside the rect returns `true` (`Rect::intersects_ray`).
    pub fn intersectsRay(origin: Pos2, dir: Vec2): bool {
        let tmin: f32 = -std.math.inf(f32);
        let tmax: f32 = std.math.inf(f32);

        if (dir.x != 0.0) {
            const tx1 = (_.min.x - origin.x) / dir.x;
            const tx2 = (_.max.x - origin.x) / dir.x;
            const lo = if (tx1 < tx2) tx1 else tx2;
            const hi = if (tx1 > tx2) tx1 else tx2;
            if (lo > tmin) tmin = lo;
            if (hi < tmax) tmax = hi;
        } else if (origin.x < _.min.x or origin.x > _.max.x) {
            return false;
        }

        if (dir.y != 0.0) {
            const ty1 = (_.min.y - origin.y) / dir.y;
            const ty2 = (_.max.y - origin.y) / dir.y;
            const lo = if (ty1 < ty2) ty1 else ty2;
            const hi = if (ty1 > ty2) ty1 else ty2;
            if (lo > tmin) tmin = lo;
            if (hi < tmax) tmax = hi;
        } else if (origin.y < _.min.y or origin.y > _.max.y) {
            return false;
        }

        return 0.0 <= tmax and tmin <= tmax;
    }

    /// Intersection point of a ray leaving the rect center along normalized direction `dir`
    /// (`Rect::intersects_ray_from_center`).
    pub fn intersectsRayFromCenter(dir: Vec2): Pos2 {
        const c = _.center();
        let tmin: f32 = -std.math.inf(f32);
        let tmax: f32 = std.math.inf(f32);

        let axis: usize = 0;
        while (axis < 2) {
            const d_i = dir.at(axis);
            if (d_i != 0.0) {
                const inv_d = 1.0 / -d_i;
                let t0 = (_.min.at(axis) - c.at(axis)) * inv_d;
                let t1 = (_.max.at(axis) - c.at(axis)) * inv_d;
                if (inv_d < 0.0) {
                    const tmp = t0;
                    t0 = t1;
                    t1 = tmp;
                }
                if (t0 > tmin) tmin = t0;
                if (t1 < tmax) tmax = t1;
            }
            axis += 1;
        }

        const t = if (tmax < tmin) tmax else tmin;
        return c.addVec(dir.neg().scale(t));
    }

    /// Return the non-overlapping parts of `self` outside all rectangles in `others`
    /// (`Rect::subtract`). Cuts into horizontal bands and merges adjacent bands sharing the same x-range.
    pub fn subtract(allocator: std.mem.Allocator, others: []const Rect): std.ArrayListUnmanaged(Rect) {
        let clipped: std.ArrayListUnmanaged(Rect) = .empty;
        defer clipped.deinit(allocator);
        let i: usize = 0;
        while (i < others.len) {
            const inter = others[i].intersect(_);
            if (inter.min.x < inter.max.x and inter.min.y < inter.max.y) {
                clipped.append(allocator, inter) catch {};
            }
            i += 1;
        }

        let ys: std.ArrayListUnmanaged(f32) = .empty;
        defer ys.deinit(allocator);
        ys.append(allocator, _.min.y) catch {};
        ys.append(allocator, _.max.y) catch {};
        i = 0;
        while (i < clipped.items.len) {
            ys.append(allocator, clipped.items[i].min.y) catch {};
            ys.append(allocator, clipped.items[i].max.y) catch {};
            i += 1;
        }

        // Insertion sort ascending on ys
        i = 1;
        while (i < ys.items.len) {
            const key = ys.items[i];
            let j: usize = i;
            while (j > 0 and ys.items[j - 1] > key) {
                ys.items[j] = ys.items[j - 1];
                j -= 1;
            }
            ys.items[j] = key;
            i += 1;
        }

        // Deduplicate ys in place
        let unique_ys: std.ArrayListUnmanaged(f32) = .empty;
        defer unique_ys.deinit(allocator);
        i = 0;
        while (i < ys.items.len) {
            if (unique_ys.items.len == 0 or unique_ys.items[unique_ys.items.len - 1] != ys.items[i]) {
                unique_ys.append(allocator, ys.items[i]) catch {};
            }
            i += 1;
        }

        let parts: std.ArrayListUnmanaged(Rect) = .empty;
        let open: std.ArrayListUnmanaged(Rect) = .empty;
        defer open.deinit(allocator);

        if (unique_ys.items.len < 2) {
            return parts;
        }

        let b: usize = 0;
        while (b + 1 < unique_ys.items.len) {
            const top_y = unique_ys.items[b];
            const bot_y = unique_ys.items[b + 1];

            let cuts: std.ArrayListUnmanaged(Rangef) = .empty;
            defer cuts.deinit(allocator);
            i = 0;
            while (i < clipped.items.len) {
                const c_r = clipped.items[i];
                if (c_r.min.y < bot_y and top_y < c_r.max.y) {
                    cuts.append(allocator, c_r.xRange()) catch {};
                }
                i += 1;
            }

            // Sort cuts by min.x
            i = 1;
            while (i < cuts.items.len) {
                const key_c = cuts.items[i];
                let j: usize = i;
                while (j > 0 and cuts.items[j - 1].min > key_c.min) {
                    cuts.items[j] = cuts.items[j - 1];
                    j -= 1;
                }
                cuts.items[j] = key_c;
                i += 1;
            }

            let in_band: std.ArrayListUnmanaged(Rangef) = .empty;
            defer in_band.deinit(allocator);
            let x_cur = _.min.x;
            i = 0;
            while (i < cuts.items.len) {
                const cut = cuts.items[i];
                if (x_cur < cut.min) {
                    in_band.append(allocator, Rangef.init(x_cur, cut.min)) catch {};
                }
                if (cut.max > x_cur) {
                    x_cur = cut.max;
                }
                i += 1;
            }
            if (x_cur < _.max.x) {
                in_band.append(allocator, Rangef.init(x_cur, _.max.x)) catch {};
            }

            let still_open: std.ArrayListUnmanaged(Rect) = .empty;
            i = 0;
            while (i < in_band.items.len) {
                const xr = in_band.items[i];
                let found_idx: usize? = null;
                let k: usize = 0;
                while (k < open.items.len) {
                    if (open.items[k].xRange().eq(xr)) {
                        found_idx = k;
                        break;
                    }
                    k += 1;
                }
                if (idx := found_idx) {
                    let part = open.swapRemove(idx);
                    part.max.y = bot_y;
                    still_open.append(allocator, part) catch {};
                } else {
                    still_open.append(allocator, Rect.fromXYRanges(xr, Rangef.init(top_y, bot_y))) catch {};
                }
                i += 1;
            }

            // Flush remaining closed rects from `open` into `parts`
            i = 0;
            while (i < open.items.len) {
                parts.append(allocator, open.items[i]) catch {};
                i += 1;
            }
            open.deinit(allocator);
            open = still_open;
            b += 1;
        }

        i = 0;
        while (i < open.items.len) {
            parts.append(allocator, open.items[i]) catch {};
            i += 1;
        }
        return parts;
    }

    /// Format `[[min.x min.y] - [max.x max.y]]` into `buf`.
    pub fn format(buf: []u8): []const u8 {
        return std.fmt.bufPrint(buf, "[[{d:.2} {d:.2}] - [{d:.2} {d:.2}]]", .{
            _.min.x,
            _.min.y,
            _.max.x,
            _.max.y,
        }) catch "";
    }
}
