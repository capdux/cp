// Ported 1:1 from tiny-skia-path@0.12.0 `src/rect.rs` + `src/size.rs`
const std = @import("std");
import { FiniteF32, NonZeroPositiveF32 } from "strict-num";
import { F32_MAX, F32_MIN, saturateFloor, saturateCeil, saturateRound } from "./floating_point.cp";
import { f32x4 } from "./f32x4_t.cp";
import { Point } from "./point.cp";
import { f32Min, f32Max } from "./scalar.cp";
import { Transform } from "./transform.cp";

// ============================================================================
// Integer & Float Checked Arithmetic Helpers
// ============================================================================

fn checkedI32Add(a: i32, b: i32): i32? {
    const res = @addWithOverflow(a, b);
    if (res[1] != 0) { return null; }
    return res[0];
}

fn checkedI32Sub(a: i32, b: i32): i32? {
    const res = @subWithOverflow(a, b);
    if (res[1] != 0) { return null; }
    return res[0];
}

fn satI32Add(a: i32, b: i32): i32 {
    return a +| b;
}

fn satI32Sub(a: i32, b: i32): i32 {
    return a -| b;
}

fn u32ToI32Checked(v: u32): i32? {
    if (v > @as(u32, @intCast(std.math.maxInt(i32)))) {
        return null;
    }
    return @intCast(v);
}

fn i32ToU32Checked(v: i32): u32? {
    if (v < 0) {
        return null;
    }
    return @intCast(v);
}

fn checkedF32Sub(a: f32, b: f32): f32? {
    const n: f64 = (a as f64) - (b as f64);
    if (n > (F32_MIN as f64) && n < (F32_MAX as f64)) {
        return n as f32;
    }
    return null;
}

fn clampF32ToU32(x: f32): u32 {
    if (!(x > 0.0)) {
        return 0;
    }
    if (x >= 4294967295.0) {
        return std.math.maxInt(u32);
    }
    return @intFromFloat(x);
}

// ============================================================================
// IntSize & Size (mirrors `src/size.rs`)
// ============================================================================

/// Dimensions pair returned by `IntSize.dimensions()`.
pub struct IntDimensions {
    pub width: u32,
    pub height: u32,
}

/// An integer size with positive, non-zero width and height.
pub struct IntSize {
    w: u32,
    h: u32,

    /// Creates a new `IntSize` from width and height.
    pub static fn fromWh(w: u32, h: u32): IntSize? {
        if (w == 0 || h == 0) {
            return null;
        }
        return IntSize { w: w, h: h };
    }

    pub static fn fromWhSafe(w: u32, h: u32): IntSize {
        return IntSize { w: w, h: h };
    }

    pub fn width(): u32 { return _.w; }
    pub fn height(): u32 { return _.h; }

    pub fn dimensions(): IntDimensions {
        return IntDimensions { width: _.w, height: _.h };
    }

    pub fn eql(other: IntSize): bool {
        return _.w == other.w && _.h == other.h;
    }

    /// Scales current size by the specified factor.
    pub fn scaleBy(factor: f32): IntSize? {
        const nw = clampF32ToU32(@round(@as(f32, @floatFromInt(_.w)) * factor));
        const nh = clampF32ToU32(@round(@as(f32, @floatFromInt(_.h)) * factor));
        return IntSize.fromWh(nw, nh);
    }

    /// Scales current size to the specified size.
    pub fn scaleTo(to: IntSize): IntSize {
        return sizeScale(_.*, to, false);
    }

    /// Scales current size to the specified width.
    pub fn scaleToWidth(new_width: u32): IntSize? {
        const nh = @ceil(@as(f32, @floatFromInt(new_width)) * @as(f32, @floatFromInt(_.h)) / @as(f32, @floatFromInt(_.w)));
        return IntSize.fromWh(new_width, clampF32ToU32(nh));
    }

    /// Scales current size to the specified height.
    pub fn scaleToHeight(new_height: u32): IntSize? {
        const nw = @ceil(@as(f32, @floatFromInt(new_height)) * @as(f32, @floatFromInt(_.w)) / @as(f32, @floatFromInt(_.h)));
        return IntSize.fromWh(clampF32ToU32(nw), new_height);
    }

    /// Converts into `Size`.
    pub fn toSize(): Size {
        return Size.fromWh(@floatFromInt(_.w), @floatFromInt(_.h)).?;
    }

    /// Converts into `IntRect` at `(rx, ry)`.
    pub fn toIntRect(rx: i32, ry: i32): IntRect {
        return IntRect.fromXywh(rx, ry, _.w, _.h).?;
    }
}

fn sizeScale(s1: IntSize, s2: IntSize, expand: bool): IntSize {
    const rw = clampF32ToU32(@ceil(@as(f32, @floatFromInt(s2.h)) * @as(f32, @floatFromInt(s1.w)) / @as(f32, @floatFromInt(s1.h))));
    const with_h = if (expand) (rw <= s2.w) else (rw >= s2.w);
    if (!with_h) {
        return IntSize.fromWh(rw, s2.h).?;
    }
    const nh = clampF32ToU32(@ceil(@as(f32, @floatFromInt(s2.w)) * @as(f32, @floatFromInt(s1.h)) / @as(f32, @floatFromInt(s1.w))));
    return IntSize.fromWh(s2.w, nh).?;
}

/// A size with positive, non-zero, finite width and height.
pub struct Size {
    w: NonZeroPositiveF32,
    h: NonZeroPositiveF32,

    /// Creates a new `Size` from width and height.
    pub static fn fromWh(w: f32, h: f32): Size? {
        const wf = NonZeroPositiveF32.new(w) orelse return null;
        const hf = NonZeroPositiveF32.new(h) orelse return null;
        return Size { w: wf, h: hf };
    }

    pub fn width(): f32 { return _.w.get(); }
    pub fn height(): f32 { return _.h.get(); }

    pub fn eql(other: Size): bool {
        return _.w.get() == other.w.get() && _.h.get() == other.h.get();
    }

    /// Scales current size to specified size.
    pub fn scaleTo(to: Size): Size {
        return sizeScaleF32(_.*, to, false);
    }

    /// Expands current size to specified size.
    pub fn expandTo(to: Size): Size {
        return sizeScaleF32(_.*, to, true);
    }

    /// Scales current size by the specified factor.
    pub fn scaleBy(factor: f32): Size? {
        return Size.fromWh(_.width() * factor, _.height() * factor);
    }

    /// Scales current size to the specified width.
    pub fn scaleToWidth(new_width: f32): Size? {
        const new_height = new_width * _.height() / _.width();
        return Size.fromWh(new_width, new_height);
    }

    /// Scales current size to the specified height.
    pub fn scaleToHeight(new_height: f32): Size? {
        const new_width = new_height * _.width() / _.height();
        return Size.fromWh(new_width, new_height);
    }

    /// Converts into `IntSize`.
    pub fn toIntSize(): IntSize {
        const rw = clampF32ToU32(@round(_.width()));
        const rh = clampF32ToU32(@round(_.height()));
        return IntSize.fromWh(if (rw > 1) rw else 1, if (rh > 1) rh else 1).?;
    }

    /// Converts into `Rect` at `(rx, ry)`.
    pub fn toRect(rx: f32, ry: f32): Rect? {
        return Rect.fromXywh(rx, ry, _.w.get(), _.h.get());
    }

    /// Converts into `NonZeroRect` at `(rx, ry)`.
    pub fn toNonZeroRect(rx: f32, ry: f32): NonZeroRect {
        return NonZeroRect.fromXywh(rx, ry, _.w.get(), _.h.get()).?;
    }
}

fn sizeScaleF32(s1: Size, s2: Size, expand: bool): Size {
    const rw = s2.h.get() * s1.w.get() / s1.h.get();
    const with_h = if (expand) (rw <= s2.w.get()) else (rw >= s2.w.get());
    if (!with_h) {
        return Size.fromWh(rw, s2.h.get()).?;
    }
    const nh = s2.w.get() * s1.h.get() / s1.w.get();
    return Size.fromWh(s2.w.get(), nh).?;
}

// ============================================================================
// IntRect (mirrors `src/rect.rs`)
// ============================================================================

/// An integer rectangle with width and height in `1..=i32::MAX` and non-overflowing edges.
pub struct IntRect {
    rx: i32,
    ry: i32,
    w: u32,
    h: u32,

    /// Creates a new `IntRect`.
    pub static fn fromXywh(rx: i32, ry: i32, w: u32, h: u32): IntRect? {
        if (w == 0 || h == 0) {
            return null;
        }
        const wi = u32ToI32Checked(w) orelse return null;
        const hi = u32ToI32Checked(h) orelse return null;
        * = checkedI32Add(rx, wi) orelse return null;
        * = checkedI32Add(ry, hi) orelse return null;
        return IntRect { rx: rx, ry: ry, w: w, h: h };
    }

    /// Creates a new `IntRect` from edges.
    pub static fn fromLtrb(l: i32, t: i32, r: i32, b: i32): IntRect? {
        const dw = checkedI32Sub(r, l) orelse return null;
        const dh = checkedI32Sub(b, t) orelse return null;
        const w = i32ToU32Checked(dw) orelse return null;
        const h = i32ToU32Checked(dh) orelse return null;
        return IntRect.fromXywh(l, t, w, h);
    }

    pub fn x(): i32 { return _.rx; }
    pub fn y(): i32 { return _.ry; }
    pub fn width(): u32 { return _.w; }
    pub fn height(): u32 { return _.h; }
    pub fn left(): i32 { return _.rx; }
    pub fn top(): i32 { return _.ry; }
    pub fn right(): i32 { return _.rx + @as(i32, @intCast(_.w)); }
    pub fn bottom(): i32 { return _.ry + @as(i32, @intCast(_.h)); }

    pub fn eql(other: IntRect): bool {
        return _.rx == other.rx && _.ry == other.ry && _.w == other.w && _.h == other.h;
    }

    /// Returns rect's `IntSize`.
    pub fn size(): IntSize {
        return IntSize.fromWhSafe(_.w, _.h);
    }

    /// Checks that this rect completely includes `other`.
    pub fn contains(other: IntRect): bool {
        return _.rx <= other.rx
            && _.ry <= other.ry
            && _.right() >= other.right()
            && _.bottom() >= other.bottom();
    }

    /// Returns an intersection of two rectangles, or `null`.
    pub fn intersect(other: IntRect): IntRect? {
        const l = if (_.rx > other.rx) _.rx else other.rx;
        const t = if (_.ry > other.ry) _.ry else other.ry;
        const r = if (_.right() < other.right()) _.right() else other.right();
        const b = if (_.bottom() < other.bottom()) _.bottom() else other.bottom();

        const dw = checkedI32Sub(r, l) orelse return null;
        const dh = checkedI32Sub(b, t) orelse return null;
        const w = i32ToU32Checked(dw) orelse return null;
        const h = i32ToU32Checked(dh) orelse return null;
        return IntRect.fromXywh(l, t, w, h);
    }

    /// Insets the rectangle.
    pub fn inset(dx: i32, dy: i32): IntRect? {
        return IntRect.fromLtrb(
            _.left() + dx,
            _.top() + dy,
            _.right() - dx,
            _.bottom() - dy,
        );
    }

    /// Outsets the rectangle.
    pub fn makeOutset(dx: i32, dy: i32): IntRect? {
        return IntRect.fromLtrb(
            satI32Sub(_.left(), dx),
            satI32Sub(_.top(), dy),
            satI32Add(_.right(), dx),
            satI32Add(_.bottom(), dy),
        );
    }

    /// Translates the rect by `(tx, ty)`.
    pub fn translate(tx: i32, ty: i32): IntRect? {
        return IntRect.fromXywh(_.rx + tx, _.ry + ty, _.w, _.h);
    }

    /// Translates the rect to `(nx, ny)`.
    pub fn translateTo(nx: i32, ny: i32): IntRect? {
        return IntRect.fromXywh(nx, ny, _.w, _.h);
    }

    /// Converts into `Rect`.
    pub fn toRect(): Rect {
        const fx: f32 = @floatFromInt(_.rx);
        const fy: f32 = @floatFromInt(_.ry);
        return Rect.fromLtrb(
            fx,
            fy,
            fx + @as(f32, @floatFromInt(_.w)),
            fy + @as(f32, @floatFromInt(_.h)),
        ).?;
    }
}

// ============================================================================
// Rect (mirrors `src/rect.rs`)
// ============================================================================

/// A finite rectangle defined by left, top, right, and bottom edges (`left <= right`, `top <= bottom`).
pub struct Rect {
    l: FiniteF32,
    t: FiniteF32,
    r: FiniteF32,
    b: FiniteF32,

    /// Creates a new `Rect` from edges.
    pub static fn fromLtrb(l: f32, t: f32, r: f32, b: f32): Rect? {
        const lf = FiniteF32.new(l) orelse return null;
        const tf = FiniteF32.new(t) orelse return null;
        const rf = FiniteF32.new(r) orelse return null;
        const bf = FiniteF32.new(b) orelse return null;

        if (lf.get() <= rf.get() && tf.get() <= bf.get()) {
            * = checkedF32Sub(rf.get(), lf.get()) orelse return null;
            * = checkedF32Sub(bf.get(), tf.get()) orelse return null;
            return Rect { l: lf, t: tf, r: rf, b: bf };
        }
        return null;
    }

    /// Creates a new `Rect` from position and size.
    pub static fn fromXywh(rx: f32, ry: f32, w: f32, h: f32): Rect? {
        return Rect.fromLtrb(rx, ry, w + rx, h + ry);
    }

    pub fn left(): f32 { return _.l.get(); }
    pub fn top(): f32 { return _.t.get(); }
    pub fn right(): f32 { return _.r.get(); }
    pub fn bottom(): f32 { return _.b.get(); }
    pub fn x(): f32 { return _.l.get(); }
    pub fn y(): f32 { return _.t.get(); }
    pub fn width(): f32 { return _.r.get() - _.l.get(); }
    pub fn height(): f32 { return _.b.get() - _.t.get(); }

    pub fn isEmpty(): bool {
        return _.l.get() == _.r.get() || _.t.get() == _.b.get();
    }

    pub fn eql(other: Rect): bool {
        return _.l.eq(other.l) && _.t.eq(other.t) && _.r.eq(other.r) && _.b.eq(other.b);
    }

    /// Converts into `IntRect` by rounding (`floor(x) + 0.5`).
    pub fn round(): IntRect? {
        const rl = saturateRound(_.left());
        const rt = saturateRound(_.top());
        const rr = saturateRound(_.right());
        const rb = saturateRound(_.bottom());
        const dw = satI32Sub(rr, rl);
        const dh = satI32Sub(rb, rt);
        return IntRect.fromXywh(
            rl,
            rt,
            @intCast(if (dw > 1) dw else 1),
            @intCast(if (dh > 1) dh else 1),
        );
    }

    /// Converts into `IntRect` rounding outwards.
    pub fn roundOut(): IntRect? {
        const rl = saturateFloor(_.left());
        const rt = saturateFloor(_.top());
        const rr = saturateCeil(_.right());
        const rb = saturateCeil(_.bottom());
        const dw = satI32Sub(rr, rl);
        const dh = satI32Sub(rb, rt);
        return IntRect.fromXywh(
            rl,
            rt,
            @intCast(if (dw > 1) dw else 1),
            @intCast(if (dh > 1) dh else 1),
        );
    }

    /// Returns an intersection of two rectangles, or `null`.
    pub fn intersect(other: Rect): Rect? {
        const nl = f32Max(_.x(), other.x());
        const nt = f32Max(_.y(), other.y());
        const nr = f32Min(_.right(), other.right());
        const nb = f32Min(_.bottom(), other.bottom());
        return Rect.fromLtrb(nl, nt, nr, nb);
    }

    /// Returns the union of two rectangles, or `null` on overflow.
    pub fn join(other: Rect): Rect? {
        if (other.isEmpty()) {
            return _.*;
        }
        if (_.isEmpty()) {
            return other;
        }
        const nl = f32Min(_.x(), other.x());
        const nt = f32Min(_.y(), other.y());
        const nr = f32Max(_.right(), other.right());
        const nb = f32Max(_.bottom(), other.bottom());
        return Rect.fromLtrb(nl, nt, nr, nb);
    }

    /// Creates a `Rect` bounding a slice of `Point`s.
    /// Returns `null` if empty or any coordinate is NaN/infinity.
    pub static fn fromPoints(points: []const Point): Rect? {
        if (points.len == 0) {
            return null;
        }
        if (points.len == 1) {
            return Rect.fromXywh(points[0].x, points[0].y, 0.0, 0.0);
        }
        if (points.len == 2) {
            const x0 = points[0].x;
            const y0 = points[0].y;
            const x1 = points[1].x;
            const y1 = points[1].y;
            const nl = if (x0 < x1) x0 else x1;
            const nr = if (x0 < x1) x1 else x0;
            const nt = if (y0 < y1) y0 else y1;
            const nb = if (y0 < y1) y1 else y0;
            return Rect.fromLtrb(nl, nt, nr, nb);
        }

        let offset: usize = 0;
        let min_v = f32x4.default();
        let max_v = f32x4.default();
        if ((points.len & 1) != 0) {
            const pt = points[0];
            min_v = f32x4.new(pt.x, pt.y, pt.x, pt.y);
            max_v = min_v;
            offset = 1;
        } else {
            const pt0 = points[0];
            const pt1 = points[1];
            min_v = f32x4.new(pt0.x, pt0.y, pt1.x, pt1.y);
            max_v = min_v;
            offset = 2;
        }

        let accum = f32x4.default();
        while (offset != points.len) {
            const pt0 = points[offset];
            const pt1 = points[offset + 1];
            const xy = f32x4.new(pt0.x, pt0.y, pt1.x, pt1.y);
            accum.mulAssign(xy);
            min_v = min_v.min(xy);
            max_v = max_v.max(xy);
            offset += 2;
        }

        const all_finite = accum.mul(f32x4.default()).eql(f32x4.default());
        if (all_finite) {
            return Rect.fromLtrb(
                f32Min(min_v.v[0], min_v.v[2]),
                f32Min(min_v.v[1], min_v.v[3]),
                f32Max(max_v.v[0], max_v.v[2]),
                f32Max(max_v.v[1], max_v.v[3]),
            );
        }
        return null;
    }

    /// Insets the rectangle by `(dx, dy)`.
    pub fn inset(dx: f32, dy: f32): Rect? {
        return Rect.fromLtrb(
            _.left() + dx,
            _.top() + dy,
            _.right() - dx,
            _.bottom() - dy,
        );
    }

    /// Outsets the rectangle by `(dx, dy)`.
    pub fn outset(dx: f32, dy: f32): Rect? {
        return _.inset(-dx, -dy);
    }

    /// Transforms the rect using `ts`.
    pub fn transform(ts: Transform): Rect? {
        if (ts.isIdentity()) {
            return _.*;
        }
        if (ts.hasSkew()) {
            let pts: [4]Point = [
                Point.fromXy(_.left(), _.top()),
                Point.fromXy(_.right(), _.top()),
                Point.fromXy(_.left(), _.bottom()),
                Point.fromXy(_.right(), _.bottom()),
            ];
            ts.mapPoints(pts[0..]);
            return Rect.fromPoints(pts[0..]);
        }
        let pts: [2]Point = [
            Point.fromXy(_.left(), _.top()),
            Point.fromXy(_.right(), _.bottom()),
        ];
        ts.mapPoints(pts[0..]);
        return Rect.fromPoints(pts[0..]);
    }

    /// Applies a bounding box transform.
    pub fn bboxTransform(bbox: NonZeroRect): Rect {
        const nx = _.x() * bbox.width() + bbox.x();
        const ny = _.y() * bbox.height() + bbox.y();
        const nw = _.width() * bbox.width();
        const nh = _.height() * bbox.height();
        return Rect.fromXywh(nx, ny, nw, nh).?;
    }

    /// Converts into `NonZeroRect`.
    pub fn toNonZeroRect(): NonZeroRect? {
        return NonZeroRect.fromXywh(_.x(), _.y(), _.width(), _.height());
    }
}

// ============================================================================
// NonZeroRect (mirrors `src/rect.rs`)
// ============================================================================

/// A finite rectangle with strictly positive width and height (`left < right`, `top < bottom`).
pub struct NonZeroRect {
    l: FiniteF32,
    t: FiniteF32,
    r: FiniteF32,
    b: FiniteF32,

    /// Creates a new `NonZeroRect`.
    pub static fn fromLtrb(l: f32, t: f32, r: f32, b: f32): NonZeroRect? {
        const lf = FiniteF32.new(l) orelse return null;
        const tf = FiniteF32.new(t) orelse return null;
        const rf = FiniteF32.new(r) orelse return null;
        const bf = FiniteF32.new(b) orelse return null;

        if (lf.get() < rf.get() && tf.get() < bf.get()) {
            * = checkedF32Sub(rf.get(), lf.get()) orelse return null;
            * = checkedF32Sub(bf.get(), tf.get()) orelse return null;
            return NonZeroRect { l: lf, t: tf, r: rf, b: bf };
        }
        return null;
    }

    /// Creates a new `NonZeroRect` from position and size.
    pub static fn fromXywh(rx: f32, ry: f32, w: f32, h: f32): NonZeroRect? {
        return NonZeroRect.fromLtrb(rx, ry, w + rx, h + ry);
    }

    pub fn left(): f32 { return _.l.get(); }
    pub fn top(): f32 { return _.t.get(); }
    pub fn right(): f32 { return _.r.get(); }
    pub fn bottom(): f32 { return _.b.get(); }
    pub fn x(): f32 { return _.l.get(); }
    pub fn y(): f32 { return _.t.get(); }
    pub fn width(): f32 { return _.r.get() - _.l.get(); }
    pub fn height(): f32 { return _.b.get() - _.t.get(); }

    pub fn eql(other: NonZeroRect): bool {
        return _.l.eq(other.l) && _.t.eq(other.t) && _.r.eq(other.r) && _.b.eq(other.b);
    }

    /// Returns rect's `Size`.
    pub fn size(): Size {
        return Size.fromWh(_.width(), _.height()).?;
    }

    /// Translates the rect to `(nx, ny)`.
    pub fn translateTo(nx: f32, ny: f32): NonZeroRect? {
        return NonZeroRect.fromXywh(nx, ny, _.width(), _.height());
    }

    /// Transforms the rect using `ts`.
    pub fn transform(ts: Transform): NonZeroRect? {
        if (ts.isIdentity()) {
            return _.*;
        }
        const r = _.toRect().transform(ts) orelse return null;
        return r.toNonZeroRect();
    }

    /// Applies a bounding box transform.
    pub fn bboxTransform(bbox: NonZeroRect): NonZeroRect {
        const nx = _.x() * bbox.width() + bbox.x();
        const ny = _.y() * bbox.height() + bbox.y();
        const nw = _.width() * bbox.width();
        const nh = _.height() * bbox.height();
        return NonZeroRect.fromXywh(nx, ny, nw, nh).?;
    }

    /// Converts into `Rect`.
    pub fn toRect(): Rect {
        return Rect.fromXywh(_.x(), _.y(), _.width(), _.height()).?;
    }

    /// Converts into `IntRect`.
    pub fn toIntRect(): IntRect {
        const cw = clampF32ToU32(@ceil(_.width()));
        const ch = clampF32ToU32(@ceil(_.height()));
        return IntRect.fromXywh(
            @intFromFloat(@floor(_.x())),
            @intFromFloat(@floor(_.y())),
            if (cw > 1) cw else 1,
            if (ch > 1) ch else 1,
        ).?;
    }
}
