// Type definitions for CP

export fn Numeric(comptime T: type): type;
export fn numericToF64(comptime T: type, val: T): f64;
export fn numericFromF64(comptime T: type, num: f64): T;
export fn numericIsIntegral(comptime T: type): bool;
export enum FloatOrder {
    Less,
    Equal,
    Greater
}

export fn canonicalF32Bits(v: f32): u32;
export fn canonicalF64Bits(v: f64): u64;
export fn cmpF32Total(a: f32, b: f32): FloatOrder;
export fn cmpF64Total(a: f64, b: f64): FloatOrder;
export fn OrderedFloat(comptime T: type): type;
export fn ordF32(v: f32): OrderedF32;
export fn ordF64(v: f64): OrderedF64;
export class Vec2b {
    x: bool,
    y: bool,
    fn init(xv: bool, yv: bool): Vec2b;
    fn splat(v: bool): Vec2b;
    fn fromArray(arr: [2]bool): Vec2b;
    fn toArray(): [2]bool;
    fn any(): bool;
    fn all(): bool;
    fn none(): bool;
    fn bitAnd(other: Vec2b): Vec2b;
    fn bitOr(other: Vec2b): Vec2b;
    fn bitXor(other: Vec2b): Vec2b;
    fn invert(): Vec2b;
    fn eq(other: Vec2b): bool;
    fn at(axis: usize): bool;
    fn setAt(_: auto, axis: usize, val: bool);
    fn swap(): Vec2b;
}

export fn vec2b(x: bool, y: bool): Vec2b;
export fn lerpF32(start: f32, end: f32, t: f32): f32;
export fn lerpF64(start: f64, end: f64, t: f64): f64;
export fn fastMidpointF32(a: f32, b: f32): f32;
export fn fastMidpointF64(a: f64, b: f64): f64;
export fn inverseLerpF32(min_v: f32, max_v: f32, value: f32): f32?;
export fn inverseLerpF64(min_v: f64, max_v: f64, value: f64): f64?;
export fn remapF32(x: f32, from_min: f32, from_max: f32, to_min: f32, to_max: f32): f32;
export fn remapF64(x: f64, from_min: f64, from_max: f64, to_min: f64, to_max: f64): f64;
export fn remapClampF32(x: f32, from_min: f32, from_max: f32, to_min: f32, to_max: f32): f32;
export fn remapClampF64(x: f64, from_min: f64, from_max: f64, to_min: f64, to_max: f64): f64;
export fn roundToDecimals(value: f64, decimal_places: usize): f64;
export fn formatWithDecimalsInRange(value: f64, min_decimals: usize, max_decimals: usize, out_buf: []u8): &[]u8;
export fn formatWithMinimumDecimals(value: f64, decimals: usize, out_buf: []u8): &[]u8;
export fn almostEqual(a: f32, b: f32, epsilon: f32): bool;
export fn almostEqualF64(a: f64, b: f64, epsilon: f64): bool;
export fn normalizedAngle(angle_in: f32): f32;
export fn exponentialSmoothFactor(aggressiveness: f32, exponent: f32, dt: f32): f32;
export fn interpolationFactor(start: f32, end: f32, current_value: f32, dt: f32): f32;
export fn easeInEaseOut(t_in: f32): f32;
export fn clampF32(v: f32, lo: f32, hi: f32): f32;
export fn clampF64(v: f64, lo: f64, hi: f64): f64;
export fn atLeastF32(v: f32, min_v: f32): f32;
export fn atMostF32(v: f32, max_v: f32): f32;
export fn roundToPixelsF32(v: f32, pixels_per_point: f32): f32;
export fn floorToPixelsF32(v: f32, pixels_per_point: f32): f32;
export fn ceilToPixelsF32(v: f32, pixels_per_point: f32): f32;
export fn fastRound(v: f32): f32;
export fn sqrF32(x: f32): f32;
export fn sqrF64(x: f64): f64;
export class Vec2 {
    x: f32,
    y: f32,
    fn init(xv: f32, yv: f32): Vec2;
    fn new(xv: f32, yv: f32): Vec2;
    fn splat(v: f32): Vec2;
    fn fromArray(arr: [2]f32): Vec2;
    fn angled(angle_rad: f32): Vec2;
    fn toArray(): [2]f32;
    fn eq(other: Vec2): bool;
    fn add(rhs: Vec2): Vec2;
    fn sub(rhs: Vec2): Vec2;
    fn neg(): Vec2;
    fn mul(rhs: Vec2): Vec2;
    fn div(rhs: Vec2): Vec2;
    fn scale(s: f32): Vec2;
    fn divScalar(s: f32): Vec2;
    fn addAssign(_: auto, rhs: Vec2);
    fn subAssign(_: auto, rhs: Vec2);
    fn scaleAssign(_: auto, s: f32);
    fn length(): f32;
    fn lengthSq(): f32;
    fn normalized(): Vec2;
    fn normalize(_: auto): f32;
    fn rot90(): Vec2;
    fn angle(): f32;
    fn dot(other: Vec2): f32;
    fn cross(other: Vec2): f32;
    fn min(other: Vec2): Vec2;
    fn max(other: Vec2): Vec2;
    fn minElem(): f32;
    fn maxElem(): f32;
    fn clamp(lo: Vec2, hi: Vec2): Vec2;
    fn atLeast(min_v: Vec2): Vec2;
    fn atMost(max_v: Vec2): Vec2;
    fn abs(): Vec2;
    fn floor(): Vec2;
    fn ceil(): Vec2;
    fn round(): Vec2;
    fn isFinite(): bool;
    fn anyNan(): bool;
    fn lerp(other: Vec2, t: f32): Vec2;
    fn yx(): Vec2;
    fn sum(): f32;
    fn product(): f32;
    fn cmpLt(other: Vec2): Vec2b;
    fn cmpLe(other: Vec2): Vec2b;
    fn cmpGt(other: Vec2): Vec2b;
    fn cmpGe(other: Vec2): Vec2b;
    fn at(axis: usize): f32;
    fn setAt(_: auto, axis: usize, val: f32);
    fn mulAssign(_: auto, rhs: Vec2);
    fn divAssign(_: auto, rhs: Vec2);
    fn divScalarAssign(_: auto, s: f32);
    fn negAssign(_: auto);
    fn isNormalized(): bool;
    fn isZero(): bool;
    fn anyInfinite(): bool;
    fn approxEq(other: Vec2, eps: f32): bool;
    fn rot90CCW(): Vec2;
    fn distance(other: Vec2): f32;
    fn distanceSq(other: Vec2): f32;
    fn angleBetween(other: Vec2): f32;
    fn projectOnto(onto: Vec2): Vec2;
    fn rejectFrom(onto: Vec2): Vec2;
    fn reflect(normal: Vec2): Vec2;
    fn clampLength(min_len: f32, max_len: f32): Vec2;
    fn clampLengthMax(max_len: f32): Vec2;
    fn clampLengthMin(min_len: f32): Vec2;
    fn rem(rhs: Vec2): Vec2;
    fn recip(): Vec2;
    fn signum(): Vec2;
    fn format(buf: []u8): &[]u8;
}

export fn vec2(x: f32, y: f32): Vec2;
export class Pos2 {
    x: f32,
    y: f32,
    fn init(xv: f32, yv: f32): Pos2;
    fn new(xv: f32, yv: f32): Pos2;
    fn fromVec2(v: Vec2): Pos2;
    fn fromArray(arr: [2]f32): Pos2;
    fn toArray(): [2]f32;
    fn toVec2(): Vec2;
    fn eq(other: Pos2): bool;
    fn addVec(v: Vec2): Pos2;
    fn subVec(v: Vec2): Pos2;
    fn subPos(other: Pos2): Vec2;
    fn addVecAssign(_: auto, v: Vec2);
    fn subVecAssign(_: auto, v: Vec2);
    fn distance(other: Pos2): f32;
    fn distanceSq(other: Pos2): f32;
    fn floor(): Pos2;
    fn round(): Pos2;
    fn ceil(): Pos2;
    fn isFinite(): bool;
    fn anyNan(): bool;
    fn min(other: Pos2): Pos2;
    fn max(other: Pos2): Pos2;
    fn clamp(lo: Pos2, hi: Pos2): Pos2;
    fn lerp(other: Pos2, t: f32): Pos2;
    fn midpoint(other: Pos2): Pos2;
    fn at(axis: usize): f32;
    fn setAt(_: auto, axis: usize, val: f32);
    fn atLeast(min_p: Pos2): Pos2;
    fn atMost(max_p: Pos2): Pos2;
    fn yx(): Pos2;
    fn scaleFromOrigin(s: f32): Pos2;
    fn divFromOrigin(s: f32): Pos2;
    fn abs(): Pos2;
    fn isZero(): bool;
    fn approxEq(other: Pos2, eps: f32): bool;
    fn manhattanDistance(other: Pos2): f32;
    fn chebyshevDistance(other: Pos2): f32;
    fn projectOntoSegment(a: Pos2, b: Pos2): Pos2;
    fn distanceToSegment(a: Pos2, b: Pos2): f32;
    fn moveTowards(target: Pos2, max_delta: f32): Pos2;
    fn format(buf: []u8): &[]u8;
}

export fn pos2(x: f32, y: f32): Pos2;
export fn vec2ToPos2(v: Vec2): Pos2;
export class Rangef {
    min: f32,
    max: f32,
    fn init(min_v: f32, max_v: f32): Rangef;
    fn new(min_v: f32, max_v: f32): Rangef;
    fn fromSlice(vals: &[]f32): Rangef;
    fn point(x: f32): Rangef;
    fn fromCenterSpan(center_v: f32, span_v: f32): Rangef;
    fn eq(other: Rangef): bool;
    fn span(): f32;
    fn center(): f32;
    fn contains(x: f32): bool;
    fn containsRange(other: Rangef): bool;
    fn clamp(x: f32): f32;
    fn intersects(other: Rangef): bool;
    fn intersection(other: Rangef): Rangef;
    fn unionWith(other: Rangef): Rangef;
    fn extendWith(_: auto, x: f32);
    fn expand(amnt: f32): Rangef;
    fn shrink(amnt: f32): Rangef;
    fn translate(delta: f32): Rangef;
    fn flip(): Rangef;
    fn asPositive(): Rangef;
    fn isInverted(): bool;
    fn isFinite(): bool;
    fn anyNan(): bool;
    fn lerp(t: f32): f32;
    fn distanceTo(x: f32): f32;
    fn flipped(): Rangef;
    fn unionRange(other: Rangef): Rangef;
    fn extendWithRange(_: auto, other: Rangef);
    fn inverseLerp(x: f32): f32?;
    fn remap(x: f32, to_range: Rangef): f32;
    fn remapClamp(x: f32, to_range: Rangef): f32;
    fn scaleFromCenter(factor: f32): Rangef;
    fn splitAt(x: f32): [2]Rangef;
    fn splitAtFraction(frac: f32): [2]Rangef;
    fn isPositive(): bool;
    fn isEmpty(): bool;
    fn approxEq(other: Rangef, eps: f32): bool;
    fn round(): Rangef;
    fn floor(): Rangef;
    fn ceil(): Rangef;
    fn format(buf: []u8): &[]u8;
}

export fn rangef(min_v: f32, max_v: f32): Rangef;
export class Rot2 {
    c: f32,
    s: f32,
    fn fromAngle(angle_rad: f32): Rot2;
    fn fromAngleDeg(degrees: f32): Rot2;
    fn fromVec2(v: Vec2): Rot2;
    fn fromCosSin(c_val: f32, s_val: f32): Rot2;
    fn inverse(): Rot2;
    fn lengthSquared(): f32;
    fn length(): f32;
    fn isFinite(): bool;
    fn normalized(): Rot2;
    fn angle(): f32;
    fn mulVec(v: Vec2): Vec2;
    fn mulRot(other: Rot2): Rot2;
    fn eq(other: Rot2): bool;
    fn approxEq(other: Rot2, eps: f32): bool;
    fn angleDeg(): f32;
    fn toVec2(): Vec2;
    fn inverseMulVec(v: Vec2): Vec2;
    fn isNormalized(): bool;
    fn isIdentity(eps: f32): bool;
    fn deltaTo(other: Rot2): Rot2;
    fn pow(t: f32): Rot2;
    fn slerp(other: Rot2, t: f32): Rot2;
    fn nlerp(other: Rot2, t: f32): Rot2;
    fn format(buf: []u8): &[]u8;
}

export class Rect {
    min: Pos2,
    max: Pos2,
    fn fromMinMax(min_p: Pos2, max_p: Pos2): Rect;
    fn fromMinSize(min_p: Pos2, size_v: Vec2): Rect;
    fn fromCenterSize(center_p: Pos2, size_v: Vec2): Rect;
    fn fromXYRanges(x_range: Rangef, y_range: Rangef): Rect;
    fn fromTwoPos(a: Pos2, b: Pos2): Rect;
    fn fromPos(point: Pos2): Rect;
    fn fromArray(arr: [2]Pos2): Rect;
    fn fromPoints(points: &[]Pos2): Rect;
    fn everythingRightOf(x: f32): Rect;
    fn everythingLeftOf(x: f32): Rect;
    fn everythingBelow(y: f32): Rect;
    fn everythingAbove(y: f32): Rect;
    fn eq(other: Rect): bool;
    fn withMinX(min_x: f32): Rect;
    fn withMinY(min_y: f32): Rect;
    fn withMaxX(max_x: f32): Rect;
    fn withMaxY(max_y: f32): Rect;
    fn expand(amnt: f32): Rect;
    fn expand2(amnt: Vec2): Rect;
    fn shrink(amnt: f32): Rect;
    fn shrink2(amnt: Vec2): Rect;
    fn translate(delta: Vec2): Rect;
    fn scaleFromOrigin(factor: f32): Rect;
    fn rot90(): Rect;
    fn intersect(other: Rect): Rect;
    fn unionWith(other: Rect): Rect;
    fn extendWith(_: auto, p: Pos2);
    fn extendWithX(_: auto, x: f32);
    fn extendWithY(_: auto, y: f32);
    fn setCenter(_: auto, center_p: Pos2);
    fn setWidth(_: auto, w: f32);
    fn setHeight(_: auto, h: f32);
    fn setLeft(_: auto, x: f32);
    fn setRight(_: auto, x: f32);
    fn setTop(_: auto, y: f32);
    fn setBottom(_: auto, y: f32);
    fn size(): Vec2;
    fn width(): f32;
    fn height(): f32;
    fn area(): f32;
    fn aspectRatio(): f32;
    fn left(): f32;
    fn right(): f32;
    fn top(): f32;
    fn bottom(): f32;
    fn xRange(): Rangef;
    fn yRange(): Rangef;
    fn center(): Pos2;
    fn leftTop(): Pos2;
    fn centerTop(): Pos2;
    fn rightTop(): Pos2;
    fn leftCenter(): Pos2;
    fn rightCenter(): Pos2;
    fn leftBottom(): Pos2;
    fn centerBottom(): Pos2;
    fn rightBottom(): Pos2;
    fn lerpInside(t: Vec2): Pos2;
    fn contains(p: Pos2): bool;
    fn containsRect(other: Rect): bool;
    fn intersects(other: Rect): bool;
    fn clamp(p: Pos2): Pos2;
    fn distanceSqToPos(p: Pos2): f32;
    fn distanceToPos(p: Pos2): f32;
    fn signedDistanceToPos(p: Pos2): f32;
    fn isPositive(): bool;
    fn isNegative(): bool;
    fn isFinite(): bool;
    fn anyNan(): bool;
    fn splitLeftRightAtX(x: f32): [2]Rect;
    fn splitLeftRightAtFraction(frac: f32): [2]Rect;
    fn splitTopBottomAtY(y: f32): [2]Rect;
    fn splitTopBottomAtFraction(frac: f32): [2]Rect;
    fn floor(): Rect;
    fn round(): Rect;
    fn ceil(): Rect;
    fn toArray(): [2]Pos2;
    fn corners(): [4]Pos2;
    fn scaleFromCenter(scale_factor: f32): Rect;
    fn scaleFromCenter2(scale_factor: Vec2): Rect;
    fn rotateBb(rot: Rot2): Rect;
    fn unionRect(other: Rect): Rect;
    fn extendWithRect(_: auto, other: Rect);
    fn mulScalar(factor: f32): Rect;
    fn divScalar(factor: f32): Rect;
    fn centerX(): f32;
    fn centerY(): f32;
    fn setCenterX(_: auto, cx: f32);
    fn setCenterY(_: auto, cy: f32);
    fn leftMut(_: auto): &mut f32;
    fn rightMut(_: auto): &mut f32;
    fn topMut(_: auto): &mut f32;
    fn bottomMut(_: auto): &mut f32;
    fn squareProportions(): Vec2;
    fn lerpTowards(other: Rect, t: f32): Rect;
    fn rangeAlong(axis: usize): Rangef;
    fn sizeAlong(axis: usize): f32;
    fn bottomUpRange(): Rangef;
    fn asPositive(): Rect;
    fn approxEq(other: Rect, eps: f32): bool;
    fn intersectsRay(origin: Pos2, dir: Vec2): bool;
    fn intersectsRayFromCenter(dir: Vec2): Pos2;
    fn subtract(allocator: std.mem.Allocator, others: &[]Rect): std.ArrayListUnmanaged(Rect);
    fn format(buf: []u8): &[]u8;
}

export enum Align {
    Min,
    Center,
    Max
}

export class Align2 {
    x_align: Align,
    y_align: Align,
    fn init(xa: Align, ya: Align): Align2;
    fn x(): Align;
    fn y(): Align;
    fn eq(other: Align2): bool;
    fn toSign(): Vec2;
    fn toFactor(): Vec2;
    fn flip(): Align2;
    fn flipX(): Align2;
    fn flipY(): Align2;
    fn anchorSize(pos: Pos2, size_v: Vec2): Rect;
    fn anchorRect(rect: Rect): Rect;
    fn alignSizeWithinRect(size_v: Vec2, frame: Rect): Rect;
    fn posInRect(rect: Rect): Pos2;
    fn new(xa: Align, ya: Align): Align2;
    fn fromArray(arr: [2]Align): Align2;
    fn toArray(): [2]Align;
    fn withX(xa: Align): Align2;
    fn withY(ya: Align): Align2;
    fn setX(_: auto, xa: Align);
    fn setY(_: auto, ya: Align);
    fn flipped(): Align2;
    fn flippedX(): Align2;
    fn flippedY(): Align2;
    fn isCentered(): bool;
    fn isCorner(): bool;
    fn isEdge(): bool;
    fn name(): &[]u8;
}

export fn centerSizeInRect(size_v: Vec2, frame: Rect): Rect;
export class PivotPos {
    pivot: Align2,
    pos: Pos2,
}

export class RectAlign {
    parent: Align2,
    child: Align2,
    fn init(parent_a: Align2, child_a: Align2): RectAlign;
    fn eq(other: RectAlign): bool;
    fn flip(): RectAlign;
    fn flipX(): RectAlign;
    fn flipY(): RectAlign;
    fn gapDirection(): Vec2;
    fn alignRect(parent_rect: Rect, child_size: Vec2, gap: f32): Rect;
    fn findBestRect(parent_rect: Rect, child_size: Vec2, gap: f32, bounds: Rect): Rect;
    fn isCentered(): bool;
    fn parentAlign(): Align2;
    fn childAlign(): Align2;
    fn fromAlign2(a: Align2): RectAlign;
    fn overCorner(a: Align2): RectAlign;
    fn outside(a: Align2): RectAlign;
    fn gapVector(): Vec2;
    fn anchor(parent_rect: Rect, gap: f32): Pos2;
    fn pivotPos(parent_rect: Rect, gap: f32): PivotPos;
    fn flippedX(): RectAlign;
    fn flippedY(): RectAlign;
    fn flipped(): RectAlign;
    fn symmetries(): [3]RectAlign;
    fn findBestAlign(values_to_try: &[]RectAlign, content_rect: Rect, parent_rect: Rect, gap: f32, expected_size: Vec2): RectAlign?;
    fn name(): &[]u8;
}

export class RectTransform {
    from_rect: Rect,
    to_rect: Rect,
    fn fromTo(from_r: Rect, to_r: Rect): RectTransform;
    fn identity(r: Rect): RectTransform;
    fn from(): Rect;
    fn to(): Rect;
    fn inverse(): RectTransform;
    fn scale(): Vec2;
    fn transformVec(v: Vec2): Vec2;
    fn transformPos(p: Pos2): Pos2;
    fn transformRect(r: Rect): Rect;
    fn inverseTransformPos(p: Pos2): Pos2;
    fn inverseTransformVec(v: Vec2): Vec2;
    fn inverseTransformRect(r: Rect): Rect;
    fn eq(other: RectTransform): bool;
    fn new(from_r: Rect, to_r: Rect): RectTransform;
    fn transformX(x: f32): f32;
    fn transformY(y: f32): f32;
    fn transformPosClamped(p: Pos2): Pos2;
    fn inverseTransformX(x: f32): f32;
    fn inverseTransformY(y: f32): f32;
    fn isFinite(): bool;
}

export class TSTransform {
    scaling: f32,
    translation: Vec2,
    fn init(translation_v: Vec2, scaling_v: f32): TSTransform;
    fn fromTranslation(translation_v: Vec2): TSTransform;
    fn fromScaling(scaling_v: f32): TSTransform;
    fn eq(other: TSTransform): bool;
    fn isValid(): bool;
    fn inverse(): TSTransform;
    fn mulTransform(rhs: TSTransform): TSTransform;
    fn mulPos(p: Pos2): Pos2;
    fn mulVec(v: Vec2): Vec2;
    fn mulRect(r: Rect): Rect;
    fn inverseMulPos(p: Pos2): Pos2;
    fn inverseMulVec(v: Vec2): Vec2;
    fn inverseMulRect(r: Rect): Rect;
    fn approxEq(other: TSTransform, eps: f32): bool;
    fn new(translation_v: Vec2, scaling_v: f32): TSTransform;
    fn scaleAroundPos(pivot: Pos2, scaling_v: f32): TSTransform;
    fn withScaling(scaling_v: f32): TSTransform;
    fn withTranslation(translation_v: Vec2): TSTransform;
    fn lerp(other: TSTransform, t: f32): TSTransform;
    fn isIdentity(eps: f32): bool;
}

export fn roundUiF32(v: f32): f32;
export fn floorUiF32(v: f32): f32;
export fn ceilUiF32(v: f32): f32;
export fn roundUiVec2(v: Vec2): Vec2;
export fn floorUiVec2(v: Vec2): Vec2;
export fn ceilUiVec2(v: Vec2): Vec2;
export fn roundUiPos2(p: Pos2): Pos2;
export fn floorUiPos2(p: Pos2): Pos2;
export fn ceilUiPos2(p: Pos2): Pos2;
export fn roundUiRangef(r: Rangef): Rangef;
export fn floorUiRangef(r: Rangef): Rangef;
export fn ceilUiRangef(r: Rangef): Rangef;
export fn roundUiRect(r: Rect): Rect;
export fn floorUiRect(r: Rect): Rect;
export fn ceilUiRect(r: Rect): Rect;
export fn roundPosToPixels(p: Pos2, pixels_per_point: f32): Pos2;
export fn roundPosToPixelCenter(p: Pos2, pixels_per_point: f32): Pos2;
export fn roundVecToPixels(v: Vec2, pixels_per_point: f32): Vec2;
export fn roundRectToPixels(r: Rect, pixels_per_point: f32): Rect;
export fn roundRectToPixelCenter(r: Rect, pixels_per_point: f32): Rect;
export enum Easing {
    Linear,
    QuadraticIn,
    QuadraticOut,
    QuadraticInOut,
    CubicIn,
    CubicOut,
    CubicInOut,
    SinIn,
    SinOut,
    SinInOut,
    CircularIn,
    CircularOut,
    CircularInOut,
    ExponentialIn,
    ExponentialOut,
    ExponentialInOut,
    BackIn,
    BackOut,
    BackInOut,
    BounceIn,
    BounceOut,
    BounceInOut
}

export fn linear(t: f32): f32;
export fn quadraticIn(t_in: f32): f32;
export fn quadraticOut(t_in: f32): f32;
export fn quadraticInOut(t_in: f32): f32;
export fn cubicIn(t_in: f32): f32;
export fn cubicOut(t_in: f32): f32;
export fn cubicInOut(t_in: f32): f32;
export fn sinIn(t_in: f32): f32;
export fn sinOut(t_in: f32): f32;
export fn sinInOut(t_in: f32): f32;
export fn circularIn(t_in: f32): f32;
export fn circularOut(t_in: f32): f32;
export fn circularInOut(t_in: f32): f32;
export fn exponentialIn(t_in: f32): f32;
export fn exponentialOut(t_in: f32): f32;
export fn exponentialInOut(t_in: f32): f32;
export fn backIn(t_in: f32): f32;
export fn backOut(t_in: f32): f32;
export fn backInOut(t_in: f32): f32;
export fn bounceOut(t_in: f32): f32;
export fn bounceIn(t_in: f32): f32;
export fn bounceInOut(t_in: f32): f32;
export fn HistoryEntry(comptime T: type): type;
export fn History(comptime T: type): type;
export fn bestInRangeF64(min_v: f64, max_v: f64): f64;
export fn bestInRangeF32(min_v: f32, max_v: f32): f32;
