// Source: 1:1 port from vendor/taffy/src/{geometry.rs, util/math.rs, util/resolve.rs, tree/layout.rs} | Synced: 2026-12-04
// Pure CP geometry, math, resolution, and layout output primitives for @cap/taffy.
// Provides Point<T>, Size<T>, Rect<T>, Line<T>, AbstractAxis, MinMax, AvailableSpace,
// Layout (with content-box & scroll helpers), MaybeMath and ResolveOrZero utilities.
//
// Geometric primitives useful for layout
// Contains numerical helper traits and functions
// Helper trait to calculate dimensions during layout resolution

/// The CSS abstract axis (inline vs block).
// The CSS abstract axis
// <https://www.w3.org/TR/css-writing-modes-3/#abstract-axes>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AbstractAxis {
    // The axis in the inline dimension, i.e. the horizontal axis in horizontal writing modes and the vertical axis in vertical writing modes.
    Inline,
    // The axis in the block dimension, i.e. the vertical axis in horizontal writing modes and the horizontal axis in vertical writing modes.
    Block,

    // Returns the other variant of the enum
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
    // The value representing the minimum
    min: Min;
    // The value representing the maximum
    max: Max;

    static fn from(min: Min, max: Max): MinMax<Min, Max> {
        return MinMax<Min, Max>{ min: min, max: max };
    }
}

/// Horizontal insets taken up by floats or containing blocks.
// The distances that a horizontal band of space is inset from the left and right edges of a
// container. Used for the space taken up by floats, and for the position of a containing block
// within a block formatting context.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct FloatInsets {
    // The inset from the left edge
    left: f32 = 0.0;
    // The inset from the right edge
    right: f32 = 0.0;

    // Zero insets on both sides
    static fn zero(): FloatInsets {
        return FloatInsets{ left: 0.0, right: 0.0 };
    }

    // Create a new `FloatInsets`
    static fn new(left: f32, right: f32): FloatInsets {
        return FloatInsets{ left: left, right: right };
    }

    // The sum of the left and right insets
    fn sum(): f32 {
        return _.left + _.right;
    }

    // The larger of the two insets on each side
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

// A 2-dimensional coordinate.
//
// When used in association with a [`Rect`], represents the top-left corner.
pub struct Point<T> {
    // The x-coordinate
    x: T;
    // The y-coordinate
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

    // Swap x and y components
    fn transpose(): Point<T> {
        return Point<T>{ x: _.y, y: _.x };
    }

    // Gets the extent of the specified layout axis
    // Whether this is the width or height depends on the `GridAxis` provided
    fn get(axis: AbstractAxis): T {
        if (axis == .Inline) {
            return _.x;
        }
        return _.y;
    }

    // Sets the extent of the specified layout axis
    // Whether this is the width or height depends on the `GridAxis` provided
    fn set(*_, axis: AbstractAxis, value: T) {
        if (axis == .Inline) {
            _.x = value;
        } else {
            _.y = value;
        }
    }

    // Gets the component in the main layout axis
    //
    // Whether this is the x or y depends on the `direction` provided
    fn getMain(is_row: bool): T {
        if (is_row) {
            return _.x;
        }
        return _.y;
    }

    // Gets the component in the cross layout axis
    //
    // Whether this is the x or y depends on the `direction` provided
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

// A [`Point`] with values (0,0), representing the origin
pub fn pointZero(): Point<f32> {
    return Point<f32>{ x: 0.0, y: 0.0 };
}

// A [`Point`] with values (None, None)
pub fn pointNone(): Point<f32?> {
    return Point<f32?>{ x: null, y: null };
}

// The width and height of a [`Rect`]
pub struct Size<T> {
    // The x extent of the rectangle
    width: T;
    // The y extent of the rectangle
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

    // Swap the width and height components
    fn transpose(): Size<T> {
        return Size<T>{ width: _.height, height: _.width };
    }

    // Gets the extent of the specified layout axis
    // Whether this is the width or height depends on the `GridAxis` provided
    fn get(axis: AbstractAxis): T {
        if (axis == .Inline) {
            return _.width;
        }
        return _.height;
    }

    // Sets the extent of the specified layout axis
    // Whether this is the width or height depends on the `GridAxis` provided
    fn set(*_, axis: AbstractAxis, value: T) {
        if (axis == .Inline) {
            _.width = value;
        } else {
            _.height = value;
        }
    }

    // Sets the extent of the specified layout axis
    // Whether this is the width or height depends on the `GridAxis` provided
    fn withAxis(axis: AbstractAxis, value: T): Size<T> {
        if (axis == .Inline) {
            return Size<T>{ width: value, height: _.height };
        }
        return Size<T>{ width: _.width, height: value };
    }

    // Gets the extent of the main layout axis
    //
    // Whether this is the width or height depends on the `direction` provided
    fn getMain(is_row: bool): T {
        if (is_row) {
            return _.width;
        }
        return _.height;
    }

    // Gets the extent of the cross layout axis
    //
    // Whether this is the width or height depends on the `direction` provided
    fn getCross(is_row: bool): T {
        if (is_row) {
            return _.height;
        }
        return _.width;
    }

    // Sets the extent of the main layout axis
    //
    // Whether this is the width or height depends on the `direction` provided
    fn setMain(*_, is_row: bool, value: T) {
        if (is_row) {
            _.width = value;
        } else {
            _.height = value;
        }
    }

    // Sets the extent of the cross layout axis
    //
    // Whether this is the width or height depends on the `direction` provided
    fn setCross(*_, is_row: bool, value: T) {
        if (is_row) {
            _.height = value;
        } else {
            _.width = value;
        }
    }

    // Creates a new value of type Self with the main axis set to value provided
    //
    // Whether this is the width or height depends on the `direction` provided
    fn withMain(is_row: bool, value: T): Size<T> {
        if (is_row) {
            return Size<T>{ width: value, height: _.height };
        }
        return Size<T>{ width: _.width, height: value };
    }

    // Creates a new value of type Self with the cross axis set to value provided
    //
    // Whether this is the width or height depends on the `direction` provided
    fn withCross(is_row: bool, value: T): Size<T> {
        if (is_row) {
            return Size<T>{ width: _.width, height: value };
        }
        return Size<T>{ width: value, height: _.height };
    }
}

// A [`Size`] with zero width and height
pub fn sizeZero(): Size<f32> {
    return Size<f32>{ width: 0.0, height: 0.0 };
}

// A [`Size`] with `None` width and height
pub fn sizeNone(): Size<f32?> {
    return Size<f32?>{ width: null, height: null };
}

// Applies f32_max to each component separately
pub fn sizeF32Max(a: Size<f32>, b: Size<f32>): Size<f32> {
    return Size<f32>{ width: f32Max(a.width, b.width), height: f32Max(a.height, b.height) };
}

// Applies f32_min to each component separately
pub fn sizeF32Min(a: Size<f32>, b: Size<f32>): Size<f32> {
    return Size<f32>{ width: f32Min(a.width, b.width), height: f32Min(a.height, b.height) };
}

// Return true if both width and height are greater than 0 else false
pub fn sizeHasNonZeroArea(s: Size<f32>): bool {
    return s.width > 0.0 && s.height > 0.0;
}

// Performs Option::unwrap_or on each component separately
pub fn sizeOptUnwrapOr(s: Size<f32?>, alt: Size<f32>): Size<f32> {
    return Size<f32>{
        width: resolveOr(s.width, alt.width),
        height: resolveOr(s.height, alt.height),
    };
}

// Performs Option::or on each component separately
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

// Return true if both components are Some, else false.
pub fn sizeOptBothDefined(s: Size<f32?>): bool {
    return s.width != null && s.height != null;
}

// Applies aspect_ratio (if one is supplied) to the Size:
//   - If width is `Some` but height is `None`, then height is computed from width and aspect_ratio
//   - If height is `Some` but width is `None`, then width is computed from height and aspect_ratio
//
// If aspect_ratio is `None` then this function simply returns self.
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

// An axis-aligned UI rectangle
pub struct Rect<T> {
    // This can represent either the x-coordinate of the starting edge,
    // or the amount of padding on the starting side.
    //
    // The starting edge is the left edge when working with LTR text,
    // and the right edge when working with RTL text.
    left: T;
    // This can represent either the x-coordinate of the ending edge,
    // or the amount of padding on the ending side.
    //
    // The ending edge is the right edge when working with LTR text,
    // and the left edge when working with RTL text.
    right: T;
    // This can represent either the y-coordinate of the top edge,
    // or the amount of padding on the top side.
    top: T;
    // This can represent either the y-coordinate of the bottom edge,
    // or the amount of padding on the bottom side.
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

    // Swap the horizontal and vertical sides (`left <-> top`, `right <-> bottom`)
    fn transpose(): Rect<T> {
        return Rect<T>{ left: _.top, right: _.bottom, top: _.left, bottom: _.right };
    }

    // Returns a `Line<T>` representing the left and right properties of the Rect
    fn horizontalComponents(): Line<T> {
        return Line<T>{ start: _.left, end: _.right };
    }

    // Returns a `Line<T>` containing the top and bottom properties of the Rect
    fn verticalComponents(): Line<T> {
        return Line<T>{ start: _.top, end: _.bottom };
    }

    // The sum of [`Rect.start`](Rect) and [`Rect.end`](Rect)
    //
    // This is typically used when computing total padding.
    //
    // **NOTE:** this is *not* the width of the rectangle.
    fn horizontalAxisSum(): T {
        return _.left + _.right;
    }

    // The sum of [`Rect.top`](Rect) and [`Rect.bottom`](Rect)
    //
    // This is typically used when computing total padding.
    //
    // **NOTE:** this is *not* the height of the rectangle.
    fn verticalAxisSum(): T {
        return _.top + _.bottom;
    }

    // Both horizontal_axis_sum and vertical_axis_sum as a `Size<T>`
    //
    // **NOTE:** this is *not* the width/height of the rectangle.
    fn sumAxes(): Size<T> {
        return Size<T>{ width: _.left + _.right, height: _.top + _.bottom };
    }

    // The sum of the two fields of the [`Rect`] representing the main axis.
    //
    // This is typically used when computing total padding.
    //
    // If the [`FlexDirection`] is [`FlexDirection::Row`] or [`FlexDirection::RowReverse`], this is [`Rect::horizontal`].
    // Otherwise, this is [`Rect::vertical`].
    fn mainAxisSum(is_row: bool): T {
        if (is_row) {
            return _.left + _.right;
        }
        return _.top + _.bottom;
    }

    // The sum of the two fields of the [`Rect`] representing the cross axis.
    //
    // If the [`FlexDirection`] is [`FlexDirection::Row`] or [`FlexDirection::RowReverse`], this is [`Rect::vertical`].
    // Otherwise, this is [`Rect::horizontal`].
    fn crossAxisSum(is_row: bool): T {
        if (is_row) {
            return _.top + _.bottom;
        }
        return _.left + _.right;
    }

    // The `start` or `top` value of the [`Rect`], from the perspective of the main layout axis
    fn mainStart(is_row: bool): T {
        if (is_row) {
            return _.left;
        }
        return _.top;
    }

    // The `end` or `bottom` value of the [`Rect`], from the perspective of the main layout axis
    fn mainEnd(is_row: bool): T {
        if (is_row) {
            return _.right;
        }
        return _.bottom;
    }

    // The `start` or `top` value of the [`Rect`], from the perspective of the cross layout axis
    fn crossStart(is_row: bool): T {
        if (is_row) {
            return _.top;
        }
        return _.left;
    }

    // The `end` or `bottom` value of the [`Rect`], from the perspective of the main layout axis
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

// Creates a new Rect with `0.0` as all parameters
pub fn rectZero(): Rect<f32> {
    return Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
}

// A [`Rect`] with `None` as all parameters
pub fn rectNone(): Rect<f32?> {
    return Rect<f32?>{ left: null, right: null, top: null, bottom: null };
}

// The sum of [`Rect.start`](Rect) and [`Rect.end`](Rect)
//
// This is typically used when computing total padding.
//
// **NOTE:** this is *not* the width of the rectangle.
pub fn rectHorizontalSum(r: Rect<f32>): f32 {
    return r.left + r.right;
}

// The sum of [`Rect.top`](Rect) and [`Rect.bottom`](Rect)
//
// This is typically used when computing total padding.
//
// **NOTE:** this is *not* the height of the rectangle.
pub fn rectVerticalSum(r: Rect<f32>): f32 {
    return r.top + r.bottom;
}

// Returns the smallest rectangle that contains both `self` and `other`, where the fields
// of each `Rect` are interpreted as edge coordinates (`left`/`top` being the minimum
// coordinates and `right`/`bottom` the maximum coordinates of the rectangle)
pub fn rectUnion(a: Rect<f32>, b: Rect<f32>): Rect<f32> {
    return Rect<f32>{
        left: f32Min(a.left, b.left),
        right: f32Max(a.right, b.right),
        top: f32Min(a.top, b.top),
        bottom: f32Max(a.bottom, b.bottom),
    };
}

// An abstract "line". Represents any type that has a start and an end
pub struct Line<T> {
    // The start position of a line
    start: T;
    // The end position of a line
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

    // Adds the start and end values together and returns the result
    fn sum(): T {
        return _.start + _.end;
    }

    fn transpose(): Line<T> {
        return Line<T>{ start: _.end, end: _.start };
    }
}

// A `Line<bool>` with both start and end set to `true`
pub fn lineTrue(): Line<bool> {
    return Line<bool>{ start: true, end: true };
}

// A `Line<bool>` with both start and end set to `false`
pub fn lineFalse(): Line<bool> {
    return Line<bool>{ start: false, end: false };
}

pub fn lineZero(): Line<f32> {
    return Line<f32>{ start: 0.0, end: 0.0 };
}

// The amount of space available to a node in a given axis
// <https://www.w3.org/TR/css-sizing-3/#available>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub enum AvailableSpaceKind {
    // The amount of space available is the specified number of pixels
    Definite,
    // The amount of space available is indefinite and the node should be laid out under a min-content constraint
    MinContent,
    // The amount of space available is indefinite and the node should be laid out under a max-content constraint
    MaxContent,
}

// The amount of space available to a node in a given axis
// <https://www.w3.org/TR/css-sizing-3/#available>
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct AvailableSpace {
    kind: AvailableSpaceKind = .MaxContent;
    value: f32 = 0.0;

    // The amount of space available is the specified number of pixels
    static fn definite(v: f32): AvailableSpace {
        return AvailableSpace{ kind: .Definite, value: v };
    }

    // The amount of space available is indefinite and the node should be laid out under a min-content constraint
    static fn minContent(): AvailableSpace {
        return AvailableSpace{ kind: .MinContent, value: 0.0 };
    }

    // The amount of space available is indefinite and the node should be laid out under a max-content constraint
    static fn maxContent(): AvailableSpace {
        return AvailableSpace{ kind: .MaxContent, value: 0.0 };
    }

    // Returns true for definite values, else false
    fn isDefinite(): bool {
        return _.kind == .Definite;
    }

    fn isMinContent(): bool {
        return _.kind == .MinContent;
    }

    fn isMaxContent(): bool {
        return _.kind == .MaxContent;
    }

    // Convert to Option
    // Definite values become Some(value). Constraints become None.
    fn intoOption(): f32? {
        if (_.kind == .Definite) {
            return _.value;
        }
        return null;
    }

    // Return the definite value or a default value
    fn unwrapOr(fallback: f32): f32 {
        if (_.kind == .Definite) {
            return _.value;
        }
        return fallback;
    }

    // Returns the minimum of `self` and `rhs`
    fn maybeMin(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Min(_.value, rhs));
        }
        return AvailableSpace.definite(rhs);
    }

    // Returns the maximum of `self` and `rhs`
    fn maybeMax(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Max(_.value, rhs));
        }
        return _;
    }

    // Returns `self` clamped between `min` and `max`
    fn maybeClamp(lo: f32, hi: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Max(f32Min(_.value, hi), lo));
        }
        return _;
    }

    // Adds `self` and `rhs`.
    fn maybeAdd(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(_.value + rhs);
        }
        return _;
    }

    // Subtracts rhs from `self`, treating [`None`] values as default
    fn maybeSub(rhs: f32): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(_.value - rhs);
        }
        return _;
    }

    // Returns the minimum of `self` and `rhs`
    fn maybeMinOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeMin(r);
        }
        return _;
    }

    // Returns the maximum of `self` and `rhs`
    fn maybeMaxOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeMax(r);
        }
        return _;
    }

    // Returns `self` clamped between `min` and `max`
    fn maybeClampOpt(lo: f32?, hi: f32?): AvailableSpace {
        if (_.kind == .Definite) {
            return AvailableSpace.definite(f32Clamp(_.value, lo, hi));
        }
        return _;
    }

    // Adds `self` and `rhs`.
    fn maybeAddOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeAdd(r);
        }
        return _;
    }

    // Subtracts rhs from `self`, treating [`None`] values as default
    fn maybeSubOpt(rhs: f32?): AvailableSpace {
        if (r := rhs) {
            return _.maybeSub(r);
        }
        return _;
    }
}

// The final result of a layout algorithm for a single node.
@[Copy, Clone, PartialEq, Eq, Debug, Hash]
pub struct Layout {
    // The relative ordering of the node
    //
    // Nodes with a higher order should be rendered on top of those with a lower order.
    // This is effectively a topological sort of each tree.
    order: u32 = 0;
    // The top-left corner of the node
    location: Point<f32> = Point<f32>{ x: 0.0, y: 0.0 };
    // The width and height of the node
    size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    // The scrollable overflow rectangle of the node: the axis-aligned rectangle containing the
    // content of the node (the border boxes of its descendants plus their non-clipped overflow),
    // corresponding to the CSS "scrollable overflow rectangle"
    // (<https://www.w3.org/TR/css-overflow-3/#scrollable>), except that transforms are not
    // accounted for.
    //
    // See [`ScrollableOverflow`] for physical coordinates and reversed-origin flags.
    // A normal axis has range `0..scroll_width()` (or `scroll_height()`); a reversed axis
    // has range `-scroll_width()..0` (or `-scroll_height()..0`). The initial offset is zero.
    content_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    // The size of the scrollbars in each dimension. If there is no scrollbar then the size will be zero.
    scrollbar_size: Size<f32> = Size<f32>{ width: 0.0, height: 0.0 };
    // The size of the borders of the node
    border: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    // The size of the padding of the node
    padding: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };
    // The size of the margin of the node
    margin: Rect<f32> = Rect<f32>{ left: 0.0, right: 0.0, top: 0.0, bottom: 0.0 };

    // Creates a new zero-[`Layout`].
    //
    // The Zero-layout has size and location set to ZERO.
    // The `order` value of this layout is set to the minimum value of 0.
    // This means it should be rendered below all other [`Layout`]s.
    static fn zero(): Layout {
        return Layout{};
    }

    // Creates a new zero-[`Layout`] with the supplied `order` value.
    //
    // Nodes with a higher order should be rendered on top of those with a lower order.
    // The Zero-layout has size and location set to ZERO.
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
    // Return the magnitude of the reachable horizontal scroll range.
    // This is the reachable extent of the content less the width of the padding box, floored at zero.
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
    // Return the magnitude of the reachable vertical scroll range.
    // This is the reachable extent of the content less the height of the padding box, floored at zero.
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

// Applies f32_max to each component separately
pub fn f32Max(a: f32, b: f32): f32 {
    if (a >= b) {
        return a;
    }
    return b;
}

// Applies f32_min to each component separately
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

// Returns the minimum of `self` and `rhs`
pub fn maybeMin(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return f32Min(l, r);
        }
        return l;
    }
    return null;
}

// Returns the maximum of `self` and `rhs`
pub fn maybeMax(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return f32Max(l, r);
        }
        return l;
    }
    return null;
}

// Returns `self` clamped between `min` and `max`
pub fn maybeClamp(lhs: f32?, lo: f32?, hi: f32?): f32? {
    if (base := lhs) {
        return f32Clamp(base, lo, hi);
    }
    return null;
}

// Adds `self` and `rhs`.
pub fn maybeAdd(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return l + r;
        }
        return l;
    }
    return null;
}

// Subtracts rhs from `self`, treating [`None`] values as default
pub fn maybeSub(lhs: f32?, rhs: f32?): f32? {
    if (l := lhs) {
        if (r := rhs) {
            return l - r;
        }
        return l;
    }
    return null;
}

// Returns the minimum of `self` and `rhs`
pub fn maybeMinF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return f32Min(lhs, r);
    }
    return lhs;
}

// Returns the maximum of `self` and `rhs`
pub fn maybeMaxF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return f32Max(lhs, r);
    }
    return lhs;
}

// Returns `self` clamped between `min` and `max`
pub fn maybeClampF32(lhs: f32, lo: f32?, hi: f32?): f32 {
    return f32Clamp(lhs, lo, hi);
}

// Adds `self` and `rhs`.
pub fn maybeAddF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return lhs + r;
    }
    return lhs;
}

// Subtracts rhs from `self`, treating [`None`] values as default
pub fn maybeSubF32(lhs: f32, rhs: f32?): f32 {
    if (r := rhs) {
        return lhs - r;
    }
    return lhs;
}

// Returns the minimum of `self` and `rhs`
pub fn maybeMinSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeMin(lhs.width, rhs.width),
        height: maybeMin(lhs.height, rhs.height),
    };
}

// Returns the maximum of `self` and `rhs`
pub fn maybeMaxSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeMax(lhs.width, rhs.width),
        height: maybeMax(lhs.height, rhs.height),
    };
}

// Returns `self` clamped between `min` and `max`
pub fn maybeClampSize(lhs: Size<f32?>, lo: Size<f32?>, hi: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeClamp(lhs.width, lo.width, hi.width),
        height: maybeClamp(lhs.height, lo.height, hi.height),
    };
}

// Adds `self` and `rhs`.
pub fn maybeAddSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeAdd(lhs.width, rhs.width),
        height: maybeAdd(lhs.height, rhs.height),
    };
}

// Subtracts rhs from `self`, treating [`None`] values as default
pub fn maybeSubSize(lhs: Size<f32?>, rhs: Size<f32?>): Size<f32?> {
    return Size<f32?>{
        width: maybeSub(lhs.width, rhs.width),
        height: maybeSub(lhs.height, rhs.height),
    };
}

// Returns the minimum of `self` and `rhs`
pub fn maybeMinAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeMinOpt(rhs.width),
        height: lhs.height.maybeMinOpt(rhs.height),
    };
}

// Returns the maximum of `self` and `rhs`
pub fn maybeMaxAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeMaxOpt(rhs.width),
        height: lhs.height.maybeMaxOpt(rhs.height),
    };
}

// Adds `self` and `rhs`.
pub fn maybeAddAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeAddOpt(rhs.width),
        height: lhs.height.maybeAddOpt(rhs.height),
    };
}

// Subtracts rhs from `self`, treating [`None`] values as default
pub fn maybeSubAvailSize(lhs: Size<AvailableSpace>, rhs: Size<f32?>): Size<AvailableSpace> {
    return Size<AvailableSpace>{
        width: lhs.width.maybeSubOpt(rhs.width),
        height: lhs.height.maybeSubOpt(rhs.height),
    };
}

// ============================================================================
// ResolveOrZero / ResolveOr Helpers (1:1 port of vendor/taffy/src/util/resolve.rs)
// ============================================================================

// Resolve a dimension that might be dependent on a context, with a default fallback value
// Trait to encapsulate behaviour where we need to resolve from a
// potentially context-dependent size or dimension into
// a context-independent size or dimension.
//
// Will return a default value if it unable to resolve.
pub fn resolveOrZero(val: f32?): f32 {
    if (v := val) {
        return v;
    }
    return 0.0;
}

// Resolve a dimension that might be dependent on a context, with `None` as fallback value
pub fn resolveOr(val: f32?, fallback: f32): f32 {
    if (v := val) {
        return v;
    }
    return fallback;
}

// Resolve a dimension that might be dependent on a context, with a default fallback value
pub fn resolveSizeOrZero(val: Size<f32?>): Size<f32> {
    return Size<f32>{
        width: resolveOrZero(val.width),
        height: resolveOrZero(val.height),
    };
}

// Resolve a dimension that might be dependent on a context, with a default fallback value
pub fn resolveRectOrZero(val: Rect<f32?>): Rect<f32> {
    return Rect<f32>{
        left: resolveOrZero(val.left),
        right: resolveOrZero(val.right),
        top: resolveOrZero(val.top),
        bottom: resolveOrZero(val.bottom),
    };
}
