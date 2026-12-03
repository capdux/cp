// Source: 1:1 port from vendor/taffy/src/{geometry.rs, util/math.rs, util/resolve.rs, tree/layout.rs} | Synced: 2026-12-04
// Pure CP geometry, math, resolution, and layout output primitives for @cap/taffy.
// Provides Point<T>, Size<T>, Rect<T>, Line<T>, AbstractAxis, MinMax, AvailableSpace,
// Layout (with content-box & scroll helpers), MaybeMath and ResolveOrZero utilities.

/// The CSS abstract axis (inline vs block).
pub enum AbstractAxis {
    Inline,
    Block,

    fn other(): AbstractAxis {
        if (_ == .Inline) {
            return .Block;
        }
        return .Inline;
    }

    fn toAbsolute(is_row: bool): AbstractAxis {
        if (is_row) {
            return _;
        }
        return _.other();
    }

    fn isHorizontal(is_row: bool): bool {
        if (is_row) {
            return _ == .Inline;
        }
        return _ == .Block;
    }
}

/// Generic struct holding a minimum value and a maximum value.
pub struct MinMax<Min, Max> {
    min: Min;
    max: Max;

    static fn from(min: Min, max: Max): MinMax<Min, Max> {
        return MinMax<Min, Max>{ min: min, max: max };
    }
}

/// Horizontal insets taken up by floats or containing blocks.
pub struct FloatInsets {
    left: f32 = 0.0;
    right: f32 = 0.0;

    static fn zero(): FloatInsets {
        return FloatInsets{ left: 0.0, right: 0.0 };
    }

    static fn new(left: f32, right: f32): FloatInsets {
        return FloatInsets{ left: left, right: right };
    }

    fn sum(): f32 {
        return _.left + _.right;
    }

    fn max(other: FloatInsets): FloatInsets {
        return FloatInsets{
            left: f32Max(_.left, other.left),
            right: f32Max(_.right, other.right),
        };
    }

    fn add(rhs: FloatInsets): FloatInsets {
        return FloatInsets{
            left: _.left + rhs.left,
            right: _.right + rhs.right,
        };
    }
}

pub struct Point<T> {
    x: T;
    y: T;

    static fn from(x: T, y: T): Point<T> {
        return Point<T>{ x: x, y: y };
    }

    fn add(rhs: Point<T>): Point<T> {
        return Point<T>{ x: _.x + rhs.x, y: _.y + rhs.y };
    }

    fn sub(rhs: Point<T>): Point<T> {
        return Point<T>{ x: _.x - rhs.x, y: _.y - rhs.y };
    }

    fn mul(rhs: Point<T>): Point<T> {
        return Point<T>{ x: _.x * rhs.x, y: _.y * rhs.y };
    }

    fn div(rhs: Point<T>): Point<T> {
        return Point<T>{ x: _.x / rhs.x, y: _.y / rhs.y };
    }

    fn scale(factor: T): Point<T> {
        return Point<T>{ x: _.x * factor, y: _.y * factor };
    }

    fn transpose(): Point<T> {
        return Point<T>{ x: _.y, y: _.x };
    }

    fn get(axis: AbstractAxis): T {
        if (axis == .Inline) {
            return _.x;
        }
        return _.y;
    }

    fn set(*_, axis: AbstractAxis, value: T) {
        if (axis == .Inline) {
            _.x = value;
        } else {
            _.y = value;
        }
    }

    fn getMain(is_row: bool): T {
        if (is_row) {
            return _.x;
        }
        return _.y;
    }

    fn getCross(is_row: bool): T {
        if (is_row) {
            return _.y;
        }
        return _.x;
    }

    fn withMain(is_row: bool, value: T): Point<T> {
        if (is_row) {
            return Point<T>{ x: value, y: _.y };
        }
        return Point<T>{ x: _.x, y: value };
    }

    fn withCross(is_row: bool, value: T): Point<T> {
        if (is_row) {
            return Point<T>{ x: _.x, y: value };
        }
        return Point<T>{ x: value, y: _.y };
    }

    fn toSize(): Size<T> {
        return Size<T>{ width: _.x, height: _.y };
    }
}

pub fn pointZero(): Point<f32> {
    return Point<f32>{ x: 0.0, y: 0.0 };
}

pub fn pointNone(): Point<f32?> {
    return Point<f32?>{ x: null, y: null };
}

pub struct Size<T> {
    width: T;
    height: T;

    static fn from(width: T, height: T): Size<T> {
        return Size<T>{ width: width, height: height };
    }

    fn add(rhs: Size<T>): Size<T> {
        return Size<T>{ width: _.width + rhs.width, height: _.height + rhs.height };
    }

    fn sub(rhs: Size<T>): Size<T> {
        return Size<T>{ width: _.width - rhs.width, height: _.height - rhs.height };
    }

    fn mul(rhs: Size<T>): Size<T> {
        return Size<T>{ width: _.width * rhs.width, height: _.height * rhs.height };
    }

    fn div(rhs: Size<T>): Size<T> {
        return Size<T>{ width: _.width / rhs.width, height: _.height / rhs.height };
    }

    fn scale(factor: T): Size<T> {
        return Size<T>{ width: _.width * factor, height: _.height * factor };
    }

    fn transpose(): Size<T> {
        return Size<T>{ width: _.height, height: _.width };
    }

    fn get(axis: AbstractAxis): T {
        if (axis == .Inline) {
            return _.width;
        }
        return _.height;
    }

    fn set(*_, axis: AbstractAxis, value: T) {
        if (axis == .Inline) {
            _.width = value;
        } else {
            _.height = value;
        }
    }

    fn withAxis(axis: AbstractAxis, value: T): Size<T> {
        if (axis == .Inline) {
            return Size<T>{ width: value, height: _.height };
        }
        return Size<T>{ width: _.width, height: value };
    }

    fn getMain(is_row: bool): T {
        if (is_row) {
            return _.width;
        }
        return _.height;
    }

    fn getCross(is_row: bool): T {
        if (is_row) {
            return _.height;
        }
        return _.width;
    }

    fn setMain(*_, is_row: bool, value: T) {
        if (is_row) {
            _.width = value;
        } else {
            _.height = value;
        }
    }

    fn setCross(*_, is_row: bool, value: T) {
        if (is_row) {
            _.height = value;
        } else {
            _.width = value;
        }
    }

    fn withMain(is_row: bool, value: T): Size<T> {
        if (is_row) {
            return Size<T>{ width: value, height: _.height };
        }
        return Size<T>{ width: _.width, height: value };
    }

    fn withCross(is_row: bool, value: T): Size<T> {
        if (is_row) {
            return Size<T>{ width: _.width, height: value };
        }
        return Size<T>{ width: value, height: _.height };
    }
}

pub fn sizeZero(): Size<f32> {
    return Size<f32>{ width: 0.0, height: 0.0 };
}

pub fn sizeNone(): Size<f32?> {
    return Size<f32?>{ width: null, height: null };
}

pub fn sizeF32Max(a: Size<f32>, b: Size<f32>): Size<f32> {
    return Size<f32>{ width: f32Max(a.width, b.width), height: f32Max(a.height, b.height) };
}

pub fn sizeF32Min(a: Size<f32>, b: Size<f32>): Size<f32> {
    return Size<f32>{ width: f32Min(a.width, b.width), height: f32Min(a.height, b.height) };
}

pub fn sizeHasNonZeroArea(s: Size<f32>): bool {
    return s.width > 0.0 && s.height > 0.0;
}

pub fn sizeOptUnwrapOr(s: Size<f32?>, alt: Size<f32>): Size<f32> {
    return Size<f32>{
        width: resolveOr(s.width, alt.width),
        height: resolveOr(s.height, alt.height),
    };
}

pub fn sizeOptOr(a: Size<f32?>, b: Size<f32?>): Size<f32?> {
    let w: f32? = b.width;
    if (av := a.width) {
        w = av;
    }
    let h: f32? = b.height;
    if (ah := a.height) {
        h = ah;
    }
    return Size<f32?>{ width: w, height: h };
}

pub fn sizeOptBothDefined(s: Size<f32?>): bool {
    return s.width != null && s.height != null;
}

pub fn sizeOptApplyAspectRatio(s: Size<f32?>, aspect_ratio: f32?): Size<f32?> {
    if (ratio := aspect_ratio) {
        if (ratio <= 0.0) {
            return s;
        }
        if (w := s.width) {
            if (s.height == null) {
                return Size<f32?>{ width: w, height: w / ratio };
            }
        } else if (h := s.height) {
            return Size<f32?>{ width: h * ratio, height: h };
        }
    }
    return s;
}

pub struct Rect<T> {
    left: T;
    right: T;
    top: T;
    bottom: T;

    static fn all(v: T): Rect<T> {
        return Rect<T>{ left: v, right: v, top: v, bottom: v };
    }

    static fn xy(horizontal: T, vertical: T): Rect<T> {
        return Rect<T>{ left: horizontal, right: horizontal, top: vertical, bottom: vertical };
    }

    static fn from(left: T, right: T, top: T, bottom: T): Rect<T> {
        return Rect<T>{ left: left, right: right, top: top, bottom: bottom };
    }

    fn add(rhs: Rect<T>): Rect<T> {
        return Rect<T>{
            left: _.left + rhs.left,
            right: _.right + rhs.right,
            top: _.top + rhs.top,
            bottom: _.bottom + rhs.bottom,
        };
    }

    fn sub(rhs: Rect<T>): Rect<T> {
        return Rect<T>{
            left: _.left - rhs.left,
            right: _.right - rhs.right,
            top: _.top - rhs.top,
            bottom: _.bottom - rhs.bottom,
        };
    }

    fn mul(rhs: Rect<T>): Rect<T> {
        return Rect<T>{
            left: _.left * rhs.left,
            right: _.right * rhs.right,
            top: _.top * rhs.top,
            bottom: _.bottom * rhs.bottom,
        };
    }

    fn div(rhs: Rect<T>): Rect<T> {
        return Rect<T>{
            left: _.left / rhs.left,
            right: _.right / rhs.right,
            top: _.top / rhs.top,
            bottom: _.bottom / rhs.bottom,
        };
    }

    fn transpose(): Rect<T> {
        return Rect<T>{ left: _.top, right: _.bottom, top: _.left, bottom: _.right };
    }

    fn horizontalComponents(): Line<T> {
        return Line<T>{ start: _.left, end: _.right };
    }

    fn verticalComponents(): Line<T> {
        return Line<T>{ start: _.top, end: _.bottom };
    }

    fn horizontalAxisSum(): T {
        return _.left + _.right;
    }

    fn verticalAxisSum(): T {
        return _.top + _.bottom;
    }

    fn sumAxes(): Size<T> {
        return Size<T>{ width: _.left + _.right, height: _.top + _.bottom };
    }

    fn mainAxisSum(is_row: bool): T {
        if (is_row) {
            return _.left + _.right;
        }
        return _.top + _.bottom;
    }

    fn crossAxisSum(is_row: bool): T {
        if (is_row) {
            return _.top + _.bottom;
        }
        return _.left + _.right;
    }

    fn mainStart(is_row: bool): T {
        if (is_row) {
            return _.left;
        }
        return _.top;
    }

    fn mainEnd(is_row: bool): T {
        if (is_row) {
            return _.right;
        }
        return _.bottom;
    }

    fn crossStart(is_row: bool): T {
        if (is_row) {
            return _.top;
        }
        return _.left;
    }

    fn crossEnd(is_row: bool): T {
        if (is_row) {
            return _.bottom;
        }
        return _.right;
    }

    fn getMain(is_row: bool): Line<T> {
        if (is_row) {
            return Line<T>{ start: _.left, end: _.right };
        }
        return Line<T>{ start: _.top, end: _.bottom };
    }

    fn getCross(is_row: bool): Line<T> {
        if (is_row) {
            return Line<T>{ start: _.top, end: _.bottom };
        }
        return Line<T>{ start: _.left, end: _.right };
    }

    fn withMain(is_row: bool, line: Line<T>): Rect<T> {
        if (is_row) {
            return Rect<T>{ left: line.start, right: line.end, top: _.top, bottom: _.bottom };
        }
        return Rect<T>{ left: _.left, right: _.right, top: line.start, bottom: line.end };
    }

    fn withCross(is_row: bool, line: Line<T>): Rect<T> {
        if (is_row) {
            return Rect<T>{ left: _.left, right: _.right, top: line.start, bottom: line.end };
        }
        return Rect<T>{ left: line.start, right: line.end, top: _.top, bottom: _.bottom };
    }
}

pub fn rectZero(): Rect<f32> {
    return Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
}

pub fn rectNone(): Rect<f32?> {
    return Rect<f32?>{ left: null, right: null, top: null, bottom: null };
}

pub fn rectHorizontalSum(r: Rect<f32>): f32 {
    return r.left + r.right;
}

pub fn rectVerticalSum(r: Rect<f32>): f32 {
    return r.top + r.bottom;
}

pub fn rectUnion(a: Rect<f32>, b: Rect<f32>): Rect<f32> {
    return Rect<f32>{
        left: f32Min(a.left, b.left),
        right: f32Max(a.right, b.right),
        top: f32Min(a.top, b.top),
        bottom: f32Max(a.bottom, b.bottom),
    };
}

pub struct Line<T> {
    start: T;
    end: T;

    static fn from(start: T, end: T): Line<T> {
        return Line<T>{ start: start, end: end };
    }

    fn add(rhs: Line<T>): Line<T> {
        return Line<T>{ start: _.start + rhs.start, end: _.end + rhs.end };
    }

    fn sub(rhs: Line<T>): Line<T> {
        return Line<T>{ start: _.start - rhs.start, end: _.end - rhs.end };
    }

    fn mul(rhs: Line<T>): Line<T> {
        return Line<T>{ start: _.start * rhs.start, end: _.end * rhs.end };
    }

    fn div(rhs: Line<T>): Line<T> {
        return Line<T>{ start: _.start / rhs.start, end: _.end / rhs.end };
    }

    fn sum(): T {
        return _.start + _.end;
    }

    fn transpose(): Line<T> {
        return Line<T>{ start: _.end, end: _.start };
    }
}

pub fn lineTrue(): Line<bool> {
    return Line<bool>{ start: true, end: true };
}

pub fn lineFalse(): Line<bool> {
    return Line<bool>{ start: false, end: false };
}

pub fn lineZero(): Line<f32> {
    return Line<f32>{ start: 0.0, end: 0.0 };
}

pub enum AvailableSpaceKind {
    Definite,
    MinContent,
    MaxContent,
}

pub struct AvailableSpace {
    kind: AvailableSpaceKind = .MaxContent;
    value: f32 = 0.0;

    static fn definite(v: f32): AvailableSpace {
        return AvailableSpace{ kind: .Definite, value: v };
    }

    static fn minContent(): AvailableSpace {
        return AvailableSpace{ kind: .MinContent, value: 0.0 };
    }

    static fn maxContent(): AvailableSpace {
        return AvailableSpace{ kind: .MaxContent, value: 0.0 };
    }

    fn isDefinite(): bool {
        return _.kind == .Definite;
    }

    fn isMinContent(): bool {
        return _.kind == .MinContent;
    }

    fn isMaxContent(): bool {
        return _.kind == .MaxContent;
    }

    fn intoOption(): f32? {
        if (_.kind == .Definite) {
            return _.value;
        }
        return null;
    }

    fn unwrapOr(fallback: f32): f32 {
        if (_.kind == .Definite) {
            return _.value;
        }
        return fallback;
    }

    fn maybeMin(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Min(_.value, rhs));
        }
        return AvailableSpace.definite(rhs);
    }

    fn maybeMax(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Max(_.value, rhs));
        }
        return _;
    }

    fn maybeClamp(lo: f32, hi: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Max(f32Min(_.value, hi), lo));
        }
        return _;
    }

    fn maybeAdd(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(_.value + rhs);
        }
        return _;
    }

    fn maybeSub(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(_.value - rhs);
        }
        return _;
    }

    fn maybeMinOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeMin(r);
        }
        return _;
    }

    fn maybeMaxOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeMax(r);
        }
        return _;
    }

    fn maybeClampOpt(lo: f32?, hi: f32?): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Clamp(_.value, lo, hi));
        }
        return _;
    }

    fn maybeAddOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeAdd(r);
        }
        return _;
    }

    fn maybeSubOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeSub(r);
        }
        return _;
    }
}

pub struct Layout {
    order: u32 = 0;
    location: Point<f32> = Point<f32>{ x: 0.0, y: 0.0 };
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    content_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    scrollbar_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    border: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    padding: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    margin: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };

    static fn zero(): Layout {
        return Layout{};
    }

    static fn withOrder(order: u32): Layout {
        let out = Layout{};
        out.order = order;
        return out;
    }

    /// Get the width of the node's content box.
    fn contentBoxWidth(): f32 {
        return _.size.width - _.padding.left - _.padding.right - _.border.left - _.border.right;
    }

    /// Get the height of the node's content box.
    fn contentBoxHeight(): f32 {
        return _.size.height - _.padding.top - _.padding.bottom - _.border.top - _.border.bottom;
    }

    /// Get the size of the node's content box.
    fn contentBoxSize(): Size<f32> {
        return Size<f32>{
            width: _.contentBoxWidth(),
            height: _.contentBoxHeight(),
        };
    }

    /// Get x offset of the node's content box relative to its parent's border box.
    fn contentBoxX(): f32 {
        return _.location.x + _.border.left + _.padding.left;
    }

    /// Get y offset of the node's content box relative to its parent's border box.
    fn contentBoxY(): f32 {
        return _.location.y + _.border.top + _.padding.top;
    }

    /// Return the magnitude of the reachable horizontal scroll range (floored at zero).
    fn scrollWidth(): f32 {
        return f32Max(
            0.0,
            _.content_size.width + f32Min(_.scrollbar_size.width, _.size.width)
                - _.size.width
                + _.border.left
                + _.border.right
        );
    }

    /// Return the magnitude of the reachable vertical scroll range (floored at zero).
    fn scrollHeight(): f32 {
        return f32Max(
            0.0,
            _.content_size.height + f32Min(_.scrollbar_size.height, _.size.height)
                - _.size.height
                + _.border.top
                + _.border.bottom
        );
    }
}

// ============================================================================
// Core Math & MaybeMath Helpers (1:1 port of vendor/taffy/src/util/math.rs)
// ============================================================================

pub fn f32Max(a: f32, b: f32): f32 {
    if (a >= b) {
        return a;
    }
    return b;
}

pub fn f32Min(a: f32, b: f32): f32 {
    if (a <= b) {
        return a;
    }
    return b;
}

pub fn f32Clamp(v: f32, lo: f32?, hi: f32?): f32 {
    let out = v;
    if (max_v := hi) {
        if (out > max_v) {
            out = max_v;
        }
    }
    if (min_v := lo) {
        if (out < min_v) {
            out = min_v;
        }
    }
    return out;
}

pub fn maybeMin(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return f32Min(l, r);
        }
        return l;
    }
    return null;
}

pub fn maybeMax(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return f32Max(l, r);
        }
        return l;
    }
    return null;
}

pub fn maybeClamp(lhs: f32?, lo: f32?, hi: f32?): f32? {
    if (base := lhs) {
        return f32Clamp(base, lo, hi);
    }
    return null;
}

pub fn maybeAdd(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return l + r;
        }
        return l;
    }
    return null;
}

pub fn maybeSub(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return l - r;
        }
        return l;
    }
    return null;
}

pub fn maybeMinF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return f32Min(lhs, r);
    }
    return lhs;
}

pub fn maybeMaxF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return f32Max(lhs, r);
    }
    return lhs;
}

pub fn maybeClampF32(lhs: f32, lo: f32?, hi: f32?): f32 {
    return f32Clamp(lhs, lo, hi);
}

pub fn maybeAddF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return lhs + r;
    }
    return lhs;
}

pub fn maybeSubF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return lhs - r;
    }
    return lhs;
}

pub fn maybeMinSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeMin(lhs.width, rhs.width),
        height: maybeMin(lhs.height, rhs.height),
    };
}

pub fn maybeMaxSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeMax(lhs.width, rhs.width),
        height: maybeMax(lhs.height, rhs.height),
    };
}

pub fn maybeClampSize(lhs: Size<f32?>, lo: Size<f32?>, hi: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeClamp(lhs.width, lo.width, hi.width),
        height: maybeClamp(lhs.height, lo.height, hi.height),
    };
}

pub fn maybeAddSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeAdd(lhs.width, rhs.width),
        height: maybeAdd(lhs.height, rhs.height),
    };
}

pub fn maybeSubSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeSub(lhs.width, rhs.width),
        height: maybeSub(lhs.height, rhs.height),
    };
}

pub fn maybeMinAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeMinOpt(rhs.width),
        height: lhs.height.maybeMinOpt(rhs.height),
    };
}

pub fn maybeMaxAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeMaxOpt(rhs.width),
        height: lhs.height.maybeMaxOpt(rhs.height),
    };
}

pub fn maybeAddAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeAddOpt(rhs.width),
        height: lhs.height.maybeAddOpt(rhs.height),
    };
}

pub fn maybeSubAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeSubOpt(rhs.width),
        height: lhs.height.maybeSubOpt(rhs.height),
    };
}

// ============================================================================
// ResolveOrZero / ResolveOr Helpers (1:1 port of vendor/taffy/src/util/resolve.rs)
// ============================================================================

pub fn resolveOrZero(val: f32?): f32 {
    if (v := val) {
        return v;
    }
    return 0.0;
}

pub fn resolveOr(val: f32?, fallback: f32): f32 {
    if (v := val) {
        return v;
    }
    return fallback;
}

pub fn resolveSizeOrZero(val: Size<f32?>): Size<f32> {
    return Size<f32>{
        width: resolveOrZero(val.width),
        height: resolveOrZero(val.height),
    };
}

pub fn resolveRectOrZero(val: Rect<f32?>): Rect<f32> {
    return Rect<f32>{
        left: resolveOrZero(val.left),
        right: resolveOrZero(val.right),
        top: resolveOrZero(val.top),
        bottom: resolveOrZero(val.bottom),
    };
}
