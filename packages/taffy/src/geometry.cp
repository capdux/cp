// Source: Absorbed from /data/dev/capsurf/vendor/taffy | Synced: 2026-12-03
// Pure CP geometry and layout output primitives for @cap/taffy.

pub struct Point<T> {
    x: T;
    y: T;

    static fn from(x: T, y: T): Point<T> {
        return Point<T>{ x: x, y: y };
    }
}

pub fn pointZero(): Point<f32> {
    return Point<f32>{ x: 0.0, y: 0.0 };
}

pub struct Size<T> {
    width: T;
    height: T;

    static fn from(width: T, height: T): Size<T> {
        return Size<T>{ width: width, height: height };
    }
}

pub fn sizeZero(): Size<f32> {
    return Size<f32>{ width: 0.0, height: 0.0 };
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
}

pub fn rectZero(): Rect<f32> {
    return Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
}

pub fn rectHorizontalSum(r: Rect<f32>): f32 {
    return r.left + r.right;
}

pub fn rectVerticalSum(r: Rect<f32>): f32 {
    return r.top + r.bottom;
}

pub struct Line<T> {
    start: T;
    end: T;

    static fn from(start: T, end: T): Line<T> {
        return Line<T>{ start: start, end: end };
    }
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
}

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
